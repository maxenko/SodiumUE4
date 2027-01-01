// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "SodiumCrypto.generated.h"

/** Cost of password hashing. Higher costs slow down attackers and the game alike. */
UENUM(BlueprintType)
enum class ESodiumPasswordStrength : uint8
{
	/** 64 MB of memory. For logins and other operations the player waits for. */
	Interactive,
	/** 256 MB of memory. */
	Moderate,
	/** 1 GB of memory and several seconds. Not suitable for consoles or mobile devices. */
	Sensitive
};

UENUM(BlueprintType)
enum class ESodiumHashAlgorithm : uint8
{
	/** Fast, 32 bytes. The best choice unless another system dictates the algorithm. */
	Blake2b UMETA(DisplayName = "BLAKE2b"),
	/** 32 bytes. */
	Sha256 UMETA(DisplayName = "SHA-256"),
	/** 64 bytes. */
	Sha512 UMETA(DisplayName = "SHA-512")
};

/**
 * C++ API of the plugin. All functions are thread-safe and may be called from any thread.
 *
 * Functions that return bool check the length of every key, nonce and signature. On failure they return false and
 * leave their outputs empty. An output may be the same array as an input.
 */
class SODIUMUE4_API FSodium
{
public:
	static constexpr int32 KeyBytes = 32;
	static constexpr int32 SeedBytes = 32;
	static constexpr int32 BoxPublicKeyBytes = 32;
	static constexpr int32 BoxSecretKeyBytes = 32;
	static constexpr int32 SignPublicKeyBytes = 32;
	static constexpr int32 SignSecretKeyBytes = 64;
	static constexpr int32 SignatureBytes = 64;
	static constexpr int32 NonceBytes = 24;
	static constexpr int32 PasswordSaltBytes = 16;
	static constexpr int32 KeyContextCharacters = 8;

	/** Prepares libsodium. Every other function calls this itself. */
	static bool Initialize();

	// ---------------------------------------------------------------------------------------------------------------
	// Random data
	// ---------------------------------------------------------------------------------------------------------------

	static void RandomBytes(TArrayView<uint8> OutBytes);
	static TArray<uint8> RandomBytes(int32 Count);

	/** Returns an unbiased random number between 0 and UpperBound - 1. */
	static uint32 RandomUniform(uint32 UpperBound);

	/** Returns a random 32-byte key for Encrypt, SecretBoxEncrypt, DeriveSubkey or EncryptFile. */
	static TArray<uint8> GenerateKey();

	/** Returns a random 24-byte nonce for BoxEncrypt or SecretBoxEncrypt. */
	static TArray<uint8> GenerateNonce();

	// ---------------------------------------------------------------------------------------------------------------
	// Encryption with a shared key
	// ---------------------------------------------------------------------------------------------------------------

	/**
	 * Encrypts with XChaCha20-Poly1305. The nonce is generated and stored in front of the ciphertext, so there is
	 * nothing else to keep. The output is 40 bytes longer than the input.
	 *
	 * @param AdditionalData Optional data that is authenticated but neither encrypted nor stored. Decrypt needs the
	 *                       same value, so it can tie a message to a player, a slot or a protocol version.
	 */
	static bool Encrypt(TArray<uint8>& OutEncrypted, TArrayView<const uint8> Data, TArrayView<const uint8> Key, TArrayView<const uint8> AdditionalData = TArrayView<const uint8>());
	static bool Decrypt(TArray<uint8>& OutData, TArrayView<const uint8> Encrypted, TArrayView<const uint8> Key, TArrayView<const uint8> AdditionalData = TArrayView<const uint8>());

	/** Encrypts with a key derived from a password. Slow by design, so prefer a background thread. */
	static bool EncryptWithPassword(TArray<uint8>& OutEncrypted, TArrayView<const uint8> Data, const FString& Password, ESodiumPasswordStrength Strength = ESodiumPasswordStrength::Interactive);
	static bool DecryptWithPassword(TArray<uint8>& OutData, TArrayView<const uint8> Encrypted, const FString& Password);

	/** libsodium's crypto_secretbox (XSalsa20-Poly1305). Never use a nonce twice with the same key. */
	static bool SecretBoxEncrypt(TArray<uint8>& OutEncrypted, TArrayView<const uint8> Data, TArrayView<const uint8> Nonce, TArrayView<const uint8> Key);
	static bool SecretBoxDecrypt(TArray<uint8>& OutData, TArrayView<const uint8> Encrypted, TArrayView<const uint8> Nonce, TArrayView<const uint8> Key);

	// ---------------------------------------------------------------------------------------------------------------
	// Encryption with public keys
	// ---------------------------------------------------------------------------------------------------------------

	static void GenerateBoxKeyPair(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey);
	static bool BoxKeyPairFromSeed(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey, TArrayView<const uint8> Seed);

	/** Encrypts for the owner of PublicKey. The recipient cannot tell who sent the message. */
	static bool SealedBoxEncrypt(TArray<uint8>& OutEncrypted, TArrayView<const uint8> Data, TArrayView<const uint8> PublicKey);
	static bool SealedBoxDecrypt(TArray<uint8>& OutData, TArrayView<const uint8> Encrypted, TArrayView<const uint8> PublicKey, TArrayView<const uint8> SecretKey);

	/** libsodium's crypto_box. The recipient can verify the sender. Never use a nonce twice with the same keys. */
	static bool BoxEncrypt(TArray<uint8>& OutEncrypted, TArrayView<const uint8> Data, TArrayView<const uint8> Nonce, TArrayView<const uint8> RecipientPublicKey, TArrayView<const uint8> SenderSecretKey);
	static bool BoxDecrypt(TArray<uint8>& OutData, TArrayView<const uint8> Encrypted, TArrayView<const uint8> Nonce, TArrayView<const uint8> SenderPublicKey, TArrayView<const uint8> RecipientSecretKey);

	// ---------------------------------------------------------------------------------------------------------------
	// Signatures (Ed25519)
	// ---------------------------------------------------------------------------------------------------------------

	static void GenerateSigningKeyPair(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey);
	static bool SigningKeyPairFromSeed(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey, TArrayView<const uint8> Seed);
	static bool Sign(TArray<uint8>& OutSignature, TArrayView<const uint8> Data, TArrayView<const uint8> SecretKey);
	static bool VerifySignature(TArrayView<const uint8> Signature, TArrayView<const uint8> Data, TArrayView<const uint8> PublicKey);

	// ---------------------------------------------------------------------------------------------------------------
	// Key exchange and key derivation
	// ---------------------------------------------------------------------------------------------------------------

	static void GenerateKeyExchangeKeyPair(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey);

	/** Computes the client's session keys. They match the server's keys with receive and send swapped. */
	static bool ClientSessionKeys(TArray<uint8>& OutReceiveKey, TArray<uint8>& OutSendKey, TArrayView<const uint8> ClientPublicKey, TArrayView<const uint8> ClientSecretKey, TArrayView<const uint8> ServerPublicKey);
	static bool ServerSessionKeys(TArray<uint8>& OutReceiveKey, TArray<uint8>& OutSendKey, TArrayView<const uint8> ServerPublicKey, TArrayView<const uint8> ServerSecretKey, TArrayView<const uint8> ClientPublicKey);

	/**
	 * Derives an independent 32-byte key from a master key.
	 *
	 * @param Context Up to 8 ASCII characters naming what the key is for, such as "SaveGame".
	 */
	static bool DeriveSubkey(TArray<uint8>& OutKey, TArrayView<const uint8> MasterKey, uint64 SubkeyId, const FString& Context);

	// ---------------------------------------------------------------------------------------------------------------
	// Passwords (Argon2id). Slow by design, so prefer a background thread.
	// ---------------------------------------------------------------------------------------------------------------

	/** Returns a string to store for VerifyPassword, or an empty string on failure. It includes the salt and cost. */
	static FString HashPassword(const FString& Password, ESodiumPasswordStrength Strength = ESodiumPasswordStrength::Interactive);
	static bool VerifyPassword(const FString& Password, const FString& PasswordHash);

	/** Returns true if the hash was created with another strength and should be replaced at the next login. */
	static bool PasswordNeedsRehash(const FString& PasswordHash, ESodiumPasswordStrength Strength);

	/** Derives a 32-byte key. Salt is 16 random bytes that must be stored to derive the same key again. */
	static bool DeriveKeyFromPassword(TArray<uint8>& OutKey, const FString& Password, TArrayView<const uint8> Salt, ESodiumPasswordStrength Strength = ESodiumPasswordStrength::Interactive);

	// ---------------------------------------------------------------------------------------------------------------
	// Hashes and message authentication
	// ---------------------------------------------------------------------------------------------------------------

	static TArray<uint8> Hash(TArrayView<const uint8> Data, ESodiumHashAlgorithm Algorithm = ESodiumHashAlgorithm::Blake2b);
	static bool HashFile(TArray<uint8>& OutHash, const FString& Filename, ESodiumHashAlgorithm Algorithm = ESodiumHashAlgorithm::Blake2b);

	/** HMAC-SHA256, as used by many web services. Keys may have any length except 0. */
	static bool HmacSha256(TArray<uint8>& OutMac, TArrayView<const uint8> Data, TArrayView<const uint8> Key);
	static bool VerifyHmacSha256(TArrayView<const uint8> Mac, TArrayView<const uint8> Data, TArrayView<const uint8> Key);

	// ---------------------------------------------------------------------------------------------------------------
	// Files
	// ---------------------------------------------------------------------------------------------------------------

	/**
	 * Encrypts a file of any size without loading it into memory. Neither function touches DestinationFilename until
	 * the whole result is written and, when decrypting, authenticated.
	 */
	static bool EncryptFile(const FString& SourceFilename, const FString& DestinationFilename, TArrayView<const uint8> Key);
	static bool DecryptFile(const FString& SourceFilename, const FString& DestinationFilename, TArrayView<const uint8> Key);

	// ---------------------------------------------------------------------------------------------------------------
	// Utilities
	// ---------------------------------------------------------------------------------------------------------------

	static TArray<uint8> StringToBytes(const FString& String);
	static FString BytesToString(TArrayView<const uint8> Utf8);

	static FString ToHex(TArrayView<const uint8> Data);
	static bool FromHex(TArray<uint8>& OutData, const FString& Hex);

	/** Base64 that is safe in URLs and file names, without padding. */
	static FString ToBase64Url(TArrayView<const uint8> Data);
	static bool FromBase64Url(TArray<uint8>& OutData, const FString& Base64);

	/** Compares secrets without revealing through timing where they differ. */
	static bool SecureEquals(TArrayView<const uint8> A, TArrayView<const uint8> B);

	/** Overwrites the array's memory, then empties it. */
	static void SecureEmpty(TArray<uint8>& Secret);
};
