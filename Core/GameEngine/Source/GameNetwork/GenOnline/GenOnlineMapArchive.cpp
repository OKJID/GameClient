#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/GenOnline/GenOnlineMapArchive.h"

#include "Common/ArchiveFile.h"
#include "Common/ArchiveFileSystem.h"
#include "Common/FileSystem.h"
#include "Common/LocalFileSystem.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"

#include <cstring>
#include <string>

namespace
{
	struct MountableFolder
	{
		const char* folder;
		const char* extensions[3];
	};

	// The engine picks any of the listed extensions for one asset name, so a name is taken when a file with any of them exists.
	const MountableFolder MountableFolders[] =
	{
		{ "art\\w3d\\", { ".w3d", nullptr, nullptr } },
		{ "art\\textures\\", { ".tga", ".dds", nullptr } },
		{ "data\\audio\\sounds\\", { ".wav", ".mp3", nullptr } },
	};

	const UnsignedInt MaxEntries = 4096;

	const MountableFolder* FindFolder(const char* path, const char** leaf)
	{
		for (size_t i = 0; i < ARRAY_SIZE(MountableFolders); ++i)
		{
			const size_t length = strlen(MountableFolders[i].folder);
			if (strncmp(path, MountableFolders[i].folder, length) == 0)
			{
				*leaf = path + length;
				return &MountableFolders[i];
			}
		}
		return nullptr;
	}

	bool HasListedExtension(const MountableFolder& folder, const char* extension)
	{
		for (size_t i = 0; i < ARRAY_SIZE(folder.extensions) && folder.extensions[i] != nullptr; ++i)
		{
			if (strcmp(extension, folder.extensions[i]) == 0)
			{
				return true;
			}
		}
		return false;
	}

	// The lookups bypass the existence cache of TheFileSystem, which would remember the name as missing.
	bool IsNameTaken(const MountableFolder& folder, const std::string& stem)
	{
		for (size_t i = 0; i < ARRAY_SIZE(folder.extensions) && folder.extensions[i] != nullptr; ++i)
		{
			const std::string candidate = std::string(folder.folder) + stem + folder.extensions[i];
			if (TheLocalFileSystem->doesFileExist(candidate.c_str()) || TheArchiveFileSystem->doesFileExist(candidate.c_str()))
			{
				return true;
			}
		}
		return false;
	}

	UnsignedInt ReadBigEndian(const UnsignedByte* bytes)
	{
		return (UnsignedInt(bytes[0]) << 24) | (UnsignedInt(bytes[1]) << 16) | (UnsignedInt(bytes[2]) << 8) | UnsignedInt(bytes[3]);
	}

	bool ReadPath(File* file, std::string& path)
	{
		path.clear();
		for (Int i = 0; i < _MAX_PATH; ++i)
		{
			char c = 0;
			if (file->read(&c, 1) != 1)
			{
				return false;
			}
			if (c == 0)
			{
				return true;
			}
			if (c >= 'A' && c <= 'Z')
			{
				c = char(c - 'A' + 'a');
			}
			path.push_back(c == '/' ? '\\' : c);
		}
		return false;
	}

	// The archive is read at its place on disk, which is inside a data pack when the map ships in one.
	ArchiveFile* Open(const AsciiString& diskPath, UnsignedInt base, UnsignedInt size, Int* skipped)
	{
		File* file = TheLocalFileSystem->openFile(diskPath.str(), File::READ | File::BINARY);
		if (file == nullptr)
		{
			return nullptr;
		}

		UnsignedByte header[16];
		if (file->seek(Int(base), File::START) != Int(base) || file->read(header, sizeof(header)) != sizeof(header)
			|| memcmp(header, "BIGF", 4) != 0 || ReadBigEndian(header + 8) > MaxEntries)
		{
			file->close();
			return nullptr;
		}

		AsciiString archiveName = diskPath;
		archiveName.toLower();
		ArchiveFile* archive = NEW ArchiveFile(diskPath, AsciiString::TheEmptyString);
		Int mounted = 0;
		const UnsignedInt count = ReadBigEndian(header + 8);
		std::string path;
		for (UnsignedInt i = 0; i < count; ++i)
		{
			UnsignedByte entry[8];
			if (file->read(entry, sizeof(entry)) != sizeof(entry) || !ReadPath(file, path))
			{
				mounted = 0;
				break;
			}

			const UnsignedInt offset = ReadBigEndian(entry);
			const UnsignedInt length = ReadBigEndian(entry + 4);
			const char* leaf = nullptr;
			const MountableFolder* folder = FindFolder(path.c_str(), &leaf);
			if (UnsignedInt64(offset) + length > size || !GenOnlineMapArchive::IsMountablePath(path.c_str())
				|| IsNameTaken(*folder, std::string(leaf, strrchr(leaf, '.') - leaf)))
			{
				++*skipped;
				continue;
			}

			ArchivedFileInfo info;
			info.m_filename = leaf;
			info.m_archiveFilename = archiveName;
			info.m_offset = base + offset;
			info.m_size = length;
			archive->addFile(AsciiString(folder->folder), &info);
			++mounted;
		}

		if (mounted == 0)
		{
			delete archive;
			file->close();
			return nullptr;
		}

		archive->attachFile(file);
		return archive;
	}
}

const char* const GenOnlineMapArchive::FileName = "map.big";

bool GenOnlineMapArchive::IsMountablePath(const char* path)
{
	const char* leaf = nullptr;
	const MountableFolder* folder = FindFolder(path, &leaf);
	if (folder == nullptr || strchr(leaf, '\\') != nullptr)
	{
		return false;
	}
	const char* extension = strrchr(leaf, '.');
	return extension != nullptr && extension != leaf && HasListedExtension(*folder, extension);
}

void GenOnlineMapArchive::Mount(const char* mapFolder)
{
	if (TheArchiveFileSystem == nullptr || TheLocalFileSystem == nullptr || TheFileSystem == nullptr)
	{
		return;
	}

	// The last map archive leaves first, so its own files do not count as taken names when the same map loads again.
	TheArchiveFileSystem->mountMapArchive(nullptr);

	ArchiveFile* archive = nullptr;
	Int skipped = 0;
	AsciiString name;
	if (mapFolder != nullptr && mapFolder[0] != 0)
	{
		name.format("%s\\%s", mapFolder, FileName);
		AsciiString diskPath;
		UnsignedInt base = 0;
		UnsignedInt size = 0;
		FileInfo info;
		if (TheLocalFileSystem->doesFileExist(name.str()))
		{
			if (TheLocalFileSystem->getFileInfo(name, &info) && info.sizeHigh == 0)
			{
				archive = Open(name, 0, UnsignedInt(info.sizeLow), &skipped);
			}
		}
		else if (TheArchiveFileSystem->findFileOnDisk(name, &diskPath, &base, &size))
		{
			archive = Open(diskPath, base, size, &skipped);
		}
	}

	if (archive != nullptr)
	{
		TheArchiveFileSystem->mountMapArchive(archive);
		NetworkLog(ELogVerbosity::LOG_RELEASE, "Map archive %s is mounted, %d of its files are left out", name.str(), skipped);
	}
	else if (skipped > 0)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "Map archive %s is not mounted, none of its %d files may be added", name.str(), skipped);
	}

	// A name asked for before the mount is remembered as missing, and one of the last map archive as present.
	TheFileSystem->clearFileExistCache();
}
