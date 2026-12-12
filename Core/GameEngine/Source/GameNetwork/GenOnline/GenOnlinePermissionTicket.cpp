#include "GameNetwork/GenOnline/GenOnlinePermissionTicket.h"
#include "GameNetwork/GenOnline/GenOnlinePermissionTicketKeys.h"
#include "GameNetwork/GenOnline/json.hpp"

#include <openssl/evp.h>
#include <openssl/sha.h>

namespace GenOnlinePermissionTicket
{
namespace
{
enum { PUBLIC_KEY_SIZE = 32, SIGNATURE_SIZE = 64 };

// A clock that runs ahead of the service by up to a day still accepts a fresh ticket.
const int64_t ISSUED_AT_TOLERANCE_SECONDS = 24 * 60 * 60;

// The permissions of a sign-in last 72 hours offline, whatever expiry the ticket names.
const int64_t MAX_TICKET_AGE_SECONDS = 72 * 60 * 60;

int Base64Value(char c)
{
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	if (c == '+' || c == '-') return 62;
	if (c == '/' || c == '_') return 63;
	return -1;
}

// Accepts the standard and the url alphabet, with or without padding, and rejects any other character.
bool DecodeBase64(const std::string& text, std::vector<uint8_t>& out)
{
	out.clear();
	size_t end = text.size();
	while (end > 0 && text[end - 1] == '=')
	{
		--end;
	}
	if (end % 4 == 1)
	{
		return false;
	}
	uint32_t bits = 0;
	int count = 0;
	for (size_t i = 0; i < end; ++i)
	{
		const int value = Base64Value(text[i]);
		if (value < 0)
		{
			return false;
		}
		bits = (bits << 6) | (uint32_t)value;
		count += 6;
		if (count >= 8)
		{
			count -= 8;
			out.push_back((uint8_t)((bits >> count) & 0xFF));
		}
	}
	return true;
}

bool VerifySignature(const std::vector<uint8_t>& publicKey, const std::string& payload, const std::vector<uint8_t>& signature)
{
	EVP_PKEY* key = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, publicKey.data(), publicKey.size());
	if (key == nullptr)
	{
		return false;
	}
	EVP_MD_CTX* ctx = EVP_MD_CTX_new();
	const bool valid = ctx != nullptr
		&& EVP_DigestVerifyInit(ctx, nullptr, nullptr, nullptr, key) == 1
		&& EVP_DigestVerify(ctx, signature.data(), signature.size(), (const unsigned char*)payload.data(), payload.size()) == 1;
	EVP_MD_CTX_free(ctx);
	EVP_PKEY_free(key);
	return valid;
}

bool ReadStrings(const nlohmann::json& list, std::vector<std::string>& out)
{
	if (!list.is_array())
	{
		return false;
	}
	out.clear();
	for (const nlohmann::json& item : list)
	{
		if (!item.is_string())
		{
			return false;
		}
		out.push_back(item.get<std::string>());
	}
	return true;
}
}

std::string KeyIdOf(const std::vector<uint8_t>& publicKey)
{
	unsigned char digest[SHA256_DIGEST_LENGTH];
	SHA256(publicKey.data(), publicKey.size(), digest);
	static const char hex[] = "0123456789abcdef";
	std::string id;
	for (int i = 0; i < 8; ++i)
	{
		id += hex[digest[i] >> 4];
		id += hex[digest[i] & 0xF];
	}
	return id;
}

bool Verify(const std::string& ticket, const std::vector<std::string>& publicKeysBase64, const std::string& env, int64_t nowSeconds,
	Contents& out, const char*& reason)
{
	const size_t dot = ticket.find('.');
	std::vector<uint8_t> payloadBytes;
	std::vector<uint8_t> signature;
	if (dot == std::string::npos || !DecodeBase64(ticket.substr(0, dot), payloadBytes) || !DecodeBase64(ticket.substr(dot + 1), signature)
		|| signature.size() != SIGNATURE_SIZE)
	{
		reason = "malformed";
		return false;
	}
	const std::string payload(payloadBytes.begin(), payloadBytes.end());
	const nlohmann::json json = nlohmann::json::parse(payload, nullptr, false);
	if (!json.is_object() || !json.contains("v") || !json["v"].is_number_integer() || json["v"].get<int64_t>() != 1
		|| !json.contains("kid") || !json["kid"].is_string() || !json.contains("env") || !json["env"].is_string()
		|| !json.contains("uid") || !json["uid"].is_number_integer() || !json.contains("iat") || !json["iat"].is_number_integer()
		|| !json.contains("exp") || !json["exp"].is_number_integer() || !json.contains("permissions") || !json.contains("features"))
	{
		reason = "malformed";
		return false;
	}
	Contents contents;
	contents.keyId = json["kid"].get<std::string>();
	contents.env = json["env"].get<std::string>();
	contents.uid = json["uid"].get<int64_t>();
	contents.issuedAt = json["iat"].get<int64_t>();
	contents.expiresAt = json["exp"].get<int64_t>();
	if (!ReadStrings(json["permissions"], contents.permissions) || !ReadStrings(json["features"], contents.features))
	{
		reason = "malformed";
		return false;
	}

	bool signedByKey = false;
	for (const std::string& keyText : publicKeysBase64)
	{
		std::vector<uint8_t> publicKey;
		if (DecodeBase64(keyText, publicKey) && publicKey.size() == PUBLIC_KEY_SIZE && KeyIdOf(publicKey) == contents.keyId
			&& VerifySignature(publicKey, payload, signature))
		{
			signedByKey = true;
			break;
		}
	}
	if (!signedByKey)
	{
		reason = "signature";
		return false;
	}
	if (contents.env != env)
	{
		reason = "environment";
		return false;
	}
	if (contents.expiresAt <= nowSeconds || contents.issuedAt + MAX_TICKET_AGE_SECONDS <= nowSeconds
		|| contents.issuedAt > nowSeconds + ISSUED_AT_TOLERANCE_SECONDS)
	{
		reason = "expired";
		return false;
	}
	out = contents;
	reason = "";
	return true;
}

std::vector<std::string> BuiltInKeys(const std::string& env)
{
	const char* current = "";
	const char* next = "";
	if (env == "live")
	{
		current = GenOnlinePermissionTicketKeys::kLiveCurrent;
		next = GenOnlinePermissionTicketKeys::kLiveNext;
	}
	else if (env == "test")
	{
		current = GenOnlinePermissionTicketKeys::kTestCurrent;
		next = GenOnlinePermissionTicketKeys::kTestNext;
	}
	else if (env == "dev")
	{
		current = GenOnlinePermissionTicketKeys::kDevCurrent;
		next = GenOnlinePermissionTicketKeys::kDevNext;
	}
	std::vector<std::string> keys;
	if (current[0] != '\0')
	{
		keys.push_back(current);
	}
	if (next[0] != '\0')
	{
		keys.push_back(next);
	}
	return keys;
}
}
