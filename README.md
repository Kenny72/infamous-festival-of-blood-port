<div align="center">

# inFAMOUS: Festival of Blood Port

**Your own PS3 copy of inFAMOUS: Festival of Blood, rebuilt as a Windows application.**<br>
No emulator needed, native resolutions up to 4K, Ultrawide support, controller support, mouse aiming and optional cheats.

[![Windows 10/11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D6?logo=windows&logoColor=white)](#what-you-need)
[![Linux](https://img.shields.io/badge/Linux-x86--64-FCC624?logo=linux&logoColor=black)](#linux-and-the-steam-deck)
[![Version 1.6](https://img.shields.io/badge/version-1.6-8b0000)](../../releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-1baf7a)](LICENSE)

<a href="https://recomplauncher.com/game/infamous-festival-of-blood-port"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

</div>

Version 1.6. Based on the [inFAMOUS 2 PC port](https://github.com/SamiEnazi/infamous2-port) by Sami Enazi (MIT
License).

> **AI disclosure:** this entire port was created with Claude: I've personally tested every setting in the menu and have played a full playthrough of the game.
> The projects it is built on are their authors' own work and were vital to the existence of this project (see [Thanks and credits](#thanks-and-credits)).

## What you need

The port is built from **your own PSN copy** of the game, so disc images (`.iso`) are not used. You need:

- **The game, PSN version 01.00**, USA (NPUA80657) or Europe (NPEA00322; tested far less than the USA version), as either:
  - its **package** (`.pkg`), or
  - its **game folder**, `NPUA80657` or `NPEA00322` (the folder that holds `PARAM.SFO` and `USRDIR`; for example the one
    in RPCS3's `dev_hdd0\game\`).
- **Your license for it**, the file **`UP9000-NPUA80657_00-BLOODSHP10041043.rap`** (USA) or
  **`EP9000-NPEA00322_00-BLOODSHP10121433.rap`** (Europe). Put it next to the game or the
  `.pkg` and it is found by itself; it is also found in RPCS3 (`dev_hdd0\home\00000001\exdata`). Otherwise the
  installer asks for it. No license is shipped with the port.
- **A PC with:** Windows 10 or 11 (64-bit), a 64-bit CPU (AVX2 recommended), a graphics card with Vulkan, 16 GB RAM,
  and about 10 GB free on a local drive (the installed port takes about 5 GB).
- **Internet during the install:** about 200 MB from Sony's own servers (the PS3 system software; three of its modules
  are used) and about 175 MB of the port's tools from this repository's releases.

Other regions and versions of the game are not supported yet. RPCS3 is **not** needed.

## Install with RecompLauncher (recommended)

1. Get [RecompLauncher](https://recomplauncher.com) and open it.
2. Find **inFAMOUS: Festival of Blood** in its catalog and choose **Install**.
3. When it asks for your game, pick the **`.pkg`** or the **game folder**. If it asks for your license,
   pick the **`.rap`** file.
4. Wait while it builds the game from your copy. Nothing is installed into Windows.
5. Press **Play**.

RecompLauncher also keeps the port up to date. To start the game from Steam or Playnite, add
`Play Festival of Blood.cmd` from its folder.

## Install without RecompLauncher

1. Download **`FestivalOfBlood-Installer.exe`** from the [latest release](../../releases/latest) and put it in a new,
   empty folder of its own, for example `C:\Games\FestivalOfBlood`. Don't use Program Files or a network drive. It is
   the only file you need: the release's `.zip` files are for RecompLauncher and for the installer itself.
2. Run it. Windows may say it doesn't know this program: it is new and not code-signed. If you got it from this page,
   click *More info*, then *Run anyway*.
3. Pick **your game** (the `.pkg` or the `NPUA80657` / `NPEA00322` folder) and, if Setup asks, your **`.rap`**. Press **Install**.
4. Setup downloads the port and its tools, gets the PS3 system software from Sony, copies your game into the port's
   folder and builds it once. The window shows about how long is left.
5. Press **Play**.

The installer is the only program you download. When it is done, the port's folder also has:

- **Festival of Blood**, which starts the game.
- **Festival of Blood Launcher**, which opens the settings first, with a Play button and **Repair / update**.

For a shortcut to the launcher on your desktop, tick **Put a shortcut on the desktop** in Setup. If you move the
folder, start the game once from there and that shortcut works again.

Your game is only read, never changed, and the port's folder holds everything afterwards: your copy of the game,
the build, your saves and settings. You can move the folder to another drive or PC.

## Linux and the Steam Deck

The same port, built natively on Linux: no Wine or Proton. It needs a 64-bit Linux with glibc 2.35 or newer (SteamOS,
Bazzite, Ubuntu 22.04, Fedora 36 and later), a Vulkan driver, a CPU with SSE4.2 (AVX2 recommended) and about 20 GB free
while it builds. Your game and your license are the same as on Windows.

1. Download **`FestivalOfBlood-port-v<version>-Linux-x64.zip`** from the newest release that has it on the
   [releases page](../../releases) (the Linux version has a release of its own, not the one marked Latest) and unpack it
   into a folder of your own (on the Steam Deck, in Desktop Mode).
2. Double-click **Install Festival of Blood** and pick **your game** (the `.pkg` or the `NPUA80657` / `NPEA00322` folder)
   and, if it asks, your **`.rap`**. It finds a copy installed in RPCS3 by itself.
3. It sets up its build tools in the folder (they come with the download; nothing is installed, no password), compiles
   the port and your game once (15 to 60 minutes) and starts it. After that, **Play Festival of Blood** plays, and
   **Festival of Blood Launcher** (also in the application menu) changes the settings and the language first.

In a terminal, `./setup.sh` does the same (`./setup.sh --disc <your game> --rap <your .rap>`).
The installer can also add the game to Steam, for Game Mode.
Settings, saves (`game/gamedata`), backups (`saves-backup`) and each session's logs (`play`) are in the port's folder.

The installer and the launcher look and work as on Windows, in the same languages. Not on Linux: DLSS, FSR 3.1 and XeSS (FSR 1 works).

## What you get

- **Higher Resolutions:** 720p up to 4K, with SMAA, FXAA or MSAA anti-aliasing and sharpening.
- **A quality preset picked for your PC:** measured when you first play; F2 → Quality → *Match this PC* does it again.
- **Upscaling:** DLSS (NVIDIA RTX), FSR or XeSS, also at full resolution as anti-aliasing.
- **Widescreen Support:** 21:9, 32:9 and 16:10 without stretching, and a field of view slider.
- **Any controller, with proper button glyphs:** Xbox, DualShock 4, Switch Pro and more (every pad in the community
  [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB)). Every button and key can be remapped in
  F2 → Controls.
- **Mouse Aiming:** the mouse turns the camera directly.
- **A frame rate cap and an fps counter (F1 Menu).**
- **The game in the languages of your copy**, for both voices and text. USA: English, French, Spanish (Latin America) and
  Portuguese (Brazil). Europe: English, French, German, Italian, Spanish, Dutch, Polish, Portuguese and Russian. The port
  doesn't add any to the game itself.
- **The port's own menus in 14 languages:** Setup, the launcher and the F2 menu come in all of the languages above, and in
  Korean, Japanese and Simplified Chinese. Choosing one translates **only these menus**: the game's voices, subtitles and
  menus stay in the languages of your copy. The menu translations are made by a machine, and corrections are welcome
  ([how](assets/lang/README.md)).

## Playing

| Key | Action |
|---|---|
| **F1** | fps counter |
| **F2** (or hold L3+R3 on a controller; changeable under Controls) | the port's settings menu |
| **Esc** | pause: the game's own menu (START) |
| **F9** | mark a moment in the session's log (a stutter, a glitch) |
| **Alt+Enter** | fullscreen |

Keyboard and mouse: WASD to move, mouse for the camera, right button to aim, left button to shoot, Space = ✕,
Shift = ○, F = □, Q = △, Esc = pause. A click in the game holds the mouse; F2 or Alt+Tab frees it. Remap anything in
F2 → Controls → *Buttons and keys*.

For Steam, Playnite and other launchers, add `Festival of Blood.exe` from the port's folder (installed by RecompLauncher:
`Play Festival of Blood.cmd`).

**Rewards from user-made missions:** on the PS3, Sticky Rockets, Cluster Grenades, and the Full Vampire
costume were rewards for playing user-generated (UGC) missions. Those servers are gone, so the port lets you unlock
them as cheats instead: **F2 → Cheats → Unlock UGC Powers** and **Unlock the Full Vampire skin**. Both are saved with
your game. The trophy for playing 20 of those missions can't be earned any more, so the port doesn't list it.

## Updates

A copy installed by RecompLauncher is updated by RecompLauncher. For a copy made with the installer:

1. Download the newest `FestivalOfBlood-Installer.exe` and put it in the port's folder.
2. Open it and press **Update**. It keeps your saves, settings and controls, and backs them up first
   (`saves-backup` in the port's folder). You don't need your game's files again.

From version 1.2 on, **Repair / update** in the launcher does the same without a download first.

## Video Showcase
A video showcasing the port and its features is viewable here: https://www.youtube.com/watch?v=xNOyvFWLTtU

## FAQ

**Do I need RPCS3?**
No. Setup gets the PS3 system software from Sony's servers itself. If RPCS3 is on your PC, Setup can find your game
and your `.rap` there, and that is all it is used for.

**Where do I get the `.rap` file?**
It is your license for the game, from the PS3 or the PSN account that bought it. If your copy plays in RPCS3, it is
in RPCS3's `dev_hdd0\home\00000001\exdata` folder. The port can't play without it, and none is included.

**Windows or my antivirus warns about the installer.**
The installer is not code-signed, and it downloads tools and starts scripts, which looks suspicious to an antivirus.
Its source is in this repository (`tools/setup_exe/`, and the scripts it runs in `tools/`). If Windows, your browser
or your antivirus stops it and you are not sure, don't go on, and [tell us](../../issues) the name it shows.

**Setup said it was ready, but Play does nothing / the game is missing.**
Your antivirus most likely removed the game right after Setup built it (`work\port\build\FestivalOfBlood.exe` or
`FestivalOfBloodGame.dll`): a program built on your own PC is new to it. Add the port's folder as an exclusion
(Windows Security → Virus & threat protection → Manage settings → Exclusions → Add an exclusion → Folder), restore
the file from Protection history if it is there, then run Setup again.

**The game runs but there is no sound.**
Some antivirus programs block the game's sound output until they trust it. Add `FestivalOfBlood.exe` (in the port's
`work\port\build` folder) to your antivirus' exclusions, then start the game again. Also check F2 → Audio and
language: the master volume and the output device.

**Where are my saves and settings?**
All in the port's folder (RecompLauncher opens them for you from the game's page). Saves:
`game\gamedata\dev_hdd0\home\00000001\savedata`. Settings: `settings.ini`, and your controls in `input.toml`. Saves of
the USA and the European version are separate: neither game shows the other's.

**How do I uninstall?**
With RecompLauncher, uninstall it there. Otherwise delete the port's folder, and the desktop shortcut if you made one.
Copy your saves out first. Nothing was installed
into Windows, and your original game is never touched.

## Bug Reports

Found a bug, a freeze, a visual glitch or a stutter? Please [open an issue](../../issues) and include:

- **The session's log folder:** the newest folder in the port's `work\boot\` folder. It holds the frame times and every
  long frame with what the game was doing. Press **F9** in the game the moment something goes wrong: the mark shows
  up in that log.
- **What happened and where:** the mission or the place in the city, and what you were doing.
- **Your version of the game:** USA or Europe.
- **Your PC:** Windows version, CPU and graphics card.
- **If the install failed:** Setup's log (in Setup: *Details* → *Copy log*; in RecompLauncher: *Logs*, the file `setup.log`).

## Thanks and credits

**inFAMOUS: Festival of Blood PC port** by RedKenny.

**[Sami Enazi](https://github.com/SamiEnazi)** and **[the inFAMOUS 2 PC port](https://github.com/SamiEnazi/infamous2-port)**
(MIT License): this port is built from his work: its engine, Setup, F2 menu and tools all come from that project. If
you'd like to support him: [paypal.me/samiEnazi](https://paypal.me/samiEnazi).

> **About this section:** because this port is based on Sami Enazi's inFAMOUS 2 port and the work that went into it,
> the thanks and credits below are inherited from his project's own and are kept here as a result. They credit the
> people and projects his port was built on, which this port is built on in turn.

This port stands on other people's work:

- **The inFAMOUS 2 PC port's contributors:** [ANewJanuary](https://github.com/ANewJanuary),
  [legentus](https://github.com/legentus), [karellopez](https://github.com/karellopez),
  [gwennocas](https://github.com/gwennocas), [Xarishark](https://github.com/Xarishark),
  [3941701](https://github.com/3941701) and [LxLiner](https://github.com/LxLiner).
- **[ps3recomp](https://github.com/sp00nznet/ps3recomp)** by Ned Heller / sp00nznet and its contributors, and
  **[Noah Peterson's fork](https://github.com/NoahBPeterson/ps3recomp)**: the recompiler and runtime this port is built
  on (MIT, Copyright (c) 2026 Ned Heller / sp00nznet). Its full license is in [`engine/LICENSE`](engine/LICENSE) and
  its contributors in `engine/CONTRIBUTORS.md`.
- **[erikomis/infamous2-recomp](https://github.com/erikomis/infamous2-recomp)** by Erik Martins: the inFAMOUS 2 port
  the inFAMOUS 2 PC port started from (MIT, Copyright (c) 2026 Erik Martins). It is the `base/` folder of this
  repository, with its license in [`base/LICENSE`](base/LICENSE) and its credits in [`base/CREDITS.md`](base/CREDITS.md).
- **[ThiagoFraga761/infamous2-pc](https://github.com/ThiagoFraga761/infamous2-pc)**: the Vulkan SSAO and lighting
  passes and Windows groundwork, and the native versions of the heaviest SPU jobs in [`natives/spu/`](natives/) (the
  Edge geometry kernels, the BSP polygon clipper and the render-list builder; MIT, Copyright (c) 2026 the
  infamous2-recomp contributors; his notice is kept in each file).
- **[SIMDe](https://github.com/simd-everywhere/simde)** (MIT): the headers the Edge kernels need, in
  `natives/spu/simde-0.8.2/`, with its license.
- **Yahfz**: the RPCS3 community patch "Disable Mesh Trimming" for inFAMOUS 2, which this port's *Mesh trimming*
  setting carries over to Festival of Blood.
- **OutlawsProductions** ([EddyGameDev](https://github.com/EddyGameDev)): the idea of making Detail distance a slider.
- **[RPCS3](https://github.com/RPCS3/rpcs3)** and its team: its research and wiki taught much of what is known about
  the PS3. **No RPCS3 code is included** here (RPCS3 is GPL).
- Third-party libraries used by the build, each under its own license (their license files are in
  `engine/third_party/`):
  - [SDL3](https://libsdl.org) (zlib)
  - [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers) (Apache-2.0)
  - [glslang](https://github.com/KhronosGroup/glslang) (BSD-3 and others)
  - [Dear ImGui](https://github.com/ocornut/imgui) (MIT)
  - [SMAA](https://github.com/iryoku/smaa) (MIT)
  - AMD FidelityFX FSR 1 / CAS and FSR 2 (MIT)
  - NVIDIA FXAA 3.11
  - NVIDIA DLSS SDK: when a release ships NVIDIA's `nvngx_dlss.dll` beside the engine, it is NVIDIA's, under the
    NVIDIA DLSS SDK license (`nvngx_dlss_LICENSE.txt` next to it), not this project's license.
  - AMD FidelityFX FSR 3.1: when a release ships AMD's `amd_fidelityfx_*_vk.dll` beside the engine, they are AMD's,
    under AMD's FidelityFX SDK license (`amd_fidelityfx_LICENSE.md` next to them), not this project's license.
  - Intel XeSS SDK: when a release ships Intel's `libxess.dll` beside the engine, it is Intel's, under the Intel
    Simplified Software License (`libxess_LICENSE.txt` and `libxess_third-party-programs.txt` next to it), not this
    project's license.
  - [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (zlib)
  - at3_standalone (LGPL-2.1)
  - [Recomp Achievements](https://github.com/elripalda/RecompAchievements) (its own license: free for games, not
    MIT; it bundles rcheevos and cJSON, both MIT)
  - [LLVM](https://llvm.org) (clang and lld, the compiler Setup brings; Apache-2.0 with LLVM Exceptions) and the
    [Python](https://www.python.org) embeddable package (PSF License), downloaded by Setup.
- Fonts: [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) in Setup, the launcher and the F2 menu, and
  [Noto Sans KR, JP and SC](https://github.com/google/fonts/tree/main/ofl) for its Korean, Japanese and Chinese, under
  the [SIL Open Font License 1.1](https://openfontlicense.org) (`assets/fonts/`, with its license file and source in
  `assets/fonts/README.md`).

## Legal

This is a fan project for people who own the game. It is not affiliated with or endorsed by Sony Interactive
Entertainment or Sucker Punch Productions. *inFAMOUS* is a trademark of Sony Interactive Entertainment LLC.

This repository contains no game assets, firmware or keys, and no game code beyond the addresses and the few
instruction words the port's hooks and cheats use. Everything else game-specific is read from your own copy on your
own PC. Do not share builds of the game, or files taken from it.

The code in this repository is MIT-licensed (see [`LICENSE`](LICENSE)). The engine (`engine/`, from sp00nznet's
ps3recomp) and the port base (`base/`, Erik Martins' infamous2-recomp) keep their own MIT licenses and copyright
notices (`engine/LICENSE`, `base/LICENSE`). The libraries in `engine/third_party/` keep theirs;
`engine/third_party/rl_achievements` is under the Recomp Achievements License 1.0, not MIT. The fonts in
`assets/fonts/` are under the SIL Open Font License 1.1. The third-party tools Setup downloads keep their own
licenses.
