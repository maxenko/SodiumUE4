# Changelog

## 2.0

Supports Unreal Engine 4.27 and 5.9. Existing Blueprint nodes keep their names and pins, and data encrypted with version 1 can still be decrypted.

### Check your project for these

- **Encrypt Symmetric** and **Decrypt Symmetric** reported the opposite of their result in `success`. This is fixed. Remove the workaround if you inverted it.
- **Random Bytes** is deprecated. As a pure node it returned different bytes for every connected pin, so a nonce from it could not be used twice as intended. Use **Generate Random Bytes**.
- libsodium is now compiled with the plugin. Delete your own `libsodium.lib` build steps.

### Added

- Encrypt Data and Encrypt Text, which need no nonce
- Encrypted save games
- Encryption with a password, and password hashing (Argon2id)
- File encryption and hashing for files of any size
- Signatures (Ed25519)
- Key exchange for clients and servers, and subkeys
- BLAKE2b, SHA-256, SHA-512 and HMAC-SHA256
- Hexadecimal and URL-safe Base64
- `FSodium`, a C++ API for all of it
- Automation tests

### Fixed

- Decrypt Symmetric calculated its output size from the wrong array.
- Keys, nonces and signatures with a wrong length, and ciphertexts that are too short, led to invalid memory access. They are now rejected.
- C++ code outside the plugin could not link against its functions in the editor.

### Changed

- libsodium 1.0.16 was updated to 1.0.23.
