// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

// The parts of FSodium that stream files: hashing and encryption.

#include "SodiumCrypto.h"

#include "HAL/FileManager.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "SodiumUE4Log.h"
#include "Templates/UniquePtr.h"
#include "sodium.h"

namespace SodiumFilesPrivate
{
	constexpr int32 ChunkBytes = 64 * 1024;
	constexpr int32 EncryptedChunkBytes = ChunkBytes + crypto_secretstream_xchacha20poly1305_ABYTES;

	// Layout: magic (4), format version (1), secretstream header (24), then encrypted chunks. Every chunk but the last
	// holds ChunkBytes of data, and the last one is tagged as final, so a truncated file does not decrypt.
	constexpr uint8 FileMagic[5] = { 'S', 'U', 'E', 'F', 1 };

	/** Hashes data piece by piece with any of the supported algorithms. */
	class FHasher
	{
	public:
		explicit FHasher(ESodiumHashAlgorithm InAlgorithm) : Algorithm(InAlgorithm)
		{
			switch (Algorithm)
			{
			case ESodiumHashAlgorithm::Sha256: crypto_hash_sha256_init(&State.Sha256); break;
			case ESodiumHashAlgorithm::Sha512: crypto_hash_sha512_init(&State.Sha512); break;
			default: crypto_generichash_init(&State.Blake2b, nullptr, 0, crypto_generichash_BYTES); break;
			}
		}

		void Update(const uint8* Data, int64 Num)
		{
			if (Num <= 0)
			{
				return;
			}
			switch (Algorithm)
			{
			case ESodiumHashAlgorithm::Sha256: crypto_hash_sha256_update(&State.Sha256, Data, Num); break;
			case ESodiumHashAlgorithm::Sha512: crypto_hash_sha512_update(&State.Sha512, Data, Num); break;
			default: crypto_generichash_update(&State.Blake2b, Data, Num); break;
			}
		}

		TArray<uint8> Finalize()
		{
			TArray<uint8> Result;
			switch (Algorithm)
			{
			case ESodiumHashAlgorithm::Sha256:
				Result.SetNumUninitialized(crypto_hash_sha256_BYTES);
				crypto_hash_sha256_final(&State.Sha256, Result.GetData());
				break;
			case ESodiumHashAlgorithm::Sha512:
				Result.SetNumUninitialized(crypto_hash_sha512_BYTES);
				crypto_hash_sha512_final(&State.Sha512, Result.GetData());
				break;
			default:
				Result.SetNumUninitialized(crypto_generichash_BYTES);
				crypto_generichash_final(&State.Blake2b, Result.GetData(), Result.Num());
				break;
			}
			return Result;
		}

	private:
		ESodiumHashAlgorithm Algorithm;
		union
		{
			crypto_hash_sha256_state Sha256;
			crypto_hash_sha512_state Sha512;
			crypto_generichash_state Blake2b;
		} State;
	};

	/** Writes to a temporary file next to the destination and moves it into place only on success. */
	class FSafeFileWriter
	{
	public:
		explicit FSafeFileWriter(const FString& InDestination)
			: Destination(InDestination)
			, Temporary(FString::Printf(TEXT("%s.%s.tmp"), *InDestination, *FGuid::NewGuid().ToString()))
			, Archive(IFileManager::Get().CreateFileWriter(*Temporary))
		{
		}

		~FSafeFileWriter()
		{
			if (Archive.IsValid())
			{
				Archive.Reset();
				IFileManager::Get().Delete(*Temporary, false, true, true);
			}
		}

		bool IsValid() const { return Archive.IsValid(); }

		void Write(const uint8* Data, int64 Num)
		{
			Archive->Serialize(const_cast<uint8*>(Data), Num);
		}

		bool Commit()
		{
			const bool bWritten = Archive->Close() && !Archive->IsError();
			Archive.Reset();
			if (bWritten && IFileManager::Get().Move(*Destination, *Temporary, true, true))
			{
				return true;
			}
			IFileManager::Get().Delete(*Temporary, false, true, true);
			UE_LOG(LogSodium, Warning, TEXT("Could not write '%s'."), *Destination);
			return false;
		}

	private:
		FString Destination;
		FString Temporary;
		TUniquePtr<FArchive> Archive;
	};

	TUniquePtr<FArchive> OpenSource(const FString& Filename)
	{
		TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Filename));
		if (!Reader.IsValid())
		{
			UE_LOG(LogSodium, Warning, TEXT("Could not read '%s'."), *Filename);
		}
		return Reader;
	}

	bool ReadChunk(FArchive& Reader, TArray<uint8>& Buffer, int64 Num)
	{
		Reader.Serialize(Buffer.GetData(), Num);
		return !Reader.IsError();
	}

	bool CheckKey(TArrayView<const uint8> Key)
	{
		if (Key.Num() == FSodium::KeyBytes)
		{
			return true;
		}
		UE_LOG(LogSodium, Warning, TEXT("Key must be %d bytes long, not %d."), FSodium::KeyBytes, Key.Num());
		return false;
	}
}

using namespace SodiumFilesPrivate;

TArray<uint8> FSodium::Hash(TArrayView<const uint8> Data, ESodiumHashAlgorithm Algorithm)
{
	Initialize();
	FHasher Hasher(Algorithm);
	Hasher.Update(Data.GetData(), Data.Num());
	return Hasher.Finalize();
}

bool FSodium::HashFile(TArray<uint8>& OutHash, const FString& Filename, ESodiumHashAlgorithm Algorithm)
{
	OutHash.Empty();
	if (!Initialize())
	{
		return false;
	}
	const TUniquePtr<FArchive> Reader = OpenSource(Filename);
	if (!Reader.IsValid())
	{
		return false;
	}

	FHasher Hasher(Algorithm);
	TArray<uint8> Buffer;
	Buffer.SetNumUninitialized(ChunkBytes);
	for (int64 Remaining = Reader->TotalSize(); Remaining > 0;)
	{
		const int64 Num = FMath::Min<int64>(Remaining, ChunkBytes);
		if (!ReadChunk(*Reader, Buffer, Num))
		{
			return false;
		}
		Hasher.Update(Buffer.GetData(), Num);
		Remaining -= Num;
	}
	OutHash = Hasher.Finalize();
	return true;
}

bool FSodium::EncryptFile(const FString& SourceFilename, const FString& DestinationFilename, TArrayView<const uint8> Key)
{
	if (!Initialize() || !CheckKey(Key))
	{
		return false;
	}
	TUniquePtr<FArchive> Reader = OpenSource(SourceFilename);
	FSafeFileWriter Writer(DestinationFilename);
	if (!Reader.IsValid() || !Writer.IsValid())
	{
		return false;
	}

	crypto_secretstream_xchacha20poly1305_state State;
	uint8 Header[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
	crypto_secretstream_xchacha20poly1305_init_push(&State, Header, Key.GetData());
	Writer.Write(FileMagic, sizeof(FileMagic));
	Writer.Write(Header, sizeof(Header));

	TArray<uint8> Plain;
	TArray<uint8> Encrypted;
	Plain.SetNumUninitialized(ChunkBytes);
	Encrypted.SetNumUninitialized(EncryptedChunkBytes);

	bool bSuccess = true;
	int64 Remaining = Reader->TotalSize();
	// An empty file still gets one final chunk, so that truncation is always detected.
	do
	{
		const int64 Num = FMath::Min<int64>(Remaining, ChunkBytes);
		bSuccess = ReadChunk(*Reader, Plain, Num);
		if (bSuccess)
		{
			Remaining -= Num;
			const uint8 Tag = Remaining == 0 ? crypto_secretstream_xchacha20poly1305_TAG_FINAL : crypto_secretstream_xchacha20poly1305_TAG_MESSAGE;
			unsigned long long EncryptedNum = 0;
			crypto_secretstream_xchacha20poly1305_push(&State, Encrypted.GetData(), &EncryptedNum, Plain.GetData(), Num, nullptr, 0, Tag);
			Writer.Write(Encrypted.GetData(), static_cast<int64>(EncryptedNum));
		}
	}
	while (bSuccess && Remaining > 0);

	sodium_memzero(&State, sizeof(State));
	SecureEmpty(Plain);
	Reader.Reset(); // The destination may be the source file.
	return bSuccess && Writer.Commit();
}

bool FSodium::DecryptFile(const FString& SourceFilename, const FString& DestinationFilename, TArrayView<const uint8> Key)
{
	if (!Initialize() || !CheckKey(Key))
	{
		return false;
	}
	TUniquePtr<FArchive> Reader = OpenSource(SourceFilename);
	if (!Reader.IsValid())
	{
		return false;
	}

	uint8 Magic[sizeof(FileMagic)];
	uint8 Header[crypto_secretstream_xchacha20poly1305_HEADERBYTES];
	int64 Remaining = Reader->TotalSize() - static_cast<int64>(sizeof(Magic) + sizeof(Header));
	if (Remaining < static_cast<int64>(crypto_secretstream_xchacha20poly1305_ABYTES))
	{
		return false;
	}
	Reader->Serialize(Magic, sizeof(Magic));
	Reader->Serialize(Header, sizeof(Header));

	crypto_secretstream_xchacha20poly1305_state State;
	if (Reader->IsError()
		|| FMemory::Memcmp(Magic, FileMagic, sizeof(FileMagic)) != 0
		|| crypto_secretstream_xchacha20poly1305_init_pull(&State, Header, Key.GetData()) != 0)
	{
		return false;
	}

	FSafeFileWriter Writer(DestinationFilename);
	if (!Writer.IsValid())
	{
		return false;
	}

	TArray<uint8> Plain;
	TArray<uint8> Encrypted;
	Plain.SetNumUninitialized(ChunkBytes);
	Encrypted.SetNumUninitialized(EncryptedChunkBytes);

	bool bSuccess = true;
	do
	{
		const int64 Num = FMath::Min<int64>(Remaining, EncryptedChunkBytes);
		Remaining -= Num;
		unsigned long long PlainNum = 0;
		uint8 Tag = 0;
		bSuccess = Num >= static_cast<int64>(crypto_secretstream_xchacha20poly1305_ABYTES)
			&& ReadChunk(*Reader, Encrypted, Num)
			&& crypto_secretstream_xchacha20poly1305_pull(&State, Plain.GetData(), &PlainNum, &Tag, Encrypted.GetData(), Num, nullptr, 0) == 0
			// The final tag must be on the last chunk and nowhere else.
			&& (Tag == crypto_secretstream_xchacha20poly1305_TAG_FINAL) == (Remaining == 0);
		if (bSuccess)
		{
			Writer.Write(Plain.GetData(), static_cast<int64>(PlainNum));
		}
	}
	while (bSuccess && Remaining > 0);

	sodium_memzero(&State, sizeof(State));
	SecureEmpty(Plain);
	Reader.Reset(); // The destination may be the source file.
	return bSuccess && Writer.Commit();
}
