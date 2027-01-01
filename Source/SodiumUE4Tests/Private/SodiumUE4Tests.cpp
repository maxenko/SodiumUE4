// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/EngineVersionComparison.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "SodiumAsyncActions.h"
#include "SodiumCrypto.h"
#include "SodiumTestObjects.h"
#include "SodiumUE4.h"
#include "SodiumUE4BlueprintInterface.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, SodiumUE4Tests)

#if WITH_DEV_AUTOMATION_TESTS

namespace SodiumTests
{
#if UE_VERSION_OLDER_THAN(5, 5, 0)
	constexpr auto Flags = EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::EngineFilter;
#else
	constexpr auto Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
#endif

	TArray<uint8> Hex(const TCHAR* Text)
	{
		TArray<uint8> Bytes;
		verify(FSodium::FromHex(Bytes, Text));
		return Bytes;
	}

	TArray<uint8> Filled(uint8 Value, int32 Num)
	{
		TArray<uint8> Bytes;
		Bytes.Init(Value, Num);
		return Bytes;
	}

	TArray<uint8> Utf8(const TCHAR* Text)
	{
		return FSodium::StringToBytes(Text);
	}

	TArray<uint8> FlipBit(TArray<uint8> Bytes, int32 Index)
	{
		Bytes[Index] ^= 1;
		return Bytes;
	}

	const TCHAR* const UnicodeText = TEXT("Gr\u00fc\u00dfe, \u4e16\u754c");
}

using namespace SodiumTests;

// Ciphertexts created with libsodium 1.0.16, the version that SodiumUE4 1.x was built with.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumVersion1DataTest, "SodiumUE4.Version1Data", Flags)
bool FSodiumVersion1DataTest::RunTest(const FString&)
{
	const TArray<uint8> Expected = Utf8(TEXT("version 1"));
	const TArray<uint8> Nonce = Filled(3, 24);
	TArray<uint8> PublicA, SecretA, PublicB, SecretB;
	FSodium::BoxKeyPairFromSeed(PublicA, SecretA, Filled(1, 32));
	FSodium::BoxKeyPairFromSeed(PublicB, SecretB, Filled(2, 32));
	TestEqual(TEXT("Key pair from seed"), FSodium::ToHex(PublicA), FString(TEXT("1b1b58dd50ea14b60da17b790cd02754d970c9bab864ebb3c0f3016fe51d3f57")));

	bool bSuccess = false;
	TArray<uint8> Data;
	USodiumUE4PluginBPLibrary::Decrypt(Hex(TEXT("872efa827ae631f7a0adc0cf02e8e0c198cfb60dc0e33a4ceab6ffd07b03d0602bfda117c62a4c644efbaaabb2903fe6b7e66a76a31778cdf3")), PublicA, SecretA, Data, bSuccess);
	TestTrue(TEXT("Decrypt"), bSuccess && Data == Expected);

	USodiumUE4PluginBPLibrary::DecryptAuthenticated(Hex(TEXT("e4a1eefc7f23f0f34a2184bced051a1e621de1d6101a3dc25d")), PublicB, SecretA, Nonce, Data, bSuccess);
	TestTrue(TEXT("DecryptAuthenticated"), bSuccess && Data == Expected);

	const TArray<uint8> SecretBox = Hex(TEXT("ba73e1512d6500892a66da4c05e5d6e90287014658942f5eeb"));
	USodiumUE4PluginBPLibrary::DecryptSymmetric(SecretBox, Filled(4, 32), Nonce, Data, bSuccess);
	TestTrue(TEXT("DecryptSymmetric"), bSuccess && Data == Expected);

	TArray<uint8> Encrypted;
	USodiumUE4PluginBPLibrary::EncryptSymmetric(Expected, Filled(4, 32), Nonce, Encrypted, bSuccess);
	TestTrue(TEXT("EncryptSymmetric gives the same result as version 1"), bSuccess && Encrypted == SecretBox);
	return true;
}

// Published test vectors: FIPS 180, RFC 7693 (BLAKE2b with 32 bytes), RFC 4231 and RFC 8032.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumKnownAnswersTest, "SodiumUE4.KnownAnswers", Flags)
bool FSodiumKnownAnswersTest::RunTest(const FString&)
{
	const TArray<uint8> Abc = Utf8(TEXT("abc"));
	TestEqual(TEXT("SHA-256"), FSodium::ToHex(FSodium::Hash(Abc, ESodiumHashAlgorithm::Sha256)), FString(TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
	TestEqual(TEXT("SHA-512"), FSodium::ToHex(FSodium::Hash(Abc, ESodiumHashAlgorithm::Sha512)), FString(TEXT("ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f")));
	TestEqual(TEXT("BLAKE2b"), FSodium::ToHex(FSodium::Hash(Abc)), FString(TEXT("bddd813c634239723171ef3fee98579b94964e3bb1cb3e427262c8c068d52319")));
	TestEqual(TEXT("SHA-256 of nothing"), USodiumUE4PluginBPLibrary::HashText(FString(), ESodiumHashAlgorithm::Sha256), FString(TEXT("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")));

	TArray<uint8> Mac;
	const TArray<uint8> Jefe = Utf8(TEXT("Jefe"));
	const TArray<uint8> Question = Utf8(TEXT("what do ya want for nothing?"));
	TestTrue(TEXT("HMAC"), FSodium::HmacSha256(Mac, Question, Jefe));
	TestEqual(TEXT("HMAC-SHA256"), FSodium::ToHex(Mac), FString(TEXT("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843")));
	TestTrue(TEXT("HMAC verifies"), FSodium::VerifyHmacSha256(Mac, Question, Jefe));
	TestFalse(TEXT("Modified HMAC"), FSodium::VerifyHmacSha256(FlipBit(Mac, 0), Question, Jefe));

	TArray<uint8> PublicKey, SecretKey, Signature;
	TestTrue(TEXT("Signing keys"), FSodium::SigningKeyPairFromSeed(PublicKey, SecretKey, Hex(TEXT("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60"))));
	TestEqual(TEXT("Ed25519 public key"), FSodium::ToHex(PublicKey), FString(TEXT("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")));
	TestTrue(TEXT("Signs"), FSodium::Sign(Signature, TArray<uint8>(), SecretKey));
	TestEqual(TEXT("Ed25519 signature"), FSodium::ToHex(Signature), FString(TEXT("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumEncryptionTest, "SodiumUE4.Encryption", Flags)
bool FSodiumEncryptionTest::RunTest(const FString&)
{
	const TArray<uint8> Key = FSodium::GenerateKey();
	TArray<uint8> Encrypted, Again, Data;

	for (const int32 Size : { 0, 1, 63, 64, 1000, 100000 })
	{
		const TArray<uint8> Original = FSodium::RandomBytes(Size);
		TestTrue(TEXT("Encrypt"), FSodium::Encrypt(Encrypted, Original, Key));
		TestEqual(TEXT("Overhead"), Encrypted.Num(), Size + 40);
		TestTrue(TEXT("Decrypt"), FSodium::Decrypt(Data, Encrypted, Key) && Data == Original);
	}

	const TArray<uint8> Original = Utf8(TEXT("hello"));
	const TArray<uint8> Slot1 = Utf8(TEXT("slot 1"));
	const TArray<uint8> Slot2 = Utf8(TEXT("slot 2"));
	FSodium::Encrypt(Encrypted, Original, Key, Slot1);
	FSodium::Encrypt(Again, Original, Key, Slot1);
	TestFalse(TEXT("Every encryption differs"), Encrypted == Again);
	TestTrue(TEXT("Same additional data"), FSodium::Decrypt(Data, Encrypted, Key, Slot1));
	TestFalse(TEXT("Other additional data"), FSodium::Decrypt(Data, Encrypted, Key, Slot2));
	TestFalse(TEXT("Other key"), FSodium::Decrypt(Data, Encrypted, FSodium::GenerateKey(), Slot1));
	TestEqual(TEXT("No output on failure"), Data.Num(), 0);
	for (int32 Index = 0; Index < Encrypted.Num(); ++Index)
	{
		TestFalse(TEXT("Modified data"), FSodium::Decrypt(Data, FlipBit(Encrypted, Index), Key, Slot1));
	}

	Data = Original;
	TestTrue(TEXT("In place"), FSodium::Encrypt(Data, Data, Key) && FSodium::Decrypt(Data, Data, Key) && Data == Original);

	FString Text;
	TestTrue(TEXT("Text"), USodiumUE4PluginBPLibrary::EncryptText(UnicodeText, Key, Encrypted) && USodiumUE4PluginBPLibrary::DecryptText(Encrypted, Key, Text));
	TestEqual(TEXT("Unicode text"), Text, FString(UnicodeText));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumVersion1NodesTest, "SodiumUE4.Version1Nodes", Flags)
bool FSodiumVersion1NodesTest::RunTest(const FString&)
{
	using UNodes = USodiumUE4PluginBPLibrary;
	TArray<uint8> PublicA, SecretA, PublicB, SecretB, Encrypted, Data;
	UNodes::GenerateKeyPair(PublicA, SecretA);
	UNodes::GenerateKeyPair(PublicB, SecretB);
	const TArray<uint8> Nonce = UNodes::GenerateAsymmetricNonce();
	const TArray<uint8> Key = UNodes::GenerateKey();
	const TArray<uint8> Original = FSodium::RandomBytes(100);
	FString Text;
	bool bSuccess = false;

	UNodes::EncryptString(UnicodeText, PublicA, Encrypted, bSuccess);
	TestTrue(TEXT("EncryptString"), bSuccess);
	UNodes::DecryptString(Encrypted, PublicA, SecretA, Text, bSuccess);
	TestTrue(TEXT("DecryptString"), bSuccess);
	TestEqual(TEXT("DecryptString text"), Text, FString(UnicodeText));
	UNodes::DecryptString(Encrypted, PublicB, SecretB, Text, bSuccess);
	TestFalse(TEXT("DecryptString with other keys"), bSuccess);

	UNodes::EncryptStringSymmetric(UnicodeText, Key, Nonce, Encrypted, bSuccess);
	TestTrue(TEXT("EncryptStringSymmetric"), bSuccess);
	UNodes::DecryptStringSymmetric(Encrypted, Key, Nonce, Text, bSuccess);
	TestTrue(TEXT("DecryptStringSymmetric"), bSuccess);
	TestEqual(TEXT("DecryptStringSymmetric text"), Text, FString(UnicodeText));

	UNodes::EncryptAuthenticated(Original, PublicA, SecretB, Nonce, Encrypted, bSuccess);
	TestTrue(TEXT("EncryptAuthenticated"), bSuccess);
	UNodes::DecryptAuthenticated(Encrypted, PublicB, SecretA, Nonce, Data, bSuccess);
	TestTrue(TEXT("DecryptAuthenticated"), bSuccess && Data == Original);
	UNodes::DecryptAuthenticated(Encrypted, PublicA, SecretA, Nonce, Data, bSuccess);
	TestFalse(TEXT("DecryptAuthenticated from another sender"), bSuccess);

	FSodiumUE4Module& Module = FSodiumUE4Module::Get();
	TestEqual(TEXT("Module Encrypt"), Module.Encrypt(Encrypted, Original, PublicA), 0);
	TestEqual(TEXT("Module Decrypt"), Module.Decrypt(Data, Encrypted, PublicA, SecretA), 0);
	TestEqual(TEXT("Module Decrypt failure"), Module.Decrypt(Data, Encrypted, PublicB, SecretB), -1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumInvalidInputTest, "SodiumUE4.InvalidInput", Flags)
bool FSodiumInvalidInputTest::RunTest(const FString&)
{
	AddExpectedError(TEXT("must be"), EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("HMAC needs a key"), EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("longer than 8 characters"), EAutomationExpectedErrorFlags::Contains, 0);

	const TArray<uint8> Data = Filled(7, 100);
	TArray<uint8> Out, Out2;
	for (const int32 Size : { 0, 1, 23, 31, 33, 63, 65 })
	{
		const TArray<uint8> Bad = Filled(1, Size);
		const TArray<uint8> Good = Filled(1, 32);
		const TArray<uint8> Nonce = Filled(1, 24);
		TestFalse(TEXT("Encrypt"), FSodium::Encrypt(Out, Data, Bad));
		TestFalse(TEXT("Decrypt"), FSodium::Decrypt(Out, Data, Bad));
		TestFalse(TEXT("SecretBoxEncrypt key"), FSodium::SecretBoxEncrypt(Out, Data, Nonce, Bad));
		TestFalse(TEXT("SecretBoxEncrypt nonce"), FSodium::SecretBoxEncrypt(Out, Data, Bad, Good));
		TestFalse(TEXT("SecretBoxDecrypt nonce"), FSodium::SecretBoxDecrypt(Out, Data, Bad, Good));
		TestFalse(TEXT("SealedBoxEncrypt"), FSodium::SealedBoxEncrypt(Out, Data, Bad));
		TestFalse(TEXT("SealedBoxDecrypt"), FSodium::SealedBoxDecrypt(Out, Data, Good, Bad));
		TestFalse(TEXT("BoxEncrypt"), FSodium::BoxEncrypt(Out, Data, Nonce, Bad, Good));
		TestFalse(TEXT("BoxDecrypt"), FSodium::BoxDecrypt(Out, Data, Nonce, Good, Bad));
		TestFalse(TEXT("Sign"), FSodium::Sign(Out, Data, Bad));
		TestFalse(TEXT("VerifySignature"), FSodium::VerifySignature(Bad, Data, Good));
		TestFalse(TEXT("ClientSessionKeys"), FSodium::ClientSessionKeys(Out, Out2, Good, Good, Bad));
		TestFalse(TEXT("DeriveSubkey"), FSodium::DeriveSubkey(Out, Bad, 1, TEXT("Test")));
		TestFalse(TEXT("DeriveKeyFromPassword"), FSodium::DeriveKeyFromPassword(Out, TEXT("x"), Bad));
		TestFalse(TEXT("BoxKeyPairFromSeed"), FSodium::BoxKeyPairFromSeed(Out, Out2, Bad));
	}

	// Ciphertexts that are too short to be valid. Version 1 allocated negative sizes for these.
	for (int32 Size = 0; Size < 48; ++Size)
	{
		const TArray<uint8> Short = Filled(1, Size);
		const TArray<uint8> Key = Filled(1, 32);
		TestFalse(TEXT("Short Decrypt"), FSodium::Decrypt(Out, Short, Key));
		TestFalse(TEXT("Short SecretBoxDecrypt"), FSodium::SecretBoxDecrypt(Out, Short, Filled(1, 24), Key));
		TestFalse(TEXT("Short SealedBoxDecrypt"), FSodium::SealedBoxDecrypt(Out, Short, Key, Key));
		TestFalse(TEXT("Short BoxDecrypt"), FSodium::BoxDecrypt(Out, Short, Filled(1, 24), Key, Key));
		TestFalse(TEXT("Short DecryptWithPassword"), FSodium::DecryptWithPassword(Out, Short, TEXT("x")));
	}

	TestFalse(TEXT("HMAC without key"), FSodium::HmacSha256(Out, Data, TArray<uint8>()));
	TestFalse(TEXT("Long context"), FSodium::DeriveSubkey(Out, Filled(1, 32), 1, TEXT("123456789")));
	TestFalse(TEXT("Odd hex"), FSodium::FromHex(Out, TEXT("abc")));
	TestFalse(TEXT("Not hex"), FSodium::FromHex(Out, TEXT("zz")));
	TestFalse(TEXT("Not Base64"), FSodium::FromBase64Url(Out, TEXT("!!!!")));
	TestFalse(TEXT("Not a password hash"), FSodium::VerifyPassword(TEXT("x"), TEXT("not a hash")));
	TestEqual(TEXT("Negative count"), USodiumUE4PluginBPLibrary::GenerateRandomBytes(-5).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumKeysTest, "SodiumUE4.SignaturesAndKeys", Flags)
bool FSodiumKeysTest::RunTest(const FString&)
{
	TArray<uint8> PublicKey, SecretKey, Signature;
	const TArray<uint8> Data = FSodium::RandomBytes(500);
	FSodium::GenerateSigningKeyPair(PublicKey, SecretKey);
	TestTrue(TEXT("Sign"), FSodium::Sign(Signature, Data, SecretKey));
	TestTrue(TEXT("Verify"), FSodium::VerifySignature(Signature, Data, PublicKey));
	TestFalse(TEXT("Modified data"), FSodium::VerifySignature(Signature, FlipBit(Data, 499), PublicKey));
	TestFalse(TEXT("Modified signature"), FSodium::VerifySignature(FlipBit(Signature, 10), Data, PublicKey));

	TArray<uint8> ClientPublic, ClientSecret, ServerPublic, ServerSecret, ClientReceive, ClientSend, ServerReceive, ServerSend;
	FSodium::GenerateKeyExchangeKeyPair(ClientPublic, ClientSecret);
	FSodium::GenerateKeyExchangeKeyPair(ServerPublic, ServerSecret);
	TestTrue(TEXT("Client session"), FSodium::ClientSessionKeys(ClientReceive, ClientSend, ClientPublic, ClientSecret, ServerPublic));
	TestTrue(TEXT("Server session"), FSodium::ServerSessionKeys(ServerReceive, ServerSend, ServerPublic, ServerSecret, ClientPublic));
	TestTrue(TEXT("Session keys match"), ClientReceive == ServerSend && ClientSend == ServerReceive && ClientSend != ClientReceive);

	TArray<uint8> Key1, Key1Again, Key2, OtherContext;
	const TArray<uint8> MasterKey = FSodium::GenerateKey();
	FSodium::DeriveSubkey(Key1, MasterKey, 1, TEXT("SaveGame"));
	FSodium::DeriveSubkey(Key1Again, MasterKey, 1, TEXT("SaveGame"));
	FSodium::DeriveSubkey(Key2, MasterKey, 2, TEXT("SaveGame"));
	FSodium::DeriveSubkey(OtherContext, MasterKey, 1, TEXT("Network"));
	TestTrue(TEXT("Subkeys"), Key1.Num() == 32 && Key1 == Key1Again && Key1 != Key2 && Key1 != OtherContext);

	TestTrue(TEXT("Random keys differ"), FSodium::GenerateKey() != FSodium::GenerateKey());
	TSet<int32> Seen;
	for (int32 Index = 0; Index < 500; ++Index)
	{
		const int32 Value = USodiumUE4PluginBPLibrary::SecureRandomIntegerInRange(-2, 2);
		TestTrue(TEXT("Random integer in range"), Value >= -2 && Value <= 2);
		Seen.Add(Value);
	}
	TestEqual(TEXT("All values occur"), Seen.Num(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumConversionsTest, "SodiumUE4.Conversions", Flags)
bool FSodiumConversionsTest::RunTest(const FString&)
{
	TArray<uint8> Data;
	for (int32 Size = 0; Size < 70; ++Size)
	{
		const TArray<uint8> Original = FSodium::RandomBytes(Size);
		TestTrue(TEXT("Hex"), FSodium::FromHex(Data, FSodium::ToHex(Original)) && Data == Original);
		TestTrue(TEXT("Base64Url"), FSodium::FromBase64Url(Data, FSodium::ToBase64Url(Original)) && Data == Original);
		bool bSuccess = false;
		TestTrue(TEXT("Base64"), USodiumUE4PluginBPLibrary::FromBase64(USodiumUE4PluginBPLibrary::ToBase64(Original), bSuccess) == Original && bSuccess);
	}
	TestEqual(TEXT("Base64Url alphabet"), FSodium::ToBase64Url(Hex(TEXT("fbff"))), FString(TEXT("-_8")));
	TestEqual(TEXT("Hex format"), FSodium::ToHex(Hex(TEXT("00FFa1"))), FString(TEXT("00ffa1")));
	TestEqual(TEXT("UTF-8"), FSodium::BytesToString(FSodium::StringToBytes(UnicodeText)), FString(UnicodeText));
	TestTrue(TEXT("SecureEquals"), FSodium::SecureEquals(Filled(1, 5), Filled(1, 5)) && FSodium::SecureEquals(TArray<uint8>(), TArray<uint8>()));
	TestFalse(TEXT("SecureEquals with other sizes"), FSodium::SecureEquals(Filled(1, 5), Filled(1, 6)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumPasswordsTest, "SodiumUE4.Passwords", Flags)
bool FSodiumPasswordsTest::RunTest(const FString&)
{
	const FString PasswordHash = FSodium::HashPassword(UnicodeText);
	TestTrue(TEXT("Hash format"), PasswordHash.StartsWith(TEXT("$argon2id$")));
	TestTrue(TEXT("Right password"), FSodium::VerifyPassword(UnicodeText, PasswordHash));
	TestFalse(TEXT("Wrong password"), FSodium::VerifyPassword(TEXT("wrong"), PasswordHash));
	TestFalse(TEXT("Same strength"), FSodium::PasswordNeedsRehash(PasswordHash, ESodiumPasswordStrength::Interactive));
	TestTrue(TEXT("Higher strength"), FSodium::PasswordNeedsRehash(PasswordHash, ESodiumPasswordStrength::Moderate));

	const TArray<uint8> Original = FSodium::RandomBytes(100);
	TArray<uint8> Encrypted, Data;
	TestTrue(TEXT("Encrypt"), FSodium::EncryptWithPassword(Encrypted, Original, TEXT("secret")));
	TestTrue(TEXT("Decrypt"), FSodium::DecryptWithPassword(Data, Encrypted, TEXT("secret")) && Data == Original);
	TestFalse(TEXT("Decrypt with a wrong password"), FSodium::DecryptWithPassword(Data, Encrypted, TEXT("Secret")));
	TestFalse(TEXT("Modified salt"), FSodium::DecryptWithPassword(Data, FlipBit(Encrypted, 10), TEXT("secret")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumFilesTest, "SodiumUE4.Files", Flags)
bool FSodiumFilesTest::RunTest(const FString&)
{
	const FString Directory = FPaths::ProjectIntermediateDir() / TEXT("SodiumTests");
	const FString Plain = Directory / TEXT("plain.bin");
	const FString Encrypted = Directory / TEXT("encrypted.bin");
	const FString Decrypted = Directory / TEXT("decrypted.bin");
	const TArray<uint8> Key = FSodium::GenerateKey();
	TArray<uint8> Data, FileHash;

	// Around the chunk size of 64 KB.
	for (const int32 Size : { 0, 1, 65535, 65536, 65537, 131072, 300000 })
	{
		const TArray<uint8> Original = FSodium::RandomBytes(Size);
		FFileHelper::SaveArrayToFile(Original, *Plain);
		TestTrue(TEXT("EncryptFile"), FSodium::EncryptFile(Plain, Encrypted, Key));
		TestTrue(TEXT("DecryptFile"), FSodium::DecryptFile(Encrypted, Decrypted, Key));
		TestTrue(TEXT("Same content"), FFileHelper::LoadFileToArray(Data, *Decrypted) && Data == Original);
		TestTrue(TEXT("HashFile"), FSodium::HashFile(FileHash, Plain) && FileHash == FSodium::Hash(Original));
	}

	// Failures must not touch an existing destination.
	const TArray<uint8> Existing = Utf8(TEXT("existing"));
	TArray<uint8> Ciphertext;
	FFileHelper::LoadFileToArray(Ciphertext, *Encrypted);
	const auto FailsAndKeepsDestination = [&](const TArray<uint8>& Content, const TArray<uint8>& UsedKey)
	{
		FFileHelper::SaveArrayToFile(Content, *Encrypted);
		FFileHelper::SaveArrayToFile(Existing, *Decrypted);
		return !FSodium::DecryptFile(Encrypted, Decrypted, UsedKey) && FFileHelper::LoadFileToArray(Data, *Decrypted) && Data == Existing;
	};
	TestTrue(TEXT("Wrong key"), FailsAndKeepsDestination(Ciphertext, FSodium::GenerateKey()));
	TestTrue(TEXT("Modified"), FailsAndKeepsDestination(FlipBit(Ciphertext, 200000), Key));
	// Cut off exactly after the first chunks, which are valid on their own.
	const int32 TwoChunks = 29 + 2 * (65536 + 17);
	TestTrue(TEXT("Truncated"), FailsAndKeepsDestination(TArray<uint8>(Ciphertext.GetData(), TwoChunks), Key));
	TArray<uint8> Extended = Ciphertext;
	Extended.Append(Ciphertext.GetData() + 29, 65536 + 17);
	TestTrue(TEXT("Extended"), FailsAndKeepsDestination(Extended, Key));

	TArray<FString> Leftovers;
	IFileManager::Get().FindFiles(Leftovers, *(Directory / TEXT("*.tmp")), true, false);
	TestEqual(TEXT("No temporary files left"), Leftovers.Num(), 0);

	FFileHelper::SaveArrayToFile(Existing, *Plain);
	TestTrue(TEXT("In place"), FSodium::EncryptFile(Plain, Plain, Key) && FSodium::DecryptFile(Plain, Plain, Key) && FFileHelper::LoadFileToArray(Data, *Plain) && Data == Existing);

	IFileManager::Get().DeleteDirectory(*Directory, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumSaveGameTest, "SodiumUE4.SaveGame", Flags)
bool FSodiumSaveGameTest::RunTest(const FString&)
{
	AddExpectedError(TEXT("was modified or saved with another key"), EAutomationExpectedErrorFlags::Contains, 0);

	const FString Slot = TEXT("SodiumUE4_AutomationTest");
	const TArray<uint8> Key = FSodium::GenerateKey();
	USodiumTestSaveGame* SaveGame = NewObject<USodiumTestSaveGame>();
	SaveGame->PlayerName = UnicodeText;
	SaveGame->Score = 42;

	TestTrue(TEXT("Save"), USodiumUE4PluginBPLibrary::SaveEncryptedGameToSlot(SaveGame, Slot, 0, Key));
	const USodiumTestSaveGame* Loaded = Cast<USodiumTestSaveGame>(USodiumUE4PluginBPLibrary::LoadEncryptedGameFromSlot(Slot, 0, Key));
	TestTrue(TEXT("Load"), Loaded != nullptr && Loaded->PlayerName == UnicodeText && Loaded->Score == 42);
	TestNull(TEXT("Load with another key"), USodiumUE4PluginBPLibrary::LoadEncryptedGameFromSlot(Slot, 0, FSodium::GenerateKey()));

	TArray<uint8> Raw;
	UGameplayStatics::LoadDataFromSlot(Raw, Slot, 0);
	UGameplayStatics::SaveDataToSlot(FlipBit(Raw, Raw.Num() / 2), Slot, 0);
	TestNull(TEXT("Load modified"), USodiumUE4PluginBPLibrary::LoadEncryptedGameFromSlot(Slot, 0, Key));

	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	TestNull(TEXT("Load missing"), USodiumUE4PluginBPLibrary::LoadEncryptedGameFromSlot(Slot, 0, Key));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FCheckAsyncResult, FAutomationTestBase*, Test, TStrongObjectPtr<UObject>, Action, TStrongObjectPtr<USodiumTestReceiver>, Receiver, FString, Password);
bool FCheckAsyncResult::Update()
{
	if (!Receiver->bDone)
	{
		if (FPlatformTime::Seconds() - Receiver->CreationTime < 30.0)
		{
			return false;
		}
		Test->AddError(TEXT("The async action did not finish."));
		return true;
	}
	Test->TestTrue(TEXT("Async success on the game thread"), Receiver->bSucceeded);
	if (!Password.IsEmpty())
	{
		Test->TestTrue(TEXT("Async password hash"), FSodium::VerifyPassword(Password, Receiver->Text));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSodiumAsyncTest, "SodiumUE4.AsyncActions", Flags)
bool FSodiumAsyncTest::RunTest(const FString&)
{
	const FString Password = TEXT("secret");

	TStrongObjectPtr<USodiumTestReceiver> HashReceiver(NewObject<USodiumTestReceiver>());
	USodiumTextAsyncAction* HashAction = USodiumTextAsyncAction::HashPasswordAsync(nullptr, Password, ESodiumPasswordStrength::Interactive);
	TStrongObjectPtr<UObject> HashObject(HashAction);
	HashAction->OnSuccess.AddDynamic(HashReceiver.Get(), &USodiumTestReceiver::TextSucceeded);
	HashAction->OnFailure.AddDynamic(HashReceiver.Get(), &USodiumTestReceiver::TextFailed);
	HashAction->Activate();
	ADD_LATENT_AUTOMATION_COMMAND(FCheckAsyncResult(this, HashObject, HashReceiver, Password));

	TStrongObjectPtr<USodiumTestReceiver> VerifyReceiver(NewObject<USodiumTestReceiver>());
	USodiumAsyncAction* VerifyAction = USodiumAsyncAction::VerifyPasswordAsync(nullptr, Password, FSodium::HashPassword(Password));
	TStrongObjectPtr<UObject> VerifyObject(VerifyAction);
	VerifyAction->OnSuccess.AddDynamic(VerifyReceiver.Get(), &USodiumTestReceiver::Succeeded);
	VerifyAction->OnFailure.AddDynamic(VerifyReceiver.Get(), &USodiumTestReceiver::Failed);
	VerifyAction->Activate();
	ADD_LATENT_AUTOMATION_COMMAND(FCheckAsyncResult(this, VerifyObject, VerifyReceiver, FString()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
