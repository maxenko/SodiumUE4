// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#include "SodiumCrypto.h"

#include "SodiumUE4Log.h"
#include "sodium.h"

static_assert(FSodium::KeyBytes == crypto_secretbox_KEYBYTES, "Key size changed");
static_assert(FSodium::KeyBytes == crypto_aead_xchacha20poly1305_ietf_KEYBYTES, "Key size changed");
static_assert(FSodium::KeyBytes == crypto_secretstream_xchacha20poly1305_KEYBYTES, "Key size changed");
static_assert(FSodium::KeyBytes == crypto_kdf_KEYBYTES, "Key size changed");
static_assert(FSodium::KeyBytes == crypto_kx_SESSIONKEYBYTES, "Key size changed");
static_assert(FSodium::SeedBytes == crypto_box_SEEDBYTES, "Seed size changed");
static_assert(FSodium::SeedBytes == crypto_sign_SEEDBYTES, "Seed size changed");
static_assert(FSodium::BoxPublicKeyBytes == crypto_box_PUBLICKEYBYTES, "Key size changed");
static_assert(FSodium::BoxSecretKeyBytes == crypto_box_SECRETKEYBYTES, "Key size changed");
static_assert(FSodium::BoxPublicKeyBytes == crypto_kx_PUBLICKEYBYTES, "Key size changed");
static_assert(FSodium::BoxSecretKeyBytes == crypto_kx_SECRETKEYBYTES, "Key size changed");
static_assert(FSodium::SignPublicKeyBytes == crypto_sign_PUBLICKEYBYTES, "Key size changed");
static_assert(FSodium::SignSecretKeyBytes == crypto_sign_SECRETKEYBYTES, "Key size changed");
static_assert(FSodium::SignatureBytes == crypto_sign_BYTES, "Signature size changed");
static_assert(FSodium::NonceBytes == crypto_box_NONCEBYTES, "Nonce size changed");
static_assert(FSodium::NonceBytes == crypto_secretbox_NONCEBYTES, "Nonce size changed");
static_assert(FSodium::NonceBytes == crypto_aead_xchacha20poly1305_ietf_NPUBBYTES, "Nonce size changed");
static_assert(FSodium::PasswordSaltBytes == crypto_pwhash_SALTBYTES, "Salt size changed");
static_assert(FSodium::KeyContextCharacters == crypto_kdf_CONTEXTBYTES, "Context size changed");

namespace SodiumCryptoPrivate
{
	using FBytes = TArrayView<const uint8>;

	constexpr int32 AeadOverhead = FSodium::NonceBytes + crypto_aead_xchacha20poly1305_ietf_ABYTES;

	/** Empty arrays have a null data pointer, which libsodium does not accept everywhere. */
	const uint8* DataOf(FBytes Bytes)
	{
		static const uint8 Empty = 0;
		return Bytes.Num() > 0 ? Bytes.GetData() : &Empty;
	}

	bool HasSize(const TCHAR* Name, FBytes Bytes, int32 Expected)
	{
		if (Bytes.Num() == Expected)
		{
			return true;
		}
		UE_LOG(LogSodium, Warning, TEXT("%s must be %d bytes long, not %d."), Name, Expected, Bytes.Num());
		return false;
	}

	/** Checks that the result still fits into a TArray. */
	bool CanGrow(FBytes Bytes, int32 Overhead)
	{
		if (Bytes.Num() <= MAX_int32 - Overhead)
		{
			return true;
		}
		UE_LOG(LogSodium, Warning, TEXT("The data is too large to encrypt in memory. Use EncryptFile instead."));
		return false;
	}

	/** Moves the result to the output on success. On failure, no partial result remains. */
	bool Finish(bool bSuccess, TArray<uint8>& Result, TArray<uint8>& Out)
	{
		if (bSuccess)
		{
			Out = MoveTemp(Result);
			return true;
		}
		FSodium::SecureEmpty(Result);
		Out.Empty();
		return false;
	}

	void GetPasswordLimits(ESodiumPasswordStrength Strength, unsigned long long& OutOperations, size_t& OutMemory)
	{
		switch (Strength)
		{
		case ESodiumPasswordStrength::Sensitive:
			OutOperations = crypto_pwhash_OPSLIMIT_SENSITIVE;
			OutMemory = crypto_pwhash_MEMLIMIT_SENSITIVE;
			break;
		case ESodiumPasswordStrength::Moderate:
			OutOperations = crypto_pwhash_OPSLIMIT_MODERATE;
			OutMemory = crypto_pwhash_MEMLIMIT_MODERATE;
			break;
		case ESodiumPasswordStrength::Interactive:
		default:
			OutOperations = crypto_pwhash_OPSLIMIT_INTERACTIVE;
			OutMemory = crypto_pwhash_MEMLIMIT_INTERACTIVE;
			break;
		}
	}

	/** A password as UTF-8 that is overwritten when it goes out of scope. */
	struct FPasswordUtf8
	{
		explicit FPasswordUtf8(const FString& Password) : Bytes(FSodium::StringToBytes(Password)) {}
		~FPasswordUtf8() { FSodium::SecureEmpty(Bytes); }

		const char* Get() const { return reinterpret_cast<const char*>(DataOf(Bytes)); }
		unsigned long long Num() const { return static_cast<unsigned long long>(Bytes.Num()); }

	private:
		TArray<uint8> Bytes;
	};

	/** Password hashes contain ASCII only. Anything else cannot be a hash. */
	bool CopyPasswordHash(const FString& PasswordHash, char (&OutHash)[crypto_pwhash_STRBYTES])
	{
		FMemory::Memzero(OutHash, sizeof(OutHash));
		if (PasswordHash.IsEmpty() || PasswordHash.Len() >= static_cast<int32>(sizeof(OutHash)))
		{
			return false;
		}
		for (int32 Index = 0; Index < PasswordHash.Len(); ++Index)
		{
			const TCHAR Character = PasswordHash[Index];
			if (Character <= 0 || Character > 127)
			{
				return false;
			}
			OutHash[Index] = static_cast<char>(Character);
		}
		return true;
	}

	using FSessionKeysFunction = int (*)(unsigned char*, unsigned char*, const unsigned char*, const unsigned char*, const unsigned char*);

	bool SessionKeys(FSessionKeysFunction Function, TArray<uint8>& OutReceiveKey, TArray<uint8>& OutSendKey, FBytes OwnPublicKey, FBytes OwnSecretKey, FBytes OtherPublicKey)
	{
		TArray<uint8> ReceiveKey;
		TArray<uint8> SendKey;
		bool bSuccess = FSodium::Initialize()
			&& HasSize(TEXT("Public key"), OwnPublicKey, FSodium::BoxPublicKeyBytes)
			&& HasSize(TEXT("Secret key"), OwnSecretKey, FSodium::BoxSecretKeyBytes)
			&& HasSize(TEXT("Other public key"), OtherPublicKey, FSodium::BoxPublicKeyBytes);
		if (bSuccess)
		{
			ReceiveKey.SetNumUninitialized(FSodium::KeyBytes);
			SendKey.SetNumUninitialized(FSodium::KeyBytes);
			bSuccess = Function(ReceiveKey.GetData(), SendKey.GetData(), OwnPublicKey.GetData(), OwnSecretKey.GetData(), OtherPublicKey.GetData()) == 0;
		}
		Finish(bSuccess, ReceiveKey, OutReceiveKey);
		return Finish(bSuccess, SendKey, OutSendKey);
	}
}

using namespace SodiumCryptoPrivate;

bool FSodium::Initialize()
{
	static const bool bInitialized = sodium_init() >= 0;
	if (!bInitialized)
	{
		UE_LOG(LogSodium, Error, TEXT("libsodium could not be initialized."));
	}
	return bInitialized;
}

// ---------------------------------------------------------------------------------------------------------------------
// Random data
// ---------------------------------------------------------------------------------------------------------------------

void FSodium::RandomBytes(TArrayView<uint8> OutBytes)
{
	// Continuing without randomness would silently create predictable keys.
	verifyf(Initialize(), TEXT("No secure random numbers without libsodium."));
	if (OutBytes.Num() > 0)
	{
		randombytes_buf(OutBytes.GetData(), OutBytes.Num());
	}
}

TArray<uint8> FSodium::RandomBytes(int32 Count)
{
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(FMath::Max(Count, 0));
	RandomBytes(MakeArrayView(Bytes));
	return Bytes;
}

uint32 FSodium::RandomUniform(uint32 UpperBound)
{
	verifyf(Initialize(), TEXT("No secure random numbers without libsodium."));
	return randombytes_uniform(UpperBound);
}

TArray<uint8> FSodium::GenerateKey()
{
	return RandomBytes(KeyBytes);
}

TArray<uint8> FSodium::GenerateNonce()
{
	return RandomBytes(NonceBytes);
}

// ---------------------------------------------------------------------------------------------------------------------
// Encryption with a shared key
// ---------------------------------------------------------------------------------------------------------------------

bool FSodium::Encrypt(TArray<uint8>& OutEncrypted, FBytes Data, FBytes Key, FBytes AdditionalData)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Key"), Key, KeyBytes) || !CanGrow(Data, AeadOverhead))
	{
		return Finish(false, Result, OutEncrypted);
	}

	Result.SetNumUninitialized(Data.Num() + AeadOverhead);
	uint8* Nonce = Result.GetData();
	randombytes_buf(Nonce, NonceBytes);
	const int Error = crypto_aead_xchacha20poly1305_ietf_encrypt(Nonce + NonceBytes, nullptr, DataOf(Data), Data.Num(), DataOf(AdditionalData), AdditionalData.Num(), nullptr, Nonce, Key.GetData());
	return Finish(Error == 0, Result, OutEncrypted);
}

bool FSodium::Decrypt(TArray<uint8>& OutData, FBytes Encrypted, FBytes Key, FBytes AdditionalData)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Key"), Key, KeyBytes) || Encrypted.Num() < AeadOverhead)
	{
		return Finish(false, Result, OutData);
	}

	// One spare byte, so that GetData() is never null.
	Result.Reserve(Encrypted.Num() - AeadOverhead + 1);
	Result.SetNumUninitialized(Encrypted.Num() - AeadOverhead);
	const uint8* Nonce = Encrypted.GetData();
	const int Error = crypto_aead_xchacha20poly1305_ietf_decrypt(Result.GetData(), nullptr, nullptr, Nonce + NonceBytes, Encrypted.Num() - NonceBytes, DataOf(AdditionalData), AdditionalData.Num(), Nonce, Key.GetData());
	return Finish(Error == 0, Result, OutData);
}

namespace SodiumCryptoPrivate
{
	// Layout: magic (4), format version (1), strength (1), salt (16), then the output of FSodium::Encrypt. The header
	// is authenticated as additional data.
	constexpr uint8 PasswordMagic[4] = { 'S', 'U', 'E', 'P' };
	constexpr uint8 PasswordFormatVersion = 1;
	constexpr int32 PasswordSaltOffset = 6;
	constexpr int32 PasswordHeaderBytes = PasswordSaltOffset + FSodium::PasswordSaltBytes;
}

bool FSodium::EncryptWithPassword(TArray<uint8>& OutEncrypted, FBytes Data, const FString& Password, ESodiumPasswordStrength Strength)
{
	TArray<uint8> Result;
	if (!Initialize() || !CanGrow(Data, PasswordHeaderBytes + AeadOverhead))
	{
		return Finish(false, Result, OutEncrypted);
	}

	Result.Reserve(PasswordHeaderBytes + Data.Num() + AeadOverhead);
	Result.Append(PasswordMagic, sizeof(PasswordMagic));
	Result.Add(PasswordFormatVersion);
	Result.Add(static_cast<uint8>(Strength));
	Result.Append(RandomBytes(PasswordSaltBytes));

	TArray<uint8> Key;
	TArray<uint8> Ciphertext;
	const bool bSuccess = DeriveKeyFromPassword(Key, Password, FBytes(Result.GetData() + PasswordSaltOffset, PasswordSaltBytes), Strength)
		&& Encrypt(Ciphertext, Data, Key, Result);
	SecureEmpty(Key);
	Result.Append(Ciphertext);
	return Finish(bSuccess, Result, OutEncrypted);
}

bool FSodium::DecryptWithPassword(TArray<uint8>& OutData, FBytes Encrypted, const FString& Password)
{
	TArray<uint8> Result;
	// The strength comes from untrusted data. The enum bounds how much memory it can make us allocate.
	if (Encrypted.Num() < PasswordHeaderBytes + AeadOverhead
		|| FMemory::Memcmp(Encrypted.GetData(), PasswordMagic, sizeof(PasswordMagic)) != 0
		|| Encrypted[4] != PasswordFormatVersion
		|| Encrypted[5] > static_cast<uint8>(ESodiumPasswordStrength::Sensitive))
	{
		return Finish(false, Result, OutData);
	}

	TArray<uint8> Key;
	const bool bSuccess = DeriveKeyFromPassword(Key, Password, Encrypted.Slice(PasswordSaltOffset, PasswordSaltBytes), static_cast<ESodiumPasswordStrength>(Encrypted[5]))
		&& Decrypt(Result, Encrypted.Slice(PasswordHeaderBytes, Encrypted.Num() - PasswordHeaderBytes), Key, Encrypted.Slice(0, PasswordHeaderBytes));
	SecureEmpty(Key);
	return Finish(bSuccess, Result, OutData);
}

bool FSodium::SecretBoxEncrypt(TArray<uint8>& OutEncrypted, FBytes Data, FBytes Nonce, FBytes Key)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Nonce"), Nonce, NonceBytes) || !HasSize(TEXT("Key"), Key, KeyBytes) || !CanGrow(Data, crypto_secretbox_MACBYTES))
	{
		return Finish(false, Result, OutEncrypted);
	}

	Result.SetNumUninitialized(Data.Num() + crypto_secretbox_MACBYTES);
	const int Error = crypto_secretbox_easy(Result.GetData(), DataOf(Data), Data.Num(), Nonce.GetData(), Key.GetData());
	return Finish(Error == 0, Result, OutEncrypted);
}

bool FSodium::SecretBoxDecrypt(TArray<uint8>& OutData, FBytes Encrypted, FBytes Nonce, FBytes Key)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Nonce"), Nonce, NonceBytes) || !HasSize(TEXT("Key"), Key, KeyBytes) || Encrypted.Num() < static_cast<int32>(crypto_secretbox_MACBYTES))
	{
		return Finish(false, Result, OutData);
	}

	Result.Reserve(Encrypted.Num());
	Result.SetNumUninitialized(Encrypted.Num() - crypto_secretbox_MACBYTES);
	const int Error = crypto_secretbox_open_easy(Result.GetData(), Encrypted.GetData(), Encrypted.Num(), Nonce.GetData(), Key.GetData());
	return Finish(Error == 0, Result, OutData);
}

// ---------------------------------------------------------------------------------------------------------------------
// Encryption with public keys
// ---------------------------------------------------------------------------------------------------------------------

void FSodium::GenerateBoxKeyPair(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey)
{
	BoxKeyPairFromSeed(OutPublicKey, OutSecretKey, RandomBytes(SeedBytes));
}

bool FSodium::BoxKeyPairFromSeed(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey, FBytes Seed)
{
	TArray<uint8> PublicKey;
	TArray<uint8> SecretKey;
	bool bSuccess = Initialize() && HasSize(TEXT("Seed"), Seed, SeedBytes);
	if (bSuccess)
	{
		PublicKey.SetNumUninitialized(BoxPublicKeyBytes);
		SecretKey.SetNumUninitialized(BoxSecretKeyBytes);
		bSuccess = crypto_box_seed_keypair(PublicKey.GetData(), SecretKey.GetData(), Seed.GetData()) == 0;
	}
	Finish(bSuccess, PublicKey, OutPublicKey);
	return Finish(bSuccess, SecretKey, OutSecretKey);
}

bool FSodium::SealedBoxEncrypt(TArray<uint8>& OutEncrypted, FBytes Data, FBytes PublicKey)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Public key"), PublicKey, BoxPublicKeyBytes) || !CanGrow(Data, crypto_box_SEALBYTES))
	{
		return Finish(false, Result, OutEncrypted);
	}

	Result.SetNumUninitialized(Data.Num() + crypto_box_SEALBYTES);
	const int Error = crypto_box_seal(Result.GetData(), DataOf(Data), Data.Num(), PublicKey.GetData());
	return Finish(Error == 0, Result, OutEncrypted);
}

bool FSodium::SealedBoxDecrypt(TArray<uint8>& OutData, FBytes Encrypted, FBytes PublicKey, FBytes SecretKey)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Public key"), PublicKey, BoxPublicKeyBytes) || !HasSize(TEXT("Secret key"), SecretKey, BoxSecretKeyBytes) || Encrypted.Num() < static_cast<int32>(crypto_box_SEALBYTES))
	{
		return Finish(false, Result, OutData);
	}

	Result.Reserve(Encrypted.Num());
	Result.SetNumUninitialized(Encrypted.Num() - crypto_box_SEALBYTES);
	const int Error = crypto_box_seal_open(Result.GetData(), Encrypted.GetData(), Encrypted.Num(), PublicKey.GetData(), SecretKey.GetData());
	return Finish(Error == 0, Result, OutData);
}

bool FSodium::BoxEncrypt(TArray<uint8>& OutEncrypted, FBytes Data, FBytes Nonce, FBytes RecipientPublicKey, FBytes SenderSecretKey)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Nonce"), Nonce, NonceBytes) || !HasSize(TEXT("Public key"), RecipientPublicKey, BoxPublicKeyBytes) || !HasSize(TEXT("Secret key"), SenderSecretKey, BoxSecretKeyBytes) || !CanGrow(Data, crypto_box_MACBYTES))
	{
		return Finish(false, Result, OutEncrypted);
	}

	Result.SetNumUninitialized(Data.Num() + crypto_box_MACBYTES);
	const int Error = crypto_box_easy(Result.GetData(), DataOf(Data), Data.Num(), Nonce.GetData(), RecipientPublicKey.GetData(), SenderSecretKey.GetData());
	return Finish(Error == 0, Result, OutEncrypted);
}

bool FSodium::BoxDecrypt(TArray<uint8>& OutData, FBytes Encrypted, FBytes Nonce, FBytes SenderPublicKey, FBytes RecipientSecretKey)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Nonce"), Nonce, NonceBytes) || !HasSize(TEXT("Public key"), SenderPublicKey, BoxPublicKeyBytes) || !HasSize(TEXT("Secret key"), RecipientSecretKey, BoxSecretKeyBytes) || Encrypted.Num() < static_cast<int32>(crypto_box_MACBYTES))
	{
		return Finish(false, Result, OutData);
	}

	Result.Reserve(Encrypted.Num());
	Result.SetNumUninitialized(Encrypted.Num() - crypto_box_MACBYTES);
	const int Error = crypto_box_open_easy(Result.GetData(), Encrypted.GetData(), Encrypted.Num(), Nonce.GetData(), SenderPublicKey.GetData(), RecipientSecretKey.GetData());
	return Finish(Error == 0, Result, OutData);
}

// ---------------------------------------------------------------------------------------------------------------------
// Signatures
// ---------------------------------------------------------------------------------------------------------------------

void FSodium::GenerateSigningKeyPair(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey)
{
	SigningKeyPairFromSeed(OutPublicKey, OutSecretKey, RandomBytes(SeedBytes));
}

bool FSodium::SigningKeyPairFromSeed(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey, FBytes Seed)
{
	TArray<uint8> PublicKey;
	TArray<uint8> SecretKey;
	bool bSuccess = Initialize() && HasSize(TEXT("Seed"), Seed, SeedBytes);
	if (bSuccess)
	{
		PublicKey.SetNumUninitialized(SignPublicKeyBytes);
		SecretKey.SetNumUninitialized(SignSecretKeyBytes);
		bSuccess = crypto_sign_seed_keypair(PublicKey.GetData(), SecretKey.GetData(), Seed.GetData()) == 0;
	}
	Finish(bSuccess, PublicKey, OutPublicKey);
	return Finish(bSuccess, SecretKey, OutSecretKey);
}

bool FSodium::Sign(TArray<uint8>& OutSignature, FBytes Data, FBytes SecretKey)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Signing secret key"), SecretKey, SignSecretKeyBytes))
	{
		return Finish(false, Result, OutSignature);
	}

	Result.SetNumUninitialized(SignatureBytes);
	const int Error = crypto_sign_detached(Result.GetData(), nullptr, DataOf(Data), Data.Num(), SecretKey.GetData());
	return Finish(Error == 0, Result, OutSignature);
}

bool FSodium::VerifySignature(FBytes Signature, FBytes Data, FBytes PublicKey)
{
	return Initialize()
		&& HasSize(TEXT("Signature"), Signature, SignatureBytes)
		&& HasSize(TEXT("Signing public key"), PublicKey, SignPublicKeyBytes)
		&& crypto_sign_verify_detached(Signature.GetData(), DataOf(Data), Data.Num(), PublicKey.GetData()) == 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Key exchange and key derivation
// ---------------------------------------------------------------------------------------------------------------------

void FSodium::GenerateKeyExchangeKeyPair(TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey)
{
	verifyf(Initialize(), TEXT("No secure random numbers without libsodium."));
	OutPublicKey.SetNumUninitialized(crypto_kx_PUBLICKEYBYTES);
	OutSecretKey.SetNumUninitialized(crypto_kx_SECRETKEYBYTES);
	crypto_kx_keypair(OutPublicKey.GetData(), OutSecretKey.GetData());
}

bool FSodium::ClientSessionKeys(TArray<uint8>& OutReceiveKey, TArray<uint8>& OutSendKey, FBytes ClientPublicKey, FBytes ClientSecretKey, FBytes ServerPublicKey)
{
	return SessionKeys(&crypto_kx_client_session_keys, OutReceiveKey, OutSendKey, ClientPublicKey, ClientSecretKey, ServerPublicKey);
}

bool FSodium::ServerSessionKeys(TArray<uint8>& OutReceiveKey, TArray<uint8>& OutSendKey, FBytes ServerPublicKey, FBytes ServerSecretKey, FBytes ClientPublicKey)
{
	return SessionKeys(&crypto_kx_server_session_keys, OutReceiveKey, OutSendKey, ServerPublicKey, ServerSecretKey, ClientPublicKey);
}

bool FSodium::DeriveSubkey(TArray<uint8>& OutKey, FBytes MasterKey, uint64 SubkeyId, const FString& Context)
{
	TArray<uint8> Result;
	const TArray<uint8> ContextUtf8 = StringToBytes(Context);
	if (ContextUtf8.Num() > KeyContextCharacters)
	{
		UE_LOG(LogSodium, Warning, TEXT("The key context '%s' is longer than %d characters."), *Context, KeyContextCharacters);
		return Finish(false, Result, OutKey);
	}
	if (!Initialize() || !HasSize(TEXT("Master key"), MasterKey, KeyBytes))
	{
		return Finish(false, Result, OutKey);
	}

	char PaddedContext[crypto_kdf_CONTEXTBYTES] = {};
	FMemory::Memcpy(PaddedContext, DataOf(ContextUtf8), ContextUtf8.Num());

	Result.SetNumUninitialized(KeyBytes);
	const int Error = crypto_kdf_derive_from_key(Result.GetData(), Result.Num(), SubkeyId, PaddedContext, MasterKey.GetData());
	return Finish(Error == 0, Result, OutKey);
}

// ---------------------------------------------------------------------------------------------------------------------
// Passwords
// ---------------------------------------------------------------------------------------------------------------------

FString FSodium::HashPassword(const FString& Password, ESodiumPasswordStrength Strength)
{
	if (!Initialize())
	{
		return FString();
	}

	unsigned long long Operations;
	size_t Memory;
	GetPasswordLimits(Strength, Operations, Memory);

	const FPasswordUtf8 Utf8(Password);
	char PasswordHash[crypto_pwhash_STRBYTES];
	if (crypto_pwhash_str(PasswordHash, Utf8.Get(), Utf8.Num(), Operations, Memory) != 0)
	{
		UE_LOG(LogSodium, Error, TEXT("Password hashing failed, most likely because %llu MB of memory are not available."), static_cast<uint64>(Memory / (1024 * 1024)));
		return FString();
	}
	return FString(ANSI_TO_TCHAR(PasswordHash));
}

bool FSodium::VerifyPassword(const FString& Password, const FString& PasswordHash)
{
	char HashAnsi[crypto_pwhash_STRBYTES];
	if (!Initialize() || !CopyPasswordHash(PasswordHash, HashAnsi))
	{
		return false;
	}
	const FPasswordUtf8 Utf8(Password);
	return crypto_pwhash_str_verify(HashAnsi, Utf8.Get(), Utf8.Num()) == 0;
}

bool FSodium::PasswordNeedsRehash(const FString& PasswordHash, ESodiumPasswordStrength Strength)
{
	char HashAnsi[crypto_pwhash_STRBYTES];
	if (!Initialize() || !CopyPasswordHash(PasswordHash, HashAnsi))
	{
		return true;
	}
	unsigned long long Operations;
	size_t Memory;
	GetPasswordLimits(Strength, Operations, Memory);
	return crypto_pwhash_str_needs_rehash(HashAnsi, Operations, Memory) != 0;
}

bool FSodium::DeriveKeyFromPassword(TArray<uint8>& OutKey, const FString& Password, FBytes Salt, ESodiumPasswordStrength Strength)
{
	TArray<uint8> Result;
	if (!Initialize() || !HasSize(TEXT("Salt"), Salt, PasswordSaltBytes))
	{
		return Finish(false, Result, OutKey);
	}

	unsigned long long Operations;
	size_t Memory;
	GetPasswordLimits(Strength, Operations, Memory);

	const FPasswordUtf8 Utf8(Password);
	Result.SetNumUninitialized(KeyBytes);
	const int Error = crypto_pwhash(Result.GetData(), Result.Num(), Utf8.Get(), Utf8.Num(), Salt.GetData(), Operations, Memory, crypto_pwhash_ALG_ARGON2ID13);
	return Finish(Error == 0, Result, OutKey);
}

// ---------------------------------------------------------------------------------------------------------------------
// Message authentication
// ---------------------------------------------------------------------------------------------------------------------

bool FSodium::HmacSha256(TArray<uint8>& OutMac, FBytes Data, FBytes Key)
{
	TArray<uint8> Result;
	if (!Initialize() || Key.Num() == 0)
	{
		UE_LOG(LogSodium, Warning, TEXT("HMAC needs a key."));
		return Finish(false, Result, OutMac);
	}

	crypto_auth_hmacsha256_state State;
	Result.SetNumUninitialized(crypto_auth_hmacsha256_BYTES);
	crypto_auth_hmacsha256_init(&State, Key.GetData(), Key.Num());
	crypto_auth_hmacsha256_update(&State, DataOf(Data), Data.Num());
	crypto_auth_hmacsha256_final(&State, Result.GetData());
	sodium_memzero(&State, sizeof(State));
	return Finish(true, Result, OutMac);
}

bool FSodium::VerifyHmacSha256(FBytes Mac, FBytes Data, FBytes Key)
{
	TArray<uint8> Expected;
	return HmacSha256(Expected, Data, Key) && SecureEquals(Expected, Mac);
}

// ---------------------------------------------------------------------------------------------------------------------
// Utilities
// ---------------------------------------------------------------------------------------------------------------------

TArray<uint8> FSodium::StringToBytes(const FString& String)
{
	const FTCHARToUTF8 Utf8(*String, String.Len());
	return TArray<uint8>(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

FString FSodium::BytesToString(FBytes Utf8)
{
	FString String;
	if (Utf8.Num() > 0)
	{
		const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Utf8.GetData()), Utf8.Num());
		String.AppendChars(Converted.Get(), Converted.Length());
	}
	return String;
}

FString FSodium::ToHex(FBytes Data)
{
	return BytesToHex(Data.GetData(), Data.Num()).ToLower();
}

bool FSodium::FromHex(TArray<uint8>& OutData, const FString& Hex)
{
	TArray<uint8> Result;
	const TArray<uint8> Ascii = StringToBytes(Hex);
	size_t Length = 0;
	Result.SetNumUninitialized(Ascii.Num() / 2 + 1);
	const bool bSuccess = Ascii.Num() % 2 == 0
		&& sodium_hex2bin(Result.GetData(), Result.Num(), reinterpret_cast<const char*>(DataOf(Ascii)), Ascii.Num(), nullptr, &Length, nullptr) == 0
		&& Length == static_cast<size_t>(Ascii.Num() / 2);
	Result.SetNum(static_cast<int32>(Length));
	return Finish(bSuccess, Result, OutData);
}

FString FSodium::ToBase64Url(FBytes Data)
{
	if (!CanGrow(Data, Data.Num() / 2 + 8))
	{
		return FString();
	}
	TArray<char> Text;
	Text.SetNumUninitialized(static_cast<int32>(sodium_base64_encoded_len(Data.Num(), sodium_base64_VARIANT_URLSAFE_NO_PADDING)));
	sodium_bin2base64(Text.GetData(), Text.Num(), DataOf(Data), Data.Num(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
	return FString(ANSI_TO_TCHAR(Text.GetData()));
}

bool FSodium::FromBase64Url(TArray<uint8>& OutData, const FString& Base64)
{
	TArray<uint8> Result;
	const TArray<uint8> Ascii = StringToBytes(Base64);
	size_t Length = 0;
	Result.SetNumUninitialized(Ascii.Num() + 1);
	const bool bSuccess = sodium_base642bin(Result.GetData(), Result.Num(), reinterpret_cast<const char*>(DataOf(Ascii)), Ascii.Num(), nullptr, &Length, nullptr, sodium_base64_VARIANT_URLSAFE_NO_PADDING) == 0;
	Result.SetNum(static_cast<int32>(Length));
	return Finish(bSuccess, Result, OutData);
}

bool FSodium::SecureEquals(FBytes A, FBytes B)
{
	return A.Num() == B.Num() && sodium_memcmp(DataOf(A), DataOf(B), A.Num()) == 0;
}

void FSodium::SecureEmpty(TArray<uint8>& Secret)
{
	if (Secret.Num() > 0)
	{
		sodium_memzero(Secret.GetData(), Secret.Num());
	}
	Secret.Empty();
}
