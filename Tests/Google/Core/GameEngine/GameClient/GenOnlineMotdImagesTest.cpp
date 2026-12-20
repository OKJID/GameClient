#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "GameClient/GenOnlineMotdImages.h"

using namespace GenOnlineMotdImages;

namespace
{

void Put16(std::vector<uint8_t> &out, int value)
{
	out.push_back((uint8_t)(value >> 8));
	out.push_back((uint8_t)value);
}

void Put32(std::vector<uint8_t> &out, int value)
{
	Put16(out, value >> 16);
	Put16(out, value & 0xFFFF);
}

// The start of a PNG up to its first data chunk, which is all the size check reads.
std::vector<uint8_t> PngHeader(int width, int height)
{
	std::vector<uint8_t> out = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	Put32(out, 13);
	for (char c : std::string("IHDR"))
		out.push_back((uint8_t)c);
	Put32(out, width);
	Put32(out, height);
	for (uint8_t b : { 8, 6, 0, 0, 0 })
		out.push_back(b);
	Put32(out, 0);
	Put32(out, 0);
	for (char c : std::string("IDAT"))
		out.push_back((uint8_t)c);
	return out;
}

// Only the start of a JPEG up to its frame header.
std::vector<uint8_t> JpegHeader(int width, int height)
{
	std::vector<uint8_t> out = { 0xFF, 0xD8, 0xFF, 0xC0 };
	Put16(out, 17);
	out.push_back(8);
	Put16(out, height);
	Put16(out, width);
	out.push_back(3);
	for (uint8_t id = 1; id <= 3; ++id)
	{
		out.push_back(id);
		out.push_back(0x11);
		out.push_back(0);
	}
	return out;
}

bool Read(const std::vector<uint8_t> &bytes, Header &header)
{
	return ReadHeader(bytes.data(), bytes.size(), header);
}

} // namespace

TEST(GenOnlineMotdImagesTest, AcceptsPngAndJpegWithinTheLimits)
{
	Header header;
	ASSERT_TRUE(Read(PngHeader(1024, 512), header));
	EXPECT_EQ(header.format, Format::Png);
	EXPECT_EQ(header.width, 1024);
	EXPECT_EQ(header.height, 512);
	ASSERT_TRUE(Read(JpegHeader(300, 1), header));
	EXPECT_EQ(header.format, Format::Jpeg);
	EXPECT_EQ(header.width, 300);
	EXPECT_EQ(header.height, 1);
}

TEST(GenOnlineMotdImagesTest, RejectsOversizeDimensions)
{
	Header header;
	EXPECT_FALSE(Read(PngHeader(1025, 100), header));
	EXPECT_FALSE(Read(PngHeader(100, 513), header));
	EXPECT_FALSE(Read(JpegHeader(1025, 100), header));
	EXPECT_FALSE(Read(JpegHeader(100, 513), header));
	EXPECT_FALSE(Read(PngHeader(0, 100), header));
}

TEST(GenOnlineMotdImagesTest, RejectsOtherFormatsAndOversizeBytes)
{
	Header header;
	const std::string gif = "GIF89a\x01\x00\x01\x00\x00\x00\x00;";
	EXPECT_FALSE(ReadHeader(gif.data(), gif.size(), header));
	const std::string bmp = "BM\x1a\x00\x00\x00\x00\x00\x00\x00\x1a\x00\x00\x00";
	EXPECT_FALSE(ReadHeader(bmp.data(), bmp.size(), header));
	EXPECT_FALSE(ReadHeader(nullptr, 0, header));
	std::vector<uint8_t> big = PngHeader(10, 10);
	big.resize(MaxBytes + 1);
	EXPECT_FALSE(Read(big, header));
	big.resize(MaxBytes);
	EXPECT_TRUE(Read(big, header));
}

TEST(GenOnlineMotdImagesTest, FitScalesDownToTheListWidthKeepingAspect)
{
	int w, h;
	FitWidth(1000, 500, 400, w, h);
	EXPECT_EQ(w, 400);
	EXPECT_EQ(h, 200);
	FitWidth(1000, 1, 400, w, h);
	EXPECT_EQ(w, 400);
	EXPECT_EQ(h, 1);
}

TEST(GenOnlineMotdImagesTest, FitNeverUpscales)
{
	int w, h;
	FitWidth(120, 60, 400, w, h);
	EXPECT_EQ(w, 120);
	EXPECT_EQ(h, 60);
	FitWidth(400, 60, 400, w, h);
	EXPECT_EQ(w, 400);
	EXPECT_EQ(h, 60);
}

TEST(GenOnlineMotdImagesTest, HashPrefixMustMatchTheId)
{
	std::array<uint8_t, 32> digest = {};
	for (size_t i = 0; i < digest.size(); ++i)
		digest[i] = (uint8_t)(0x10 + i);
	EXPECT_TRUE(HashMatchesId(digest, "101112131415161718191a1b1c1d1e1f"));
	EXPECT_FALSE(HashMatchesId(digest, "101112131415161718191a1b1c1d1e1e"));
	EXPECT_FALSE(HashMatchesId(digest, "101112131415161718191a1b1c1d1e1"));
	EXPECT_FALSE(HashMatchesId(digest, "101112131415161718191A1B1C1D1E1F"));
}
