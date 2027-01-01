// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

// Blueprint nodes for operations that are too slow for the game thread. They work on a background thread and then
// continue on the game thread.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "SodiumCrypto.h"
#include "SodiumAsyncActions.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSodiumTextResult, const FString&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSodiumBytesResult, const TArray<uint8>&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSodiumResult);

/** Produces text. */
UCLASS()
class SODIUMUE4_API USodiumTextAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FSodiumTextResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FSodiumTextResult OnFailure;

	/** Hashes a password for storage. The result includes the salt and is meant for Verify Password (Async). */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Passwords", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Hash Password (Async)"))
	static USodiumTextAsyncAction* HashPasswordAsync(UObject* WorldContextObject, const FString& Password, ESodiumPasswordStrength Strength);

	virtual void Activate() override;

private:
	TFunction<bool(FString&)> Work;
};

/** Produces bytes. */
UCLASS()
class SODIUMUE4_API USodiumBytesAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FSodiumBytesResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FSodiumBytesResult OnFailure;

	/**
	 * Derives a 32-byte key for Encrypt Data from a password.
	 * @param Salt From Generate Password Salt. Store it, because the same salt is needed to get the same key again.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Passwords", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Derive Key From Password (Async)"))
	static USodiumBytesAsyncAction* DeriveKeyFromPasswordAsync(UObject* WorldContextObject, const FString& Password, const TArray<uint8>& Salt, ESodiumPasswordStrength Strength);

	/** Encrypts data with a password. The result includes everything except the password that decryption needs. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Passwords", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Encrypt With Password (Async)"))
	static USodiumBytesAsyncAction* EncryptWithPasswordAsync(UObject* WorldContextObject, const TArray<uint8>& Data, const FString& Password, ESodiumPasswordStrength Strength);

	/** Decrypts the result of Encrypt With Password (Async). Fails if the password is wrong or the data was modified. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Passwords", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Decrypt With Password (Async)"))
	static USodiumBytesAsyncAction* DecryptWithPasswordAsync(UObject* WorldContextObject, const TArray<uint8>& Encrypted, const FString& Password);

	/** Hashes a file of any size, for example to check a download. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Files", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Hash File (Async)"))
	static USodiumBytesAsyncAction* HashFileAsync(UObject* WorldContextObject, const FString& Filename, ESodiumHashAlgorithm Algorithm);

	virtual void Activate() override;

private:
	TFunction<bool(TArray<uint8>&)> Work;
};

/** Only succeeds or fails. */
UCLASS()
class SODIUMUE4_API USodiumAsyncAction : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FSodiumResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FSodiumResult OnFailure;

	/** Checks a password against the result of Hash Password (Async). */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Passwords", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Verify Password (Async)"))
	static USodiumAsyncAction* VerifyPasswordAsync(UObject* WorldContextObject, const FString& Password, const FString& PasswordHash);

	/** Encrypts a file of any size. The destination is only replaced if everything succeeds. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Files", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Encrypt File (Async)"))
	static USodiumAsyncAction* EncryptFileAsync(UObject* WorldContextObject, const FString& SourceFilename, const FString& DestinationFilename, const TArray<uint8>& Key);

	/** Decrypts a file from Encrypt File (Async). Fails if the key is wrong or the file was modified or truncated. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Files", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Decrypt File (Async)"))
	static USodiumAsyncAction* DecryptFileAsync(UObject* WorldContextObject, const FString& SourceFilename, const FString& DestinationFilename, const TArray<uint8>& Key);

	virtual void Activate() override;

private:
	TFunction<bool()> Work;
};
