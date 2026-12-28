// Copyright PoFig Games Studio. All Rights Reserved.

#include "Core/ModularOnlineTags.h"
#include "Match/ModularMatchSubsystem.h"
#include "Match/ModularMatchTypes.h"
#include "Misc/AutomationTest.h"
#include "Online/OnlineErrorDefinitions.h"
#include "Tests/ModularOnlineTestFlags.h"
#include "Tests/ModularOnlineTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace PoFigGames::Online::Tests
{
	/**
	 * @struct FTestSearch
	 *
	 * @brief What a search answered.
	 */
	struct FTestSearch
	{
		TOptional<FModularOnlineResult> Result { };
		TArray<FModularMatchInfo> Matches { };


		bool Succeeded() const { return Result.IsSet() && Result->bWasSuccessful; }
		bool FailedWith(const EModularOnlineErrorCategory Category) const
		{
			return Result.IsSet() && !Result->bWasSuccessful && Result->Category == Category;
		}
	};


	static TSharedRef<const UE::Online::FLobby> MakeLobby(const UE::Online::EOnlineServices Provider, const uint32 Handle,
		const TMap<UE::Online::FSchemaAttributeId, UE::Online::FSchemaVariant>& Attributes = { })
	{
		const auto Lobby = MakeShared<UE::Online::FLobby>();
		Lobby->LobbyId = { Provider, Handle };
		Lobby->MaxMembers = 4;
		Lobby->JoinPolicy = UE::Online::ELobbyJoinPolicy::PublicAdvertised;
		Lobby->Attributes = Attributes;

		return Lobby;
	}

	/** Every answer of the tests' providers comes before the call returns. */
	static FTestSearch Search(const FTestGame& Game, const FModularMatchSearchParams& Params = FModularMatchSearchParams { })
	{
		FTestSearch Found;

		Game.GetMatches().FindMatches(0, Params, FModularMatchSearchDelegate::CreateLambda([&Found](const FModularOnlineResult& Result,
			const TArray<FModularMatchInfo>& Matches)
		{
			Found.Result = Result;
			Found.Matches = Matches;
		}));

		return Found;
	}

	/** One host that published on both roles, and another that published on the platform only. */
	static void PublishTwoGames(const FTestGame& Game)
	{
		GetMutableDefault<UModularCrossPlaySettings>()->CrossPlayPolicy = EModularCrossPlayPolicy::BothRoles;

		const auto OnTheBackend = MakeLobby(FTestGame::BackendProvider, 1);

		Game.Backend->Lobbies = { OnTheBackend };
		Game.Platform->Lobbies =
		{
			MakeLobby(FTestGame::PlatformProvider, 1, { { TEXT("LinkedMatchId"), ToLogString(OnTheBackend->LobbyId) } }),
			MakeLobby(FTestGame::PlatformProvider, 2)
		};
	}
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularSearchOneRoleTest, "ModularOnline.Match.Search.OneRole", PoFigGames::Online::Tests::TestFlags)

bool FModularSearchOneRoleTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	{
		FTestGame Game { true };
		PublishTwoGames(Game);
		GetMutableDefault<UModularCrossPlaySettings>()->CrossPlayPolicy = EModularCrossPlayPolicy::SingleRole;

		TestTrue(TEXT("Nobody searches before signing in"), Search(Game).FailedWith(EModularOnlineErrorCategory::NotLoggedIn));

		Game.LogIn(0);
		const auto Found = Search(Game);

		TestTrue(TEXT("The match role is searched"),
			Found.Succeeded() && Found.Matches.Num() == 1 && Found.Matches[0].Handle.Role == EModularOnlineRole::Service);
		TestEqual(TEXT("And nothing else is"), Game.Platform->SearchCount, 0);
	}

	{
		// Both roles are asked for and one provider serves them, so the second search would only repeat the first.
		AddExpectedMessagePlain(TEXT("Cross play asks for two publications"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);

		FTestGame Game { false };
		PublishTwoGames(Game);
		Game.LogIn(0);

		TestEqual(TEXT("One provider lists what it has"), Search(Game).Matches.Num(), 2);
		TestEqual(TEXT("And is searched once"), Game.Platform->SearchCount, 1);
	}

	{
		AddExpectedMessagePlain(TEXT("does not implement"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);

		FTestGame Game { false };
		Game.Platform->bHasLobbies = false;
		Game.LogIn(0);

		const auto Found = Search(Game);
		TestTrue(TEXT("A provider without lobbies says so"), Found.FailedWith(EModularOnlineErrorCategory::NotSupported));
		TestTrue(TEXT("And names what is missing"),
			Found.Result.IsSet() && Found.Result->MissingFeature == ModularOnlineTags::Feature_Lobbies.GetTag());
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularSearchBothRolesTest, "ModularOnline.Match.Search.BothRoles", PoFigGames::Online::Tests::TestFlags)

bool FModularSearchBothRolesTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	FTestGame Game { true };
	PublishTwoGames(Game);
	Game.LogIn(0);

	{
		const auto Found = Search(Game);

		TestTrue(TEXT("A game published twice is listed once"), Found.Succeeded() && Found.Matches.Num() == 2);

		if (Found.Matches.Num() == 2)
		{
			TestEqual(TEXT("On the match role"), Found.Matches[0].Handle.Role, EModularOnlineRole::Service);
			TestEqual(TEXT("The other game is reached through the platform"), Found.Matches[1].Handle.Role, EModularOnlineRole::Platform);
			TestTrue(TEXT("And is the other host's"), Found.Matches[1].Handle.LobbyId == Game.Platform->Lobbies[1]->LobbyId);
		}
	}

	TestEqual(TEXT("A search answers with no more than it was asked for"), Search(Game, { .MaxResults = 1 }).Matches.Num(), 1);

	{
		const TGuardValue<FName> NoLink { GetMutableDefault<UModularCrossPlaySettings>()->MatchLinkAttribute, FName { } };

		TestEqual(TEXT("With no link configured a game published twice is listed twice"), Search(Game).Matches.Num(), 3);
	}

	{
		Game.Platform->SearchRefusal = UE::Online::Errors::NoConnection();
		const auto Found = Search(Game);
		Game.Platform->SearchRefusal.Reset();

		TestTrue(TEXT("The platform failing does not lose what the backend found"), Found.Succeeded() && Found.Matches.Num() == 1);
	}

	{
		Game.Backend->SearchRefusal = UE::Online::Errors::NoConnection();
		const auto Found = Search(Game);
		Game.Backend->SearchRefusal.Reset();

		TestTrue(TEXT("The backend failing fails the search"), Found.FailedWith(EModularOnlineErrorCategory::NoConnection));
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularSearchCrossPlayTest, "ModularOnline.Match.Search.CrossPlay", PoFigGames::Online::Tests::TestFlags)

bool FModularSearchCrossPlayTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	{
		FTestGame Game { true };
		PublishTwoGames(Game);
		Game.LogIn(0);

		const auto Found = Search(Game, { .CrossPlay = EModularCrossPlayScope::OwnPlatformOnly });
		TestEqual(TEXT("A search of the own platform lists what is published there"), Found.Matches.Num(), 2);
		TestEqual(TEXT("And leaves the backend alone"), Game.Backend->SearchCount, 0);
	}

	{
		FTestGame Game { true };
		PublishTwoGames(Game);
		Game.Platform->PrivilegeRefusals.Emplace(UE::Online::EUserPrivileges::CanCrossPlay, UE::Online::EPrivilegeResults::OnlinePlayRestricted);
		Game.LogIn(0);

		const auto Found = Search(Game);
		TestTrue(TEXT("An account that may not cross play still finds its own platform"), Found.Succeeded() && Found.Matches.Num() == 2);
		TestEqual(TEXT("And is kept off the backend, whatever it asked for"), Game.Backend->SearchCount, 0);
	}

	{
		FTestGame Game { true };
		PublishTwoGames(Game);
		Game.Backend->Lobbies = { MakeLobby(FTestGame::BackendProvider, 1, { { TEXT("CrossPlay"), FString(TEXT("0")) } }) };
		Game.LogIn(0);

		const auto Found = Search(Game);
		const bool bOnlyThePlatform = !Found.Matches.ContainsByPredicate([](const FModularMatchInfo& Match)
		{
			return Match.Handle.Role != EModularOnlineRole::Platform;
		});

		TestTrue(TEXT("A host that refuses cross play is not listed on the backend"), Found.Succeeded() && bOnlyThePlatform);
		TestEqual(TEXT("Only where its own platform published it"), Found.Matches.Num(), 2);
	}

	return true;
}

#endif
