// Copyright PoFig Games Studio. All Rights Reserved.

#pragma once

#include "Core/ModularOnlineSettings.h"
#include "Core/ModularOnlineTypes.h"
#include "Tests/ModularOnlineTestProvider.h"
#include "UObject/StrongObjectPtr.h"
#include "User/ModularUserTypes.h"

class UGameInstance;
class UModularMatchSubsystem;
class UModularOnlineSubsystem;
class UModularUserInfo;
class UModularUserSubsystem;

#if WITH_DEV_AUTOMATION_TESTS

namespace PoFigGames::Online::Tests
{
	/**
	 * @class FTestGame
	 *
	 * @brief A game instance with the real subsystems of this plugin over providers of the tests.
	 *
	 * Everything is asked the way a game asks it. The settings a test changes are put back with the game.
	 */
	class FTestGame final
	{
	public:
		/** The provider of the machine, and the one that takes the service role in a game with a backend of its own. */
		static constexpr UE::Online::EOnlineServices PlatformProvider { UE::Online::EOnlineServices::GameDefined_1 };
		static constexpr UE::Online::EOnlineServices BackendProvider { UE::Online::EOnlineServices::GameDefined_2 };

		const TSharedRef<FTestProviderAnswers> Platform { MakeShared<FTestProviderAnswers>() };
		const TSharedRef<FTestProviderAnswers> Backend { MakeShared<FTestProviderAnswers>() };


		explicit FTestGame(bool bHasBackend);
		~FTestGame();

		UE_NONCOPYABLE(FTestGame);

		UModularOnlineSubsystem& GetOnline() const;
		UModularUserSubsystem& GetUsers() const;
		UModularMatchSubsystem& GetMatches() const;

		/** How signing in works on the provider of a role. */
		TSharedPtr<FTestAuth> GetAuth(EModularOnlineRole Role) const;

		/** Signs a player in as the system user of the same index. */
		bool LogIn(int32 LocalPlayerIndex, FModularLoginParams Params = FModularLoginParams { });

		/** The player at an index, or an empty record where there is none. */
		const UModularUserInfo& GetPlayer(int32 LocalPlayerIndex) const;

		/** What the last login of a player ended with, or nothing while none has. */
		const FModularOnlineResult* FindLoginResult(int32 LocalPlayerIndex) const;

	protected:
		TGuardValue<FString> ServiceProvider;
		TGuardValue<EModularOnlineRole> MatchRole;
		TGuardValue<EModularOnlineRole> CompanionMatchRole;
		TGuardValue<EModularMatchBackendKind> MatchBackend;
		TGuardValue<EModularCrossPlayPolicy> CrossPlayPolicy;
		TGuardValue<EModularMatchBackendKind> CompanionMatchBackend;
		TGuardValue<FName> MatchCrossPlayAttribute;
		TGuardValue<FName> MatchLinkAttribute;

		/** What the project names as the platform's provider, taken away while the tests bring their own. */
		FString ConfiguredPlatformServices { };

		TStrongObjectPtr<UGameInstance> GameInstance { };
		TMap<int32, FModularOnlineResult> LoginResults { };
	};
}

#endif
