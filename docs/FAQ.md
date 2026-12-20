# Frequently Asked Questions

## Is this Wine / CrossOver?

**No.** This is a full native recompilation of the game engine for macOS ARM64. There is no Wine, no translation layer for Windows APIs, and no x86 emulation. The game binary runs directly on Apple Silicon.

## Is this DXVK / MoltenVK?

**No.** The rendering backend is a custom **DirectX 8 → Metal** translation layer written specifically for this port. It translates DX8 render states, shaders, and draw calls directly to Metal API calls. MoltenVK (which translates Vulkan → Metal) is not used.

## Does online multiplayer work?

**Yes, together with Windows players.** Mac players play Zero Hour and Generals on the official [Generals Online](https://www.generals.online/) servers: the same lobbies, the same matches, quick match and match stats. Easy Anti-Cheat works on the Mac too, so Mac players join lobbies where the host requires it.

This works since update 3.0.4 of December 2026, when deterministic math reached Generals Online. See [DETERMINISTIC_MATH.md](DETERMINISTIC_MATH.md) for details.

## Can I play mods online?

Yes. In a mod match everyone must run the same build of the same mod. Between Mac players this is guaranteed: the launcher installs the same build of each mod for everyone. Windows players install mods on their own, with their own patches and versions, so a mod match with them works only when the builds match.

## Are old replays compatible?

**macOS ↔ macOS:** Yes, replays recorded on macOS work on macOS builds.

**From Windows:** Yes, Generals Online replays recorded on Windows play on the Mac.

## What macOS version do I need?

macOS 13 Ventura or later on an Apple Silicon Mac (M1 or newer).

## Do I need the original game?

Yes. This project contains only the game engine source code. You need your own copy of *Command & Conquer: Generals Zero Hour* for the game data files (maps, textures, audio, etc.): from Steam, from the original CDs or ISO images, or copied from a Windows PC.

## How do I install it?

Download the installer, signed and notarized by Apple: [Generals Online for macOS](https://general-online-zh.web.app/download). The step-by-step guide in 12 languages is at [general-online-zh.web.app](https://general-online-zh.web.app/).

## Are there other ports?

Yes, dozens of projects build on the released source code. The main ones and how they depend on each other are in [Related projects](https://github.com/OKJID/GameClient#related-projects).

## Can I play on Intel Mac?

Currently only Apple Silicon (ARM64) is supported. Intel Mac support is not planned but may work with additional build configuration.

## Where do I report bugs?

Open an issue on [GitHub](https://github.com/OKJID/GameClient/issues), or write in the community chats: [Telegram](https://t.me/GeneralsOnlineMacOS) and [Discord](https://discord.gg/khSv8re5Hb).
