// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#include "SodiumAsyncActions.h"

#include "Async/Async.h"
#include "UObject/WeakObjectPtr.h"

namespace SodiumAsyncPrivate
{
	template <typename ActionType, typename WorkType>
	ActionType* MakeAction(UObject* WorldContextObject, WorkType ActionType::*WorkMember, WorkType&& Work)
	{
		ActionType* Action = NewObject<ActionType>();
		Action->*WorkMember = MoveTemp(Work);
		Action->RegisterWithGameInstance(WorldContextObject);
		return Action;
	}

	/**
	 * Runs Work on a pool thread, then Finish on the game thread unless the action is gone by then, for example because
	 * the game ended.
	 */
	template <typename ResultType, typename ActionType>
	void Run(ActionType* Action, TFunction<bool(ResultType&)> Work, void (*Finish)(ActionType&, bool, const ResultType&))
	{
		TWeakObjectPtr<ActionType> WeakAction(Action);
		Async(EAsyncExecution::ThreadPool, [WeakAction, Work = MoveTemp(Work), Finish]()
		{
			ResultType Result{};
			const bool bSuccess = Work && Work(Result);
			AsyncTask(ENamedThreads::GameThread, [WeakAction, bSuccess, Result = MoveTemp(Result), Finish]()
			{
				if (ActionType* FinishedAction = WeakAction.Get())
				{
					Finish(*FinishedAction, bSuccess, Result);
					FinishedAction->SetReadyToDestroy();
				}
			});
		});
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------------------------------------------------

USodiumTextAsyncAction* USodiumTextAsyncAction::HashPasswordAsync(UObject* WorldContextObject, const FString& Password, ESodiumPasswordStrength Strength)
{
	return SodiumAsyncPrivate::MakeAction<USodiumTextAsyncAction, TFunction<bool(FString&)>>(WorldContextObject, &USodiumTextAsyncAction::Work, [Password, Strength](FString& Result)
	{
		Result = FSodium::HashPassword(Password, Strength);
		return !Result.IsEmpty();
	});
}

void USodiumTextAsyncAction::Activate()
{
	SodiumAsyncPrivate::Run<FString, USodiumTextAsyncAction>(this, MoveTemp(Work), [](USodiumTextAsyncAction& Action, bool bSuccess, const FString& Result)
	{
		(bSuccess ? Action.OnSuccess : Action.OnFailure).Broadcast(Result);
	});
}

// ---------------------------------------------------------------------------------------------------------------------
// Bytes
// ---------------------------------------------------------------------------------------------------------------------

USodiumBytesAsyncAction* USodiumBytesAsyncAction::DeriveKeyFromPasswordAsync(UObject* WorldContextObject, const FString& Password, const TArray<uint8>& Salt, ESodiumPasswordStrength Strength)
{
	return SodiumAsyncPrivate::MakeAction<USodiumBytesAsyncAction, TFunction<bool(TArray<uint8>&)>>(WorldContextObject, &USodiumBytesAsyncAction::Work, [Password, Salt, Strength](TArray<uint8>& Result)
	{
		return FSodium::DeriveKeyFromPassword(Result, Password, Salt, Strength);
	});
}

USodiumBytesAsyncAction* USodiumBytesAsyncAction::EncryptWithPasswordAsync(UObject* WorldContextObject, const TArray<uint8>& Data, const FString& Password, ESodiumPasswordStrength Strength)
{
	return SodiumAsyncPrivate::MakeAction<USodiumBytesAsyncAction, TFunction<bool(TArray<uint8>&)>>(WorldContextObject, &USodiumBytesAsyncAction::Work, [Data, Password, Strength](TArray<uint8>& Result)
	{
		return FSodium::EncryptWithPassword(Result, Data, Password, Strength);
	});
}

USodiumBytesAsyncAction* USodiumBytesAsyncAction::DecryptWithPasswordAsync(UObject* WorldContextObject, const TArray<uint8>& Encrypted, const FString& Password)
{
	return SodiumAsyncPrivate::MakeAction<USodiumBytesAsyncAction, TFunction<bool(TArray<uint8>&)>>(WorldContextObject, &USodiumBytesAsyncAction::Work, [Encrypted, Password](TArray<uint8>& Result)
	{
		return FSodium::DecryptWithPassword(Result, Encrypted, Password);
	});
}

USodiumBytesAsyncAction* USodiumBytesAsyncAction::HashFileAsync(UObject* WorldContextObject, const FString& Filename, ESodiumHashAlgorithm Algorithm)
{
	return SodiumAsyncPrivate::MakeAction<USodiumBytesAsyncAction, TFunction<bool(TArray<uint8>&)>>(WorldContextObject, &USodiumBytesAsyncAction::Work, [Filename, Algorithm](TArray<uint8>& Result)
	{
		return FSodium::HashFile(Result, Filename, Algorithm);
	});
}

void USodiumBytesAsyncAction::Activate()
{
	SodiumAsyncPrivate::Run<TArray<uint8>, USodiumBytesAsyncAction>(this, MoveTemp(Work), [](USodiumBytesAsyncAction& Action, bool bSuccess, const TArray<uint8>& Result)
	{
		(bSuccess ? Action.OnSuccess : Action.OnFailure).Broadcast(Result);
	});
}

// ---------------------------------------------------------------------------------------------------------------------
// Success or failure
// ---------------------------------------------------------------------------------------------------------------------

USodiumAsyncAction* USodiumAsyncAction::VerifyPasswordAsync(UObject* WorldContextObject, const FString& Password, const FString& PasswordHash)
{
	return SodiumAsyncPrivate::MakeAction<USodiumAsyncAction, TFunction<bool()>>(WorldContextObject, &USodiumAsyncAction::Work, [Password, PasswordHash]()
	{
		return FSodium::VerifyPassword(Password, PasswordHash);
	});
}

USodiumAsyncAction* USodiumAsyncAction::EncryptFileAsync(UObject* WorldContextObject, const FString& SourceFilename, const FString& DestinationFilename, const TArray<uint8>& Key)
{
	return SodiumAsyncPrivate::MakeAction<USodiumAsyncAction, TFunction<bool()>>(WorldContextObject, &USodiumAsyncAction::Work, [SourceFilename, DestinationFilename, Key]()
	{
		return FSodium::EncryptFile(SourceFilename, DestinationFilename, Key);
	});
}

USodiumAsyncAction* USodiumAsyncAction::DecryptFileAsync(UObject* WorldContextObject, const FString& SourceFilename, const FString& DestinationFilename, const TArray<uint8>& Key)
{
	return SodiumAsyncPrivate::MakeAction<USodiumAsyncAction, TFunction<bool()>>(WorldContextObject, &USodiumAsyncAction::Work, [SourceFilename, DestinationFilename, Key]()
	{
		return FSodium::DecryptFile(SourceFilename, DestinationFilename, Key);
	});
}

void USodiumAsyncAction::Activate()
{
	TFunction<bool()> SimpleWork = MoveTemp(Work);
	SodiumAsyncPrivate::Run<bool, USodiumAsyncAction>(this, [SimpleWork](bool&) { return SimpleWork && SimpleWork(); }, [](USodiumAsyncAction& Action, bool bSuccess, const bool&)
	{
		(bSuccess ? Action.OnSuccess : Action.OnFailure).Broadcast();
	});
}
