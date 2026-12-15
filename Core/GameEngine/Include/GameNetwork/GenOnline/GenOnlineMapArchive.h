#pragma once

#include <cstring>

// A map may ship one archive of its own next to the map file. The models, textures and sounds in it are mounted while the
// map is loaded, and only where no other file of the game already has that name.
namespace GenOnlineMapArchive
{
	extern const char* const FileName;

	/// TRUE for a path inside the archive that may be mounted. The path is lowercase with backslashes.
	bool IsMountablePath(const char* path);

	/// Replaces the mounted map archive with the one of the given map folder. A folder without one only unmounts.
	void Mount(const char* mapFolder);

	/// TRUE for a transferred path whose file is the archive of its map. The game folder scan mounts every other archive
	/// it finds as game data, so a map transfer may carry no other archive.
	inline bool IsTransferableArchive(const char* path)
	{
		const char* leaf = path;
		for (const char* c = path; *c != 0; ++c)
		{
			if (*c == '\\' || *c == '/')
			{
				leaf = c + 1;
			}
		}
		const char name[] = "map.big";
		for (size_t i = 0; i < sizeof(name); ++i)
		{
			const char c = (leaf[i] >= 'A' && leaf[i] <= 'Z') ? char(leaf[i] - 'A' + 'a') : leaf[i];
			if (c != name[i])
			{
				return false;
			}
		}
		return true;
	}
}
