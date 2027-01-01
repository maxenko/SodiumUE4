# SodiumUE4

Encryption, signatures, password hashing and encrypted save games for Unreal Engine, for Blueprint and C++. Based on [libsodium](https://libsodium.org) 1.0.23.

| Branch | Use it for |
| --- | --- |
| [`5.9`](https://github.com/maxenko/SodiumUE4/tree/5.9) | Unreal Engine 5.9 |
| [`4.27`](https://github.com/maxenko/SodiumUE4/tree/4.27) | Unreal Engine 4.27 |
| `main` | Development. Builds on both engines. |

Tested on Win64, in the editor and in Shipping builds. The build files also cover Linux, Mac, Android and iOS, but the plugin has not been tested there.

## Installation

### Ready-built for Win64

1. Download the zip for your engine from the [releases](https://github.com/maxenko/SodiumUE4/releases) and extract it into your project's `Plugins` folder. Create the folder if it does not exist.
2. Enable **SodiumUE4** in *Edit > Plugins*, or in your `.uproject` file, and restart the editor.

The editor needs nothing else. To package your game, you need Visual Studio with the C++ workload, even if your project has no C++ code of its own.

### From source

1. Clone the branch for your engine into your project's `Plugins` folder. `--recursive` matters, because libsodium is a submodule. GitHub's *Download ZIP* leaves it out.

       git clone --recursive -b 5.9 https://github.com/maxenko/SodiumUE4.git

2. Enable **SodiumUE4** in *Edit > Plugins*, or in your `.uproject` file.
3. Open the project and let the editor build the plugin. You need Visual Studio with the C++ workload. libsodium is compiled along with the plugin, so there is no separate build step.

To use the plugin from C++, add `"SodiumUE4"` to the dependencies in your `.Build.cs` file.

## Which function do I need?

| I want to | Blueprint node | C++ (`FSodium`) |
| --- | --- | --- |
| Encrypt with a key that both sides have | Encrypt Data, Encrypt Text | `Encrypt` |
| Encrypt a save game | Save Encrypted Game to Slot | |
| Encrypt with a password | Encrypt With Password (Async) | `EncryptWithPassword` |
| Encrypt a file | Encrypt File (Async) | `EncryptFile` |
| Send something only one recipient can read | Encrypt, Encrypt String | `SealedBoxEncrypt` |
| The same, and prove who sent it | Encrypt Authenticated | `BoxEncrypt` |
| Prove that data is genuine, readable by all | Sign Data | `Sign` |
| Agree on keys for a client and a server | Client / Server Session Keys | `ClientSessionKeys`, `ServerSessionKeys` |
| Store passwords for a login | Hash Password (Async), Verify Password (Async) | `HashPassword`, `VerifyPassword` |
| Get several keys from one | Derive Subkey | `DeriveSubkey` |
| Hash data or a file | Hash Data, Hash File (Async) | `Hash`, `HashFile` |
| Sign web requests | Hmac Sha 256 | `HmacSha256` |

Password functions are slow on purpose, and each call uses 64 MB of memory or more. In C++, call them on a background thread. The Blueprint nodes already do that.

## Examples

- [Blueprint](#blueprint): [text](#encrypt-and-decrypt-text), [save games](#encrypted-save-games), [passwords](#password-login), [password-protected data](#password-protected-data), [public keys](#messages-for-one-recipient), [signatures](#signatures), [client and server](#client-and-server), [files](#files)
- [C++](#c): [shared key](#encrypt-with-a-shared-key), [additional data](#bind-data-to-its-context), [save games](#save-games), [passwords](#passwords), [public keys](#public-keys), [signatures](#sign-and-verify), [secure channel](#secure-channel-between-client-and-server), [subkeys](#several-keys-from-one), [files](#encrypt-and-hash-files), [hashes](#hashes), [web requests](#sign-web-requests), [random numbers](#random-numbers), [text formats](#store-bytes-as-text), [libsodium](#use-libsodium-directly)
- [Other languages](#other-languages)

Always check whether a function succeeded. Decryption fails if the key is wrong or if even one bit of the data changed, and the output is then empty.

### Blueprint

All nodes are in the **Sodium** category. Keys and encrypted data are byte arrays. Promote a key to a variable right after generating it, because every call of a *Generate* node returns a new one.

#### Encrypt and decrypt text

![Generate Key, Encrypt Text and Decrypt Text in an event graph](Docs/Images/encrypt-text.png)

1. Call **Generate Key** once and promote the result to a variable `Key`.
2. Call **Encrypt Text** with your text and `Key`. Branch on *Return Value*, then store *Encrypted*.
3. Later, call **Decrypt Text** with *Encrypted* and the same `Key`. Branch on *Return Value* before you use *Text*.

To store *Encrypted* in a text field or send it in JSON, convert it with **To Base64 Url**, and back with **From Base64 Url**. Use **Encrypt Data** and **Decrypt Data** for byte arrays.

#### Encrypted save games

![Save Encrypted Game to Slot and Load Encrypted Game from Slot](Docs/Images/save-game.png)

1. Create your save game object with **Create Save Game Object** and fill it in as usual.
2. Call **Save Encrypted Game to Slot** instead of *Save Game to Slot*, with the object, a slot name, the user index and `Key`.
3. To load, call **Load Encrypted Game from Slot** with the same slot and `Key`. Check the result with **Is Valid**: it is empty if the slot is missing, was modified or was saved with another key. Then cast it to your save game class.

The key has to be the same every time the game runs, so do not generate a new one at startup. Get it from your server, or derive it from a password.

#### Password login

![Hash Password and Verify Password](Docs/Images/password-login.png)

Run this on a server. To register a player:

1. Call **Hash Password (Async)** with the password and the strength *Interactive*.
2. From *On Success*, store *Result* with the account. It already contains the salt.

To log in:

1. Call **Verify Password (Async)** with the entered password and the stored hash.
2. Continue from *On Success* if the password is right and from *On Failure* if it is wrong.
3. After a success, call **Password Needs Rehash** with the strength you use now. If it returns true, hash the password again and replace the stored hash.

#### Password-protected data

![Encrypt With Password and Decrypt With Password](Docs/Images/password-data.png)

1. Call **Encrypt With Password (Async)** with your data and the password. Use **String to Bytes (UTF-8)** first if you have text.
2. From *On Success*, store *Result*.
3. To decrypt, call **Decrypt With Password (Async)** with *Result* and the password. *On Failure* means the password is wrong or the data was modified.

To encrypt many things with one password, call **Generate Password Salt** once and store the salt. Then call **Derive Key From Password (Async)** once per session, and use its result as the key for **Encrypt Data**.

#### Messages for one recipient

![Generate Key Pair, Encrypt String and Decrypt String](Docs/Images/public-key.png)

1. The recipient calls **Generate Key Pair**, keeps the private key and gives away the public key.
2. The sender calls **Encrypt String** with the text and the recipient's public key.
3. The recipient calls **Decrypt String** with its public key and private key.

Anybody who has the public key can write such a message. If the recipient must know who sent it, use **Encrypt Authenticated** instead:

1. The sender calls **Generate Asymmetric Nonce** for every message and promotes it to a variable.
2. The sender calls **Encrypt Authenticated** with the *recipient's* public key, its *own* private key and the nonce, then sends the nonce along with the encrypted data.
3. The recipient calls **Decrypt Authenticated** with the *sender's* public key, its *own* private key and the nonce.

#### Signatures

![Sign Data and Verify Signature](Docs/Images/signature.png)

1. Call **Generate Signing Key Pair** once, outside the game. Keep the secret key private and ship the public key with the game.
2. Your server or build tool calls **Sign Data** and sends the signature together with the data.
3. The game calls **Verify Signature** with the data, the signature and the public key, and ignores the data if it returns false.

#### Client and server

![Verify Signature, Client Session Keys and Server Session Keys](Docs/Images/client-server.png)

1. The client and the server each call **Generate Key Exchange Key Pair** when a player connects, and send each other the public key in an RPC.
2. The client calls **Client Session Keys**, and the server calls **Server Session Keys**.
3. Each side encrypts with its *Send Key* in **Encrypt Data** and decrypts with its *Receive Key* in **Decrypt Data**.

The server should sign its public key with **Sign Data**, and the client should check it with **Verify Signature**. Otherwise somebody between them can replace the keys. The [C++ example](#secure-channel-between-client-and-server) shows this, and also rejects repeated messages.

#### Files

![Encrypt File and Decrypt File](Docs/Images/files.png)

1. Call **Encrypt File (Async)** with the full paths of the source and the destination, and `Key`.
2. Continue from *On Success*. On failure, an existing destination file is left as it was.
3. **Decrypt File (Async)** works the same way. **Hash File (Async)** returns the hash of a file; use **To Hex** to show it.

### C++

Add `"SodiumUE4"` to the dependencies in your `.Build.cs` file.

#### Encrypt with a shared key

```cpp
#include "SodiumCrypto.h"

bool EncryptMessage(const FString& Message, const TArray<uint8>& Key, TArray<uint8>& OutEncrypted)
{
	return FSodium::Encrypt(OutEncrypted, FSodium::StringToBytes(Message), Key);
}

bool DecryptMessage(const TArray<uint8>& Encrypted, const TArray<uint8>& Key, FString& OutMessage)
{
	TArray<uint8> Data;
	if (!FSodium::Decrypt(Data, Encrypted, Key))
	{
		return false; // Wrong key or modified data
	}
	OutMessage = FSodium::BytesToString(Data);
	return true;
}

// const TArray<uint8> Key = FSodium::GenerateKey();
```

#### Bind data to its context

Additional data is not stored, but decryption needs the same value. Here it stops a player from copying another player's encrypted inventory into their own account.

```cpp
#include "SodiumCrypto.h"

bool EncryptInventory(const TArray<uint8>& Inventory, const FString& PlayerId, const TArray<uint8>& Key, TArray<uint8>& OutEncrypted)
{
	return FSodium::Encrypt(OutEncrypted, Inventory, Key, FSodium::StringToBytes(PlayerId));
}

bool DecryptInventory(const TArray<uint8>& Encrypted, const FString& PlayerId, const TArray<uint8>& Key, TArray<uint8>& OutInventory)
{
	// Fails if the inventory was encrypted for another PlayerId.
	return FSodium::Decrypt(OutInventory, Encrypted, Key, FSodium::StringToBytes(PlayerId));
}
```

#### Save games

```cpp
#include "GameFramework/SaveGame.h"
#include "SodiumUE4BlueprintInterface.h"

bool SaveProgress(USaveGame* SaveGame, const TArray<uint8>& Key)
{
	return USodiumUE4PluginBPLibrary::SaveEncryptedGameToSlot(SaveGame, TEXT("Progress"), 0, Key);
}

USaveGame* LoadProgress(const TArray<uint8>& Key)
{
	// Null if the slot is missing, was modified or was saved with another key.
	return USodiumUE4PluginBPLibrary::LoadEncryptedGameFromSlot(TEXT("Progress"), 0, Key);
}
```

#### Passwords

Password functions take a while on purpose, so this runs them on a background thread and reports back on the game thread.

```cpp
#include "Async/Async.h"
#include "SodiumCrypto.h"

void HashPasswordInBackground(const FString& Password, TFunction<void(FString)> OnDone)
{
	Async(EAsyncExecution::ThreadPool, [Password, OnDone]()
	{
		const FString PasswordHash = FSodium::HashPassword(Password, ESodiumPasswordStrength::Interactive);
		AsyncTask(ENamedThreads::GameThread, [PasswordHash, OnDone]()
		{
			OnDone(PasswordHash); // Empty if hashing failed
		});
	});
}

/** Returns whether the password is right. Updates InOutStoredHash if it was made with an older strength. */
bool LogIn(const FString& Password, FString& InOutStoredHash)
{
	if (!FSodium::VerifyPassword(Password, InOutStoredHash))
	{
		return false;
	}
	if (FSodium::PasswordNeedsRehash(InOutStoredHash, ESodiumPasswordStrength::Interactive))
	{
		const FString NewHash = FSodium::HashPassword(Password, ESodiumPasswordStrength::Interactive);
		if (!NewHash.IsEmpty())
		{
			InOutStoredHash = NewHash;
		}
	}
	return true;
}
```

Encrypt something with a password:

```cpp
#include "SodiumCrypto.h"

bool EncryptDiary(const FString& Text, const FString& Password, TArray<uint8>& OutEncrypted)
{
	// The salt and the strength are stored in the output.
	return FSodium::EncryptWithPassword(OutEncrypted, FSodium::StringToBytes(Text), Password);
}

bool DecryptDiary(const TArray<uint8>& Encrypted, const FString& Password, FString& OutText)
{
	TArray<uint8> Data;
	const bool bSuccess = FSodium::DecryptWithPassword(Data, Encrypted, Password);
	OutText = FSodium::BytesToString(Data);
	return bSuccess;
}

/** For many items with one password: derive the key once, then use FSodium::Encrypt. Store the salt. */
bool GetKeyForPassword(const FString& Password, TArray<uint8>& InOutSalt, TArray<uint8>& OutKey)
{
	if (InOutSalt.Num() == 0)
	{
		InOutSalt = FSodium::RandomBytes(FSodium::PasswordSaltBytes);
	}
	return FSodium::DeriveKeyFromPassword(OutKey, Password, InOutSalt);
}
```

#### Public keys

```cpp
#include "SodiumCrypto.h"

bool PublicKeyExample()
{
	TArray<uint8> AlicePublic, AliceSecret, BobPublic, BobSecret;
	FSodium::GenerateBoxKeyPair(AlicePublic, AliceSecret);
	FSodium::GenerateBoxKeyPair(BobPublic, BobSecret);

	const TArray<uint8> Message = FSodium::StringToBytes(TEXT("Meet me at the tavern"));
	TArray<uint8> Encrypted, Decrypted;

	// Anonymous: only Bob can read it, and he cannot tell who wrote it.
	if (!FSodium::SealedBoxEncrypt(Encrypted, Message, BobPublic)
		|| !FSodium::SealedBoxDecrypt(Decrypted, Encrypted, BobPublic, BobSecret))
	{
		return false;
	}

	// Authenticated: only Bob can read it, and he knows that Alice wrote it. The nonce is not secret.
	// Send it along, and create a new one for every message.
	const TArray<uint8> Nonce = FSodium::GenerateNonce();
	return FSodium::BoxEncrypt(Encrypted, Message, Nonce, BobPublic, AliceSecret)
		&& FSodium::BoxDecrypt(Decrypted, Encrypted, Nonce, AlicePublic, BobSecret);
}
```

#### Sign and verify

Create the key pair once, outside the game:

```cpp
#include "SodiumCrypto.h"

void PrintNewSigningKeys()
{
	TArray<uint8> PublicKey, SecretKey;
	FSodium::GenerateSigningKeyPair(PublicKey, SecretKey);
	UE_LOG(LogTemp, Display, TEXT("Ship with the game: %s"), *FSodium::ToHex(PublicKey));
	UE_LOG(LogTemp, Display, TEXT("Keep secret: %s"), *FSodium::ToHex(SecretKey));
}
```

Sign a downloadable file in your build tool, and check it in the game before you load it. Only the hash is signed, so the file can be large.

```cpp
#include "SodiumCrypto.h"

bool SignFile(const FString& Filename, const TArray<uint8>& SecretKey, TArray<uint8>& OutSignature)
{
	TArray<uint8> FileHash;
	return FSodium::HashFile(FileHash, Filename) && FSodium::Sign(OutSignature, FileHash, SecretKey);
}

bool IsGenuineFile(const FString& Filename, const TArray<uint8>& Signature, const FString& PublicKeyHex)
{
	TArray<uint8> FileHash, PublicKey;
	return FSodium::FromHex(PublicKey, PublicKeyHex)
		&& FSodium::HashFile(FileHash, Filename)
		&& FSodium::VerifySignature(Signature, FileHash, PublicKey);
}
```

#### Secure channel between client and server

Both sides create new keys for every connection. The server signs its key, so that the client knows it is talking to the real server. Message numbers make a repeated, missing or reordered message fail, so send the messages with reliable RPCs.

```cpp
#include "SodiumCrypto.h"

struct FSecureChannel
{
	TArray<uint8> ReceiveKey;
	TArray<uint8> SendKey;
	uint64 NumReceived = 0;
	uint64 NumSent = 0;

	bool Send(const TArray<uint8>& Message, TArray<uint8>& OutPacket)
	{
		return FSodium::Encrypt(OutPacket, Message, SendKey, NumberToBytes(NumSent++));
	}

	bool Receive(const TArray<uint8>& Packet, TArray<uint8>& OutMessage)
	{
		if (!FSodium::Decrypt(OutMessage, Packet, ReceiveKey, NumberToBytes(NumReceived)))
		{
			return false;
		}
		++NumReceived;
		return true;
	}

private:
	static TArray<uint8> NumberToBytes(uint64 Number)
	{
		return FSodium::StringToBytes(FString::Printf(TEXT("%llu"), Number));
	}
};

/** Server: call when a player connects. Send both outputs to the client. */
bool ServerHello(const TArray<uint8>& SigningSecretKey, TArray<uint8>& OutPublicKey, TArray<uint8>& OutSecretKey, TArray<uint8>& OutSignature)
{
	FSodium::GenerateKeyExchangeKeyPair(OutPublicKey, OutSecretKey);
	return FSodium::Sign(OutSignature, OutPublicKey, SigningSecretKey);
}

/** Client: call with what the server sent. Send OutPublicKey back to the server. */
bool ClientConnect(const TArray<uint8>& ServerPublicKey, const TArray<uint8>& Signature, const TArray<uint8>& SigningPublicKey, TArray<uint8>& OutPublicKey, FSecureChannel& OutChannel)
{
	if (!FSodium::VerifySignature(Signature, ServerPublicKey, SigningPublicKey))
	{
		return false; // Not our server
	}
	TArray<uint8> SecretKey;
	FSodium::GenerateKeyExchangeKeyPair(OutPublicKey, SecretKey);
	return FSodium::ClientSessionKeys(OutChannel.ReceiveKey, OutChannel.SendKey, OutPublicKey, SecretKey, ServerPublicKey);
}

/** Server: call with the client's public key and the server's own keys from ServerHello. */
bool ServerAccept(const TArray<uint8>& ServerPublicKey, const TArray<uint8>& ServerSecretKey, const TArray<uint8>& ClientPublicKey, FSecureChannel& OutChannel)
{
	return FSodium::ServerSessionKeys(OutChannel.ReceiveKey, OutChannel.SendKey, ServerPublicKey, ServerSecretKey, ClientPublicKey);
}
```

This shows the server's identity to the client, not the player's identity to the server. Send a login or session token through the finished channel for that.

#### Several keys from one

```cpp
#include "SodiumCrypto.h"

/** The same master key, number and context always give the same key. Knowing one subkey reveals no other. */
bool GetSaveSlotKey(const TArray<uint8>& MasterKey, int32 SlotIndex, TArray<uint8>& OutKey)
{
	return FSodium::DeriveSubkey(OutKey, MasterKey, static_cast<uint64>(SlotIndex), TEXT("SaveSlot"));
}
```

The context can have up to 8 characters.

#### Encrypt and hash files

These can take a while for large files, so call them on a background thread as in [Passwords](#passwords).

```cpp
#include "Misc/Paths.h"
#include "SodiumCrypto.h"

bool ProtectReplay(const FString& Name, const TArray<uint8>& Key)
{
	const FString Replay = FPaths::ProjectSavedDir() / Name;
	return FSodium::EncryptFile(Replay, Replay + TEXT(".encrypted"), Key);
}

bool RestoreReplay(const FString& Name, const TArray<uint8>& Key)
{
	// The destination is only written if the whole file is genuine.
	const FString Replay = FPaths::ProjectSavedDir() / Name;
	return FSodium::DecryptFile(Replay + TEXT(".encrypted"), Replay, Key);
}

bool DownloadIsComplete(const FString& Filename, const FString& ExpectedSha256)
{
	TArray<uint8> FileHash;
	return FSodium::HashFile(FileHash, Filename, ESodiumHashAlgorithm::Sha256)
		&& FSodium::ToHex(FileHash) == ExpectedSha256.ToLower();
}
```

#### Hashes

```cpp
#include "SodiumCrypto.h"

FString GetFingerprint(const TArray<uint8>& Data)
{
	return FSodium::ToHex(FSodium::Hash(Data)); // BLAKE2b
}

FString GetSha256(const FString& Text)
{
	return FSodium::ToHex(FSodium::Hash(FSodium::StringToBytes(Text), ESodiumHashAlgorithm::Sha256));
}
```

Do not use these for passwords.

#### Sign web requests

Needs the `"HTTP"` module. Only use it on your own server, because a secret inside the game can be extracted. Header names and the exact text to sign depend on the web service.

```cpp
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "SodiumCrypto.h"

bool PostSigned(const FString& Url, const FString& Json, const FString& Secret)
{
	TArray<uint8> Mac;
	if (!FSodium::HmacSha256(Mac, FSodium::StringToBytes(Json), FSodium::StringToBytes(Secret)))
	{
		return false;
	}
	const auto Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("X-Signature"), FSodium::ToHex(Mac));
	Request->SetContentAsString(Json);
	return Request->ProcessRequest();
}

bool IsGenuineWebhook(const TArray<uint8>& Body, const FString& SignatureHex, const FString& Secret)
{
	TArray<uint8> Mac;
	return FSodium::FromHex(Mac, SignatureHex) && FSodium::VerifyHmacSha256(Mac, Body, FSodium::StringToBytes(Secret));
}
```

#### Random numbers

```cpp
#include "SodiumCrypto.h"

/** Unlike FMath::Rand, players cannot predict the result from earlier ones. */
int32 RollDice()
{
	return static_cast<int32>(FSodium::RandomUniform(6)) + 1;
}

FString MakeSessionToken()
{
	return FSodium::ToBase64Url(FSodium::RandomBytes(32));
}

bool IsSameToken(const FString& A, const FString& B)
{
	// Takes equally long wherever the tokens differ.
	return FSodium::SecureEquals(FSodium::StringToBytes(A), FSodium::StringToBytes(B));
}
```

#### Store bytes as text

```cpp
#include "SodiumCrypto.h"

FString KeyToText(const TArray<uint8>& Key)
{
	return FSodium::ToBase64Url(Key); // Or ToHex
}

bool KeyFromText(const FString& Text, TArray<uint8>& OutKey)
{
	return FSodium::FromBase64Url(OutKey, Text) && OutKey.Num() == FSodium::KeyBytes;
}

void ForgetKey(TArray<uint8>& Key)
{
	FSodium::SecureEmpty(Key); // Overwrites the memory first
}
```

#### Use libsodium directly

```cpp
#include "SodiumCrypto.h"
#include "sodium.h"

/** A fast hash for hash tables that players cannot flood with collisions. Key has 16 random bytes. */
uint64 GetTableHash(const TArray<uint8>& Data, const uint8 (&Key)[crypto_shorthash_KEYBYTES])
{
	FSodium::Initialize();
	uint64 Result = 0;
	static_assert(sizeof(Result) == crypto_shorthash_BYTES, "Unexpected hash size");
	crypto_shorthash(reinterpret_cast<uint8*>(&Result), Data.GetData(), Data.Num(), Key);
	return Result;
}
```

See the [libsodium documentation](https://doc.libsodium.org) for everything it offers.

### Other languages

Any libsodium binding, such as [PyNaCl](https://pynacl.readthedocs.io) for Python, can read and write the same data. These are the formats:

| Function | Algorithm | Layout |
| --- | --- | --- |
| `Encrypt` | XChaCha20-Poly1305 (IETF) | nonce (24), ciphertext, tag (16) |
| `SecretBoxEncrypt` | `crypto_secretbox_easy` | tag (16), ciphertext |
| `BoxEncrypt` | `crypto_box_easy` | tag (16), ciphertext |
| `SealedBoxEncrypt` | `crypto_box_seal` | temporary public key (32), tag (16), ciphertext |
| `Sign` | Ed25519 | signature (64) |
| `HashPassword` | Argon2id | standard `$argon2id$` text |

Text is always encrypted as UTF-8. `EncryptWithPassword` and `EncryptFile` use the plugin's own file layouts, described in [`SodiumCrypto.cpp`](Source/SodiumUE4/Private/SodiumCrypto.cpp) and [`SodiumFiles.cpp`](Source/SodiumUE4/Private/SodiumFiles.cpp).

## What encryption cannot do

A key that ships with your game, or that the game creates on the player's computer, can be extracted by that player. Encrypted save games stop casual editing, not a determined cheater. Keep secrets that matter on a server. To let clients check data from you, sign it and ship only the public key.

## Development

Work happens on `main`, which has to build on both engines. Release branches only add what is specific to their engine, so updating one is a merge:

    git checkout 5.9
    git merge main

The tests are in *Tools > Session Frontend > Automation* under **SodiumUE4**. To run them from a command line:

    UnrealEditor-Cmd.exe <project> -ExecCmds="Automation RunTests SodiumUE4;Quit" -unattended -nullrhi

To update libsodium, follow the instructions in [`Scripts/update_libsodium_wrappers.py`](Scripts/update_libsodium_wrappers.py).

To make a ready-built version, run this with the engine it is for:

    <Engine>\Engine\Build\BatchFiles\RunUAT.bat BuildPlugin -Plugin=<path>\SodiumUE4.uplugin -Package=<output folder> -TargetPlatforms=Win64

- On 4.27, add `-VS2019`. Without it, Unreal insists on Visual Studio 2017. With it, Unreal uses the version you have, and 2022 and 2026 work too.
- Afterwards, add `"EnabledByDefault": false` to the `.uplugin` file in the output folder. Unreal removes it, and without it, games without C++ code are packaged without the plugin.

To make the package for Fab, follow [`Docs/FabListing.md`](Docs/FabListing.md).

## License

[MIT](LICENSE). libsodium uses the [ISC license](https://github.com/jedisct1/libsodium/blob/master/LICENSE).
