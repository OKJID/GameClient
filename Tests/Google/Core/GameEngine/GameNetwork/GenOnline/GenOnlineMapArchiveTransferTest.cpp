#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineMapArchive.h"

TEST(GenOnlineMapArchiveTransfer, TheArchiveOfAMapComesIn)
{
	EXPECT_TRUE(GenOnlineMapArchive::IsTransferableArchive("maps\\arctic frost\\map.big"));
	EXPECT_TRUE(GenOnlineMapArchive::IsTransferableArchive("C:\\Users\\a\\Documents\\Command and Conquer Generals Zero Hour Data\\Maps\\x\\MAP.BIG"));
	EXPECT_TRUE(GenOnlineMapArchive::IsTransferableArchive("maps/x/Map.Big"));
}

TEST(GenOnlineMapArchiveTransfer, NoOtherArchiveComesIn)
{
	EXPECT_FALSE(GenOnlineMapArchive::IsTransferableArchive("maps\\x\\evil.big"));
	EXPECT_FALSE(GenOnlineMapArchive::IsTransferableArchive("maps\\x\\map.big.big"));
	EXPECT_FALSE(GenOnlineMapArchive::IsTransferableArchive("maps\\x\\amap.big"));
	EXPECT_FALSE(GenOnlineMapArchive::IsTransferableArchive("maps\\x\\map.bi"));
	EXPECT_FALSE(GenOnlineMapArchive::IsTransferableArchive("maps\\x\\"));
	EXPECT_FALSE(GenOnlineMapArchive::IsTransferableArchive(""));
}
