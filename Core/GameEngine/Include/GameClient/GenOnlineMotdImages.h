#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Image;

// Images of the message of the day. The service stores PNG and JPEG files by the first 32 hex characters of their SHA-256.
namespace GenOnlineMotdImages
{

const size_t MaxBytes = 262144;
const int MaxWidth = 1024;
const int MaxHeight = 512;

enum class Format
{
	None,
	Png,
	Jpeg
};

struct Header
{
	Format format = Format::None;
	int width = 0;
	int height = 0;
};

// Reads the format from the magic bytes and the size from the file header without decoding. Fails for a file over
// MaxBytes, a file that is no PNG or JPEG and a size outside 1 to MaxWidth by 1 to MaxHeight pixels.
bool ReadHeader(const void *data, size_t size, Header &header);

// True when the id is the lowercase hex of the first 16 bytes of the digest.
bool HashMatchesId(const std::array<uint8_t, 32> &digest, const std::string &id);

// Scales an image down to maxWidth keeping its aspect, and never up.
void FitWidth(int width, int height, int maxWidth, int &fitWidth, int &fitHeight);

// Removes cached images that the ids do not reference and forgets the requests in flight.
void Prune(const std::vector<std::string> &referencedIds);

typedef std::function<void(const Image *image, int width, int height)> ReadyCallback;

// Calls onReady on the game thread with the decoded image once it is cached, from the cache at once when it is there.
// A download, hash, format or decode failure logs once per id and never calls back.
void Request(const std::string &id, ReadyCallback onReady);

} // namespace GenOnlineMotdImages
