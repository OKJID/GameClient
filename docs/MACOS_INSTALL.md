# macOS Port — Installation Guide

This guide is for **players** who want to run C&C Generals Zero Hour natively on macOS. The full step-by-step guide in 12 languages, with answers to common questions, is at [general-online-zh.web.app](https://general-online-zh.web.app/).

---

## System Requirements

| Requirement | Details |
|:---|:---|
| **Mac** | Apple Silicon (M1 or newer) |
| **macOS** | 13 Ventura or later |
| **Disk** | ~4 GB for the game files |
| **Game files** | Your own copy of C&C Generals Zero Hour: Steam, the original CDs or ISO images, or a copy from a Windows PC |

---

## Step 1 — Install the launcher

Download [Generals Online for macOS](https://general-online-zh.web.app/download) and open the installer. It is signed and notarized by Apple, so macOS opens it without Terminal commands.

---

## Step 2 — Get the game files

Open **Generals Online** from Applications or Launchpad and choose how to get the game data:

1. **Steam** — sign in, and the launcher downloads the game data from your Steam account. *Command & Conquer: The Ultimate Collection* is on [Steam](https://store.steampowered.com/bundle/39394).
2. **Original CDs or ISO images** — the launcher installs Generals and Zero Hour from them.
3. **A copy you already have** — point the launcher at the game folder, for example one copied from a Windows PC.

> **Important:** No game assets are included in this project. You need your own copy of the game.

---

## Step 3 — Play

Press **LAUNCH** in the launcher. Choose **Online** in the game to play on the Generals Online servers together with Windows players.

---

## Building from source

Developers can build the port themselves, see the [README](https://github.com/OKJID/GameClient#building-from-source) and [Platform/MacOS/docs/SETUP.md](../Platform/MacOS/docs/SETUP.md).

---

## Troubleshooting

| Problem | Solution |
|:---|:---|
| Game crashes on launch | Check that all game data files are in place. See the guide at [general-online-zh.web.app](https://general-online-zh.web.app/). |
| No sound | Ensure macOS audio output is configured. The game uses AVAudioEngine. |
| Black screen | Try toggling fullscreen/windowed mode. Check display resolution settings. |
| Cannot join a mod game online | Everyone in the match must run the same build of the same mod. Between Mac players the launcher guarantees it. Windows players install mods on their own, so their build may differ. |

For more details, see [FAQ.md](FAQ.md).
