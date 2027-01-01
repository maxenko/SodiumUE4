# SodiumUE4

Encryption, signatures, password hashing and encrypted save games for Unreal Engine, for Blueprint and C++. Based on [libsodium](https://libsodium.org) 1.0.23.

| Branch | Use it for |
| --- | --- |
| [`5.9`](https://github.com/maxenko/SodiumUE4/tree/5.9) | Unreal Engine 5.9 |
| [`4.27`](https://github.com/maxenko/SodiumUE4/tree/4.27) | Unreal Engine 4.27 |
| `main` | Development. Builds on both engines. |

Tested on Win64, in the editor and in Shipping builds. The build files also cover Linux, Mac, Android and iOS, but the plugin has not been tested there.

## Installation

1. Clone the branch for your engine into your project's `Plugins` folder. `--recursive` matters, because libsodium is a submodule. GitHub's *Download ZIP* leaves it out.

       git clone --recursive -b 5.9 https://github.com/maxenko/SodiumUE4.git

2. Enable **SodiumUE4** in *Edit > Plugins*, or in your `.uproject` file.
3. Open the project and let the editor build the plugin. You need Visual Studio with the C++ workload. libsodium is compiled along with the plugin, so there is no separate build step.
4. To use it from C++, add `"SodiumUE4"` to the dependencies in your `.Build.cs` file.

If your project has no C++ code, the editor cannot package it with a plugin in source form. Build the plugin first and put the result into `Plugins` instead:

    <Engine>\Engine\Build\BatchFiles\RunUAT.bat BuildPlugin -Plugin=<path>\SodiumUE4.uplugin -Package=<output folder> -TargetPlatforms=Win64

On 4.27, add `-VS2019`. Without it, Unreal insists on Visual Studio 2017. With it, Unreal uses the version you have, and 2022 and 2026 work too.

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

## C++ example

```cpp
#include "SodiumCrypto.h"

const TArray<uint8> Key = FSodium::GenerateKey();

TArray<uint8> Encrypted;
FSodium::Encrypt(Encrypted, FSodium::StringToBytes(TEXT("Hello")), Key);

TArray<uint8> Decrypted;
if (FSodium::Decrypt(Decrypted, Encrypted, Key))
{
	const FString Text = FSodium::BytesToString(Decrypted);
}
```

Everything else in libsodium is available too, through `#include "sodium.h"`.

## What encryption cannot do

A key that ships with your game, or that the game creates on the player's computer, can be extracted by that player. Encrypted save games stop casual editing, not a determined cheater. Keep secrets that matter on a server. To let clients check data from you, sign it and ship only the public key.

## Development

Work happens on `main`, which has to build on both engines. Release branches only add what is specific to their engine, so updating one is a merge:

    git checkout 5.9
    git merge main

The tests are in *Tools > Session Frontend > Automation* under **SodiumUE4**. To run them from a command line:

    UnrealEditor-Cmd.exe <project> -ExecCmds="Automation RunTests SodiumUE4;Quit" -unattended -nullrhi

To update libsodium, follow the instructions in [`Scripts/update_libsodium_wrappers.py`](Scripts/update_libsodium_wrappers.py).

## License

[MIT](LICENSE). libsodium uses the [ISC license](https://github.com/jedisct1/libsodium/blob/master/LICENSE).
