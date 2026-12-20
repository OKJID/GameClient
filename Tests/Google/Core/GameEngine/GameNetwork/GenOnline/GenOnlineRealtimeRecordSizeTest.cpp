#include <gtest/gtest.h>

#include <algorithm>

#include "GameNetwork/GenOnline/Realtime/RealtimeProtocol.h"

using namespace GenOnlineRealtime;

// A record above the 64 KB the service sends is still accepted when it stays under the limit.
TEST(GenOnlineRealtimeRecordSize, LargeRecordAcrossFramesIsAccepted)
{
	RecordSplitter splitter;
	const std::string body(100 * 1024, 'x');
	const size_t frame = 32 * 1024;
	for (size_t offset = 0; offset < body.size(); offset += frame)
	{
		ASSERT_TRUE(splitter.Append(body.data() + offset, std::min(frame, body.size() - offset)));
	}
	ASSERT_TRUE(splitter.Append(&RECORD_SEPARATOR, 1));

	std::string record;
	ASSERT_TRUE(splitter.Next(record));
	EXPECT_EQ(record.size(), body.size());
	EXPECT_LE(record.size(), MAX_RECEIVED_RECORD_BYTES);
}

TEST(GenOnlineRealtimeRecordSize, RecordPastTheLimitIsRejected)
{
	RecordSplitter splitter;
	const std::string body(MAX_RECEIVED_RECORD_BYTES + 1, 'x');
	EXPECT_FALSE(splitter.Append(body.data(), body.size()));
}
