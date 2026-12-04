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

//////// BIGFileSystem.cpp ///////////////////////////
// Bryan Cleveland, August 2002
/////////////////////////////////////////////////////////////

#include "PreRTS.h"

#include "Common/BIGFileSystem.h"

#include "Common/AudioAffect.h"
#include "Common/ArchiveFile.h"
#include "Common/file.h"
#include "Common/GameAudio.h"
#include "Common/GameMemory.h"
#include "Common/LocalFileSystem.h"
#if defined(GENONLINE)
#include "../GenOnlineInclude.h"
#include "../GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineGameFolder.h"
#endif

#if RTS_ZEROHOUR
#include "Common/Registry.h"
#endif

#include "Utility/endian_compat.h"


static const char BIGFileIdentifier[] = { 'B', 'I', 'G', 'F' };

struct BIGFileHeader {
	char identifier[sizeof(BIGFileIdentifier)];
	UnsignedInt archiveFileSize; // little endian, retail reads it as Int so 2 GB max
	UnsignedInt numFiles; // big endian
	UnsignedInt firstEntryOffset; // big endian
};

struct BIGFileEntryHeader {
	UnsignedInt fileOffset; // big endian
	UnsignedInt fileSize; // big endian
};

static_assert(sizeof(BIGFileHeader) == 16, "Incorrect BIG header size");
static_assert(sizeof(BIGFileEntryHeader) == 8, "Incorrect BIG entry header size");

// Returns the length of the string, or -1 if it is truncated or does not fit the buffer.
static Int readNullTerminatedString(File *fp, char *buffer, Int bufferSize) {
	for (Int i = 0; i < bufferSize; ++i) {
		if (fp->read(buffer + i, 1) != 1) {
			return -1;
		}
		if (buffer[i] == 0) {
			return i;
		}
	}
	return -1;
}

#ifdef __APPLE__
static Bool hasAddonNumberPrefix(const AsciiString& path) {
	const char *name = getFileName(path.str());
	return isdigit((unsigned char)name[0]) && isdigit((unsigned char)name[1]) && isdigit((unsigned char)name[2]) && name[3] == '_';
}

static Bool isOverlayHiddenByActiveMod(const AsciiString& path) {
	return TheGlobalData != nullptr && TheGlobalData->m_modDir.isNotEmpty() && hasAddonNumberPrefix(path);
}
#endif

BIGFileSystem::BIGFileSystem() : ArchiveFileSystem() {
}

BIGFileSystem::~BIGFileSystem() {
}

void BIGFileSystem::init() {
	DEBUG_ASSERTCRASH(TheLocalFileSystem != nullptr, ("TheLocalFileSystem must be initialized before TheArchiveFileSystem."));
	if (TheLocalFileSystem == nullptr) {
		return;
	}

	loadArchiveFilesFromDirectory("", "*.big");

#if RTS_ZEROHOUR
    // load original Generals assets
#if defined(GENONLINE)
    // The Steam install ships them in ZH_Generals, which the scan above already mounted. Mounting the Generals install as well would only add its mods.
    if (TheLocalFileSystem->doesFileExist("ZH_Generals\\INI.big")) {
      m_generalsBaseSource = "ZH_Generals folder";
      return;
    }
    // The Generals folder the launcher chose wins over the registry, which an EA App or a moved install may not have set.
    const std::string configured = GenOnlineGameFolder::Configured("generals");
    if (GenOnlineGameFolder::HasArchives(configured, "generals")) {
      const std::wstring wide = from_utf8(configured);
      const int length = WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
      if (length > 1) {
        std::string ansi(length - 1, '\0');
        WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, &ansi[0], length, nullptr, nullptr);
        m_generalsBaseSource.format("Generals folder from settings.client.json %s", ansi.c_str());
        loadArchiveFilesFromDirectory(AsciiString(ansi.c_str()), "*.big");
        return;
      }
    }

#endif
    AsciiString installPath;
    GetStringFromGeneralsRegistry("", "InstallPath", installPath );
    //@todo this will need to be ramped up to a crash for release
    DEBUG_ASSERTCRASH(!installPath.isEmpty(), ("Be 1337! Go install Generals!"));
#if defined(GENONLINE)
    if (!installPath.isEmpty()) {
      m_generalsBaseSource.format("Generals install folder %s", installPath.str());
#else
    if (!installPath.isEmpty())
#endif
      loadArchiveFilesFromDirectory(installPath, "*.big");
#if defined(GENONLINE)
    }
#endif
#endif
}

void BIGFileSystem::reset() {
}

void BIGFileSystem::update() {
}

void BIGFileSystem::postProcessLoad() {
}

#if defined(GENONLINE)
ArchiveFile * BIGFileSystem::openArchiveFile(const Char *filename, ArchivePathFilter includePath) {
#else
ArchiveFile * BIGFileSystem::openArchiveFile(const Char *filename) {
#endif
	File *fp = TheLocalFileSystem->openFile(filename, File::READ | File::BINARY);
	AsciiString archiveFileName;
	archiveFileName = filename;
	archiveFileName.toLower();
	UnsignedInt archiveFileSize = 0;
	UnsignedInt numLittleFiles = 0;
	BIGFileHeader header;

	DEBUG_LOG(("BIGFileSystem::openArchiveFile - opening BIG file %s", filename));

	if (fp == nullptr) {
		DEBUG_FILESYSTEM_MAC(("FAILED to open BIG Archive: %s", filename));
		DEBUG_CRASH(("Could not open archive file %s for parsing", filename));
		return nullptr;
	}

	AsciiString asciibuf;
	char buffer[_MAX_PATH];
	if (fp->read(&header, sizeof(header)) != sizeof(header) || memcmp(header.identifier, BIGFileIdentifier, sizeof(BIGFileIdentifier)) != 0) {
		DEBUG_CRASH(("Error reading BIG file header in file %s", filename));
		fp->close();
		fp = nullptr;
		return nullptr;
	}

	archiveFileSize = letoh(header.archiveFileSize);
	numLittleFiles = betoh(header.numFiles);

	DEBUG_LOG(("BIGFileSystem::openArchiveFile - size of archive file is %u bytes", archiveFileSize));

//	char t;

	DEBUG_LOG(("BIGFileSystem::openArchiveFile - %u are contained in archive", numLittleFiles));
//	for (Int i = 0; i < 2; ++i) {
//		t = buffer[i];
//		buffer[i] = buffer[(4-i)-1];
//		buffer[(4-i)-1] = t;
//	}

	// read in each directory listing.
	ArchivedFileInfo fileInfo;
	ArchiveFile *archiveFile = NEW ArchiveFile(filename, AsciiString::TheEmptyString);

	Bool corrupt = FALSE;
	for (UnsignedInt i = 0; i < numLittleFiles; ++i) {
		BIGFileEntryHeader entry;
		if (fp->read(&entry, sizeof(entry)) != sizeof(entry)) {
			corrupt = TRUE;
			break;
		}

		fileInfo.m_archiveFilename = archiveFileName;
		fileInfo.m_offset = betoh(entry.fileOffset);
		fileInfo.m_size = betoh(entry.fileSize);

		// read in the path name of the file.
		const Int pathIndex = readNullTerminatedString(fp, buffer, sizeof(buffer));
		if (pathIndex < 0) {
			corrupt = TRUE;
			break;
		}

#if defined(GENONLINE)
		if (includePath != nullptr && !includePath(buffer)) {
			continue;
		}

#endif
		char *leafName = getFileName(buffer);

		fileInfo.m_filename = leafName;
		fileInfo.m_filename.toLower();
		*leafName = 0;

		AsciiString path;
		path = buffer;

		AsciiString debugpath;
		debugpath = path;
		debugpath.concat(fileInfo.m_filename);
//		DEBUG_LOG(("BIGFileSystem::openArchiveFile - adding file %s to archive file %s, file number %d", debugpath.str(), fileInfo.m_archiveFilename.str(), i));

		archiveFile->addFile(path, &fileInfo);
	}

	if (corrupt) {
		DEBUG_CRASH(("Truncated or corrupt directory in BIG file %s", filename));
		delete archiveFile;
		fp->close();
		fp = nullptr;
		return nullptr;
	}

	archiveFile->attachFile(fp);

	// leave fp open as the archive file will be using it.

	return archiveFile;
}

void BIGFileSystem::closeArchiveFile(const Char *filename) {
	// Need to close the specified big file
	ArchiveFileMap::iterator it =  m_archiveFileMap.find(filename);
	if (it == m_archiveFileMap.end()) {
		return;
	}

	if (stricmp(filename, MUSIC_BIG) == 0) {
		// Stop the current audio
		TheAudio->stopAudio(AudioAffect_Music);

		// No need to turn off other audio, as the lookups will just fail.
	}
	DEBUG_ASSERTCRASH(stricmp(filename, MUSIC_BIG) == 0, ("Attempting to close Archive file '%s', need to add code to handle its shutdown correctly.", filename));

	// may need to do some other processing here first.

	delete (it->second);
	m_archiveFileMap.erase(it);
}

void BIGFileSystem::closeAllArchiveFiles() {
}

void BIGFileSystem::closeAllFiles() {
}

Bool BIGFileSystem::loadArchiveFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite) {

	FilenameList filenameList;
	TheLocalFileSystem->getFileListInDirectory(dir, "", fileMask, filenameList, TRUE);

#if defined(GENONLINE) && defined(__APPLE__)
	const Int modDirectoryPriority = overwrite ? getNextModPriority() : ARCHIVE_PRIORITY_MOD;
#endif

	Bool actuallyAdded = FALSE;
	FilenameListIter it = filenameList.begin();
	while (it != filenameList.end()) {
#ifdef __APPLE__
		if (!overwrite && isOverlayHiddenByActiveMod(*it)) {
			it++;
			continue;
		}
#endif
#if RTS_ZEROHOUR
		// TheSuperHackers @bugfix bobtista 18/11/2025 Skip duplicate INIZH.big in Data\INI to prevent CRC mismatches.
		// English, Chinese, and Korean SKUs shipped with two INIZH.big files (one in Run directory, one in Run\Data\INI).
		// The DeleteFile cleanup doesn't work on EA App/Origin installs because the folder is not writable, so we skip loading it instead.
		if (it->endsWithNoCase("Data\\INI\\INIZH.big") || it->endsWithNoCase("Data/INI/INIZH.big")) {
			it++;
			continue;
		}
#endif

#if defined(GENONLINE)
#if RTS_ZEROHOUR
		const Bool zeroHour = TRUE;
#else
		const Bool zeroHour = FALSE;
#endif
		// The first scan is the game folder, the second one the Generals install: the retail archives are the bottom of the lookup
#ifdef __APPLE__
		const Int priority = overwrite ? modDirectoryPriority : getGameFolderArchivePriority((*it), dir.isNotEmpty(), zeroHour);
#else
		const Int priority = overwrite ? getNextModPriority() : getGameFolderArchivePriority((*it), dir.isNotEmpty(), zeroHour);
#endif
		if (priority == ARCHIVE_PRIORITY_EXCLUDED) {
			it++;
			continue;
		}

#endif
		ArchiveFile *archiveFile = openArchiveFile((*it).str());

		if (archiveFile != nullptr) {
			DEBUG_FILESYSTEM_MAC(("Loaded BIG Archive: %s", (*it).str()));
			DEBUG_LOG(("BIGFileSystem::loadArchiveFilesFromDirectory - loading %s into the directory tree.", (*it).str()));
#if defined(GENONLINE)
			loadIntoDirectoryTree(archiveFile, priority);
#else
			loadIntoDirectoryTree(archiveFile, overwrite);
#endif
			m_archiveFileMap[(*it)] = archiveFile;
			DEBUG_LOG(("BIGFileSystem::loadArchiveFilesFromDirectory - %s inserted into the archive file map.", (*it).str()));
			actuallyAdded = TRUE;
		}

		it++;
	}

	return actuallyAdded;
}

void BIGFileSystem::loadMods()
{
#if defined(GENONLINE)
	const GenOnlineSettings& settings = GenOnlineServicesManager::Settings;
	// The excludes take effect here and not at settings load, so the reads before loadMods, like GameData.ini, see the game folder and the retail archives in full.
	applyDataExcludes(settings.Data_ExcludePaths());

	// Order, highest first: loose files of the game folder, the GO menu layouts of the genonline_ data packs, -mod and -modDir, the BIGs of the game folders that are not retail (data.exclude removes some),
	// the data packs of data.include or the baseline pack, the retail archives. The BIGs of the game folders were mounted by init().
	NetworkLog(ELogVerbosity::LOG_RELEASE, "Generals data: %s", m_generalsBaseSource.isEmpty() ? "none" : m_generalsBaseSource.str());
	NetworkLog(ELogVerbosity::LOG_RELEASE, "Game folder archives above the data packs: %d", static_cast<int>(m_gameFolderArchives.size()));
	for (const AsciiString& gameFolderArchive : m_gameFolderArchives)
		NetworkLog(ELogVerbosity::LOG_RELEASE, "  %s", gameFolderArchive.str());

	mountDataPacks(settings.Data_HasInclude() ? &settings.Data_Include() : nullptr);
#endif
#ifndef __APPLE__
	loadModPackages();
#endif
}

void BIGFileSystem::loadModPackages()
{
	if (TheGlobalData->m_modBIG.isNotEmpty())
	{
		ArchiveFile *archiveFile = openArchiveFile(TheGlobalData->m_modBIG.str());

		if (archiveFile != nullptr) {
			DEBUG_LOG(("BIGFileSystem::loadModPackages - loading %s into the directory tree.", TheGlobalData->m_modBIG.str()));
#if defined(GENONLINE)
			loadIntoDirectoryTree(archiveFile, getNextModPriority());
#else
			loadIntoDirectoryTree(archiveFile, TRUE);
#endif
			m_archiveFileMap[TheGlobalData->m_modBIG] = archiveFile;
			DEBUG_LOG(("BIGFileSystem::loadModPackages - %s inserted into the archive file map.", TheGlobalData->m_modBIG.str()));
		}
		else
		{
			DEBUG_LOG(("BIGFileSystem::loadModPackages - could not openArchiveFile(%s)", TheGlobalData->m_modBIG.str()));
		}
	}

	if (TheGlobalData->m_modDir.isNotEmpty())
	{
		MAYBE_UNUSED Bool ret = loadArchiveFilesFromDirectory(TheGlobalData->m_modDir, "*.big", TRUE);
		(void)ret;
		DEBUG_ASSERTLOG(ret, ("loadArchiveFilesFromDirectory(%s) returned FALSE!", TheGlobalData->m_modDir.str()));
	}
}
