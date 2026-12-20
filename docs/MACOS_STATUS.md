# macOS Port — Detailed Status

Detailed status of the native macOS Apple Silicon port of C&C Generals Zero Hour / Generals Online.

---

## ✅ Working

- **Native ARM64 build** — Compiles and runs natively on Apple Silicon (M1 or newer), macOS 13 Ventura or later
- **Direct Metal renderer** — Custom DX8 → Metal translation layer with MSAA, alpha blending, cubemaps, clip planes
- **Singleplayer** — Skirmish and Campaign fully playable, in Zero Hour and the original Generals
- **AI** — All AI difficulties working (including Brutal)
- **Online multiplayer with Windows players** — Zero Hour and Generals in the same Generals Online lobbies and matches as Windows players, since update 3.0.4
- **Online mod matches between Mac players** — The launcher installs the same build of each mod for every Mac player
- **Replays** — Replays recorded on macOS and on Windows play on the Mac
- **Easy Anti-Cheat** — Works on the Mac, the same as on Windows: Mac players join lobbies where the host requires it
- **Quick match and match stats** — Matchmaking, match stats and replays upload to Generals Online
- **Deterministic math** — Bit-identical simulation on ARM64 and x86, see [DETERMINISTIC_MATH.md](DETERMINISTIC_MATH.md)
- **Native audio** — AVAudioEngine-based audio system replacing Miles Sound System
- **File system** — NativeFileSystem facade handling path translation (backslash ↔ forward slash)
- **Input** — Native macOS keyboard and mouse input
- **macOS Launcher** — SwiftUI-based launcher: Steam download, install from the original CDs and ISO images, community mods, your own mod from any folder, one-click updates
- **Installer** — Signed and notarized by Apple
- **WorldBuilder** — The map editor runs natively, with mods
- **Water rendering** — Transparent water with Z-bias fix for banding artifacts
- **Fog of War / Shroud** — Working on minimap and terrain
- **UI / HUD** — Adapted for macOS display scaling and resolution switching

## ⚠️ Known Limitations

- **`std::chrono::utc_clock`** — Not available in Apple libc++. Frame pacing uses `system_clock` on macOS (functionally equivalent for this use case).
- **`std::format` edge cases** — Some C++20 `<format>` features may behave differently on Apple Clang vs MSVC.
- **`localtime_s`** — MSVC extension, replaced with POSIX `localtime_r` on macOS via `#ifdef __APPLE__`.
- **Windows-only features** — Patcher/updater (`ShellExecuteA`, `CryptProtectData`) stubbed or replaced with macOS equivalents.
- **Intel Mac** — Not tested. ARM64 only.

---

## Architecture Overview

```
┌─────────────────────────────────────────────────┐
│                  Game Engine                     │
│          (C++20, platform-agnostic)              │
├─────────────────────────────────────────────────┤
│  Platform/MacOS/                                │
│  ├── Metal/        DX8 → Metal bridge           │
│  ├── Audio/        AVAudioEngine bridge         │
│  ├── Input/        Native keyboard/mouse        │
│  ├── System/       MacOSLocalFileSystem          │
│  └── Main/         MacOSGameEngine entry point  │
├─────────────────────────────────────────────────┤
│  Common/System/NativeFileSystem                  │
│  (Cross-platform path normalization facade)     │
└─────────────────────────────────────────────────┘
```

For full architecture details, see [Platform/MacOS/docs/README.md](../Platform/MacOS/docs/README.md).
