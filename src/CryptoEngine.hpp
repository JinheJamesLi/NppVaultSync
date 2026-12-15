#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cstring>
#include <string>
#include <vector>

class CryptoEngine {
public:
    static constexpr size_t kMagicLen = 6; // "WXAES1"
    static constexpr size_t kSaltLen = 16;
    static constexpr size_t kNonceLen = 12;
    static constexpr size_t kTagLen = 16;
    static constexpr ULONGLONG kPbkdf2Iterations = 100000;

    static bool IsAesEncrypted(const std::string& raw) {
        return raw.size() >= (kMagicLen + kSaltLen + kNonceLen + kTagLen) &&
               raw.compare(0, kMagicLen, "WXAES1") == 0;
    }

    static bool RandomBytes(UCHAR* buf, ULONG len) {
        return BCryptGenRandom(nullptr, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
    }

    static bool DeriveKey256(const std::string& passphraseUtf8, const UCHAR* salt, UCHAR outKey[32]) {
        BCRYPT_ALG_HANDLE hPrf = nullptr;
        if (BCryptOpenAlgorithmProvider(&hPrf, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) {
            return false;
        }
        NTSTATUS st = BCryptDeriveKeyPBKDF2(
            hPrf,
            (PUCHAR)(passphraseUtf8.empty() ? "" : passphraseUtf8.data()),
            (ULONG)passphraseUtf8.size(),
            (PUCHAR)salt,
            (ULONG)kSaltLen,
            kPbkdf2Iterations,
            outKey,
            32,
            0);
        BCryptCloseAlgorithmProvider(hPrf, 0);
        return st == 0;
    }

    static bool EncryptAesGcm(const std::string& plain, const std::string& passphraseUtf8, std::string& outBlob) {
        UCHAR salt[kSaltLen]{};
        UCHAR nonce[kNonceLen]{};
        UCHAR rawKey[32]{};
        if (!RandomBytes(salt, kSaltLen) || !RandomBytes(nonce, kNonceLen)) return false;
        if (!DeriveKey256(passphraseUtf8, salt, rawKey)) return false;

        BCRYPT_ALG_HANDLE hAlg = nullptr;
        BCRYPT_KEY_HANDLE hKey = nullptr;
        if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0) != 0) return false;
        if (BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM,
                              (ULONG)sizeof(BCRYPT_CHAIN_MODE_GCM), 0) != 0) {
            BCryptCloseAlgorithmProvider(hAlg, 0);
            return false;
        }
        if (BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0, rawKey, 32, 0) != 0) {
            BCryptCloseAlgorithmProvider(hAlg, 0);
            return false;
        }

        UCHAR tag[kTagLen]{};
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
        BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
        authInfo.pbNonce = nonce;
        authInfo.cbNonce = kNonceLen;
        authInfo.pbTag = tag;
        authInfo.cbTag = kTagLen;

        std::vector<UCHAR> cipher(std::max<size_t>(1, plain.size()));
        UCHAR dummyIn = 0;
        ULONG cbResult = 0;
        NTSTATUS st = BCryptEncrypt(
            hKey,
            plain.empty() ? &dummyIn : (PUCHAR)plain.data(),
            (ULONG)plain.size(),
            &authInfo,
            nullptr, 0,
            cipher.data(),
            (ULONG)plain.size(),
            &cbResult,
            0);

        BCryptDestroyKey(hKey);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        SecureZeroMemory(rawKey, sizeof(rawKey));
        if (st != 0) return false;

        outBlob.clear();
        outBlob.reserve(kMagicLen + kSaltLen + kNonceLen + kTagLen + cbResult);
        outBlob.append("WXAES1", kMagicLen);
        outBlob.append(reinterpret_cast<const char*>(salt), kSaltLen);
        outBlob.append(reinterpret_cast<const char*>(nonce), kNonceLen);
        outBlob.append(reinterpret_cast<const char*>(tag), kTagLen);
        if (cbResult > 0) outBlob.append(reinterpret_cast<const char*>(cipher.data()), cbResult);
        return true;
    }

    static bool DecryptAesGcm(const std::string& blob, const std::string& passphraseUtf8, std::string& outPlain) {
        if (!IsAesEncrypted(blob)) return false;
        const UCHAR* ptr = reinterpret_cast<const UCHAR*>(blob.data()) + kMagicLen;
        const UCHAR* salt = ptr;
        const UCHAR* nonce = ptr + kSaltLen;
        const UCHAR* tag = ptr + kSaltLen + kNonceLen;
        const UCHAR* cipher = ptr + kSaltLen + kNonceLen + kTagLen;
        ULONG cipherLen = (ULONG)(blob.size() - (kMagicLen + kSaltLen + kNonceLen + kTagLen));

        UCHAR rawKey[32]{};
        if (!DeriveKey256(passphraseUtf8, salt, rawKey)) return false;

        BCRYPT_ALG_HANDLE hAlg = nullptr;
        BCRYPT_KEY_HANDLE hKey = nullptr;
        if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0) != 0) {
            SecureZeroMemory(rawKey, sizeof(rawKey));
            return false;
        }
        if (BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM,
                              (ULONG)sizeof(BCRYPT_CHAIN_MODE_GCM), 0) != 0) {
            BCryptCloseAlgorithmProvider(hAlg, 0);
            SecureZeroMemory(rawKey, sizeof(rawKey));
            return false;
        }
        if (BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0, rawKey, 32, 0) != 0) {
            BCryptCloseAlgorithmProvider(hAlg, 0);
            SecureZeroMemory(rawKey, sizeof(rawKey));
            return false;
        }

        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
        BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
        authInfo.pbNonce = (PUCHAR)nonce;
        authInfo.cbNonce = kNonceLen;
        authInfo.pbTag = (PUCHAR)tag;
        authInfo.cbTag = kTagLen;

        std::vector<UCHAR> plain(std::max<ULONG>(1, cipherLen));
        UCHAR dummyIn = 0;
        ULONG cbResult = 0;
        NTSTATUS st = BCryptDecrypt(
            hKey,
            cipherLen ? (PUCHAR)cipher : &dummyIn,
            cipherLen,
            &authInfo,
            nullptr, 0,
            plain.data(),
            cipherLen,
            &cbResult,
            0);

        BCryptDestroyKey(hKey);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        SecureZeroMemory(rawKey, sizeof(rawKey));
        if (st != 0) return false;

        outPlain.assign(reinterpret_cast<const char*>(plain.data()), cbResult);
        return true;
    }
};
