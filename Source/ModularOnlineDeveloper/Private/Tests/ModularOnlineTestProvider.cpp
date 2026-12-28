// Copyright PoFig Games Studio. All Rights Reserved.

#include "Tests/ModularOnlineTestProvider.h"

#include "Online/OnlineAsyncOp.h"
#include "Online/OnlineErrorDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace PoFigGames::Online::Tests
{
	void FTestAccounts::Register(const TSharedRef<UE::Online::FAccountInfo>& AccountInfo)
	{
		FWriteScopeLock Lock { IndexLock };
		DoRegister(AccountInfo);
	}

	void FTestAccounts::Unregister(const TSharedRef<UE::Online::FAccountInfo>& AccountInfo)
	{
		FWriteScopeLock Lock { IndexLock };
		DoUnregister(AccountInfo);
	}

	UE::Online::TOnlineAsyncOpHandle<UE::Online::FAuthLogin> FTestAuth::Login(UE::Online::FAuthLogin::Params&& Params)
	{
		auto& Answers = GetServices<FTestOnlineServices>().GetAnswers();
		++Answers.LoginCount;
		Answers.LastCredentialsType = Params.CredentialsType;

		const auto Operation = GetOp<UE::Online::FAuthLogin>(MoveTemp(Params));

		if (Answers.bHoldsLogins)
		{
			HeldLogins.Add(Operation);
		}
		else
		{
			AnswerLogin(Operation);
		}

		return Operation->GetHandle();
	}

	UE::Online::TOnlineAsyncOpHandle<UE::Online::FAuthLogout> FTestAuth::Logout(UE::Online::FAuthLogout::Params&& Params)
	{
		++GetServices<FTestOnlineServices>().GetAnswers().LogoutCount;

		const auto Operation = GetOp<UE::Online::FAuthLogout>(MoveTemp(Params));
		HeldLogouts.Add(Operation);

		return Operation->GetHandle();
	}

	UE::Online::TOnlineAsyncOpHandle<UE::Online::FAuthQueryExternalAuthToken> FTestAuth::QueryExternalAuthToken(
		UE::Online::FAuthQueryExternalAuthToken::Params&& Params)
	{
		const auto Operation = GetOp<UE::Online::FAuthQueryExternalAuthToken>(MoveTemp(Params));

		if (GetServices<FTestOnlineServices>().GetAnswers().bGivesTokens)
		{
			Operation->SetResult({ .ExternalAuthToken = { .Type = TEXT("Test"), .Data = TEXT("Token") } });
		}
		else
		{
			Operation->SetError(UE::Online::Errors::NotImplemented());
		}

		return Operation->GetHandle();
	}

	void FTestAuth::AnswerHeldRequests()
	{
		const auto Logins = MoveTemp(HeldLogins);
		const auto Logouts = MoveTemp(HeldLogouts);

		for (const auto& Operation : Logins)
		{
			AnswerLogin(Operation);
		}

		for (const auto& Operation : Logouts)
		{
			if (const auto AccountInfo = Accounts.Find(Operation->GetParams().LocalAccountId))
			{
				SignOut(AccountInfo->PlatformUserId);
				Operation->SetResult({ });
			}
			else
			{
				Operation->SetError(UE::Online::Errors::InvalidUser());
			}
		}
	}

	void FTestAuth::SignOut(const FPlatformUserId PlatformUser)
	{
		if (const auto AccountInfo = Accounts.Find(PlatformUser))
		{
			Accounts.Unregister(AccountInfo.ToSharedRef());
			AccountInfo->LoginStatus = UE::Online::ELoginStatus::NotLoggedIn;

			OnAuthLoginStatusChangedEvent.Broadcast({ .AccountInfo = AccountInfo.ToSharedRef(), .LoginStatus = AccountInfo->LoginStatus });
		}
	}

	void FTestAuth::AnswerLogin(const UE::Online::TOnlineAsyncOpRef<UE::Online::FAuthLogin>& Operation)
	{
		const auto& TestServices = GetServices<FTestOnlineServices>();
		const auto PlatformUser = Operation->GetParams().PlatformUserId;

		if (const auto Refusal = TestServices.GetAnswers().LoginRefusals.Find(PlatformUser))
		{
			Operation->SetError(UE::Online::FOnlineError { *Refusal });
		}
		else
		{
			const auto AccountInfo = MakeShared<UE::Online::FAccountInfo>();
			// Zero is the handle of nobody.
			AccountInfo->AccountId = { TestServices.GetServicesProvider(), static_cast<uint32>(PlatformUser.GetInternalId()) + 1 };
			AccountInfo->PlatformUserId = PlatformUser;
			AccountInfo->LoginStatus = UE::Online::ELoginStatus::LoggedIn;
			AccountInfo->Attributes.Emplace(UE::Online::AccountAttributeData::DisplayName,
				FString::Printf(TEXT("%s player %d"), LexToString(TestServices.GetServicesProvider()), PlatformUser.GetInternalId()));

			Accounts.Register(AccountInfo);
			Operation->SetResult({ .AccountInfo = AccountInfo });
		}
	}

	void FTestLobbies::Initialize()
	{
		// Not the parent's, which reads the lobby schema of the project the tests happen to run in.
		TOnlineComponent<UE::Online::ILobbies>::Initialize();
	}

	UE::Online::TOnlineAsyncOpHandle<UE::Online::FFindLobbies> FTestLobbies::FindLobbies(
		UE::Online::FFindLobbies::Params&& Params)
	{
		auto& Answers = GetServices<FTestOnlineServices>().GetAnswers();
		++Answers.SearchCount;

		const auto Operation = GetOp<UE::Online::FFindLobbies>(MoveTemp(Params));

		if (Answers.SearchRefusal.IsSet())
		{
			Operation->SetError(UE::Online::FOnlineError { Answers.SearchRefusal.GetValue() });
		}
		else
		{
			Operation->SetResult({ .Lobbies = Answers.Lobbies });
		}

		return Operation->GetHandle();
	}

	UE::Online::TOnlineAsyncOpHandle<UE::Online::FQueryUserPrivilege> FTestPrivileges::QueryUserPrivilege(
		UE::Online::FQueryUserPrivilege::Params&& Params)
	{
		const auto Operation = GetOp<UE::Online::FQueryUserPrivilege>(MoveTemp(Params));
		const auto Refusal = GetServices<FTestOnlineServices>().GetAnswers().PrivilegeRefusals.Find(Operation->GetParams().Privilege);

		Operation->SetResult({ .PrivilegeResult = Refusal ? *Refusal : UE::Online::EPrivilegeResults::NoFailures });

		return Operation->GetHandle();
	}

	FTestOnlineServices::FTestOnlineServices(const UE::Online::EOnlineServices InProvider, const TSharedRef<FTestProviderAnswers>& InAnswers,
		const FName InInstanceName, const FName InInstanceConfigName)
		: Super(LexToString(InProvider), InInstanceName, InInstanceConfigName)
		, Provider(InProvider)
		, Answers(InAnswers)
	{
	}

	void FTestOnlineServices::RegisterComponents()
	{
		Components.Register<FTestAuth>(*this);

		if (Answers->bHasLobbies)
		{
			Components.Register<FTestLobbies>(*this);
		}

		if (Answers->bHasPrivileges)
		{
			Components.Register<FTestPrivileges>(*this);
		}

		Super::RegisterComponents();
	}

	FTestOnlineServicesFactory::FTestOnlineServicesFactory(const UE::Online::EOnlineServices InProvider,
		const TSharedRef<FTestProviderAnswers>& InAnswers)
		: Provider(InProvider)
		, Answers(InAnswers)
	{
	}

	TSharedPtr<UE::Online::IOnlineServices> FTestOnlineServicesFactory::Create(const FName InstanceName, const FName InstanceConfigName)
	{
		return MakeShared<FTestOnlineServices>(Provider, Answers, InstanceName, InstanceConfigName);
	}
}

#endif
