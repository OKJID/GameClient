#include "PreRTS.h"

#include "GameClient/GenOnlineMotdImages.h"

#include "Common/FileSystem.h"
#include "Common/GlobalData.h"
#include "GameClient/Image.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Provider/GenOnlinePluginPlatform.h"
#ifdef __APPLE__
#include "Common/System/NativeFileSystem.h"
#endif

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include <stb_image.h>

namespace GenOnlineMotdImages
{

namespace
{

const char *const FilePrefix = "motd_";
const size_t IdLength = 32;

std::map<std::string, std::vector<ReadyCallback>> s_waiting;
std::set<std::string> s_reported;

std::filesystem::path CacheFolder()
{
	AsciiString folder;
	folder.format(MAP_PREVIEW_DIR_PATH, TheGlobalData->getPath_UserData().str());
#ifdef __APPLE__
	return NativeFileSystem::native_path(std::string(folder.str()));
#else
	return std::filesystem::path(folder.str());
#endif
}

// The cache file name holds the size of the image because the texture is padded to powers of two.
bool FindCached(const std::string &id, std::string &fileName, int &width, int &height)
{
	std::error_code ec;
	const std::string start = FilePrefix + id + "_";
	for (std::filesystem::directory_iterator it(CacheFolder(), ec), end; !ec && it != end; it.increment(ec))
	{
		const std::string name = it->path().filename().string();
		int length = 0;
		if (name.compare(0, start.size(), start) == 0 && sscanf(name.c_str() + start.size(), "%dx%d.tga%n", &width, &height, &length) == 2
			&& start.size() + length == name.size() && width > 0 && height > 0 && width <= MaxWidth && height <= MaxHeight)
		{
			fileName = name;
			return true;
		}
	}
	return false;
}

int NextPowerOfTwo(int value)
{
	int power = 1;
	while (power < value)
		power *= 2;
	return power;
}

const Image *MakeImage(const std::string &id, const std::string &fileName, int width, int height)
{
	AsciiString name;
	name.format("%s%s", FilePrefix, id.c_str());
	Image *image = (Image *)TheMappedImageCollection->findImageByName(name);
	const Bool isNew = image == nullptr;
	if (isNew)
	{
		image = newInstance(Image);
		image->setName(name);
	}
	const int textureWidth = NextPowerOfTwo(width);
	const int textureHeight = NextPowerOfTwo(height);
	image->setFilename(AsciiString(fileName.c_str()));
	image->setStatus(IMAGE_STATUS_NONE);
	Region2D uv;
	uv.lo.x = 0.0f;
	uv.lo.y = 0.0f;
	uv.hi.x = (Real)width / textureWidth;
	uv.hi.y = (Real)height / textureHeight;
	image->setUV(&uv);
	image->setTextureWidth(textureWidth);
	image->setTextureHeight(textureHeight);
	ICoord2D size;
	size.x = width;
	size.y = height;
	image->setImageSize(&size);
	if (isNew)
		TheMappedImageCollection->addImage(image);
	return image;
}

// Writes an uncompressed 32 bit TGA with the image in the top left corner of a texture of powers of two.
bool WriteTga(const std::filesystem::path &path, const unsigned char *rgba, int width, int height)
{
	const int textureWidth = NextPowerOfTwo(width);
	const int textureHeight = NextPowerOfTwo(height);
	unsigned char header[18] = {};
	header[2] = 2;
	header[12] = (unsigned char)(textureWidth & 0xFF);
	header[13] = (unsigned char)(textureWidth >> 8);
	header[14] = (unsigned char)(textureHeight & 0xFF);
	header[15] = (unsigned char)(textureHeight >> 8);
	header[16] = 32;
	header[17] = 8;

	std::vector<unsigned char> pixels((size_t)textureWidth * textureHeight * 4, 0);
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const unsigned char *in = rgba + ((size_t)y * width + x) * 4;
			unsigned char *out = &pixels[((size_t)(textureHeight - 1 - y) * textureWidth + x) * 4];
			out[0] = in[2];
			out[1] = in[1];
			out[2] = in[0];
			out[3] = in[3];
		}
	}

	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	std::filesystem::path temp = path;
	temp += ".tmp";
	{
		std::ofstream file(temp, std::ios::binary | std::ios::trunc);
		file.write((const char *)header, sizeof(header));
		file.write((const char *)pixels.data(), (std::streamsize)pixels.size());
		if (!file.good())
		{
			file.close();
			std::filesystem::remove(temp, ec);
			return false;
		}
	}
	std::filesystem::rename(temp, path, ec);
	if (ec)
	{
		std::error_code ignored;
		std::filesystem::remove(temp, ignored);
		return false;
	}
	return true;
}

void Report(const std::string &id, const char *reason)
{
	if (s_reported.insert(id).second)
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[MOTD] Image %s is not shown: %s", id.c_str(), reason);
}

const Image *Store(const std::string &id, const GenOnlineRealtime::RestOutcome &outcome, int &width, int &height)
{
	if (!outcome.Succeeded())
	{
		Report(id, "the download failed");
		return nullptr;
	}
	const std::string &body = outcome.body;
	if (body.size() > MaxBytes)
	{
		Report(id, "the file is larger than the limit");
		return nullptr;
	}
	std::array<uint8_t, 32> digest;
	if (!GenOnlinePluginPlatform::ComputeSha256OfData(body.data(), body.size(), digest) || !HashMatchesId(digest, id))
	{
		Report(id, "the hash does not match the id");
		return nullptr;
	}
	Header header;
	if (!ReadHeader(body.data(), body.size(), header))
	{
		Report(id, "the file is no PNG or JPEG within the limits");
		return nullptr;
	}
	int components = 0;
	unsigned char *rgba = stbi_load_from_memory((const stbi_uc *)body.data(), (int)body.size(), &width, &height, &components, 4);
	if (rgba == nullptr)
	{
		Report(id, "the file does not decode");
		return nullptr;
	}
	AsciiString name;
	name.format("%s%s_%dx%d.tga", FilePrefix, id.c_str(), width, height);
	const std::string fileName = name.str();
	const bool written = width == header.width && height == header.height && WriteTga(CacheFolder() / fileName, rgba, width, height);
	stbi_image_free(rgba);
	if (!written)
	{
		Report(id, "the decoded image could not be cached");
		return nullptr;
	}
	return MakeImage(id, fileName, width, height);
}

} // namespace

bool ReadHeader(const void *data, size_t size, Header &header)
{
	const unsigned char *bytes = (const unsigned char *)data;
	static const unsigned char png[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	if (bytes == nullptr || size < sizeof(png) || size > MaxBytes)
		return false;
	Format format = Format::None;
	if (memcmp(bytes, png, sizeof(png)) == 0)
		format = Format::Png;
	else if (bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF)
		format = Format::Jpeg;
	int width = 0;
	int height = 0;
	int components = 0;
	if (format == Format::None || !stbi_info_from_memory(bytes, (int)size, &width, &height, &components))
		return false;
	if (width < 1 || width > MaxWidth || height < 1 || height > MaxHeight)
		return false;
	header.format = format;
	header.width = width;
	header.height = height;
	return true;
}

bool HashMatchesId(const std::array<uint8_t, 32> &digest, const std::string &id)
{
	static const char hex[] = "0123456789abcdef";
	if (id.size() != IdLength)
		return false;
	for (size_t i = 0; i < IdLength / 2; ++i)
	{
		if (id[i * 2] != hex[digest[i] >> 4] || id[i * 2 + 1] != hex[digest[i] & 0xF])
			return false;
	}
	return true;
}

void FitWidth(int width, int height, int maxWidth, int &fitWidth, int &fitHeight)
{
	if (width <= maxWidth)
	{
		fitWidth = width;
		fitHeight = height;
		return;
	}
	fitWidth = maxWidth;
	fitHeight = (int)(((int64_t)height * maxWidth + width / 2) / width);
	if (fitHeight < 1)
		fitHeight = 1;
}

void Prune(const std::vector<std::string> &referencedIds)
{
	s_waiting.clear();
	if (TheGlobalData == nullptr)
		return;
	std::error_code ec;
	const size_t prefixLength = strlen(FilePrefix);
	std::vector<std::filesystem::path> unreferenced;
	for (std::filesystem::directory_iterator it(CacheFolder(), ec), end; !ec && it != end; it.increment(ec))
	{
		const std::string name = it->path().filename().string();
		if (name.compare(0, prefixLength, FilePrefix) != 0 || name.size() < prefixLength + IdLength + 1 || name[prefixLength + IdLength] != '_')
			continue;
		const std::string id = name.substr(prefixLength, IdLength);
		if (id.find_first_not_of("0123456789abcdef") != std::string::npos)
			continue;
		bool referenced = false;
		for (const std::string &keep : referencedIds)
			referenced = referenced || keep == id;
		if (!referenced)
			unreferenced.push_back(it->path());
	}
	for (const std::filesystem::path &path : unreferenced)
		std::filesystem::remove(path, ec);
}

void Request(const std::string &id, ReadyCallback onReady)
{
	if (TheGlobalData == nullptr || TheMappedImageCollection == nullptr)
		return;
	std::string fileName;
	int width = 0;
	int height = 0;
	if (FindCached(id, fileName, width, height))
	{
		onReady(MakeImage(id, fileName, width, height), width, height);
		return;
	}
	std::vector<ReadyCallback> &waiting = s_waiting[id];
	waiting.push_back(onReady);
	if (waiting.size() > 1)
		return;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, "/api/v1/motd-images/" + id, std::string(), [id](const GenOnlineRealtime::RestOutcome &outcome)
		{
			// Prune forgets the requests of an older list, so a late answer for a list that is gone stops here.
			auto it = s_waiting.find(id);
			if (it == s_waiting.end())
				return;
			std::vector<ReadyCallback> callbacks = std::move(it->second);
			s_waiting.erase(it);
			int width = 0;
			int height = 0;
			if (const Image *image = Store(id, outcome, width, height))
			{
				for (const ReadyCallback &callback : callbacks)
					callback(image, width, height);
			}
		});
}

} // namespace GenOnlineMotdImages
