/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright(C) 2001 - All Rights Reserved
//
//----------------------------------------------------------------------------
//
// Project:   WSYS Library
//
// Module:    IO
//
// File name: IO_FileSystem.cpp
//
// Created:   4/23/01
//
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//         Includes
//----------------------------------------------------------------------------

#include "PreRTS.h"
#include "Common/file.h"
#include "Common/FileSystem.h"

#include "Common/ArchiveFile.h"
#include "Common/ArchiveFileSystem.h"
#include "Common/GameAudio.h"
#include "Common/GlobalData.h"
#include "Common/LocalFileSystem.h"
#include "Common/PerfTimer.h"

#include <Utility/algorithm_adapter.h>


#if defined(GENONLINE)
#include <cctype>

#endif

DECLARE_PERF_TIMER(FileSystem)

//----------------------------------------------------------------------------
//         Externals
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Defines
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Private Types
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Private Data
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Public Data
//----------------------------------------------------------------------------

//===============================
// TheFileSystem
//===============================
/**
  *	This is the FileSystem's singleton class. All file access
	* should be through TheFileSystem, unless code needs to use an explicit
	* File or FileSystem derivative.
	*
	* Using TheFileSystem->open and File exclusively for file access, particularly
	* in library or modular code, allows applications to transparently implement
	* file access as they see fit. This is particularly important for code that
	* needs to be shared between applications, such as games and tools.
	*/
//===============================

FileSystem	*TheFileSystem = nullptr;

//----------------------------------------------------------------------------
//         Private Prototypes
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
//         Private Functions
//----------------------------------------------------------------------------

// An active mod owns its loose files: they must win over the loose files of the
// install it runs on. Engine paths, so backslashes.
static AsciiString modLoosePath( const Char *filename )
{
	if (TheGlobalData == nullptr || TheGlobalData->m_modDir.isEmpty())
		return AsciiString::TheEmptyString;

	if (filename == nullptr || *filename == '\0')
		return AsciiString::TheEmptyString;

	if (*filename == '\\' || *filename == '/' || strchr(filename, ':') != nullptr)
		return AsciiString::TheEmptyString;

	AsciiString path = TheGlobalData->m_modDir;
	path.concat(filename);

	return path;
}

static Bool pathStartsWithDirectory( const Char *filename, const char *lowerDirectory )
{
	for (size_t i = 0; lowerDirectory[i] != '\0'; ++i)
	{
		Char c = filename[i];
		if (c == '\0')
			return FALSE;

		if (c == '/')
			c = '\\';
		else
			c = (Char)tolower((unsigned char)c);

		if (c != lowerDirectory[i])
			return FALSE;
	}

	return TRUE;
}

// Loose files normally outrank every archive. A mod is the exception: its archives carry
// content the install must not shadow. Mod archives are inserted at the front of the
// directory tree, so if the tree answers with one, no other archive holds that file.
static Bool isServedByModArchive( const Char *filename )
{
	if (TheGlobalData == nullptr || TheGlobalData->m_modDir.isEmpty())
		return FALSE;

	if (TheArchiveFileSystem == nullptr)
		return FALSE;

	ArchiveFile *archive = TheArchiveFileSystem->getArchiveFile(AsciiString(filename), 0);
	if (archive == nullptr)
		return FALSE;

	return archive->getName().startsWithNoCase(TheGlobalData->m_modDir);
}

// A mod brings loose files the install has never heard of: its own INI, its own maps.
// Enumeration has to offer them too, otherwise the engine only ever discovers names the
// base already knows and the mod's new factions and maps simply do not exist.
// Every local file system composes its results from the directory it was handed, so the
// mod copy is listed under the mod root and the root is stripped off again: callers see
// install-relative paths, identical in form to the ones the install itself returns.
static void listModLooseFiles( const AsciiString& directory, const AsciiString& searchName,
	FilenameList &filenameList, Bool searchSubdirectories )
{
	if (TheLocalFileSystem == nullptr)
		return;

	const AsciiString modDirectory = modLoosePath(directory.str());
	if (modDirectory.isEmpty())
		return;

	FilenameList modFiles;
	TheLocalFileSystem->getFileListInDirectory(AsciiString::TheEmptyString, modDirectory,
		searchName, modFiles, searchSubdirectories);

	const Int modRootLength = TheGlobalData->m_modDir.getLength();
	for (const AsciiString &modFile : modFiles)
	{
		filenameList.insert(AsciiString(modFile.str() + modRootLength));
	}

	if (!modFiles.empty())
	{
		DEBUG_FILESYSTEM_MAC(("getFileListInDirectory: %s <- %d entries from mod",
			directory.str(), (Int)modFiles.size()));
	}
}

// Contra and friends rely on their own AI scripts. On Windows a manual install deletes the
// base ones; we keep them on disk, so the mod asks us to hide them instead.
static Bool isMaskedBaseFile( const Char *filename )
{
	if (TheGlobalData == nullptr || TheGlobalData->m_modDir.isEmpty())
		return FALSE;

	if (!TheGlobalData->m_modMaskBaseScripts)
		return FALSE;

	return pathStartsWithDirectory(filename, "data\\scripts\\");
}

// The character as it is written in a path key.
static UnsignedByte toPathKeyChar(Char ch)
{
	if (isPathSeparator(ch))
		return '\\';

	if (ch >= 'A' && ch <= 'Z')
		return (UnsignedByte)(ch + ('a' - 'A'));

	return (UnsignedByte)ch;
}

// Returns the end of the separator pair that starts a UNC or device path, such as \\server\share.
// Windows keeps this pair apart from the single separator of a rooted path. Other platforms read
// two leading separators as one.
static const Char* getPathKeyPairEnd(const Char* path)
{
#ifdef _WIN32
	if (isPathSeparator(path[0]) && isPathSeparator(path[1]))
		return path + 2;
#endif
	return path;
}

#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
// Returns the key under which a file is held in the file exist cache.
// A path that is too long for a path key is held under its own spelling.
static const Char* getFileExistKey(Char* keyBuffer, size_t keyBufferSize, const Char* filename)
{
	return FileSystem::makePathKey(keyBuffer, keyBufferSize, filename) ? keyBuffer : filename;
}
#endif


//----------------------------------------------------------------------------
//         Public Functions
//----------------------------------------------------------------------------


#if defined(GENONLINE)
//============================================================================
//============================================================================

static std::string normalizeExcludeText(const std::string& text)
{
	std::string value = text;
	for (size_t i = 0; i < value.size(); ++i)
	{
		if (value[i] == '/')
			value[i] = '\\';
		value[i] = static_cast<char>(tolower(static_cast<unsigned char>(value[i])));
	}
	return value;
}

static std::string stripCurrentFolder(const std::string& value)
{
	size_t start = 0;
	while (start + 2 <= value.size() && value.compare(start, 2, ".\\") == 0)
		start += 2;
	return value.substr(start);
}

Bool PathExcludeList::parse(const std::string& text, std::string* pattern, AsciiString* reason)
{
	std::string value = text;
	while (!value.empty() && isspace(static_cast<unsigned char>(value[value.size() - 1])))
		value.erase(value.size() - 1);
	size_t start = 0;
	while (start < value.size() && isspace(static_cast<unsigned char>(value[start])))
		++start;
	value = normalizeExcludeText(value.substr(start));

	if (value.empty())
	{
		if (reason != nullptr)
			*reason = "empty";
		return FALSE;
	}
	for (size_t i = 0; i < value.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(value[i]);
		if (c < 32 || c == '<' || c == '>' || c == '"' || c == '|')
		{
			if (reason != nullptr)
				*reason = "invalid character";
			return FALSE;
		}
	}

	std::string rest;
	std::string prefix;
	if (value.compare(0, 5, "game:") == 0 || value.compare(0, 5, "user:") == 0)
	{
		prefix = value.substr(0, 5);
		rest = stripCurrentFolder(value.substr(5));
		if (rest.empty() || rest[0] == '\\' || rest.find(':') != std::string::npos)
		{
			if (reason != nullptr)
				*reason = "invalid path";
			return FALSE;
		}
	}
	else if (isAbsolutePath(value.c_str()))
	{
		rest = value;
	}
	else
	{
		if (reason != nullptr)
			*reason = "needs the prefix game: or user:, or an absolute path";
		return FALSE;
	}

	size_t pos = 0;
	while (pos <= rest.size())
	{
		size_t next = rest.find('\\', pos);
		if (next == std::string::npos)
			next = rest.size();
		if (next - pos == 2 && rest.compare(pos, 2, "..") == 0)
		{
			if (reason != nullptr)
				*reason = "parent folder";
			return FALSE;
		}
		pos = next + 1;
	}

	if (rest[rest.size() - 1] == '\\')
		rest += "*";

	if (pattern != nullptr)
		*pattern = prefix + rest;
	return TRUE;
}

std::string PathExcludeList::makeKey(const Char* path)
{
	std::string value = stripCurrentFolder(normalizeExcludeText(path));
	if (isAbsolutePath(value.c_str()))
		return value;
	return "game:" + value;
}

std::string PathExcludeList::makeKey(const Char* path, const Char* userDataPath)
{
	std::string value = normalizeExcludeText(path);
	std::string userData = normalizeExcludeText(userDataPath);
	if (!userData.empty() && userData[userData.size() - 1] != '\\')
		userData += "\\";
	if (!userData.empty() && value.size() > userData.size() && value.compare(0, userData.size(), userData) == 0)
		return "user:" + value.substr(userData.size());
	return makeKey(path);
}

void PathExcludeList::set(const std::vector<std::string>& entries)
{
	m_patterns.clear();
	for (size_t i = 0; i < entries.size(); ++i)
	{
		std::string pattern;
		if (parse(entries[i], &pattern, nullptr))
			m_patterns.push_back(pattern);
	}
}

static Bool matchesExcludePattern(const char* pattern, const char* text)
{
	const char* starPattern = nullptr;
	const char* starText = nullptr;
	while (*text != '\0')
	{
		if (*pattern == '*')
		{
			starPattern = ++pattern;
			starText = text;
		}
		else if (*pattern == '?' || *pattern == *text)
		{
			++pattern;
			++text;
		}
		else if (starPattern != nullptr)
		{
			pattern = starPattern;
			text = ++starText;
		}
		else
		{
			return FALSE;
		}
	}
	while (*pattern == '*')
		++pattern;
	return *pattern == '\0';
}

Bool PathExcludeList::matches(const std::string& key) const
{
	for (size_t i = 0; i < m_patterns.size(); ++i)
	{
		if (matchesExcludePattern(m_patterns[i].c_str(), key.c_str()))
			return TRUE;
	}
	return FALSE;
}

//============================================================================
//============================================================================

Bool FileSystem::isLooseFileExcluded(const Char *filename) const
{
	return m_excludedPaths.matchesPath(filename);
}

void FileSystem::clearFileExistCache()
{
#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
	FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
	m_fileExist.clear();
#endif
}

Bool FileSystem::isGenOnlineMenuFile(const Char *filename) const
{
	// A loose file wins over every archive in openFile, so it is never a GO menu file.
	if (TheLocalFileSystem != nullptr && !isLooseFileExcluded(filename) && TheLocalFileSystem->doesFileExist(filename))
	{
		return FALSE;
	}

	return TheArchiveFileSystem != nullptr && TheArchiveFileSystem->isGenOnlineMenuFile(filename);
}

#endif
//============================================================================
// FileSystem::FileSystem
//============================================================================

FileSystem::FileSystem()
{

}

//============================================================================
// FileSystem::~FileSystem
//============================================================================

FileSystem::~FileSystem()
{

}

//============================================================================
// FileSystem::init
//============================================================================

void		FileSystem::init()
{
	TheLocalFileSystem->init();
	TheArchiveFileSystem->init();
}

//============================================================================
// FileSystem::update
//============================================================================

void		FileSystem::update()
{
	USE_PERF_TIMER(FileSystem)
	TheLocalFileSystem->update();
	TheArchiveFileSystem->update();
}

//============================================================================
// FileSystem::reset
//============================================================================

void		FileSystem::reset()
{
	USE_PERF_TIMER(FileSystem)
	TheLocalFileSystem->reset();
	TheArchiveFileSystem->reset();
}

//============================================================================
// FileSystem::open
//============================================================================

File*		FileSystem::openFile( const Char *filename, Int access, size_t bufferSize, FileInstance instance )
{
	USE_PERF_TIMER(FileSystem)
	DEBUG_FILESYSTEM_MAC(("openFile Request: %s", filename));
	File *file = nullptr;

	// Writes always go to the install, never into the mod package.
	const Bool isRead = (access & (File::WRITE | File::APPEND | File::CREATE | File::TRUNCATE)) == 0;
	const AsciiString modFile = isRead ? modLoosePath(filename) : AsciiString::TheEmptyString;
	const Bool skipInstallLoose = isRead && (isMaskedBaseFile(filename)
		|| (instance == 0 && isServedByModArchive(filename)));

#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
	Char keyBuffer[_MAX_PATH];
	const Char* key = getFileExistKey(keyBuffer, ARRAY_SIZE(keyBuffer), filename);
#endif

	if ( TheLocalFileSystem != nullptr )
	{
#if defined(GENONLINE)
		// an excluded loose file does not exist, unless the file is written
		const Bool excluded = (access & (File::WRITE | File::APPEND | File::CREATE | File::TRUNCATE)) == 0 && isLooseFileExcluded(filename);

#endif
		if (instance != 0)
		{
			if (!modFile.isEmpty() && TheLocalFileSystem->doesFileExist(modFile.str()))
			{
				--instance;
			}

#if defined(GENONLINE)
			if (instance != 0 && !excluded && !skipInstallLoose && TheLocalFileSystem->doesFileExist(filename))
#else
			if (instance != 0 && !skipInstallLoose && TheLocalFileSystem->doesFileExist(filename))
#endif
			{
				--instance;
			}
		}
		else if (!modFile.isEmpty() && (file = TheLocalFileSystem->openFile( modFile.str(), access, bufferSize )) != nullptr)
		{
			DEBUG_FILESYSTEM_MAC(("openFile Served: %s <- mod loose", filename));
		}
#if defined(GENONLINE)
		else if (!excluded && !skipInstallLoose)
#else
		else if (!skipInstallLoose)
#endif
		{
			file = TheLocalFileSystem->openFile( filename, access, bufferSize );

#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
			if (file != nullptr && (file->getAccess() & File::CREATE))
			{
				FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
				FileExistMap::iterator it = m_fileExist.find(FileExistMap::key_type::temporary(key));
				if (it != m_fileExist.end())
				{
					++it->second.instanceExists;
					if (it->second.instanceDoesNotExist != ~FileInstance(0))
						++it->second.instanceDoesNotExist;
				}
				else
				{
					m_fileExist[key];
				}
			}
#endif

			if (file != nullptr)
			{
				DEBUG_FILESYSTEM_MAC(("openFile Served: %s <- loose", filename));
			}
		}
	}

	if ( (TheArchiveFileSystem != nullptr) && (file == nullptr) )
	{
		// TheSuperHackers @todo Pass 'access' here?
		file = TheArchiveFileSystem->openFile( filename, 0, instance );

		if (file != nullptr)
		{
			ArchiveFile *archive = TheArchiveFileSystem->getArchiveFile(AsciiString(filename), instance);
			DEBUG_FILESYSTEM_MAC(("openFile Served: %s <- %s", filename,
				archive != nullptr ? archive->getName().str() : "archive"));
		}
	}

	return file;
}

//============================================================================
// FileSystem::openFileInMod
//============================================================================

File*		FileSystem::openFileInMod( const Char *filename, Int access )
{
	if (TheGlobalData == nullptr || TheGlobalData->m_modDir.isEmpty())
		return nullptr;

	const AsciiString modFile = modLoosePath(filename);
	if (!modFile.isEmpty() && TheLocalFileSystem != nullptr)
	{
		File *file = TheLocalFileSystem->openFile(modFile.str(), access);
		if (file != nullptr)
			return file;
	}

	if (!isServedByModArchive(filename))
		return nullptr;

	return TheArchiveFileSystem->openFile(filename, access, 0);
}

//============================================================================
// FileSystem::openFileOutsideMod
//============================================================================

File*		FileSystem::openFileOutsideMod( const Char *filename, Int access )
{
	if (TheLocalFileSystem != nullptr && !isMaskedBaseFile(filename))
	{
		File *file = TheLocalFileSystem->openFile(filename, access);
		if (file != nullptr)
			return file;
	}

	if (TheArchiveFileSystem == nullptr)
		return nullptr;

	const AsciiString archivedName(filename);

	for (FileInstance instance = 0; instance < ~FileInstance(0); ++instance)
	{
		ArchiveFile *archive = TheArchiveFileSystem->getArchiveFile(archivedName, instance);
		if (archive == nullptr)
			return nullptr;

		if (TheGlobalData == nullptr
			|| TheGlobalData->m_modDir.isEmpty()
			|| !archive->getName().startsWithNoCase(TheGlobalData->m_modDir))
		{
			return TheArchiveFileSystem->openFile(filename, access, instance);
		}
	}

	return nullptr;
}

//============================================================================
// FileSystem::doesFileExist
//============================================================================

Bool FileSystem::doesFileExist(const Char *filename, FileInstance instance) const
{
	USE_PERF_TIMER(FileSystem)

#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
	Char keyBuffer[_MAX_PATH];
	const Char* key = getFileExistKey(keyBuffer, ARRAY_SIZE(keyBuffer), filename);

	{
		FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
		FileExistMap::const_iterator it = m_fileExist.find(FileExistMap::key_type::temporary(key));
		if (it != m_fileExist.end())
		{
			// Must test instanceDoesNotExist first!
			if (instance >= it->second.instanceDoesNotExist)
				return FALSE;
			if (instance <= it->second.instanceExists)
				return TRUE;
		}
	}
#endif

	const AsciiString modFile = modLoosePath(filename);
	const Bool maskBase = isMaskedBaseFile(filename);

	if (!modFile.isEmpty() && TheLocalFileSystem->doesFileExist(modFile.str()))
	{
		if (instance == 0)
		{
#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
			{
				FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
				m_fileExist[key];
			}
#endif
			return TRUE;
		}

		--instance;
	}

#if defined(GENONLINE)
	if (!maskBase && !isLooseFileExcluded(filename) && TheLocalFileSystem->doesFileExist(filename))
#else
	if (!maskBase && TheLocalFileSystem->doesFileExist(filename))
#endif
	{
		if (instance == 0)
		{
#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
			{
				FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
				m_fileExist[key];
			}
#endif
			return TRUE;
		}

		--instance;
	}

	if (TheArchiveFileSystem->doesFileExist(filename, instance))
	{
#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
		{
			FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
			FileExistMap::mapped_type& value = m_fileExist[key];
			value.instanceExists = std::max(instance, value.instanceExists);
		}
#endif
		return TRUE;
	}

#if ENABLE_FILESYSTEM_EXISTENCE_CACHE
	{
		FastCriticalSectionClass::LockClass lock(m_fileExistMutex);
		FileExistMap::mapped_type& value = m_fileExist[key];
		value.instanceDoesNotExist = std::min(instance, value.instanceDoesNotExist);
	}
#endif
	return FALSE;
}

//============================================================================
// FileSystem::getFileListInDirectory
//============================================================================
void FileSystem::getFileListInDirectory(const AsciiString& directory, const AsciiString& searchName, FilenameList &filenameList, Bool searchSubdirectories) const
{
	USE_PERF_TIMER(FileSystem)
	listModLooseFiles(directory, searchName, filenameList, searchSubdirectories);
#if defined(GENONLINE)
	if (m_excludedPaths.isEmpty())
	{
		TheLocalFileSystem->getFileListInDirectory(AsciiString::TheEmptyString, directory, searchName, filenameList, searchSubdirectories);
	}
	else
	{
		FilenameList localFiles;
		TheLocalFileSystem->getFileListInDirectory(AsciiString::TheEmptyString, directory, searchName, localFiles, searchSubdirectories);
		for (FilenameListIter it = localFiles.begin(); it != localFiles.end(); ++it)
		{
			if (!isLooseFileExcluded(it->str()))
				filenameList.insert(*it);
		}
	}
#else
	TheLocalFileSystem->getFileListInDirectory(AsciiString::TheEmptyString, directory, searchName, filenameList, searchSubdirectories);
#endif
	TheArchiveFileSystem->getFileListInDirectory(AsciiString::TheEmptyString, directory, searchName, filenameList, searchSubdirectories);
}

//============================================================================
// FileSystem::getFileInfo
//============================================================================
Bool FileSystem::getFileInfo(const AsciiString& filename, FileInfo *fileInfo, FileInstance instance) const
{
	USE_PERF_TIMER(FileSystem)

	// TheSuperHackers @todo Add file info cache?

	if (fileInfo == nullptr) {
		return FALSE;
	}
	memset(fileInfo, 0, sizeof(*fileInfo));

	const AsciiString modFile = modLoosePath(filename.str());
	const Bool skipInstallLoose = isMaskedBaseFile(filename.str())
		|| (instance == 0 && isServedByModArchive(filename.str()));

	if (!modFile.isEmpty() && TheLocalFileSystem->getFileInfo(modFile, fileInfo)) {
		if (instance == 0) {
			return TRUE;
		}

		--instance;
	}

#if defined(GENONLINE)
	if (!skipInstallLoose && !isLooseFileExcluded(filename.str()) && TheLocalFileSystem->getFileInfo(filename, fileInfo)) {
#else
	if (!skipInstallLoose && TheLocalFileSystem->getFileInfo(filename, fileInfo)) {
#endif
		if (instance == 0) {
			return TRUE;
		}

		--instance;
	}

	if (TheArchiveFileSystem->getFileInfo(filename, fileInfo, instance)) {
		return TRUE;
	}

	return FALSE;
}

//============================================================================
// FileSystem::createDirectory
//============================================================================
Bool FileSystem::createDirectory(AsciiString directory)
{
	USE_PERF_TIMER(FileSystem)
	if (TheLocalFileSystem != nullptr) {
		return TheLocalFileSystem->createDirectory(directory);
	}
	return FALSE;
}

//============================================================================
// FileSystem::normalizePath
//============================================================================
AsciiString FileSystem::normalizePath(const AsciiString& path)
{
	return TheLocalFileSystem->normalizePath(path);
}

//============================================================================
// FileSystem::isPathInDirectory
//============================================================================
Bool FileSystem::isPathInDirectory(const AsciiString& testPath, const AsciiString& basePath)
{
	AsciiString testPathNormalized = TheFileSystem->normalizePath(testPath);
	AsciiString basePathNormalized = TheFileSystem->normalizePath(basePath);

	if (basePathNormalized.isEmpty())
	{
		DEBUG_CRASH(("Unable to normalize base directory path '%s'.", basePath.str()));
		return false;
	}
	else if (testPathNormalized.isEmpty())
	{
		DEBUG_CRASH(("Unable to normalize file path '%s'.", testPath.str()));
		return false;
	}

	const char pathSep = getNativePathSeparator();

	if (basePathNormalized.getCharAt(basePathNormalized.getLength() - 1) != pathSep)
	{
		basePathNormalized.concat(pathSep);
	}

#if defined(_WIN32) || defined(__APPLE__)
	if (!testPathNormalized.startsWithNoCase(basePathNormalized))
#else
	if (!testPathNormalized.startsWith(basePathNormalized))
#endif
	{
		return false;
	}

	return true;
}

//============================================================================
// FileSystem::removeExtension - Ascii handling variant
//============================================================================
bool FileSystem::removeExtension(AsciiString& path)
{
	if (const Char* ext = getExtension(path.str()))
	{
		path.truncateTo(ext - path.str());
		return true;
	}

	return false;
}

//============================================================================
// FileSystem::removeExtension - Unicode handling variant
//============================================================================
bool FileSystem::removeExtension(UnicodeString& path)
{
	if (const WideChar* ext = getExtension(path.str()))
	{
		path.truncateTo(ext - path.str());
		return true;
	}

	return false;
}

//============================================================================
// FileSystem::normalizePathSeparators
//============================================================================
AsciiString FileSystem::normalizePathSeparators(const AsciiString& path)
{
	const char otherSeparator = getNativePathSeparator() == '/' ? '\\' : '/';
	if (path.find(otherSeparator) == nullptr)
	{
		return path;
	}

	AsciiString normalized;
	::normalizePathSeparators(normalized.getBufferForRead(path.getLength()), path.str());
	return normalized;
}

//============================================================================
// FileSystem::ensureTrailingPathSeparatorInPath
//============================================================================
void FileSystem::ensureTrailingPathSeparatorInPath(AsciiString& path)
{
	if (path.isNotEmpty() && !isPathSeparator(path.back()))
	{
		path.concat(getNativePathSeparator());
	}
}

//============================================================================
// FileSystem::makePathKey
//============================================================================
Bool FileSystem::makePathKey(Char* key, size_t keySize, const Char* path)
{
	DEBUG_ASSERTCRASH(keySize > 0, ("FileSystem::makePathKey - key buffer is empty"));

	Char* const keyBegin = key;
	const Char* const keyEnd = key + keySize - 1;
	const Char* const pairEnd = getPathKeyPairEnd(path);

	for (;;)
	{
		const UnsignedByte ch = toPathKeyChar(*path);

		if (ch == '\0')
			break;

		if (key == keyEnd)
		{
			*keyBegin = '\0';
			return FALSE;
		}

		*key++ = ch;
		++path;

		if (ch == '\\')
		{
			while (path > pairEnd && isPathSeparator(*path))
				++path;
		}
	}

	*key = '\0';
	return TRUE;
}

//============================================================================
// FileSystem::comparePath
//============================================================================
Int FileSystem::comparePath(const Char* a, const Char* b)
{
	const Char* const pairEndA = getPathKeyPairEnd(a);
	const Char* const pairEndB = getPathKeyPairEnd(b);

	for (;;)
	{
		const UnsignedByte ca = toPathKeyChar(*a);
		const UnsignedByte cb = toPathKeyChar(*b);

		if (ca != cb || ca == '\0')
			return (Int)ca - (Int)cb;

		++a;
		++b;

		if (ca == '\\')
		{
			while (a > pairEndA && isPathSeparator(*a))
				++a;
			while (b > pairEndB && isPathSeparator(*b))
				++b;
		}
	}
}
