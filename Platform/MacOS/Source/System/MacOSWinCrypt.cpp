#include <wincrypt.h>

#define Byte MacByte
#include <CommonCrypto/CommonCrypto.h>
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#undef Byte

#include <array>
#include <string>

namespace
{
constexpr size_t CipherKeySize = kCCKeySizeAES256;
constexpr size_t MacKeySize = CC_SHA256_DIGEST_LENGTH;
constexpr size_t IvSize = kCCBlockSizeAES128;
constexpr size_t TagSize = CC_SHA256_DIGEST_LENGTH;

using ProtectionKey = std::array<uint8_t, CipherKeySize + MacKeySize>;
using Tag = std::array<uint8_t, TagSize>;

CFMutableDictionaryRef CreateKeychainQuery()
{
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, CFSTR("com.generals-online.credentials"));
    CFDictionarySetValue(query, kSecAttrAccount, CFSTR("protection-key"));
    return query;
}

OSStatus LoadKey(ProtectionKey& key)
{
    CFMutableDictionaryRef query = CreateKeychainQuery();
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFTypeRef item = nullptr;
    const OSStatus status = SecItemCopyMatching(query, &item);
    CFRelease(query);
    if (status != errSecSuccess)
    {
        return status;
    }

    CFDataRef data = (CFDataRef)item;
    const bool isComplete = CFDataGetLength(data) == (CFIndex)key.size();
    if (isComplete)
    {
        memcpy(key.data(), CFDataGetBytePtr(data), key.size());
    }
    CFRelease(item);
    return isComplete ? errSecSuccess : errSecDecode;
}

OSStatus LoadOrCreateKey(ProtectionKey& key)
{
    const OSStatus loadStatus = LoadKey(key);
    if (loadStatus != errSecItemNotFound)
    {
        return loadStatus;
    }

    arc4random_buf(key.data(), key.size());
    CFDataRef data = CFDataCreate(nullptr, key.data(), (CFIndex)key.size());
    CFMutableDictionaryRef query = CreateKeychainQuery();
    CFDictionarySetValue(query, kSecValueData, data);
    const OSStatus addStatus = SecItemAdd(query, nullptr);
    CFRelease(query);
    CFRelease(data);
    return addStatus == errSecDuplicateItem ? LoadKey(key) : addStatus;
}

Tag ComputeTag(const ProtectionKey& key, const std::string& data, size_t size)
{
    Tag tag;
    CCHmac(kCCHmacAlgSHA256, key.data() + CipherKeySize, MacKeySize, data.data(), size, tag.data());
    return tag;
}

CCCryptorStatus Crypt(CCOperation operation, const ProtectionKey& key, const char* iv, const char* input, size_t inputSize, std::string& output)
{
    output.resize(inputSize + kCCBlockSizeAES128);
    size_t written = 0;
    const CCCryptorStatus status = CCCrypt(operation, kCCAlgorithmAES, kCCOptionPKCS7Padding, key.data(), CipherKeySize, iv,
        input, inputSize, output.data(), output.size(), &written);
    output.resize(status == kCCSuccess ? written : 0);
    return status;
}

OSStatus Protect(const std::string& plain, std::string& blob)
{
    ProtectionKey key;
    const OSStatus keyStatus = LoadOrCreateKey(key);
    if (keyStatus != errSecSuccess)
    {
        return keyStatus;
    }

    std::string iv(IvSize, '\0');
    arc4random_buf(iv.data(), iv.size());

    std::string encrypted;
    const CCCryptorStatus status = Crypt(kCCEncrypt, key, iv.data(), plain.data(), plain.size(), encrypted);
    blob = iv + encrypted;
    const Tag tag = ComputeTag(key, blob, blob.size());
    blob.append((const char*)tag.data(), tag.size());
    return status;
}

OSStatus Unprotect(const std::string& blob, std::string& plain)
{
    if (blob.size() <= IvSize + TagSize)
    {
        return errSecDecode;
    }

    ProtectionKey key;
    const OSStatus keyStatus = LoadKey(key);
    if (keyStatus != errSecSuccess)
    {
        return keyStatus;
    }

    const size_t signedSize = blob.size() - TagSize;
    const Tag tag = ComputeTag(key, blob, signedSize);
    if (timingsafe_bcmp(tag.data(), blob.data() + signedSize, TagSize) != 0)
    {
        return errSecDecode;
    }
    return Crypt(kCCDecrypt, key, blob.data(), blob.data() + IvSize, signedSize - IvSize, plain);
}

std::string ReadBlob(const DATA_BLOB& blob)
{
    return std::string((const char*)blob.pbData, blob.cbData);
}

BOOL FinishBlob(OSStatus status, std::string& content, DATA_BLOB* output)
{
    SetLastError((DWORD)status);
    if (status != errSecSuccess)
    {
        return FALSE;
    }

    output->cbData = (DWORD)content.size();
    output->pbData = (BYTE*)malloc(content.size() + 1);
    memcpy(output->pbData, content.data(), content.size());
    SecureZeroMemory(content.data(), content.size());
    return TRUE;
}
}

BOOL CryptProtectData(DATA_BLOB* input, LPCWSTR, DATA_BLOB*, void*, void*, DWORD, DATA_BLOB* output)
{
    std::string blob;
    const OSStatus status = Protect(ReadBlob(*input), blob);
    return FinishBlob(status, blob, output);
}

BOOL CryptUnprotectData(DATA_BLOB* input, LPWSTR*, DATA_BLOB*, void*, void*, DWORD, DATA_BLOB* output)
{
    std::string plain;
    const OSStatus status = Unprotect(ReadBlob(*input), plain);
    return FinishBlob(status, plain, output);
}
