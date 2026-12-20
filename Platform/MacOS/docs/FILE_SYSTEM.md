# macOS Port — File System

## Windows Flow (Reference)

On Windows, the `generals.exe` binary lives inside the Zero Hour folder. CWD at launch = ZH folder.

```
C:\EA Games\
├── Command and Conquer Generals Zero Hour\
│   ├── generals.exe          ← CWD = here
│   ├── *.big                 ← ZH big files
│   └── Data/Scripts/SkirmishScripts.scb
└── Command and Conquer Generals\          ← Registry InstallPath
    ├── *.big                 ← Base big files
    └── Data/...
```

`BIGFileSystem::init()`:
1. `loadArchiveFilesFromDirectory("", "*.big")` → CWD = ZH
2. `GetStringFromGeneralsRegistry("", "InstallPath")` → path to Base from registry
3. `loadArchiveFilesFromDirectory(installPath, "*.big")` → Base

**Priority (first loaded wins):** `Loose CWD > BIG CWD > BIG Base`

## macOS: Mirroring Windows via `chdir()`

On macOS the binary lives inside an `.app` bundle or the build directory — **not** in the game data folder. To make the shared engine code (`BIGFileSystem::init`) work identically to Windows without any `#ifdef`, the Windows environment is recreated at startup.

### `GENERALS_INSTALL_PATH` Variable

```bash
export GENERALS_INSTALL_PATH="/Users/okji/dev/games/Command and Conquer - Generals"
```

Points to the **root** directory containing subdirectories for each game mode.

### User Data Folder (Replays, Maps, Cache)

User data (custom maps, `MapCache.ini` cache, replays, saves) is stored in the home directory. The leaf name comes from the `UserDataLeafName` key of `GameData.ini`, then the registry key of the same name (set in `GlobalData::BuildUserDataPath()`).
The `SHGetSpecialFolderPath` shim with `CSIDL_PERSONAL` flag resolves to the home directory root (`~/`) on macOS.

Example path: `~/Command and Conquer Generals Zero Hour Data/`

Custom maps go into the `Maps/` subfolder. Cache files (`MapCache.ini`, `MapCacheGO.ini`) are auto-generated there.

Saves and replays are kept per mod. With `-mod`, `Save/`, `Replays/` and `ArchivedReplays/` gain a subfolder named after the mod folder (`Save/ContraX/`, `Replays/ContraX/00000000.rep`); without a mod they stay at the root. A save or replay from one mod does not load under another — units and CRC differ — so each mod only lists its own. Custom maps and `MapCache.ini` stay shared. The subfolder comes from `GlobalData::getModUserDataSubdir()`; the launcher reads the crashed mod from `CRASH ARGS` in `MacCrash.txt` to attach the right last replay.

> **Important:** The engine internally constructs this path with Windows-style backslashes `\`, which are translated to `/` only when reaching native macOS APIs through `MacOSLocalFileSystem` and the `fopen`/`CreateDirectory` interceptors.

### Data Structure

```
Command and Conquer - Generals/
├── Command and Conquer Generals Zero Hour/   ← ZH (marker: INIZH.big)
│   ├── *.big
│   └── Data/Scripts/SkirmishScripts.scb
└── Command and Conquer Generals/             ← Base (marker: INI.big, no INIZH.big)
    ├── *.big
    └── Data/...
```

> Subdirectory names are NOT hardcoded. The detector scans contents and looks for markers.

### Initialization (MacOSGameEngine::init)

Before calling `GameEngine::init()`:

1. Read `GENERALS_INSTALL_PATH`
2. `DetectGameModes(rootPath)` scans subdirectories:
   - **ZH** = contains `INIZH.big`
   - **Base** = contains `INI.big`, but NOT `INIZH.big`
3. `chdir(zhPath)` — CWD is now ZH, identical to Windows
4. `basePath` is saved for `registry.cpp`

After this, `GameEngine::init()` → `BIGFileSystem::init()` works **identically to Windows**:
- `loadArchiveFilesFromDirectory("", "*.big")` → CWD = ZH ✅
- `GetStringFromGeneralsRegistry("", "InstallPath")` → `basePath` ✅
- `loadArchiveFilesFromDirectory(basePath, "*.big")` → Base ✅

## Architecture

| Component | Class | Purpose |
|-----------|-------|---------|
| `TheLocalFileSystem` | `MacOSLocalFileSystem` | Loose files on disk + slash normalization + case-insensitive lookup |
| `TheArchiveFileSystem` | `BIGFileSystem` | Files inside `.big` archives |

When `TheFileSystem->openFile(path)` is called:
1. First searches for a **loose file** via `TheLocalFileSystem->openFile`
2. If not found — searches in **`.big` archives** via `TheArchiveFileSystem->openFile`

> Loose files **always** take priority over `.big` archives.

## Slash Boundary (Normalization Layer)

The SAGE engine is hardcoded for Windows paths (`\` and case-insensitive). `MacOSLocalFileSystem` isolates this from POSIX:

**Inbound (to OS):** Methods `openFile`, `doesFileExist`, `getFileInfo` pass paths through `resolveWithSearchPaths`:
- `\` → `/`
- Case-insensitive matching via `strcasecmp`

**Outbound (to SAGE engine):** `getFileListInDirectory` converts `/` → `\` in returned paths.

> No `#ifdef __APPLE__` inside `StdLocalFileSystem.cpp`, `MapUtil.cpp`, or `INIMapCache.cpp`.
> Shared code operates as if it were on Windows.

## NativeFileSystem Facade

The engine sometimes bypasses the virtual file system and calls `fopen` or `CreateDirectory` directly with Windows-style backslash paths. On macOS, these calls fail silently or create files/directories with literal backslashes in their names.

The platform header `Platform/MacOS/Include/windows.h` provides interceptors:

```cpp
// CreateDirectory interceptor — normalizes backslashes before mkdir
inline BOOL MacOS_CreateDirectory(LPCSTR lpPathName, void*) {
    std::string safePath(lpPathName);
    std::replace(safePath.begin(), safePath.end(), '\\', '/');
    return mkdir(safePath.c_str(), 0755) == 0 || errno == EEXIST;
}
#define CreateDirectory MacOS_CreateDirectory

// fopen interceptor — normalizes backslashes before opening
inline FILE* MacOS_fopen(const char* filename, const char* mode) {
    std::string safePath(filename);
    std::replace(safePath.begin(), safePath.end(), '\\', '/');
    return fopen(safePath.c_str(), mode);
}
```

This fixes `MapCache.ini` read/write, user data directory creation, and replay file operations without modifying any shared engine code.

## addSearchPath (macOS-specific)

`MacOSLocalFileSystem` has `addSearchPath` / `resolveWithSearchPaths` — absent in `Win32LocalFileSystem`. Required because:
- macOS file systems can be case-sensitive
- Loose files are searched first in CWD, then in search paths (ZH, Base)

Search paths are registered in `MacOSLocalFileSystem::init()`.

### Loose File Priority

| # | Where | Example |
|---|-------|---------|
| 1 | CWD (= ZH after chdir) | `./Data/Scripts/foo.scb` |
| 2 | ZH path (search path) | `.../Zero Hour/Data/Scripts/foo.scb` |
| 3 | Base path (search path) | `.../Generals/Data/Scripts/foo.scb` |

### Overall Priority for `openFile`

```
Loose CWD > Loose ZH > Loose Base > BIG CWD > BIG Base
```

## Mods (`-mod`)

A mod is a package in `$GENERALS_INSTALL_PATH/Mods/<id>/` selected with
`-mod .../Mods/<id>/config.json`. It runs on the install it was built for and replaces
content instead of being installed over it.

```
Loose Mod > Loose CWD > Loose ZH > Loose Base > BIG Mod > BIG CWD > BIG Base
```

- **BIG Mod** wins because `ArchiveFileSystem::loadMods` passes `overwrite = TRUE`, which
  inserts the entry at the **front** of the same-key list. The mod is loaded last but
  answers first.
- **Loose Mod** is resolved in `FileSystem::openFile` / `doesFileExist` / `getFileInfo`:
  the request is first retried under `m_modDir`. Reads only — writes never go into the
  mod package.
- `loadMods()` runs right after `TheArchiveFileSystem` is created, **before**
  `Data\INI\GameData` is parsed. Otherwise the mod cannot replace `GameData.ini`.
- `maskBaseScripts` in the manifest hides loose `Data\Scripts\*` of the install, so base
  AI scripts cannot shadow the mod's. On Windows a manual mod install deletes those files;
  we keep them on disk and hide them instead.
- Community Patch overlays (`NNN_*.big` in the ZH root, e.g. `340_ControlBarProZH.big`)
  are **not loaded** while a mod is active. They are ZH UI patches and collide with mod
  control bars. Mod BIGs themselves still load via `loadMods` (`overwrite = TRUE`).

## registry.cpp (`#ifdef __APPLE__`)

On Windows, `GetStringFromGeneralsRegistry("", "InstallPath")` returns the Base path from the registry.

On macOS, `getStringFromRegistry` is wrapped with `#ifdef __APPLE__`. For the `InstallPath` key, it returns `basePath` discovered by the detector at startup.

### `GetRegistryLanguage()` (Language from Options.ini)

On Windows, the game language is read from the Windows registry. On macOS, `GetRegistryLanguage()` reads the `Language` key from `~/Command and Conquer Generals Zero Hour Data/Options.ini`.

```
Language = russian
```

Fallback: if the key is not found → `"english"`.

> This is called **before** `OptionPreferences` initializes, so the file is parsed manually (line-by-line scan).

### Localized Asset Resolution

The engine uses `GetRegistryLanguage()` to build localized paths for speech, music, and video:

**Audio** (`AudioEventRTS::adjustForLocalization`):
```
1. Data\Audio\Speech\Russian\unit.wav    ← localized (from Language)
2. Data\Audio\Speech\unit.wav            ← base (no language subfolder)
3. Data\Audio\Speech\English\unit.wav    ← English fallback (#ifdef __APPLE__)
```

**Video** (`FFmpegVideoPlayer::open`):
```
1. Data/Russian/Movies/file.bik          ← localized
2. Data/English/Movies/file.bik          ← English fallback
3. Data\Movies\file.bik                  ← generic
```

**Text** (`GameTextManager::init`). Without a mod the order is unchanged — `Data\Generals.str`,
then `Data\<Language>\Generals.csf`, then English as a fallback. Under a mod each label is
resolved through a chain, because a mod ships its own strings but rarely in every language:

```
1. Data\<Language>\Generals.csf   [mod]       ← mod's own locale, if it has one
2. Data\<Language>\Generals.csf   [install]   ← the install's locale
3. Data\English\Generals.csf      [mod]       ← Contra007/008 keep their strings here
4. Data\Generals.str              [mod]       ← ContraX and Contra009 keep them here
5. Data\Generals.str              [install]
6. Data\English\Generals.csf      [install]
```

> The first layer that loads becomes the main table; the rest stay as fallbacks, and `fetch`
> walks main → map → fallbacks in order. Layers 3-4 are the same thing physically stored two
> ways, so both are tried.
>
> `FileSystem::openFileInMod` / `openFileOutsideMod` provide the `[mod]` / `[install]` split:
> the normal lookup cannot express it, since mod archives are inserted ahead of the install
> and would always answer first. Observed with Contra009 under Ukrainian: interface text comes
> from the install's `ukrainian` CSF (6422 labels), mod units from the mod's `.str` (5661).

> Steps 3 (audio) and 2 (video) are macOS-specific additions. Without them, non-English locales have no speech or campaign videos because `.big` archives only contain files under `English/` subfolders.

## Core / Platform Duality

Two `StdLocalFileSystem` implementations exist in the project:

| File | Location |
|------|----------|
| `Core/GameEngineDevice/.../StdLocalFileSystem.h/.cpp` | Core (base class) |
| `Platform/MacOS/.../MacOSLocalFileSystem.h/.mm` | Platform (inherits StdLocalFileSystem) |

`MacOSGameEngine::createLocalFileSystem()` returns `NEW MacOSLocalFileSystem`.

> `MacOSLocalFileSystem` inherits `StdLocalFileSystem` and overrides all methods
> with slash normalization and search path logic.

## Case-Insensitivity in .big Archives (ArchiveFileSystem)

The `std::multimap<AsciiString, ArchiveFile*>` used for the virtual file tree relies on `AsciiString::operator<`, which is **strictly case-sensitive** (`strcmp`).

To guarantee Windows-compatible file lookup inside `.big` archives (critical for `MapCache.ini`):
1. During `.big` scanning in `ArchiveFileSystem::loadIntoDirectoryTree`, extracted filenames are **forced to lowercase** (`lowerToken.toLower()`) before insertion into `m_files`
2. Removing `.toLower()` at this step critically breaks `find()` in Clang libc++, since queries often arrive in different case
3. Loading order (shadowing): ZH `.big` files are loaded first, then Base. The `overwrite = FALSE` parameter inserts duplicate keys at the end, preserving correct caching priority

## INIZH.big Duplicate Filtering

In `loadBigFilesFromDirectory`, `INIZH.big` from the `Data/INI/` subdirectory is skipped because many digital distribution versions contain a duplicate, causing CRC conflicts.

## Critical Loose Files

These files are **not packed** into `.big` archives and are found via CWD / search paths:

| File | Purpose |
|------|---------|
| `Data/Scripts/SkirmishScripts.scb` | AI scripts for skirmish (building, attacks) |
| `Data/Scripts/MultiplayerScripts.scb` | Multiplayer scripts |
| `Data/INI/*.ini` | Unit, weapon, building configuration |

> **Caution:** If `SkirmishScripts.scb` is not found, the AI bot in skirmish **does not build or attack**.

## Map Abstraction (VFS, UI, and Network Transfer)

Map loading (`.map`) relies on two independent systems: the cache parser (`INIMapCache.cpp`) and the user interface (`MapUtil.cpp` / GUI codes).

**1. Parsing and the m_isOfficial Flag (Network Transfer):**
During parsing (`MapCache.ini` / `MapCacheGO.ini` creation):
- `loadMapsFromDisk("Maps\\", TRUE)` scans the virtual root (loose files + `.big` contents). These maps get `m_isOfficial = true`.
- `loadMapsFromDisk(UserPath, FALSE)` scans `~/Command and Conquer Generals Zero Hour Data/Maps/`. These maps get `m_isOfficial = false`.

> The `m_isOfficial` flag directly controls map transfer in multiplayer (see `GUIUtil.cpp`: `willTransfer = !mapData->m_isOfficial;`). If a community map is packed into a `.big` archive, it is marked as official and **never transferred** to other players.

**2. UI Rendering (Ignores the Flag):**
The interface lists (Official/Custom tabs in Skirmish/LAN/WOL) do not use `m_isOfficial` for filtering. They use path prefix matching exclusively:
```cpp
const Bool mapOk = mapName.startsWithNoCase(mapDir.str())
```
- Official tab shows everything starting with `"maps\\"`.
- Custom tab shows everything starting with the user data path.
