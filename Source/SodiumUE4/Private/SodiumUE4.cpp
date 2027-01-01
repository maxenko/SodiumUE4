// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#include "SodiumUE4.h"

#include "SodiumUE4Log.h"

DEFINE_LOG_CATEGORY(LogSodium);

void FSodiumUE4Module::StartupModule()
{
	if (FSodium::Initialize())
	{
		UE_LOG(LogSodium, Log, TEXT("libsodium %s is ready."), ANSI_TO_TCHAR(sodium_version_string()));
	}
}

void FSodiumUE4Module::RandomBytes(unsigned char* Bytes, size_t Length)
{
	randombytes_buf(Bytes, Length);
}

void FSodiumUE4Module::GenerateKeyPair(TArray<uint8>& PublicKey, TArray<uint8>& SecretKey)
{
	FSodium::GenerateBoxKeyPair(PublicKey, SecretKey);
}

TArray<uint8> FSodiumUE4Module::GenerateKey()
{
	return FSodium::GenerateKey();
}

int FSodiumUE4Module::Encrypt(TArray<uint8>& Encrypted, const TArray<uint8>& Data, const TArray<uint8>& PublicKey)
{
	return FSodium::SealedBoxEncrypt(Encrypted, Data, PublicKey) ? 0 : -1;
}

int FSodiumUE4Module::Decrypt(TArray<uint8>& Decrypted, const TArray<uint8>& Encrypted, const TArray<uint8>& PublicKey, const TArray<uint8>& PrivateKey)
{
	return FSodium::SealedBoxDecrypt(Decrypted, Encrypted, PublicKey, PrivateKey) ? 0 : -1;
}

int FSodiumUE4Module::EncryptAuthenticated(TArray<uint8>& Encrypted, const TArray<uint8>& Data, const TArray<uint8>& Nonce, const TArray<uint8>& PublicKey, const TArray<uint8>& PrivateKey)
{
	return FSodium::BoxEncrypt(Encrypted, Data, Nonce, PublicKey, PrivateKey) ? 0 : -1;
}

int FSodiumUE4Module::DecryptAuthenticated(TArray<uint8>& Decrypted, const TArray<uint8>& Encrypted, const TArray<uint8>& Nonce, const TArray<uint8>& PublicKey, const TArray<uint8>& PrivateKey)
{
	return FSodium::BoxDecrypt(Decrypted, Encrypted, Nonce, PublicKey, PrivateKey) ? 0 : -1;
}

int FSodiumUE4Module::EncryptSymmetric(TArray<uint8>& Encrypted, const TArray<uint8>& Data, const TArray<uint8>& Nonce, const TArray<uint8>& Key)
{
	return FSodium::SecretBoxEncrypt(Encrypted, Data, Nonce, Key) ? 0 : -1;
}

int FSodiumUE4Module::DecryptSymmetric(TArray<uint8>& Decrypted, const TArray<uint8>& Encrypted, const TArray<uint8>& Nonce, const TArray<uint8>& Key)
{
	return FSodium::SecretBoxDecrypt(Decrypted, Encrypted, Nonce, Key) ? 0 : -1;
}

IMPLEMENT_MODULE(FSodiumUE4Module, SodiumUE4)
