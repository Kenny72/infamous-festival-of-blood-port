<div align="center">

# inFAMOUS: Festival of Blood: native PC port

**Your own PS3 copy of inFAMOUS: Festival of Blood, rebuilt as a real Windows PC game.**<br>
No emulator. Native resolution up to 4K, any controller, mouse aiming and cheats.

[![Windows 10/11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D6?logo=windows&logoColor=white)](#what-you-need)
[![Version 1.0](https://img.shields.io/badge/version-1.0-8b0000)](../../releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-1baf7a)](LICENSE)

</div>

Version 1.0. Based on the [inFAMOUS 2 PC port](https://github.com/SamiEnazi/infamous2-port) by Sami Enazi (MIT
License).

## What you need

The port is built from **your own PSN copy** of the game, so disc images (`.iso`) are not used. You need:

- **The game, USA PSN version** (NPUA80657, version 01.00), as either:
  - its **package** (`.pkg`), or
  - its **game folder**, `NPUA80657` (the folder that holds `PARAM.SFO` and `USRDIR`; for example the one in RPCS3's
    `dev_hdd0\game\`).
- **Your license for it**, the file **`UP9000-NPUA80657_00-BLOODSHP10041043.rap`**. Put it next to the game or the
  `.pkg` and it is found by itself; it is also found in RPCS3 (`dev_hdd0\home\00000001\exdata`). Otherwise the
  installer asks for it. No license is shipped with the port.
- **A PC with:** Windows 10 or 11 (64-bit), a 64-bit CPU (AVX2 recommended), a graphics card with Vulkan, 16 GB RAM,
  and about 10 GB free on a local drive (the installed port takes about 4.5 GB).
- **Internet during the install:** about 200 MB from Sony's own servers (the PS3 system software; three of its modules
  are used) and about 50 MB of the port's tools from this repository's releases.

Other regions and versions of the game are not supported yet. RPCS3 is **not** needed.

## Install with RecompLauncher (recommended)

1. Get [RecompLauncher](https://recomplauncher.com) and open it.
2. Find **inFAMOUS: Festival of Blood** in its catalog and choose **Install**.
3. When it asks for your game, pick the **`.pkg`** or the **`NPUA80657` folder**. If it asks for your license,
   pick the **`.rap`** file.
4. Wait while it builds the game from your copy: about 15 minutes. Nothing is installed into Windows.
5. Press **Play**.

RecompLauncher also keeps the port up to date.

## Install from the release downloads

1. Download **`Setup.exe`** from the [latest release](../../releases/latest) and put it in a new, empty folder of its
   own, for example `C:\Games\FestivalOfBlood`. Don't use Program Files or a network drive.
2. Run **Setup.exe**. Windows may say it doesn't know this program: it is new and not code-signed. If you got it from
   this page, click *More info*, then *Run anyway*.
3. Pick **your game** (the `.pkg` or the `NPUA80657` folder) and, if Setup asks, your **`.rap`**. Press **Install**.
4. Setup downloads the port and its tools, gets the PS3 system software from Sony, copies your game into the port's
   folder and builds it once. That takes about 15 minutes.
5. Press **Play**. Later, start the desktop shortcut or **Play Festival of Blood.cmd** in the port's folder.

Your game is only read, never changed, and the port's folder holds everything afterwards: your copy of the game,
the build, your saves and settings. You can move the folder to another drive or PC.

## What you get

- **Native resolution:** 720p up to 4K, with SMAA, temporal SMAA, FXAA or MSAA anti-aliasing and sharpening.
- **Widescreen:** 21:9, 32:9 and 16:10 without stretching, and a field of view slider.
- **Any controller, plug and play:** Xbox, DualShock 4, DualSense, Switch Pro, 8BitDo and every pad in the community
  [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB). Every button and key can be remapped in
  F2 → Controls.
- **Mouse aiming:** the mouse turns the camera directly, as in a PC game, with its own sensitivity for aiming.
- **World detail:** a Detail distance slider (25% to 250% of the game's), Crowd density, Mesh trimming, and Depth of
  field (on, in cutscenes only, or off).
- **A frame rate cap and an fps counter (F1).**
- **Cheats (F2 → Cheats):**
  - Invincibility and Infinite blood.
  - Unlock UGC Powers: the Sticky Rocket and Cluster Grenade, which the game gave for playing user-made missions
    (those servers are gone).
  - Unlock the Full Vampire skin, also once a reward for user-made missions.
  - Power swaps: Festival of Blood has no powers menu, and an upgrade replaces the power for good once you earn it.
    The Bolt, Blast, Grenade and Rocket rows let you pick any version of each power your save has earned.
  - Super jump.

## The F2 menu

Press **F2** (or hold L3+R3) while you play. The game stays visible behind the menu.

- **Pages:** Display, Quality, World, Lighting and effects, Controls, Audio and language, Interface, Cheats, Trophies,
  Updates and About. Change page with L1 / R1, Q / E, or a click.
- **One line of help per setting:** what it does, what it costs, and whether it applies at once or after a restart.
- **Updates and About:** the version, this repository's page, and the original inFAMOUS 2 port's page.

## Playing

| Key | Action |
|---|---|
| **F1** | fps counter |
| **F2** (or hold L3+R3) | the port's settings menu |
| **Esc** | pause: the game's own menu (START) |
| **F9** | mark a moment in the session log (a stutter, a glitch) |
| **Alt+Enter** | fullscreen |

Keyboard and mouse: WASD to move, mouse for the camera, right button to aim, left button to shoot, Space = ✕,
Shift = ○, F = □, Q = △, Esc = pause. A click in the game holds the mouse; F2 or Alt+Tab frees it. Remap anything in
F2 → Controls → *Buttons and keys*.

For Steam, Playnite and other launchers, add `work\port\build\FestivalOfBlood.exe` from the port's folder.

## Updates

- A copy installed by RecompLauncher is updated by RecompLauncher.
- Otherwise, install the newer release into a new folder the same way, then copy the `game\gamedata` folder (your
  saves) and `settings.ini` from the old port folder into the new one.

## FAQ

**Do I need RPCS3?**
No. Setup gets the PS3 system software from Sony's servers itself. If RPCS3 is on your PC, Setup can find your game
and your `.rap` there, and that is all it is used for.

**Where do I get the `.rap` file?**
It is your license for the game, from the PS3 or the PSN account that bought it. If your copy plays in RPCS3, it is
in RPCS3's `dev_hdd0\home\00000001\exdata` folder. The port can't play without it, and none is included.

**Windows or my antivirus warns about Setup.exe.**
`Setup.exe` is not code-signed, and it downloads tools and starts scripts, which looks suspicious to an antivirus.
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
All in the port's folder. Saves: `game\gamedata\dev_hdd0\home\00000001\savedata`. Settings: `settings.ini`, and your
controls in `input.toml`.

**How do I uninstall?**
Delete the port's folder and the desktop shortcut (copy your saves out first). Nothing was installed into Windows,
and your original game is never touched.

**The game looks or runs wrong.**
Please [open an issue](../../issues) and attach the newest folder in the port's `play\` folder: it holds the frame
times, your F9 marks and every long frame with what the game was doing.

## Contributing

- **Bug reports** with the session's `play\<date-time>` folder are the most useful thing.
- **Pull requests** are welcome and are reviewed before they are merged.
- Never post game files, keys, licenses or builds of the game.

## How it works

- [ps3recomp](https://github.com/sp00nznet/ps3recomp) translates the game's PowerPC (PPU) and SPU code, and three
  PS3 firmware modules from **your** download of the PS3 system software, into C/C++. The small clang + lld compiler
  Setup brings then compiles it on your PC.
- The engine is prebuilt: it is a release asset with no game code in it.
- The engine's runtime stands in for the PS3 system (files, threads, audio, input, saves, system dialogs), draws the
  PS3 graphics chip's commands with Vulkan at any internal resolution, and runs the game's heaviest PS3 helper jobs
  as plain PC code on all cores.

| Folder | What it is |
|---|---|
| [`engine/`](engine/) | The engine: the recompiler (`engine/tools/`) and the runtime (`engine/runtime/`, `engine/libs/`). It started as [sp00nznet's ps3recomp](https://github.com/sp00nznet/ps3recomp). MIT, [`engine/LICENSE`](engine/LICENSE). |
| [`base/`](base/) | The port base: [Erik Martins' infamous2-recomp](https://github.com/erikomis/infamous2-recomp) as he published it (commit 8077cda). MIT, [`base/LICENSE`](base/LICENSE). |
| `patches/port/` | Changes to the port base's files, applied to its copy at build time. |
| `port_src/` | Files added to the port. |
| `fob/` | Festival of Blood's side: the cheats, and the game functions the port hooks. |
| [`natives/`](natives/) | Native versions of the game's heaviest SPU jobs. |
| `tools/` | The build, Setup, and the tools used to test it. |

## Thanks and credits

**inFAMOUS: Festival of Blood PC port** by RedKenny.

**[Sami Enazi](https://github.com/SamiEnazi)** and **[the inFAMOUS 2 PC port](https://github.com/SamiEnazi/infamous2-port)**
(MIT License): this port is built from his work: its engine, Setup, F2 menu and tools all come from his project. If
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
  - [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (zlib)
  - at3_standalone (LGPL-2.1)
  - [Recomp Achievements](https://github.com/elripalda/RecompAchievements) (its own license: free for games, not
    MIT; it bundles rcheevos and cJSON, both MIT)
  - [LLVM](https://llvm.org) (clang and lld, the compiler Setup brings; Apache-2.0 with LLVM Exceptions) and the
    [Python](https://www.python.org) embeddable package (PSF License), downloaded by Setup.
- Fonts, each under the [SIL Open Font License 1.1](https://openfontlicense.org) (`assets/fonts/`, with their license
  files and sources in `assets/fonts/README.md`): [Comic Neue](https://github.com/crozynski/comicneue),
  [Anton](https://github.com/googlefonts/AntonFont) and [Barlow Condensed](https://github.com/jpt/barlow) in Setup, and
  [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) in the F2 menu.

## Privacy

The port sends nothing about you or your PC anywhere. Setup downloads the port's tools from this repository's GitHub
releases and the PS3 system software from Sony's own servers. Setup's launcher can also ask GitHub whether a newer
release is out: that check is off unless you tick *Check GitHub for updates*.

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
