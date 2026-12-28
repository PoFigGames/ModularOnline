// Copyright PoFig Games Studio. All Rights Reserved.

#include "Core/ModularOnlineSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Online/OnlineErrorDefinitions.h"
#include "Tests/ModularOnlineTestFlags.h"
#include "Tests/ModularOnlineTestGame.h"
#include "User/ModularUserInfo.h"
#include "User/ModularUserSubsystem.h"
#include "User/ModularUserTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLoginOneProviderTest, "ModularOnline.User.Login.OneProvider", PoFigGames::Online::Tests::TestFlags)

bool FModularLoginOneProviderTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	FTestGame Game { false };

	TArray<EModularUserState> States;
	Game.GetUsers().OnUserStateChanged.AddLambda([&States](const UModularUserInfo* User)
	{
		States.Add(User->State);
	});

	TestTrue(TEXT("The login starts"), Game.LogIn(0));

	const auto Result = Game.FindLoginResult(0);
	TestTrue(TEXT("And it succeeds"), Result && Result->bWasSuccessful);

	const auto& Player = Game.GetPlayer(0);
	TestEqual(TEXT("With one provider a player is signed in as far as the platform"), Player.State, EModularUserState::LoggedInLocally);
	TestTrue(TEXT("The game hears the login begin and end"),
		States == TArray { EModularUserState::LoggingIn, EModularUserState::LoggedInLocally });
	TestTrue(TEXT("The player has an account"), Player.IsSignedInOnline());
	TestTrue(TEXT("The service role answers with the platform's account"),
		Player.GetAccountId(EModularOnlineRole::Service) == Player.GetAccountId(EModularOnlineRole::Platform));
	TestEqual(TEXT("The account's name is known"), Player.GetNickname(), FString(TEXT("GameDefined_1 player 0")));
	TestEqual(TEXT("The provider was asked once"), Game.Platform->LoginCount, 1);
	TestEqual(TEXT("The player may play"), Player.GetPrivilege(EModularOnlinePrivilege::CanPlay), EModularOnlinePrivilegeResult::Available);

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLoginTwoProvidersTest, "ModularOnline.User.Login.TwoProviders", PoFigGames::Online::Tests::TestFlags)

bool FModularLoginTwoProvidersTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	const auto Primary = FPlatformUserId::CreateFromInternalId(0);

	{
		FTestGame Game { true };
		Game.LogIn(0);

		const auto& Player = Game.GetPlayer(0);
		TestEqual(TEXT("A player carried over to the backend is online"), Player.State, EModularUserState::LoggedInOnline);
		TestEqual(TEXT("The backend was signed in to with the platform's token"),
			Game.Backend->LastCredentialsType, UE::Online::LoginCredentialsType::ExternalAuth);
		TestEqual(TEXT("And only once"), Game.Backend->LoginCount, 1);
		TestEqual(TEXT("The platform account belongs to the platform"),
			Player.GetAccountId(EModularOnlineRole::Platform).GetOnlineServicesType(), FTestGame::PlatformProvider);
		TestEqual(TEXT("The service account belongs to the backend"),
			Player.GetAccountId(EModularOnlineRole::Service).GetOnlineServicesType(), FTestGame::BackendProvider);
	}

	{
		FTestGame Game { true };
		Game.Platform->bGivesTokens = false;
		Game.LogIn(0);

		TestEqual(TEXT("Without a token the backend is signed in to on its own"), Game.GetPlayer(0).State, EModularUserState::LoggedInOnline);
		TestEqual(TEXT("With credentials of its own"), Game.Backend->LastCredentialsType, UE::Online::LoginCredentialsType::Auto);
	}

	{
		FTestGame Game { true };
		Game.Backend->LoginRefusals.Emplace(Primary, UE::Online::Errors::NoConnection());
		Game.LogIn(0);

		const auto Result = Game.FindLoginResult(0);
		TestTrue(TEXT("A player who only asked to play does so without the backend"), Result && Result->bWasSuccessful);
		TestEqual(TEXT("Signed in no further than the platform"), Game.GetPlayer(0).State, EModularUserState::LoggedInLocally);
		TestEqual(TEXT("After the token and the backend's own login were both tried"), Game.Backend->LoginCount, 2);
	}

	{
		FTestGame Game { true };
		Game.Backend->LoginRefusals.Emplace(Primary, UE::Online::Errors::NoConnection());
		Game.LogIn(0, { .RequestedPrivilege = EModularOnlinePrivilege::CanPlayOnline });

		const auto Result = Game.FindLoginResult(0);
		TestTrue(TEXT("A player who asked to play online is told the backend is out of reach"),
			Result && !Result->bWasSuccessful && Result->Category == EModularOnlineErrorCategory::NoConnection);
		TestEqual(TEXT("And the login has failed"), Game.GetPlayer(0).State, EModularUserState::LoginFailed);
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLoginGuestTest, "ModularOnline.User.Login.Guest", PoFigGames::Online::Tests::TestFlags)

bool FModularLoginGuestTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	const auto Second = FPlatformUserId::CreateFromInternalId(1);
	const FGameplayTagContainer AllowsGuests { ModularUserTags::Trait_AllowsGuests.GetTag() };
	const FModularLoginParams AsGuest { .bAllowGuest = true };

	{
		FTestGame Game { false };
		Game.GetUsers().SetTraitTags(AllowsGuests);
		Game.Platform->LoginRefusals.Emplace(Second, UE::Online::Errors::NotLoggedIn());

		Game.LogIn(0);
		Game.LogIn(1, AsGuest);

		const auto Result = Game.FindLoginResult(1);
		const auto& Player = Game.GetPlayer(1);

		TestTrue(TEXT("A second player with no account sits as a guest"), Result && Result->bWasSuccessful && Player.bIsGuest);
		TestTrue(TEXT("A guest is in the game"), Player.IsLoggedIn());
		TestFalse(TEXT("And has no account"), Player.IsSignedInOnline());
		TestEqual(TEXT("A guest may play"), Player.GetPrivilege(EModularOnlinePrivilege::CanPlay), EModularOnlinePrivilegeResult::Available);
		TestTrue(TEXT("The primary player stays who they were"), Game.GetPlayer(0).IsSignedInOnline());

		TestTrue(TEXT("A guest signs out"), Game.GetUsers().LogoutLocalUser(1));
		TestNull(TEXT("And leaves nothing behind"), Game.GetUsers().GetUserForLocalPlayerIndex(1));
		TestEqual(TEXT("The provider has nobody to sign out"), Game.Platform->LogoutCount, 0);
	}

	{
		FTestGame Game { false };
		Game.GetUsers().SetTraitTags(AllowsGuests);
		Game.LogIn(1, AsGuest);

		TestTrue(TEXT("A second player with an account plays on it"), Game.GetPlayer(1).IsSignedInOnline() && !Game.GetPlayer(1).bIsGuest);
	}

	// Everything a guest seat must not walk around, each on its own.
	const auto TestNoGuest = [this, Second](const TCHAR* What, const FGameplayTagContainer& Traits, const FModularLoginParams& Params,
		const UE::Online::FOnlineError& Refusal)
	{
		FTestGame Game { false };
		Game.GetUsers().SetTraitTags(Traits);
		Game.Platform->LoginRefusals.Emplace(Second, Refusal);
		Game.LogIn(1, Params);

		TestFalse(What, Game.GetPlayer(1).bIsGuest);
		TestEqual(*FString::Printf(TEXT("%s: the login has failed"), What), Game.GetPlayer(1).State, EModularUserState::LoginFailed);
	};

	TestNoGuest(TEXT("A refused account does not become a guest"), AllowsGuests, AsGuest, UE::Online::Errors::AccessDenied());
	TestNoGuest(TEXT("Nor a caller who did not ask for one"), AllowsGuests, FModularLoginParams { }, UE::Online::Errors::NotLoggedIn());
	TestNoGuest(TEXT("Nor anybody where the platform has no guests"), FGameplayTagContainer { }, AsGuest, UE::Online::Errors::NotLoggedIn());

	{
		FTestGame Game { true };
		Game.GetUsers().SetTraitTags(AllowsGuests);
		Game.Backend->LoginRefusals.Emplace(Second, UE::Online::Errors::NotLoggedIn());
		Game.LogIn(1, { .RequestedPrivilege = EModularOnlinePrivilege::CanPlayOnline, .bAllowGuest = true });

		TestFalse(TEXT("Nor a player the platform signed in and the backend did not"), Game.GetPlayer(1).bIsGuest);
		TestEqual(TEXT("Who is told the login failed"), Game.GetPlayer(1).State, EModularUserState::LoginFailed);
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLoginRefusedTest, "ModularOnline.User.Login.Refused", PoFigGames::Online::Tests::TestFlags)

bool FModularLoginRefusedTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	FTestGame Game { false };
	auto& Users = Game.GetUsers();
	Users.SetMaxLocalPlayers(2);

	TestFalse(TEXT("A player past the number the game allows is refused"), Game.LogIn(2));
	TestFalse(TEXT("So is a player before the first"), Game.LogIn(INDEX_NONE));
	TestFalse(TEXT("The primary player cannot be a guest"), Game.LogIn(0, { .bAllowGuest = true }));

	Users.SetTraitTags(FGameplayTagContainer { ModularUserTags::Trait_SingleOnlineUser.GetTag() });
	TestFalse(TEXT("Where there is one online user a second player joins as a guest or not at all"), Game.LogIn(1));

	TestEqual(TEXT("The provider heard of none of them"), Game.Platform->LoginCount, 0);
	TestNull(TEXT("And nobody was told of a login"), Game.FindLoginResult(0));

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLoginPrivilegeTest, "ModularOnline.User.Login.Privilege", PoFigGames::Online::Tests::TestFlags)

bool FModularLoginPrivilegeTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	const FModularLoginParams ToPlayOnline { .RequestedPrivilege = EModularOnlinePrivilege::CanPlayOnline };

	{
		FTestGame Game { false };
		Game.Platform->PrivilegeRefusals.Emplace(UE::Online::EUserPrivileges::CanPlayOnline, UE::Online::EPrivilegeResults::AgeRestrictionFailure);
		Game.LogIn(0, ToPlayOnline);

		const auto Result = Game.FindLoginResult(0);
		TestTrue(TEXT("A player who may not play online is refused"), Result && !Result->bWasSuccessful);
		TestTrue(TEXT("And told why"), Result && !Result->ErrorText.IsEmpty());
		TestEqual(TEXT("The answer is kept for a screen to read"),
			Game.GetPlayer(0).GetPrivilege(EModularOnlinePrivilege::CanPlayOnline), EModularOnlinePrivilegeResult::AgeRestricted);

		Game.LogIn(0);
		TestTrue(TEXT("The same player may still play alone"), Game.GetPlayer(0).IsLoggedIn());
	}

	{
		FTestGame Game { false };
		Game.LogIn(0, ToPlayOnline);

		TArray<EModularOnlinePrivilegeResult> Heard;
		Game.GetUsers().OnPrivilegeChanged.AddLambda([&Heard](const UModularUserInfo* /*User*/, const EModularOnlinePrivilege /*Privilege*/,
			const EModularOnlinePrivilegeResult Result)
		{
			Heard.Add(Result);
		});

		Game.Platform->PrivilegeRefusals.Emplace(UE::Online::EUserPrivileges::CanPlayOnline, UE::Online::EPrivilegeResults::AccountTypeFailure);
		Game.GetUsers().QueryPrivilege(&Game.GetPlayer(0), EModularOnlinePrivilege::CanPlayOnline);
		Game.GetUsers().QueryPrivilege(&Game.GetPlayer(0), EModularOnlinePrivilege::CanPlayOnline);

		TestTrue(TEXT("A privilege lost in the middle of a game is heard of once"),
			Heard == TArray { EModularOnlinePrivilegeResult::AccountTypeRestricted });
	}

	{
		FTestGame Game { false };
		Game.Platform->bHasPrivileges = false;
		Game.LogIn(0, ToPlayOnline);

		TestTrue(TEXT("A provider that gates nobody grants"), Game.GetPlayer(0).IsLoggedIn());
	}

	{
		AddExpectedMessagePlain(TEXT("requires a privilege check"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);

		FTestGame Game { false };
		Game.Platform->bHasPrivileges = false;
		Game.GetUsers().SetTraitTags(FGameplayTagContainer { ModularUserTags::Trait_RequiresPrivilegeCheck.GetTag() });
		Game.LogIn(0, ToPlayOnline);

		TestEqual(TEXT("A platform that has to ask and cannot lets nobody in"), Game.GetPlayer(0).State, EModularUserState::LoginFailed);
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLoginCancelTest, "ModularOnline.User.Login.Cancel", PoFigGames::Online::Tests::TestFlags)

bool FModularLoginCancelTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	{
		FTestGame Game { false };
		Game.Platform->bHoldsLogins = true;

		TestTrue(TEXT("The login starts"), Game.LogIn(0));
		TestTrue(TEXT("And waits for the provider"), Game.GetPlayer(0).IsLoggingIn());
		TestFalse(TEXT("A second one is refused meanwhile"), Game.LogIn(0));

		TestTrue(TEXT("It can be cancelled"), Game.GetUsers().CancelLogin(0));
		TestFalse(TEXT("Once"), Game.GetUsers().CancelLogin(0));

		Game.GetAuth(EModularOnlineRole::Platform)->AnswerHeldRequests();

		TestEqual(TEXT("An answer that comes too late signs nobody in"), Game.GetPlayer(0).State, EModularUserState::Unknown);
		TestFalse(TEXT("And brings no account"), Game.GetPlayer(0).GetAccountId().IsValid());
		TestNull(TEXT("Nobody is told of a login that was cancelled"), Game.FindLoginResult(0));
	}

	{
		FTestGame Game { true };
		Game.Backend->bHoldsLogins = true;
		Game.LogIn(0);
		Game.GetUsers().CancelLogin(0);
		Game.GetAuth(EModularOnlineRole::Service)->AnswerHeldRequests();

		const auto& Player = Game.GetPlayer(0);
		TestEqual(TEXT("Cancelled at the backend, a player keeps the platform"), Player.State, EModularUserState::LoggedInLocally);
		TestTrue(TEXT("With the account there"), Player.GetAccountId(EModularOnlineRole::Platform).IsValid());
		TestFalse(TEXT("And none on the backend"),
			Player.GetAccountId(EModularOnlineRole::Service).GetOnlineServicesType() == FTestGame::BackendProvider);
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularLogoutTest, "ModularOnline.User.Logout", PoFigGames::Online::Tests::TestFlags)

bool FModularLogoutTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	for (const bool bHasBackend : { false, true })
	{
		FTestGame Game { bHasBackend };
		Game.LogIn(0);

		TestTrue(TEXT("The player signs out"), Game.GetUsers().LogoutLocalUser(0));

		TArray<EModularUserState> States;
		Game.GetUsers().OnUserStateChanged.AddLambda([&States](const UModularUserInfo* User)
		{
			States.Add(User->State);
		});

		Game.GetAuth(EModularOnlineRole::Platform)->AnswerHeldRequests();
		Game.GetAuth(EModularOnlineRole::Service)->AnswerHeldRequests();

		TestEqual(TEXT("The platform is asked once"), Game.Platform->LogoutCount, 1);
		TestEqual(TEXT("The backend is asked where there is one"), Game.Backend->LogoutCount, bHasBackend ? 1 : 0);
		TestFalse(TEXT("The account is gone"), Game.GetPlayer(0).IsSignedInOnline());
		TestEqual(TEXT("The place of the primary player is empty"), Game.GetPlayer(0).State, EModularUserState::Unknown);
		TestTrue(TEXT("The provider confirming it is not reported as a failure"), States.IsEmpty());

		TestTrue(TEXT("The player can sign in again"), Game.LogIn(0) && Game.GetPlayer(0).IsSignedInOnline());
	}

	const FTestGame Empty { false };
	TestFalse(TEXT("Nobody signs out where nobody signed in"), Empty.GetUsers().LogoutLocalUser(1));

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularSignedOutByPlatformTest, "ModularOnline.User.SignedOutByPlatform", PoFigGames::Online::Tests::TestFlags)

bool FModularSignedOutByPlatformTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	const auto Primary = FPlatformUserId::CreateFromInternalId(0);

	{
		FTestGame Game { false };
		Game.LogIn(0);
		Game.GetAuth(EModularOnlineRole::Platform)->SignOut(Primary);

		TestEqual(TEXT("A player signed out by the platform has to act"), Game.GetPlayer(0).State, EModularUserState::LoginFailed);
		TestFalse(TEXT("And has no account"), Game.GetPlayer(0).IsSignedInOnline());
	}

	{
		FTestGame Game { true };
		Game.LogIn(0);
		Game.GetAuth(EModularOnlineRole::Service)->SignOut(Primary);

		TestEqual(TEXT("A player signed out by the backend plays on locally"), Game.GetPlayer(0).State, EModularUserState::LoggedInLocally);
		TestTrue(TEXT("With the platform account"), Game.GetPlayer(0).GetAccountId(EModularOnlineRole::Platform).IsValid());

		Game.GetAuth(EModularOnlineRole::Platform)->SignOut(Primary);

		TestEqual(TEXT("Until the platform signs them out too"), Game.GetPlayer(0).State, EModularUserState::LoginFailed);
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModularOnlineRolesTest, "ModularOnline.Core.Roles", PoFigGames::Online::Tests::TestFlags)

bool FModularOnlineRolesTest::RunTest(const FString& /*Parameters*/)
{
	using namespace PoFigGames::Online::Tests;

	{
		const FTestGame Game { false };
		const auto& Online = Game.GetOnline();

		TestTrue(TEXT("One provider serves every role"),
			Online.GetContext(EModularOnlineRole::Service) == Online.GetContext(EModularOnlineRole::Default));
		TestFalse(TEXT("And none is said to have its own"), Online.HasDedicatedProvider(EModularOnlineRole::Service));
		TestFalse(TEXT("So there is no backend to sign in to"), Game.GetUsers().HasSeparateServiceProvider());
	}

	{
		const FTestGame Game { true };
		const auto& Online = Game.GetOnline();

		TestEqual(TEXT("A backend takes the service role"),
			Online.GetProviderName(EModularOnlineRole::Service), FString(LexToString(FTestGame::BackendProvider)));
		TestEqual(TEXT("And leaves the platform its own"),
			Online.GetProviderName(EModularOnlineRole::Platform), FString(LexToString(FTestGame::PlatformProvider)));
		TestTrue(TEXT("Which makes it a backend to sign in to"), Game.GetUsers().HasSeparateServiceProvider());
	}

	{
		const FTestGame Game { false };
		GetMutableDefault<UModularOnlineSettings>()->ServiceProvider = LexToString(FTestGame::PlatformProvider);

		TestTrue(TEXT("Naming the default provider is served by it"), Game.GetOnline().GetContext(EModularOnlineRole::Service) != nullptr);
		TestFalse(TEXT("And makes no second one"), Game.GetUsers().HasSeparateServiceProvider());
	}

	{
		AddExpectedMessagePlain(TEXT("did not answer"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);

		const FTestGame Game { false };
		GetMutableDefault<UModularOnlineSettings>()->ServiceProvider = LexToString(UE::Online::EOnlineServices::GameDefined_3);

		TestNull(TEXT("A backend that does not answer is not replaced by the platform"),
			Game.GetOnline().GetContext(EModularOnlineRole::Service));
		TestNotNull(TEXT("Which still answers for itself"), Game.GetOnline().GetContext(EModularOnlineRole::Platform));
	}

	return true;
}

#endif
