// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SodiumCrypto.h"
#include "SodiumUE4BlueprintInterface.generated.h"

class USaveGame;

/** Blueprint nodes of the plugin. C++ code should use FSodium instead. */
UCLASS()
class SODIUMUE4_API USodiumUE4PluginBPLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// ---------------------------------------------------------------------------------------------------------------
	// Random data
	// ---------------------------------------------------------------------------------------------------------------

	/** Returns cryptographically secure random bytes. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Random")
	static TArray<uint8> GenerateRandomBytes(int32 Count = 32);

	/** Returns an unbiased, cryptographically secure random integer between Min and Max, both included. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Random")
	static int32 SecureRandomIntegerInRange(int32 Min = 0, int32 Max = 100);

	// A pure node runs again for every pin that reads it, so two nodes sharing a "nonce" would get different bytes.
	UFUNCTION(BlueprintPure, Category = "Sodium|Utility", meta = (DeprecatedFunction, DeprecationMessage = "This node returns different bytes for every connection. Use Generate Random Bytes instead."))
	static TArray<uint8> RandomBytes(int32 len);

	// ---------------------------------------------------------------------------------------------------------------
	// Encryption with a shared key. The simplest way to encrypt.
	// ---------------------------------------------------------------------------------------------------------------

	/** Returns a random 32-byte key. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core")
	static TArray<uint8> GenerateKey();

	/**
	 * Encrypts data with a 32-byte key from Generate Key. No nonce is needed.
	 * @param AdditionalData Optional. Not encrypted or stored, but Decrypt Data fails unless it gets the same value.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "AdditionalData", AdvancedDisplay = "AdditionalData"))
	static bool EncryptData(const TArray<uint8>& Data, const TArray<uint8>& Key, const TArray<uint8>& AdditionalData, TArray<uint8>& Encrypted);

	/** Decrypts the output of Encrypt Data. Returns false if the key is wrong or the data was modified. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "AdditionalData", AdvancedDisplay = "AdditionalData"))
	static bool DecryptData(const TArray<uint8>& Encrypted, const TArray<uint8>& Key, const TArray<uint8>& AdditionalData, TArray<uint8>& Data);

	/** Encrypts text with a 32-byte key from Generate Key. No nonce is needed. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core")
	static bool EncryptText(const FString& Text, const TArray<uint8>& Key, TArray<uint8>& Encrypted);

	/** Decrypts the output of Encrypt Text. Returns false if the key is wrong or the data was modified. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core")
	static bool DecryptText(const TArray<uint8>& Encrypted, const TArray<uint8>& Key, FString& Text);

	// ---------------------------------------------------------------------------------------------------------------
	// Encryption with public keys
	// ---------------------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core")
	static void GenerateKeyPair(TArray<uint8>& publicKey, TArray<uint8>& privateKey);

	/** Creates the same key pair every time it gets the same 32-byte seed. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core")
	static bool GenerateKeyPairFromSeed(const TArray<uint8>& Seed, TArray<uint8>& PublicKey, TArray<uint8>& PrivateKey);

	/** Encrypts text that only the owner of the public key can read. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "publicKey"))
	static void EncryptString(const FString& s, const TArray<uint8>& publicKey, TArray<uint8>& encrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "encrypted,publicKey,privateKey"))
	static void DecryptString(const TArray<uint8>& encrypted, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, FString& decrypted, bool& success);

	/** Encrypts data that only the owner of the public key can read. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "data,publicKey"))
	static void Encrypt(const TArray<uint8>& data, const TArray<uint8>& publicKey, TArray<uint8>& encrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "encrypted,publicKey,privateKey"))
	static void Decrypt(const TArray<uint8>& encrypted, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, TArray<uint8>& decrypted, bool& success);

	/**
	 * Encrypts data so that the recipient can verify who sent it.
	 * @param publicKey  The recipient's public key.
	 * @param privateKey Your private key.
	 * @param nonce      From Generate Asymmetric Nonce. Send it with the data, and never use it twice.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "data,publicKey,privateKey,nonce"))
	static void EncryptAuthenticated(const TArray<uint8>& data, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, const TArray<uint8>& nonce, TArray<uint8>& encrypted, bool& success);

	/**
	 * @param publicKey  The sender's public key.
	 * @param privateKey Your private key.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "encrypted,publicKey,privateKey,nonce"))
	static void DecryptAuthenticated(const TArray<uint8>& encrypted, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, const TArray<uint8>& nonce, TArray<uint8>& decrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static TArray<uint8> GenerateAsymmetricNonce();

	UFUNCTION(BlueprintPure, Category = "Sodium|Core")
	static int32 AsymmetricNonceLength();

	// ---------------------------------------------------------------------------------------------------------------
	// Encryption with a shared key and a nonce that you store yourself. Encrypt Data is easier to use safely.
	// ---------------------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "key,nonce"))
	static void EncryptStringSymmetric(const FString& s, const TArray<uint8>& key, const TArray<uint8>& nonce, TArray<uint8>& encrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "encrypted,key,nonce"))
	static void DecryptStringSymmetric(const TArray<uint8>& encrypted, const TArray<uint8>& key, const TArray<uint8>& nonce, FString& decrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "data,key,nonce"))
	static void EncryptSymmetric(const TArray<uint8>& data, const TArray<uint8>& key, const TArray<uint8>& nonce, TArray<uint8>& encrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Core", meta = (AutoCreateRefTerm = "encrypted,key,nonce"))
	static void DecryptSymmetric(const TArray<uint8>& encrypted, const TArray<uint8>& key, const TArray<uint8>& nonce, TArray<uint8>& decrypted, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static TArray<uint8> GenerateSymmetricNonce();

	UFUNCTION(BlueprintPure, Category = "Sodium|Core")
	static int32 SymmetricNonceLength();

	// ---------------------------------------------------------------------------------------------------------------
	// Signatures
	// ---------------------------------------------------------------------------------------------------------------

	/** Generates keys for Sign Data. They do not work with the encryption nodes. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Signatures")
	static void GenerateSigningKeyPair(TArray<uint8>& PublicKey, TArray<uint8>& SecretKey);

	/** Creates a 64-byte signature that proves the data came from the owner of the secret key. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Signatures")
	static bool SignData(const TArray<uint8>& Data, const TArray<uint8>& SecretKey, TArray<uint8>& Signature);

	UFUNCTION(BlueprintPure, Category = "Sodium|Signatures")
	static bool VerifySignature(const TArray<uint8>& Data, const TArray<uint8>& Signature, const TArray<uint8>& PublicKey);

	// ---------------------------------------------------------------------------------------------------------------
	// Key exchange and key derivation
	// ---------------------------------------------------------------------------------------------------------------

	/** Generates keys for Client Session Keys and Server Session Keys. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Keys")
	static void GenerateKeyExchangeKeyPair(TArray<uint8>& PublicKey, TArray<uint8>& SecretKey);

	/** Call on the client after receiving the server's public key. Use the keys with Encrypt Data and Decrypt Data. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Keys")
	static bool ClientSessionKeys(const TArray<uint8>& ClientPublicKey, const TArray<uint8>& ClientSecretKey, const TArray<uint8>& ServerPublicKey, TArray<uint8>& ReceiveKey, TArray<uint8>& SendKey);

	/** Call on the server after receiving the client's public key. Use the keys with Encrypt Data and Decrypt Data. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Keys")
	static bool ServerSessionKeys(const TArray<uint8>& ServerPublicKey, const TArray<uint8>& ServerSecretKey, const TArray<uint8>& ClientPublicKey, TArray<uint8>& ReceiveKey, TArray<uint8>& SendKey);

	/**
	 * Derives independent keys from one master key, for example one per save slot.
	 * @param Context Up to 8 ASCII characters naming what the key is for, such as "SaveGame".
	 */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Keys")
	static bool DeriveSubkey(const TArray<uint8>& MasterKey, int64 SubkeyId, const FString& Context, TArray<uint8>& Key);

	/** Returns 16 random bytes for Derive Key From Password (Async). */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Passwords")
	static TArray<uint8> GeneratePasswordSalt();

	/** Returns true if the stored hash uses another strength and should be replaced at the next login. */
	UFUNCTION(BlueprintPure, Category = "Sodium|Passwords")
	static bool PasswordNeedsRehash(const FString& PasswordHash, ESodiumPasswordStrength Strength);

	// ---------------------------------------------------------------------------------------------------------------
	// Save games
	// ---------------------------------------------------------------------------------------------------------------

	/** Like Save Game to Slot, but encrypted and protected against modification. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|SaveGame")
	static bool SaveEncryptedGameToSlot(USaveGame* SaveGameObject, const FString& SlotName, int32 UserIndex, const TArray<uint8>& Key);

	/** Returns nothing if the slot is missing, was modified or was saved with another key. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|SaveGame")
	static USaveGame* LoadEncryptedGameFromSlot(const FString& SlotName, int32 UserIndex, const TArray<uint8>& Key);

	// ---------------------------------------------------------------------------------------------------------------
	// Hashes and message authentication
	// ---------------------------------------------------------------------------------------------------------------

	/** Not for passwords. Use Hash Password (Async) for those. */
	UFUNCTION(BlueprintPure, Category = "Sodium|Hashing")
	static TArray<uint8> HashData(const TArray<uint8>& Data, ESodiumHashAlgorithm Algorithm);

	/** Returns the hash of the UTF-8 text in hexadecimal. Not for passwords. */
	UFUNCTION(BlueprintPure, Category = "Sodium|Hashing")
	static FString HashText(const FString& Text, ESodiumHashAlgorithm Algorithm);

	/** Computes an HMAC-SHA256, as used by many web services to authenticate requests. */
	UFUNCTION(BlueprintCallable, Category = "Sodium|Hashing")
	static bool HmacSha256(const TArray<uint8>& Data, const TArray<uint8>& Key, TArray<uint8>& Mac);

	UFUNCTION(BlueprintPure, Category = "Sodium|Hashing")
	static bool VerifyHmacSha256(const TArray<uint8>& Mac, const TArray<uint8>& Data, const TArray<uint8>& Key);

	// ---------------------------------------------------------------------------------------------------------------
	// Conversions
	// ---------------------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Sodium|Utility", meta = (DisplayName = "String to Bytes (UTF-8)"))
	static TArray<uint8> StringToBytes(const FString& Text);

	UFUNCTION(BlueprintPure, Category = "Sodium|Utility", meta = (DisplayName = "Bytes to String (UTF-8)"))
	static FString BytesToString(const TArray<uint8>& Data);

	UFUNCTION(BlueprintPure, Category = "Sodium|Utility")
	static FString ToHex(const TArray<uint8>& Data);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static bool FromHex(const FString& Hex, TArray<uint8>& Data);

	/** Base64 that is safe in URLs and file names, without padding. */
	UFUNCTION(BlueprintPure, Category = "Sodium|Utility")
	static FString ToBase64Url(const TArray<uint8>& Data);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static bool FromBase64Url(const FString& Base64, TArray<uint8>& Data);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility", meta = (AutoCreateRefTerm = "data"))
	static FString ToBase64(const TArray<uint8>& data);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static FString ToBase64S(const FString& data);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static TArray<uint8> FromBase64(const FString& data, bool& success);

	UFUNCTION(BlueprintCallable, Category = "Sodium|Utility")
	static FString FromBase64S(const FString& data, bool& success);

	/** Compares secrets without revealing through timing where they differ. */
	UFUNCTION(BlueprintPure, Category = "Sodium|Utility")
	static bool SecureEquals(const TArray<uint8>& A, const TArray<uint8>& B);
};
