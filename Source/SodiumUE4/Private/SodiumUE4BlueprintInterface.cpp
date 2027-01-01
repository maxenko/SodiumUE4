// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#include "SodiumUE4BlueprintInterface.h"

#include "GameFramework/SaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"
#include "SodiumUE4Log.h"

// ---------------------------------------------------------------------------------------------------------------------
// Random data
// ---------------------------------------------------------------------------------------------------------------------

TArray<uint8> USodiumUE4PluginBPLibrary::GenerateRandomBytes(int32 Count)
{
	return FSodium::RandomBytes(Count);
}

int32 USodiumUE4PluginBPLibrary::SecureRandomIntegerInRange(int32 Min, int32 Max)
{
	if (Max <= Min)
	{
		return Min;
	}
	const uint32 Range = static_cast<uint32>(Max) - static_cast<uint32>(Min);
	// The full range of int32 has 2^32 values, one more than RandomUniform's bound can express.
	const uint32 Offset = Range == MAX_uint32 ? (FSodium::RandomUniform(1u << 16) << 16 | FSodium::RandomUniform(1u << 16)) : FSodium::RandomUniform(Range + 1);
	return static_cast<int32>(static_cast<uint32>(Min) + Offset);
}

TArray<uint8> USodiumUE4PluginBPLibrary::RandomBytes(int32 len)
{
	return FSodium::RandomBytes(len);
}

// ---------------------------------------------------------------------------------------------------------------------
// Encryption with a shared key
// ---------------------------------------------------------------------------------------------------------------------

TArray<uint8> USodiumUE4PluginBPLibrary::GenerateKey()
{
	return FSodium::GenerateKey();
}

bool USodiumUE4PluginBPLibrary::EncryptData(const TArray<uint8>& Data, const TArray<uint8>& Key, const TArray<uint8>& AdditionalData, TArray<uint8>& Encrypted)
{
	return FSodium::Encrypt(Encrypted, Data, Key, AdditionalData);
}

bool USodiumUE4PluginBPLibrary::DecryptData(const TArray<uint8>& Encrypted, const TArray<uint8>& Key, const TArray<uint8>& AdditionalData, TArray<uint8>& Data)
{
	return FSodium::Decrypt(Data, Encrypted, Key, AdditionalData);
}

bool USodiumUE4PluginBPLibrary::EncryptText(const FString& Text, const TArray<uint8>& Key, TArray<uint8>& Encrypted)
{
	return FSodium::Encrypt(Encrypted, FSodium::StringToBytes(Text), Key);
}

bool USodiumUE4PluginBPLibrary::DecryptText(const TArray<uint8>& Encrypted, const TArray<uint8>& Key, FString& Text)
{
	TArray<uint8> Utf8;
	const bool bSuccess = FSodium::Decrypt(Utf8, Encrypted, Key);
	Text = FSodium::BytesToString(Utf8);
	return bSuccess;
}

// ---------------------------------------------------------------------------------------------------------------------
// Encryption with public keys
// ---------------------------------------------------------------------------------------------------------------------

void USodiumUE4PluginBPLibrary::GenerateKeyPair(TArray<uint8>& publicKey, TArray<uint8>& privateKey)
{
	FSodium::GenerateBoxKeyPair(publicKey, privateKey);
}

bool USodiumUE4PluginBPLibrary::GenerateKeyPairFromSeed(const TArray<uint8>& Seed, TArray<uint8>& PublicKey, TArray<uint8>& PrivateKey)
{
	return FSodium::BoxKeyPairFromSeed(PublicKey, PrivateKey, Seed);
}

void USodiumUE4PluginBPLibrary::EncryptString(const FString& s, const TArray<uint8>& publicKey, TArray<uint8>& encrypted, bool& success)
{
	success = FSodium::SealedBoxEncrypt(encrypted, FSodium::StringToBytes(s), publicKey);
}

void USodiumUE4PluginBPLibrary::DecryptString(const TArray<uint8>& encrypted, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, FString& decrypted, bool& success)
{
	TArray<uint8> Utf8;
	success = FSodium::SealedBoxDecrypt(Utf8, encrypted, publicKey, privateKey);
	decrypted = FSodium::BytesToString(Utf8);
}

void USodiumUE4PluginBPLibrary::Encrypt(const TArray<uint8>& data, const TArray<uint8>& publicKey, TArray<uint8>& encrypted, bool& success)
{
	success = FSodium::SealedBoxEncrypt(encrypted, data, publicKey);
}

void USodiumUE4PluginBPLibrary::Decrypt(const TArray<uint8>& encrypted, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, TArray<uint8>& decrypted, bool& success)
{
	success = FSodium::SealedBoxDecrypt(decrypted, encrypted, publicKey, privateKey);
}

void USodiumUE4PluginBPLibrary::EncryptAuthenticated(const TArray<uint8>& data, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, const TArray<uint8>& nonce, TArray<uint8>& encrypted, bool& success)
{
	success = FSodium::BoxEncrypt(encrypted, data, nonce, publicKey, privateKey);
}

void USodiumUE4PluginBPLibrary::DecryptAuthenticated(const TArray<uint8>& encrypted, const TArray<uint8>& publicKey, const TArray<uint8>& privateKey, const TArray<uint8>& nonce, TArray<uint8>& decrypted, bool& success)
{
	success = FSodium::BoxDecrypt(decrypted, encrypted, nonce, publicKey, privateKey);
}

TArray<uint8> USodiumUE4PluginBPLibrary::GenerateAsymmetricNonce()
{
	return FSodium::GenerateNonce();
}

int32 USodiumUE4PluginBPLibrary::AsymmetricNonceLength()
{
	return FSodium::NonceBytes;
}

// ---------------------------------------------------------------------------------------------------------------------
// Encryption with a shared key and an explicit nonce
// ---------------------------------------------------------------------------------------------------------------------

void USodiumUE4PluginBPLibrary::EncryptStringSymmetric(const FString& s, const TArray<uint8>& key, const TArray<uint8>& nonce, TArray<uint8>& encrypted, bool& success)
{
	success = FSodium::SecretBoxEncrypt(encrypted, FSodium::StringToBytes(s), nonce, key);
}

void USodiumUE4PluginBPLibrary::DecryptStringSymmetric(const TArray<uint8>& encrypted, const TArray<uint8>& key, const TArray<uint8>& nonce, FString& decrypted, bool& success)
{
	TArray<uint8> Utf8;
	success = FSodium::SecretBoxDecrypt(Utf8, encrypted, nonce, key);
	decrypted = FSodium::BytesToString(Utf8);
}

void USodiumUE4PluginBPLibrary::EncryptSymmetric(const TArray<uint8>& data, const TArray<uint8>& key, const TArray<uint8>& nonce, TArray<uint8>& encrypted, bool& success)
{
	success = FSodium::SecretBoxEncrypt(encrypted, data, nonce, key);
}

void USodiumUE4PluginBPLibrary::DecryptSymmetric(const TArray<uint8>& encrypted, const TArray<uint8>& key, const TArray<uint8>& nonce, TArray<uint8>& decrypted, bool& success)
{
	success = FSodium::SecretBoxDecrypt(decrypted, encrypted, nonce, key);
}

TArray<uint8> USodiumUE4PluginBPLibrary::GenerateSymmetricNonce()
{
	return FSodium::GenerateNonce();
}

int32 USodiumUE4PluginBPLibrary::SymmetricNonceLength()
{
	return FSodium::NonceBytes;
}

// ---------------------------------------------------------------------------------------------------------------------
// Signatures
// ---------------------------------------------------------------------------------------------------------------------

void USodiumUE4PluginBPLibrary::GenerateSigningKeyPair(TArray<uint8>& PublicKey, TArray<uint8>& SecretKey)
{
	FSodium::GenerateSigningKeyPair(PublicKey, SecretKey);
}

bool USodiumUE4PluginBPLibrary::SignData(const TArray<uint8>& Data, const TArray<uint8>& SecretKey, TArray<uint8>& Signature)
{
	return FSodium::Sign(Signature, Data, SecretKey);
}

bool USodiumUE4PluginBPLibrary::VerifySignature(const TArray<uint8>& Data, const TArray<uint8>& Signature, const TArray<uint8>& PublicKey)
{
	return FSodium::VerifySignature(Signature, Data, PublicKey);
}

// ---------------------------------------------------------------------------------------------------------------------
// Key exchange and key derivation
// ---------------------------------------------------------------------------------------------------------------------

void USodiumUE4PluginBPLibrary::GenerateKeyExchangeKeyPair(TArray<uint8>& PublicKey, TArray<uint8>& SecretKey)
{
	FSodium::GenerateKeyExchangeKeyPair(PublicKey, SecretKey);
}

bool USodiumUE4PluginBPLibrary::ClientSessionKeys(const TArray<uint8>& ClientPublicKey, const TArray<uint8>& ClientSecretKey, const TArray<uint8>& ServerPublicKey, TArray<uint8>& ReceiveKey, TArray<uint8>& SendKey)
{
	return FSodium::ClientSessionKeys(ReceiveKey, SendKey, ClientPublicKey, ClientSecretKey, ServerPublicKey);
}

bool USodiumUE4PluginBPLibrary::ServerSessionKeys(const TArray<uint8>& ServerPublicKey, const TArray<uint8>& ServerSecretKey, const TArray<uint8>& ClientPublicKey, TArray<uint8>& ReceiveKey, TArray<uint8>& SendKey)
{
	return FSodium::ServerSessionKeys(ReceiveKey, SendKey, ServerPublicKey, ServerSecretKey, ClientPublicKey);
}

bool USodiumUE4PluginBPLibrary::DeriveSubkey(const TArray<uint8>& MasterKey, int64 SubkeyId, const FString& Context, TArray<uint8>& Key)
{
	return FSodium::DeriveSubkey(Key, MasterKey, static_cast<uint64>(SubkeyId), Context);
}

TArray<uint8> USodiumUE4PluginBPLibrary::GeneratePasswordSalt()
{
	return FSodium::RandomBytes(FSodium::PasswordSaltBytes);
}

bool USodiumUE4PluginBPLibrary::PasswordNeedsRehash(const FString& PasswordHash, ESodiumPasswordStrength Strength)
{
	return FSodium::PasswordNeedsRehash(PasswordHash, Strength);
}

// ---------------------------------------------------------------------------------------------------------------------
// Save games
// ---------------------------------------------------------------------------------------------------------------------

bool USodiumUE4PluginBPLibrary::SaveEncryptedGameToSlot(USaveGame* SaveGameObject, const FString& SlotName, int32 UserIndex, const TArray<uint8>& Key)
{
	TArray<uint8> Data;
	TArray<uint8> Encrypted;
	return SaveGameObject != nullptr
		&& UGameplayStatics::SaveGameToMemory(SaveGameObject, Data)
		&& FSodium::Encrypt(Encrypted, Data, Key)
		&& UGameplayStatics::SaveDataToSlot(Encrypted, SlotName, UserIndex);
}

USaveGame* USodiumUE4PluginBPLibrary::LoadEncryptedGameFromSlot(const FString& SlotName, int32 UserIndex, const TArray<uint8>& Key)
{
	TArray<uint8> Encrypted;
	if (!UGameplayStatics::LoadDataFromSlot(Encrypted, SlotName, UserIndex))
	{
		return nullptr;
	}
	TArray<uint8> Data;
	if (!FSodium::Decrypt(Data, Encrypted, Key))
	{
		UE_LOG(LogSodium, Warning, TEXT("Save slot '%s' was modified or saved with another key."), *SlotName);
		return nullptr;
	}
	return UGameplayStatics::LoadGameFromMemory(Data);
}

// ---------------------------------------------------------------------------------------------------------------------
// Hashes and message authentication
// ---------------------------------------------------------------------------------------------------------------------

TArray<uint8> USodiumUE4PluginBPLibrary::HashData(const TArray<uint8>& Data, ESodiumHashAlgorithm Algorithm)
{
	return FSodium::Hash(Data, Algorithm);
}

FString USodiumUE4PluginBPLibrary::HashText(const FString& Text, ESodiumHashAlgorithm Algorithm)
{
	return FSodium::ToHex(FSodium::Hash(FSodium::StringToBytes(Text), Algorithm));
}

bool USodiumUE4PluginBPLibrary::HmacSha256(const TArray<uint8>& Data, const TArray<uint8>& Key, TArray<uint8>& Mac)
{
	return FSodium::HmacSha256(Mac, Data, Key);
}

bool USodiumUE4PluginBPLibrary::VerifyHmacSha256(const TArray<uint8>& Mac, const TArray<uint8>& Data, const TArray<uint8>& Key)
{
	return FSodium::VerifyHmacSha256(Mac, Data, Key);
}

// ---------------------------------------------------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------------------------------------------------

TArray<uint8> USodiumUE4PluginBPLibrary::StringToBytes(const FString& Text)
{
	return FSodium::StringToBytes(Text);
}

FString USodiumUE4PluginBPLibrary::BytesToString(const TArray<uint8>& Data)
{
	return FSodium::BytesToString(Data);
}

FString USodiumUE4PluginBPLibrary::ToHex(const TArray<uint8>& Data)
{
	return FSodium::ToHex(Data);
}

bool USodiumUE4PluginBPLibrary::FromHex(const FString& Hex, TArray<uint8>& Data)
{
	return FSodium::FromHex(Data, Hex);
}

FString USodiumUE4PluginBPLibrary::ToBase64Url(const TArray<uint8>& Data)
{
	return FSodium::ToBase64Url(Data);
}

bool USodiumUE4PluginBPLibrary::FromBase64Url(const FString& Base64, TArray<uint8>& Data)
{
	return FSodium::FromBase64Url(Data, Base64);
}

FString USodiumUE4PluginBPLibrary::ToBase64(const TArray<uint8>& data)
{
	return FBase64::Encode(data);
}

FString USodiumUE4PluginBPLibrary::ToBase64S(const FString& data)
{
	return FBase64::Encode(data);
}

TArray<uint8> USodiumUE4PluginBPLibrary::FromBase64(const FString& data, bool& success)
{
	TArray<uint8> Decoded;
	success = FBase64::Decode(data, Decoded);
	return Decoded;
}

FString USodiumUE4PluginBPLibrary::FromBase64S(const FString& data, bool& success)
{
	FString Decoded;
	success = FBase64::Decode(data, Decoded);
	return Decoded;
}

bool USodiumUE4PluginBPLibrary::SecureEquals(const TArray<uint8>& A, const TArray<uint8>& B)
{
	return FSodium::SecureEquals(A, B);
}
