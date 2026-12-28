// Copyright PoFig Games Studio. All Rights Reserved.

#pragma once

#include "Online/AuthCommon.h"
#include "Online/LobbiesCommon.h"
#include "Online/OnlineServicesCommon.h"
#include "Online/OnlineServicesRegistry.h"
#include "Online/PrivilegesCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace PoFigGames::Online::Tests
{
	/**
	 * @struct FTestProviderAnswers
	 *
	 * @brief What a provider of the tests answers, and what it was asked.
	 *
	 * Held by the test and by the services alike, so a test can change an answer in the middle of a game.
	 */
	struct FTestProviderAnswers
	{
		/** Why a system user is not signed in. One that is not named here has an account. */
		TMap<FPlatformUserId, UE::Online::FOnlineError> LoginRefusals { };

		/** What keeps an account from a privilege. One that is not named here is granted. */
		TMap<UE::Online::EUserPrivileges, UE::Online::EPrivilegeResults> PrivilegeRefusals { };

		/** What a search finds. */
		TArray<TSharedRef<const UE::Online::FLobby>> Lobbies { };

		/** Why a search fails, while it does. */
		TOptional<UE::Online::FOnlineError> SearchRefusal { };

		/** The components this provider implements beside signing in. Read once, when the services are created. */
		bool bHasLobbies { true };
		bool bHasPrivileges { true };

		/** Whether an account can be carried over to another provider. */
		bool bGivesTokens { true };

		/** Whether a login waits for FTestAuth::AnswerHeldRequests rather than being answered at once. */
		bool bHoldsLogins { false };

		/** What the provider was asked, and how the last login introduced itself. */
		int32 LoginCount { 0 };
		int32 LogoutCount { 0 };
		int32 SearchCount { 0 };
		FName LastCredentialsType { };
	};


	/**
	 * @class FTestAccounts
	 *
	 * @brief The accounts signed in on a provider of the tests.
	 */
	class FTestAccounts final : public UE::Online::FAccountInfoRegistry
	{
	public:
		void Register(const TSharedRef<UE::Online::FAccountInfo>& AccountInfo);
		void Unregister(const TSharedRef<UE::Online::FAccountInfo>& AccountInfo);
	};


	/**
	 * @class FTestAuth
	 *
	 * @brief Signs in whoever the answers do not refuse.
	 */
	class FTestAuth final : public UE::Online::FAuthCommon
	{
	public:
		using Super = UE::Online::FAuthCommon;

		using Super::Super;

#pragma region IAuth
		virtual UE::Online::TOnlineAsyncOpHandle<UE::Online::FAuthLogin> Login(UE::Online::FAuthLogin::Params&& Params) override;
		virtual UE::Online::TOnlineAsyncOpHandle<UE::Online::FAuthLogout> Logout(UE::Online::FAuthLogout::Params&& Params) override;
		virtual UE::Online::TOnlineAsyncOpHandle<UE::Online::FAuthQueryExternalAuthToken> QueryExternalAuthToken(
			UE::Online::FAuthQueryExternalAuthToken::Params&& Params) override;
#pragma endregion IAuth

		/** Answers every login and logout still waiting. A logout always waits, as it does on a real provider. */
		void AnswerHeldRequests();

		/** Signs an account out without the game having asked, as a platform does. */
		void SignOut(FPlatformUserId PlatformUser);

	protected:
		FTestAccounts Accounts { };

		TArray<UE::Online::TOnlineAsyncOpRef<UE::Online::FAuthLogin>> HeldLogins { };
		TArray<UE::Online::TOnlineAsyncOpRef<UE::Online::FAuthLogout>> HeldLogouts { };


#pragma region FAuthCommon
		virtual const UE::Online::FAccountInfoRegistry& GetAccountInfoRegistry() const override { return Accounts; }
#pragma endregion FAuthCommon

		void AnswerLogin(const UE::Online::TOnlineAsyncOpRef<UE::Online::FAuthLogin>& Operation);
	};


	/**
	 * @class FTestLobbies
	 *
	 * @brief Finds the lobbies named in the answers.
	 */
	class FTestLobbies final : public UE::Online::FLobbiesCommon
	{
	public:
		using Super = UE::Online::FLobbiesCommon;

		using Super::Super;

#pragma region FLobbiesCommon
		virtual void Initialize() override;
		virtual UE::Online::TOnlineAsyncOpHandle<UE::Online::FFindLobbies> FindLobbies(UE::Online::FFindLobbies::Params&& Params) override;
#pragma endregion FLobbiesCommon
	};


	/**
	 * @class FTestPrivileges
	 *
	 * @brief Grants whatever the answers do not refuse.
	 */
	class FTestPrivileges final : public UE::Online::FPrivilegesCommon
	{
	public:
		using Super = UE::Online::FPrivilegesCommon;

		using Super::Super;

#pragma region IPrivileges
		virtual UE::Online::TOnlineAsyncOpHandle<UE::Online::FQueryUserPrivilege> QueryUserPrivilege(
			UE::Online::FQueryUserPrivilege::Params&& Params) override;
#pragma endregion IPrivileges
	};


	/**
	 * @class FTestOnlineServices
	 *
	 * @brief A provider that exists only in the tests and answers what it is told to.
	 */
	class FTestOnlineServices final : public UE::Online::FOnlineServicesCommon
	{
	public:
		using Super = UE::Online::FOnlineServicesCommon;


		FTestProviderAnswers& GetAnswers() const { return *Answers; }


		FTestOnlineServices(UE::Online::EOnlineServices InProvider, const TSharedRef<FTestProviderAnswers>& InAnswers,
			FName InInstanceName, FName InInstanceConfigName);

#pragma region FOnlineServicesCommon
		virtual void RegisterComponents() override;
		virtual UE::Online::EOnlineServices GetServicesProvider() const override { return Provider; }
#pragma endregion FOnlineServicesCommon

	protected:
		UE::Online::EOnlineServices Provider { UE::Online::EOnlineServices::None };
		TSharedRef<FTestProviderAnswers> Answers;
	};


	/**
	 * @class FTestOnlineServicesFactory
	 *
	 * @brief Creates a provider of the tests when the engine asks for it by name.
	 */
	class FTestOnlineServicesFactory final : public UE::Online::IOnlineServicesFactory
	{
	public:
		FTestOnlineServicesFactory(UE::Online::EOnlineServices InProvider, const TSharedRef<FTestProviderAnswers>& InAnswers);

#pragma region IOnlineServicesFactory
		virtual TSharedPtr<UE::Online::IOnlineServices> Create(FName InstanceName, FName InstanceConfigName) override;
#pragma endregion IOnlineServicesFactory

	protected:
		UE::Online::EOnlineServices Provider { UE::Online::EOnlineServices::None };
		TSharedRef<FTestProviderAnswers> Answers;
	};
}

#endif
