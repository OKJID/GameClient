#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlinePermissionTicket.h"

namespace
{
// The test vector of the service: seed 00 01 .. 1f, environment test, issued 1797033600, expires 1798243200.
const char* kPublicKey = "A6EHv/POEL4dcN0Y50vAmWfk1jCbpQ1fHdyGZBJVMbg=";
const char* kTicket =
	"eyJ2IjoxLCJraWQiOiI1NjQ3NWFhNzU0NjM0NzRjIiwiZW52IjoidGVzdCIsInVpZCI6MTIzNDU2Nzg5MDEyMywiaWF0IjoxNzk3MDMzNjAwLCJleHAiOjE3OTgyNDMyMDAsInBl"
	"cm1pc3Npb25zIjpbImxvYmJ5LnR3ZWx2ZV9zbG90cyIsImxvY2FsX2FwaS5yZWFkIl0sImZlYXR1cmVzIjpbImxvY2FsX2FwaSJdfQ"
	".RZczWa4wyPJ-Xgm6xcu09Sitzh5quelq2Fs6HI12agqSbrY5Cc_0Ue_5zGAGfhH2uIfQsNiOSuOo9Yg8g5WyCQ";
const int64_t kDuringTicket = 1797033600 + 60;

bool Check(const std::string& ticket, const std::vector<std::string>& keys, const char* env, int64_t now, std::string& reason,
	GenOnlinePermissionTicket::Contents& contents)
{
	const char* why = "";
	const bool ok = GenOnlinePermissionTicket::Verify(ticket, keys, env, now, contents, why);
	reason = why;
	return ok;
}
}

TEST(GenOnlinePermissionTicket, ServiceTicketVerifies)
{
	GenOnlinePermissionTicket::Contents contents;
	std::string reason;
	ASSERT_TRUE(Check(kTicket, { kPublicKey }, "test", kDuringTicket, reason, contents)) << reason;
	EXPECT_EQ(contents.uid, 1234567890123);
	EXPECT_EQ(contents.env, "test");
	EXPECT_EQ(contents.keyId, "56475aa75463474c");
	EXPECT_EQ(contents.expiresAt, 1798243200);
	EXPECT_EQ(contents.permissions, (std::vector<std::string>{ "lobby.twelve_slots", "local_api.read" }));
	EXPECT_EQ(contents.features, (std::vector<std::string>{ "local_api" }));
}

TEST(GenOnlinePermissionTicket, KeyIdIsTheStartOfTheKeyHash)
{
	const std::vector<uint8_t> key = { 0x03, 0xa1, 0x07, 0xbf, 0xf3, 0xce, 0x10, 0xbe, 0x1d, 0x70, 0xdd, 0x18, 0xe7, 0x4b, 0xc0, 0x99,
		0x67, 0xe4, 0xd6, 0x30, 0x9b, 0xa5, 0x0d, 0x5f, 0x1d, 0xdc, 0x86, 0x64, 0x12, 0x55, 0x31, 0xb8 };
	EXPECT_EQ(GenOnlinePermissionTicket::KeyIdOf(key), "56475aa75463474c");
}

TEST(GenOnlinePermissionTicket, RejectsEveryFailedCheck)
{
	GenOnlinePermissionTicket::Contents contents;
	std::string reason;

	std::string tampered = kTicket;
	tampered[20] = tampered[20] == 'A' ? 'B' : 'A';
	EXPECT_FALSE(Check(tampered, { kPublicKey }, "test", kDuringTicket, reason, contents));

	EXPECT_FALSE(Check(kTicket, {}, "test", kDuringTicket, reason, contents));
	EXPECT_EQ(reason, "signature");
	EXPECT_FALSE(Check(kTicket, { "11qYAYKxCrfVS/7TyWQHOg7hcvPapiMlrwIaaPcHURo=" }, "test", kDuringTicket, reason, contents));
	EXPECT_EQ(reason, "signature");

	EXPECT_FALSE(Check(kTicket, { kPublicKey }, "live", kDuringTicket, reason, contents));
	EXPECT_EQ(reason, "environment");

	EXPECT_FALSE(Check(kTicket, { kPublicKey }, "test", 1798243200, reason, contents));
	EXPECT_EQ(reason, "expired");
	EXPECT_TRUE(Check(kTicket, { kPublicKey }, "test", 1797033600 + 72 * 60 * 60 - 1, reason, contents)) << reason;
	EXPECT_FALSE(Check(kTicket, { kPublicKey }, "test", 1797033600 + 72 * 60 * 60, reason, contents));
	EXPECT_EQ(reason, "expired") << "a ticket lasts 72 hours after the sign-in whatever its expiry says";
	EXPECT_FALSE(Check(kTicket, { kPublicKey }, "test", 1797033600 - 2 * 24 * 60 * 60, reason, contents));
	EXPECT_EQ(reason, "expired");

	GenOnlinePermissionTicket::Contents untouched;
	EXPECT_FALSE(Check("not a ticket", { kPublicKey }, "test", kDuringTicket, reason, untouched));
	EXPECT_EQ(reason, "malformed");
	EXPECT_EQ(untouched.uid, 0) << "a rejected ticket leaves the contents untouched";
}

TEST(GenOnlinePermissionTicket, EmptyKeySlotsGiveNoKeys)
{
	EXPECT_TRUE(GenOnlinePermissionTicket::BuiltInKeys("unknown").empty());
}
