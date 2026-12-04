#pragma once

#include <windows.h>

#include <CommonCrypto/CommonDigest.h>

#include <cstdlib>

typedef int32_t NTSTATUS;
typedef void* BCRYPT_ALG_HANDLE;

#define BCRYPT_SUCCESS(status) (((NTSTATUS)(status)) >= 0)
#define BCRYPT_USE_SYSTEM_PREFERRED_RNG 0x00000002
#define BCRYPT_SHA256_ALG_HANDLE ((BCRYPT_ALG_HANDLE)0x00000041)

inline NTSTATUS BCryptGenRandom(BCRYPT_ALG_HANDLE, PUCHAR buffer, ULONG size, ULONG) {
    arc4random_buf(buffer, size);
    return 0;
}

inline NTSTATUS BCryptHash(BCRYPT_ALG_HANDLE algorithm, PUCHAR, ULONG, PUCHAR input, ULONG inputSize, PUCHAR output, ULONG outputSize) {
    if (algorithm != BCRYPT_SHA256_ALG_HANDLE || outputSize != CC_SHA256_DIGEST_LENGTH) return -1;
    CC_SHA256(input, inputSize, output);
    return 0;
}
