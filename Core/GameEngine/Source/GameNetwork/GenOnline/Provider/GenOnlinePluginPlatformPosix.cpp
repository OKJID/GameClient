/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

///////////////////////////////////////////////////////////////////////////////


#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/GenOnline/Provider/GenOnlinePluginPlatform.h"
#include "GameNetwork/GenOnline/Provider/GenOnlinePluginKeys.h"

#include <openssl/sha.h>

// Locked files, folder listing and module loading need a dlopen port with
// O_NOFOLLOW and file identities from fstat. Until then every plugin load fails with a clear error.
namespace GenOnlinePluginPlatform
{
namespace
{
const char* kUnsupported = "GenOnline plugins are not available on this platform";
}

bool IsSameFile(const FileIdentity& a, const FileIdentity& b)
{
	return a.volume == b.volume && a.id == b.id;
}

std::string JoinPath(const std::string& folder, const std::string& relativePath)
{
	std::string path = folder;
	path.push_back('/');
	for (char c : relativePath)
	{
		path.push_back(c == '\\' ? '/' : c);
	}
	return path;
}

Handle OpenLockedFile(const std::string& path, std::string& outError)
{
	outError = std::string(kUnsupported) + ", cannot open " + path;
	return nullptr;
}

Handle OpenLockedFolder(const std::string& path, std::string& outError)
{
	outError = std::string(kUnsupported) + ", cannot open " + path;
	return nullptr;
}

void CloseHandle(Handle handle)
{
	(void)handle;
}

bool ReadWholeFile(Handle file, uint64_t maxSize, std::string& outData, std::string& outError)
{
	(void)file;
	(void)maxSize;
	outData.clear();
	outError = kUnsupported;
	return false;
}

bool ComputeSha256(Handle file, std::array<uint8_t, 32>& outHash)
{
	(void)file;
	(void)outHash;
	return false;
}

bool ComputeSha256OfData(const void* data, size_t size, std::array<uint8_t, 32>& outHash)
{
	SHA256(static_cast<const unsigned char*>(data), size, outHash.data());
	return true;
}

bool GetFileSize(Handle file, uint64_t& outSize)
{
	(void)file;
	outSize = 0;
	return false;
}

bool GetFileIdentity(Handle handle, FileIdentity& outIdentity)
{
	(void)handle;
	outIdentity = FileIdentity();
	return false;
}

bool ListFolder(const std::string& folder, size_t maxEntries, std::vector<FolderEntry>& outEntries, std::string& outError)
{
	(void)maxEntries;
	outEntries.clear();
	outError = std::string(kUnsupported) + ", cannot list " + folder;
	return false;
}

std::string FoldName(const std::string& name)
{
	return name;
}

bool GetFinalPath(Handle handle, std::string& outPath)
{
	(void)handle;
	outPath.clear();
	return false;
}

Module LoadModule(Handle lockedFile, std::string& outError)
{
	(void)lockedFile;
	outError = kUnsupported;
	return nullptr;
}

void* GetSymbol(Module module, const char* name)
{
	(void)module;
	(void)name;
	return nullptr;
}

void UnloadModule(Module module)
{
	(void)module;
}

bool IsModuleBackedByFile(Module module, Handle lockedFile)
{
	(void)module;
	(void)lockedFile;
	return false;
}

std::string PluginsFolder(const std::string& executableFolder)
{
	return executableFolder + "plugins";
}

std::string PluginModuleFileName(const std::string& pluginName)
{
	return pluginName + ".so";
}

std::span<const char* const> PluginPublicKeys()
{
	static constexpr const char* kKeys[] = { GenOnlinePluginKeys::kPluginsCurrent, GenOnlinePluginKeys::kPluginsNext };
	return kKeys;
}
} // namespace GenOnlinePluginPlatform
