// Copyright PoFig Games Studio. All Rights Reserved.

#include "Tests/ModularOnlineTestGame.h"

#include "Core/ModularOnlineSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Match/ModularMatchSubsystem.h"
#include "Misc/ConfigCacheIni.h"
#include "User/ModularUserInfo.h"
#include "User/ModularUserSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace PoFigGames::Online::Tests
{
	FTestGame::FTestGame(const bool bHasBackend)
		: ServiceProvider(GetMutableDefault<UModularOnlineSettings>()->ServiceProvider, bHasBackend ? LexToString(BackendProvider) : TEXT(""))
		, MatchRole(GetMutableDefault<UModularOnlineSettings>()->MatchRole, EModularOnlineRole::Service)
		, CompanionMatchRole(GetMutableDefault<UModularOnlineSettings>()->CompanionMatchRole, EModularOnlineRole::Platform)
		, MatchBackend(GetMutableDefault<UModularMatchBackendSettings>()->MatchBackend, EModularMatchBackendKind::Lobbies)
		, CrossPlayPolicy(GetMutableDefault<UModularCrossPlaySettings>()->CrossPlayPolicy, EModularCrossPlayPolicy::SingleRole)
		, CompanionMatchBackend(GetMutableDefault<UModularCrossPlaySettings>()->CompanionMatchBackend, EModularMatchBackendKind::Lobbies)
		, MatchCrossPlayAttribute(GetMutableDefault<UModularCrossPlaySettings>()->MatchCrossPlayAttribute, TEXT("CrossPlay"))
		, MatchLinkAttribute(GetMutableDefault<UModularCrossPlaySettings>()->MatchLinkAttribute, TEXT("LinkedMatchId"))
	{
		if (GConfig->GetString(TEXT("OnlineServices"), TEXT("PlatformServices"), ConfiguredPlatformServices, GEngineIni))
		{
			GConfig->RemoveKey(TEXT("OnlineServices"), TEXT("PlatformServices"), GEngineIni);
		}

		auto& Registry = UE::Online::FOnlineServicesRegistry::Get();
		Registry.RegisterServicesFactory(PlatformProvider, MakeUnique<FTestOnlineServicesFactory>(PlatformProvider, Platform));
		Registry.RegisterServicesFactory(BackendProvider, MakeUnique<FTestOnlineServicesFactory>(BackendProvider, Backend));
		Registry.SetDefaultServiceOverride(PlatformProvider);

		GameInstance.Reset(NewObject<UGameInstance>(GEngine));
		GameInstance->InitializeStandalone();

		GetUsers().OnLoginComplete.AddLambda([this](const UModularUserInfo* User, const FModularOnlineResult& Result)
		{
			LoginResults.Add(User->LocalPlayerIndex, Result);
		});
	}

	FTestGame::~FTestGame()
	{
		const auto World = GameInstance->GetWorld();

		GameInstance->Shutdown();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		GameInstance.Reset();

		// The registry logs an error, which fails the test, when anything still holds the services by now.
		auto& Registry = UE::Online::FOnlineServicesRegistry::Get();
		Registry.ClearDefaultServiceOverride();
		Registry.UnregisterServicesFactory(BackendProvider);
		Registry.UnregisterServicesFactory(PlatformProvider);

		if (!ConfiguredPlatformServices.IsEmpty())
		{
			GConfig->SetString(TEXT("OnlineServices"), TEXT("PlatformServices"), *ConfiguredPlatformServices, GEngineIni);
		}
	}

	UModularOnlineSubsystem& FTestGame::GetOnline() const
	{
		return *GameInstance->GetSubsystem<UModularOnlineSubsystem>();
	}

	UModularUserSubsystem& FTestGame::GetUsers() const
	{
		return *GameInstance->GetSubsystem<UModularUserSubsystem>();
	}

	UModularMatchSubsystem& FTestGame::GetMatches() const
	{
		return *GameInstance->GetSubsystem<UModularMatchSubsystem>();
	}

	TSharedPtr<FTestAuth> FTestGame::GetAuth(const EModularOnlineRole Role) const
	{
		return StaticCastSharedPtr<FTestAuth>(GetOnline().GetInterface<UE::Online::IAuth>(Role));
	}

	bool FTestGame::LogIn(const int32 LocalPlayerIndex, FModularLoginParams Params)
	{
		Params.LocalPlayerIndex = LocalPlayerIndex;
		Params.PlatformUser = FPlatformUserId::CreateFromInternalId(LocalPlayerIndex);

		return GetUsers().LoginLocalUser(Params);
	}

	const UModularUserInfo& FTestGame::GetPlayer(const int32 LocalPlayerIndex) const
	{
		const auto Player = GetUsers().GetUserForLocalPlayerIndex(LocalPlayerIndex);

		return Player ? *Player : *GetDefault<UModularUserInfo>();
	}

	const FModularOnlineResult* FTestGame::FindLoginResult(const int32 LocalPlayerIndex) const
	{
		return LoginResults.Find(LocalPlayerIndex);
	}
}

#endif
