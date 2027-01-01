# Fab listing

Everything needed to publish the plugin on [Fab](https://www.fab.com), based on its [technical requirements](https://www.fab.com/technical-requirements) of September 21, 2026.

## Steps

1. Sign in to Fab, open *Publish* and finish the publisher profile. This includes accepting the distribution agreement and giving trader, tax and payout details. Set a support channel, such as the GitHub issues page.
2. Create a listing and fill it in with the texts below. Save it as a draft.
3. Copy the ID at the end of the listing's URL, and make the package with it:

       git checkout 5.9
       git submodule update --init
       python Scripts/make_fab_package.py --fab-id <ID>

   The publisher name in the package has to match the one on Fab. If yours is not `Max Enko`, add `--publisher "<name>"`.
4. Add the Unreal Engine format with the version 5.9 and upload the zip from the `FabUpload` folder.
5. Fill in the third-party software form that is linked in section 4.2.5 of the requirements.
6. Submit the listing for review. Fab builds the plugin first. If that fails, the listing becomes a draft again and shows the errors.

Every engine version needs its own zip from its own branch. Fab requires the latest engine version, and by default builds only the three latest ones. Version 4.27 is only possible if Epic agrees to it, so ask the [Fab support](https://support.fab.com) first.

## Fields

| Field | Value |
| --- | --- |
| Title | Sodium Encryption |
| Product type | Code plugin |
| Price | Free |
| Engine version | 5.9 |
| Target platforms | Windows (Win64) |
| Third-party software | Yes |
| Created with AI | Yes. Version 2.0 was written with the help of an AI coding assistant. |
| Mature content | No |
| Promotional content | No |
| Documentation | https://github.com/maxenko/SodiumUE4#examples |
| Support | https://github.com/maxenko/SodiumUE4/issues |
| Tags | encryption, security, cryptography, savegame, password, signature, networking, Blueprint |

Category names change, so pick the closest one for tools or code plugins in the portal. The license is Fab's standard license, unless Epic agrees to an open-source one.

## Description

> Encrypt data, protect save games, hash passwords and verify signatures, from Blueprint or C++. Sodium Encryption brings libsodium, a widely used cryptography library, to Unreal Engine.
>
> **Features**
>
> - Encrypt text and data with one node, without having to manage nonces
> - Encrypted save games that detect any modification
> - Password hashing and verification with Argon2id
> - Encryption with a password
> - Public key encryption, with or without proof of the sender
> - Ed25519 signatures, for example to verify downloaded content
> - Key exchange for a client and a server
> - Encryption and hashing of files of any size
> - BLAKE2b, SHA-256, SHA-512 and HMAC-SHA256
> - Secure random numbers
> - Slow operations run in the background and do not block the game
> - A documented C++ API that covers the same features
>
> **How to use it**
>
> Enable the plugin under Edit > Plugins and restart the editor. All Blueprint nodes are in the category Sodium. For C++, add "SodiumUE4" to the dependencies in your .Build.cs file. The documentation has examples for every feature, with Blueprint screenshots: https://github.com/maxenko/SodiumUE4#examples
>
> **Good to know**
>
> A key that is stored in a game can be extracted by its players. Encrypted save games stop casual editing, not a determined cheater. Keep secrets that matter on a server.
>
> **Technical details**
>
> - Supported platform: Windows (Win64)
> - Modules: SodiumUE4 (Runtime) and SodiumUE4Lib (Runtime), which contains libsodium
> - Network replicated: No
> - Packaging a game needs Visual Studio with the C++ workload
> - Third-party software: libsodium 1.0.23 (ISC license), included as source code
>
> Support and bug reports: https://github.com/maxenko/SodiumUE4/issues

## Third-party software form

| Question | Answer |
| --- | --- |
| Name and version | libsodium 1.0.23 |
| Website | https://libsodium.org |
| Source code | https://github.com/jedisct1/libsodium |
| License | ISC, https://github.com/jedisct1/libsodium/blob/master/LICENSE |
| Location in the plugin | `Source/ThirdParty/libsodium`, and a generated version header in `Source/ThirdParty/libsodium_generated` |
| How it is used | Compiled from source into the module SodiumUE4Lib |
| Changes | Files that the plugin does not compile are left out, hyphens in file names became underscores, and notices were added |
| Proof of permission | The ISC license allows use, modification and distribution if its notice is kept. It is included as `Source/ThirdParty/libsodium/LICENSE`. |

## Images

The images are in `FabUpload/Images` after running `python Scripts/make_fab_images.py`. It needs [Pillow](https://python-pillow.org). Use `00_thumbnail.png` as the thumbnail and the others as the gallery, in order.
