// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "SodiumCrypto.h"
#include "sodium.h"

/**
 * The plugin's module. New code should use FSodium from SodiumCrypto.h instead.
 *
 * The functions below exist for projects written against version 1. They return 0 on success and -1 on failure.
 */
class SODIUMUE4_API FSodiumUE4Module : public IModuleInterface
{
public:
	virtual void StartupModule() override;

	static FSodiumUE4Module& Get()
	{
		return FModuleManager::LoadModuleChecked<FSodiumUE4Module>("SodiumUE4");
	}

	static bool IsAvailable()
	{
		return FModuleManager::Get().IsModuleLoaded("SodiumUE4");
	}

	int GetPublicKeyBytes() const { return FSodium::BoxPublicKeyBytes; }
	int GetSecretKeyBytes() const { return FSodium::BoxSecretKeyBytes; }
	int GetBoxSealBytes() const { return crypto_box_SEALBYTES; }
	int GetMacBytes() const { return crypto_box_MACBYTES; }
	int GetMacBytesSymmetric() const { return crypto_secretbox_MACBYTES; }
	int GetAssymetricNonceLen() const { return FSodium::NonceBytes; }
	int GetSymmetricNonceLen() const { return FSodium::NonceBytes; }

	void RandomBytes(unsigned char* Bytes, size_t Length);
	void GenerateKeyPair(TArray<uint8>& PublicKey, TArray<uint8>& SecretKey);
	TArray<uint8> GenerateKey();

	int Encrypt(TArray<uint8>& Encrypted, const TArray<uint8>& Data, const TArray<uint8>& PublicKey);
	int Decrypt(TArray<uint8>& Decrypted, const TArray<uint8>& Encrypted, const TArray<uint8>& PublicKey, const TArray<uint8>& PrivateKey);
	int EncryptAuthenticated(TArray<uint8>& Encrypted, const TArray<uint8>& Data, const TArray<uint8>& Nonce, const TArray<uint8>& PublicKey, const TArray<uint8>& PrivateKey);
	int DecryptAuthenticated(TArray<uint8>& Decrypted, const TArray<uint8>& Encrypted, const TArray<uint8>& Nonce, const TArray<uint8>& PublicKey, const TArray<uint8>& PrivateKey);
	int EncryptSymmetric(TArray<uint8>& Encrypted, const TArray<uint8>& Data, const TArray<uint8>& Nonce, const TArray<uint8>& Key);
	int DecryptSymmetric(TArray<uint8>& Decrypted, const TArray<uint8>& Encrypted, const TArray<uint8>& Nonce, const TArray<uint8>& Key);
};
