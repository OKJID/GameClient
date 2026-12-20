![Platform](https://img.shields.io/badge/platform-macOS%2013%2B%20Apple%20Silicon-000000?style=flat&logo=apple&logoColor=white)
![Renderer](https://img.shields.io/badge/renderer-Metal-8E44AD?style=flat&logo=apple&logoColor=white)
![Version](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fgeneral-online-zh.web.app%2Fapi%2Fupdate.json&query=%24.version&label=version&color=blue&style=flat)
![Online](https://img.shields.io/badge/online-Mac%20%2B%20Windows-brightgreen?style=flat)
![Anti-cheat](https://img.shields.io/badge/anti--cheat-Easy%20Anti--Cheat-brightgreen?style=flat)
![Price](https://img.shields.io/badge/price-free-brightgreen?style=flat)

# Play C&C Generals Zero Hour on Mac — Generals Online macOS Port

**Native Apple Silicon port of Command & Conquer: Generals and Zero Hour with a direct Metal renderer and a one-click launcher. Mac players play online together with Windows players: the same Generals Online lobbies and matches, with Easy Anti-Cheat.**

Not Wine, not CrossOver, not Parallels, not an emulator: the game engine is recompiled for ARM64 macOS with its own DirectX 8 → Metal translation layer.

| | |
|:---|:---|
| 🌐 **Website** | [general-online-zh.web.app](https://general-online-zh.web.app/) — install guide in 12 languages, FAQ, mod list |
| 🎮 **About the project** | [generals-online-mac.github.io](https://generals-online-mac.github.io/) — what the port is, in plain words, with screenshots |
| 📥 **Download** | [Latest Generals Online for macOS](https://general-online-zh.web.app/download) |
| 🎬 **YouTube** | [Install guide, 5–10 minutes](https://youtu.be/Kxk3NJ307mY) · [Channel: Metal gameplay, 8-AI stress test](https://www.youtube.com/@GeneralsZeroHourMacOS) |
| 💬 **Find players** | [Telegram chat](https://t.me/GeneralsOnlineMacOS) · [Discord](https://discord.gg/khSv8re5Hb) |
| 📣 **News** | [Telegram channel](https://t.me/GeneralsOnlineMacOSChannel) |

The game data is not shipped with the port: you need your own copy of C&C Generals Zero Hour, for example from [Steam](https://store.steampowered.com/bundle/39394).

---

## Current status

| Area | Status |
|:---|:---:|
| Native Apple Silicon (ARM64) build, macOS 13+ | ✅ Working |
| Direct Metal rendering backend | ✅ Working |
| Zero Hour and classic Generals: skirmish, campaign, saves | ✅ Working |
| Online with Windows players in Zero Hour and Generals: the same Generals Online lobbies and matches | ✅ Working since 3.0.4 |
| Easy Anti-Cheat, the same as on Windows | ✅ Working |
| Quick match, match stats and replay upload | ✅ Working |
| Deterministic math shared with Windows ([TheSuperHackers #2670](https://github.com/TheSuperHackers/GeneralsGameCode/pull/2670)) | ✅ Merged |
| Community mods installed from the launcher, your own mod from any folder | ✅ Working |
| Online mod matches between Mac players: the launcher installs the same build of each mod | ✅ Working |
| WorldBuilder map editor | ✅ Working |
| Native macOS audio (AVAudioEngine) | ✅ Working |
| macOS launcher (SwiftUI): Steam download, original CDs and ISO images | ✅ Working |
| Replay compatibility (macOS ↔ macOS) | ✅ Working |
| Replays recorded on Windows play on the Mac | ✅ Working |

---

## Building from source

### Prerequisites
- Apple Silicon Mac (M1 or newer)
- macOS 13 (Ventura) or later
- Xcode Command Line Tools (`xcode-select --install`)
- Original C&C Generals Zero Hour game files

### Build & Run
The port lives in the [`okji/feat/macos-port`](https://github.com/OKJID/GameClient/tree/okji/feat/macos-port) branch.

```bash
git clone -b okji/feat/macos-port https://github.com/OKJID/GameClient.git
cd GameClient
sh build_run_mac.sh          # Build and launch
sh build_run_mac.sh --clean  # Clean rebuild
```

### Documentation

| Document | Description |
|:---|:---|
| [Platform/MacOS/docs/README.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/README.md) | macOS port architecture overview |
| [Platform/MacOS/docs/SETUP.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/SETUP.md) | Build setup and prerequisites |
| [Platform/MacOS/docs/RENDERING.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/RENDERING.md) | DX8 → Metal rendering pipeline |
| [Platform/MacOS/docs/FILE_SYSTEM.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/FILE_SYSTEM.md) | File system and resource resolution |
| [Platform/MacOS/docs/DEVELOPMENT.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/DEVELOPMENT.md) | Development guidelines |
| [Platform/MacOS/docs/BUILD_SYSTEM.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/BUILD_SYSTEM.md) | CMake build system details |
| [Platform/MacOS/docs/IMPLEMENTATION_STATUS.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/Platform/MacOS/docs/IMPLEMENTATION_STATUS.md) | Detailed implementation status |

---

## Related projects

The Generals community worked on the game long before its source code came out, and dozens of projects build on it today. This is how the main ones depend on each other:

```
Before the source release
├── TheAssemblyArmada/Thyme (2017)                Zero Hour re-implemented in C++
├── OpenSAGE/OpenSAGE (2017)                      the SAGE engine re-implemented in C#
└── TheSuperHackers/GeneralsGamePatch (2021)      community patch for Zero Hour 1.04

electronicarts/CnC_Generals_Zero_Hour             EA releases the source code under GPL-3.0, February 2025
├── TheSuperHackers/GeneralsGameCode              the community codebase for Generals and Zero Hour
│   ├── GeneralsOnlineDevelopmentTeam/GameClient  the client that launched Generals Online
│   │   └── community-outpost/genonline-client    the Generals Online client today
│   │       └── OKJID/GameClient                  this macOS port
│   ├── Okladnoj/GeneralsGameCode                 deterministic math, merged as #2670
│   ├── Gonzorro/GeneralsVR                       virtual reality: OpenXR and motion controllers
│   ├── MxAlmousawi/generals-hypersonic-engine    Generals Hypersonic mod: Iran as a fourth faction
│   ├── TheodoryLabs/command-and-conquer-generals-zero-hour-web
│   │                                             browser: WebAssembly and WebGL 2
│   └── fbraz3/GeneralsX                          Linux, macOS and Windows on SDL3, DXVK and OpenAL
│       ├── ammaarreshi/Generals-Mac-iOS-iPad     macOS, iPhone and iPad
│       │   ├── MYSOREZ/GeneralsZH-Android-Port   Android
│       │   └── tarek369/GeneralsZH-Android       Android tablets: DXVK on Vulkan
│       │       └── Cesarus85/Generals-Zero-Hour-XR
│       │                                         virtual reality on Meta Quest 3
│       ├── molotovgit/CnC-Generals-ZeroHour-Android
│       │                                         Android: SDL3, DXVK and touch controls
│       └── origami-ltd/wasm-generals             browser: WebAssembly and WebGPU
├── olcayseygan/CnCGeneralsZH-Reforged            Zero Hour Reforged: a 64-bit engine for Windows,
│                                                 macOS, Linux and Android with its own online hub
├── Agusx1211/NewShoes                            browser: WebAssembly and WebGL 2, matches over WebRTC
├── ROM-HackZ/generals-zero-hour-ayn-thor         Android on the AYN Thor handheld
├── sentifold/generals-rts-threejs-port           browser: Three.js
└── Fighter19/CnC_Generals_Zero_Hour              Linux-focused fork, the first SDL3, DXVK and OpenAL
                                                  in Zero Hour: the reference work for GeneralsX
```

Where a project names its base in its README, the tree places it by that, otherwise by its GitHub fork.

- **[Thyme](https://github.com/TheAssemblyArmada/Thyme)** re-implemented Zero Hour years before the source release. Many people who carry the community today worked on it, among them OmniBlade, jonwil, xezon and feliwir.
- **[xezon](https://github.com/xezon)** made the largest contribution to the community. He leads [TheSuperHackers](https://github.com/TheSuperHackers): first the community patch of 2021, then [GeneralsGameCode](https://github.com/TheSuperHackers/GeneralsGameCode), which most projects above build on.
- **[Fighter19](https://github.com/Fighter19/CnC_Generals_Zero_Hour)**, together with feliwir, took Zero Hour to Linux right after the source release and pioneered SDL3, DXVK and OpenAL in it. [GeneralsX](https://github.com/fbraz3/GeneralsX) credits this work as the reference for its cross-platform builds, and ports for macOS, iOS, Android and the browser grew from GeneralsX in turn.
- **TheSuperHackers and Generals Online** are one Windows community working on two tracks. TheSuperHackers keep the full codebase and move carefully; Generals Online is the fast track that launched the online service and regularly pulls from TheSuperHackers.
- **This macOS port** is an independent effort, not part of either team. It follows the Generals Online client because the online service lives there, and sends its shared changes back as pull requests, for example [GameClient #457](https://github.com/GeneralsOnlineDevelopmentTeam/GameClient/pull/457). Its deterministic math was developed in [Okladnoj/GeneralsGameCode](https://github.com/Okladnoj/GeneralsGameCode) and merged into TheSuperHackers as [#2670](https://github.com/TheSuperHackers/GeneralsGameCode/pull/2670) in October 2026. Since update 3.0.4 of December 2026, Windows and Mac players share one simulation in Generals Online matches.

## Contributing

Contributions are welcome! If you're interested in helping with the macOS port — especially in areas like deterministic math, Metal rendering, or audio — join the discussion in the pull requests above or open an issue.

Please read [CONTRIBUTING.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/CONTRIBUTING.md) before submitting a pull request.

## License & Legal Disclaimer

EA has not endorsed and does not support this product. All trademarks are the property of their respective owners.

This project is licensed under the [GPL-3.0 License](https://www.gnu.org/licenses/gpl-3.0.html). See [LICENSE.md](https://github.com/OKJID/GameClient/blob/okji/feat/macos-port/LICENSE.md) for details.

<!-- Published from src/readme.md of Okladnoj/general_online_zh by "sh deploy.sh readme" — edit it there, not here. -->
