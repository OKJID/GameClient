#include "PreRTS.h"

#include "GameNetwork/GenOnline/Provider/GenOnlinePluginPlatform.h"
#include "GameNetwork/GenOnline/Provider/GenOnlinePluginKeys_Apple.h"

#include "Common/System/NativeFileSystem.h"

#include <CommonCrypto/CommonDigest.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <cwctype>

namespace GenOnlinePluginPlatform
{
namespace
{
Handle HandleFromDescriptor(int descriptor)
{
	return reinterpret_cast<Handle>(static_cast<intptr_t>(descriptor) + 1);
}

int DescriptorFromHandle(Handle handle)
{
	return static_cast<int>(reinterpret_cast<intptr_t>(handle) - 1);
}

std::string DescribeLastError(const std::string& what)
{
	return what + " (" + std::strerror(errno) + ")";
}

FileIdentity IdentityOf(const struct stat& info)
{
	FileIdentity identity;
	identity.volume = static_cast<uint64_t>(info.st_dev);
	const uint64_t index = info.st_ino;
	std::memcpy(identity.id.data(), &index, sizeof(index));
	return identity;
}

Handle OpenEntry(const std::string& path, int flags, mode_t expectedType, const std::string& mismatch, std::string& outError)
{
	const int descriptor = open(NativeFileSystem::get_safe_path(path).c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | flags);
	if (descriptor == -1)
	{
		outError = DescribeLastError("cannot open " + path);
		return nullptr;
	}

	struct stat info;
	if (fstat(descriptor, &info) != 0 || (info.st_mode & S_IFMT) != expectedType)
	{
		outError = path + mismatch;
		close(descriptor);
		return nullptr;
	}

	return HandleFromDescriptor(descriptor);
}

bool FindModulePath(Module module, std::string& outPath)
{
	for (uint32_t i = 0; i < _dyld_image_count(); ++i)
	{
		const char* imagePath = _dyld_get_image_name(i);
		void* image = dlopen(imagePath, RTLD_LAZY | RTLD_NOLOAD);
		if (image == nullptr)
		{
			continue;
		}

		dlclose(image);
		if (image == module)
		{
			outPath = imagePath;
			return true;
		}
	}
	return false;
}
} // namespace

bool IsSameFile(const FileIdentity& a, const FileIdentity& b)
{
	return a.volume == b.volume && a.id == b.id;
}

std::string JoinPath(const std::string& folder, const std::string& relativePath)
{
	return NativeFileSystem::get_safe_path(folder + "/" + relativePath);
}

Handle OpenLockedFile(const std::string& path, std::string& outError)
{
	return OpenEntry(path, O_NONBLOCK, S_IFREG, " is a link or a folder", outError);
}

Handle OpenLockedFolder(const std::string& path, std::string& outError)
{
	Handle folder = OpenEntry(path, O_DIRECTORY, S_IFDIR, " is a link or not a folder", outError);
	if (folder == nullptr)
	{
		return nullptr;
	}

	if (fpathconf(DescriptorFromHandle(folder), _PC_CASE_SENSITIVE) == 1)
	{
		outError = "the folder " + path + " has case sensitive names";
		CloseHandle(folder);
		return nullptr;
	}

	return folder;
}

void CloseHandle(Handle handle)
{
	if (handle != nullptr)
	{
		close(DescriptorFromHandle(handle));
	}
}

bool ReadWholeFile(Handle file, uint64_t maxSize, std::string& outData, std::string& outError)
{
	uint64_t size = 0;
	if (!GetFileSize(file, size) || size == 0 || size > maxSize)
	{
		outError = "the file is empty or larger than " + std::to_string(maxSize) + " bytes";
		return false;
	}

	outData.resize(static_cast<size_t>(size));
	if (pread(DescriptorFromHandle(file), outData.data(), outData.size(), 0) != static_cast<ssize_t>(outData.size()))
	{
		outError = DescribeLastError("cannot read the file");
		return false;
	}

	return true;
}

bool ComputeSha256(Handle file, std::array<uint8_t, 32>& outHash)
{
	CC_SHA256_CTX context;
	CC_SHA256_Init(&context);

	std::vector<uint8_t> buffer(64 * 1024);
	off_t offset = 0;
	for (;;)
	{
		const ssize_t count = pread(DescriptorFromHandle(file), buffer.data(), buffer.size(), offset);
		if (count < 0)
		{
			return false;
		}

		if (count == 0)
		{
			break;
		}

		CC_SHA256_Update(&context, buffer.data(), static_cast<CC_LONG>(count));
		offset += count;
	}

	CC_SHA256_Final(outHash.data(), &context);
	return true;
}

bool ComputeSha256OfData(const void* data, size_t size, std::array<uint8_t, 32>& outHash)
{
	CC_SHA256(data, static_cast<CC_LONG>(size), outHash.data());
	return true;
}

bool GetFileSize(Handle file, uint64_t& outSize)
{
	struct stat info;
	if (fstat(DescriptorFromHandle(file), &info) != 0)
	{
		return false;
	}

	outSize = static_cast<uint64_t>(info.st_size);
	return true;
}

bool GetFileIdentity(Handle handle, FileIdentity& outIdentity)
{
	struct stat info;
	if (fstat(DescriptorFromHandle(handle), &info) != 0)
	{
		return false;
	}

	outIdentity = IdentityOf(info);
	return true;
}

bool ListFolder(const std::string& folder, size_t maxEntries, std::vector<FolderEntry>& outEntries, std::string& outError)
{
	outEntries.clear();
	std::error_code error;
	std::filesystem::directory_iterator entries(NativeFileSystem::native_path(folder), error);
	for (; !error && entries != std::filesystem::directory_iterator(); entries.increment(error))
	{
		if (outEntries.size() >= maxEntries)
		{
			outError = folder + " holds more than " + std::to_string(maxEntries) + " entries";
			return false;
		}

		struct stat info;
		if (lstat(entries->path().c_str(), &info) != 0)
		{
			outError = DescribeLastError("cannot inspect " + entries->path().string());
			return false;
		}

		FolderEntry entry;
		entry.name = entries->path().filename().string();
		entry.type = S_ISLNK(info.st_mode) ? EntryType::Link : S_ISDIR(info.st_mode) ? EntryType::Folder : EntryType::File;
		entry.bHasIdentity = entry.type == EntryType::File;
		entry.identity = IdentityOf(info);
		outEntries.push_back(entry);
	}

	if (error)
	{
		outError = "cannot list " + folder + " (" + error.message() + ")";
		return false;
	}
	return true;
}

std::string FoldName(const std::string& name)
{
	std::wstring folded = std::filesystem::path(name).wstring();
	for (wchar_t& character : folded)
	{
		character = static_cast<wchar_t>(std::towupper(character));
	}
	return std::filesystem::path(folded).string();
}

bool GetFinalPath(Handle handle, std::string& outPath)
{
	char path[MAXPATHLEN];
	if (fcntl(DescriptorFromHandle(handle), F_GETPATH, path) == -1)
	{
		return false;
	}

	outPath = path;
	return true;
}

Module LoadModule(Handle lockedFile, std::string& outError)
{
	std::string path;
	if (!GetFinalPath(lockedFile, path))
	{
		outError = DescribeLastError("cannot resolve the final path of the locked file");
		return nullptr;
	}

	Module module = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
	if (module == nullptr)
	{
		const char* reason = dlerror();
		outError = std::string("dlopen failed: ") + (reason != nullptr ? reason : "unknown");
	}

	return module;
}

void* GetSymbol(Module module, const char* name)
{
	return dlsym(module, name);
}

void UnloadModule(Module module)
{
	if (module != nullptr)
	{
		dlclose(module);
	}
}

bool IsModuleBackedByFile(Module module, Handle lockedFile)
{
	if (module == nullptr || lockedFile == nullptr)
	{
		return false;
	}

	std::string modulePath;
	struct stat moduleInfo;
	FileIdentity lockedIdentity;
	return FindModulePath(module, modulePath)
		&& stat(modulePath.c_str(), &moduleInfo) == 0
		&& GetFileIdentity(lockedFile, lockedIdentity)
		&& IsSameFile(IdentityOf(moduleInfo), lockedIdentity);
}

// Code signing refuses data files in Contents/MacOS, and the plugin folder holds its manifest and signature.
std::string PluginsFolder(const std::string& executableFolder)
{
	return std::filesystem::path(JoinPath(executableFolder, "..\\Resources\\plugins")).lexically_normal().string();
}

std::string PluginModuleFileName(const std::string& pluginName)
{
	return pluginName + ".dylib";
}

std::span<const char* const> PluginPublicKeys()
{
	static constexpr const char* kKeys[] = { GenOnlinePluginKeysApple::kPluginsCurrent, GenOnlinePluginKeysApple::kPluginsNext };
	return kKeys;
}
} // namespace GenOnlinePluginPlatform
