#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The service signs the permissions and client features of an account into a ticket, so the client keeps them while it is not signed in.
// A ticket is the base64url payload and the base64url Ed25519 signature over the payload bytes, joined by a dot. The payload is the JSON
// {"v":1,"kid":...,"env":...,"uid":...,"iat":...,"exp":...,"permissions":[...],"features":[...]}.
namespace GenOnlinePermissionTicket
{
struct Contents
{
	int64_t uid = 0;
	int64_t issuedAt = 0;
	int64_t expiresAt = 0;
	std::string env;
	std::string keyId;
	std::vector<std::string> permissions;
	std::vector<std::string> features;
};

/// The key id of a raw 32 byte Ed25519 public key, the first 8 bytes of its SHA-256 in lowercase hex.
std::string KeyIdOf(const std::vector<uint8_t>& publicKey);

/// Checks the signature against the public key (standard base64 of 32 raw bytes) whose key id the payload names, the environment and the
/// time window, which ends at the expiry or 72 hours after the ticket was issued, whichever comes first. Returns false with a reason for a ticket that fails any check.
bool Verify(const std::string& ticket, const std::vector<std::string>& publicKeysBase64, const std::string& env, int64_t nowSeconds,
	Contents& out, const char*& reason);

/// The public keys built into this exe for an environment, empty slots left out.
std::vector<std::string> BuiltInKeys(const std::string& env);
}
