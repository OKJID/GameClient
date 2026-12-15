#pragma once

// Each slot holds the Ed25519 public key that signs the permission tickets of one environment, as the base64 line that
// `GenOnlineService permission-ticket-key` prints. The current key signs the tickets that are issued now. The next key is the key that
// replaces it, so a release that carries both accepts tickets from either key during the change. The seed never enters the repository.
// An empty slot holds no key. With both slots of an environment empty, the client keeps no permissions while it is not signed in.
namespace GenOnlinePermissionTicketKeys
{
inline constexpr const char* kLiveCurrent = "i/qtjlrD20qux3n6t76uXRnZrZ2efFE8eE8Nn6hrnY0=";
inline constexpr const char* kLiveNext = "";
inline constexpr const char* kTestCurrent = "KRV982x8IKwq0qDyNnicFwVZyrDLcBvIG1xc/RP8Mww=";
inline constexpr const char* kTestNext = "";
inline constexpr const char* kDevCurrent = "";
inline constexpr const char* kDevNext = "";
} // namespace GenOnlinePermissionTicketKeys
