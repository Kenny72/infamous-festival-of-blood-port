# inFAMOUS: Festival of Blood — native PC port (bring-up)

This branch retargets the inFAMOUS 2 port (MIT, github.com/SamiEnazi/infamous2-port, v0.6.4 refresh 22) at
Festival of Blood: the USA PSN copy **NPUA80657, APP_VER 01.00** (the final version), unlocked with the
player's own `.rap`. Phase 1 analysis: `../PHASE1_FINDINGS.md`.

## Status (2026-12-19)

- Builds on Windows: the engine `work\port\build\FestivalOfBlood.exe` and the game module
  `FestivalOfBloodGame.dll` (102.8 MB), with the exe icon made from your copy's `ICON0.PNG`
  (`tools\make_icon.ps1`, git-ignored). Branded as inFAMOUS: Festival of Blood ("Branding" below).
- **Boots to the opening cutscene:** legal screen, then the bar scene with Zeke, rendered correctly at 720p,
  with its own trophies (NPWR02654, 14) and saves (`NPUA80657_INFAMOUS2_0`).
- **About 33 fps in the opening (the game's own 30 fps pace)**, up from 13: the SPU light pass and SSAO run on
  the GPU, as in inFAMOUS 2 ("Performance" below). The frames match the SPU-rendered ones. With the GDI
  present (below) the cap is the display's refresh: 60 fps in the opening and in the first gameplay area.
- **The window shows the game** (it was black): "Black window" below.
- **Input and gameplay work:** the pause menu and Options open and navigate; the opening plays through (bar
  scene, the vampire flashback) into gameplay at ~200 s, where the camera tutorial advances on the right stick
  and Cole then walks, jumps, climbs and turns. Keyboard and mouse use inFAMOUS 2's built-in layout
  (`docs/INPUT.md`: WASD, mouse camera, Space jump, Shift roll, E/left mouse R1, right mouse aim...).
- Not tried yet: gameplay past the first area, audio quality, long runs, saves.

## What changed from inFAMOUS 2

| Where | Change |
|---|---|
| `tools/rebuild_win.py` | FoB's EBOOT (`eboot/EBOOT_fob100.elf`, hash `PPU-4f5ef92b…`), code end `0x77F4BC`, Wws_Job policy module at guest `0x92D900`. inFAMOUS 2's extra SPU entry points removed. Cheats (`PORT_CHEATS`) and native SPU rewrites (`PORT_SPU_NATIVES`) off by default: both name inFAMOUS 2 addresses or modules. |
| `base/infamous2-lle/stubs.cpp` | The policy module's code region at `0x92D900`. |
| `engine/libs/spurs/wws_native.h` | `WWS_PM_EA` = `0x92D900`. Same module as inFAMOUS 2's (the `bisl` at LS 0x3214 and the API table at LS 0x1360 match). |
| `engine/runtime/game_module/ps3_module_data.c` | Defines `g_spu_get_wide` (inFAMOUS 2's module got it from a native rewrite). |
| `tools/play_fob.ps1` | A minimal launcher, with test runs and screenshots. GPU light + SSAO on by default (`-SpuLighting` = off). |
| `base/infamous2-lle/gpu_light.c`, `patches/port/0013-…`, `patches/port/0019-fob-light-job-addresses.patch` | The light job is lifted image 226 (`jobmod_faff3c1dc9a7_e5400`); its code at LS 0x5600–0x68FF sits 8 bytes lower than inFAMOUS 2's (routines 0x5608 / 0x5638 / 0x5AC0 / 0x5740, tile loop 0x62C8, call links −8). |
| `base/infamous2-lle/gpu_ssao.c`, `ssao_gpu.h`, `patches/port/0020-fob-ssao-pass-table-log.patch` | The SSAO job is the same module, lifted image 225; its five data modules (the pass ids) sit 0x48000 higher (`0x8C5500` …). The pass table's buffers are logged once. |
| `tools/fob_bench.ps1` | One timed run: fps per 10 s from the engine's counter, and the bar-scene mean. |
| `engine/libs/video/vk_gdi_present.inc` (+3 lines in `rsx_vulkan_backend.c`) | `PS3RECOMP_VK_PRESENT_GDI=1`: the window's frames through GDI instead of a Vulkan swapchain, capped at the display's refresh. On by default in `play_fob.ps1` (`-VulkanPresent` = off). |
| `fob/hooks.txt`, `engine/libs/game/inf2_music.c` | The Music volume row: FoB's Wwise addresses and hook slots ("Music volume" below). |
| `tools/fob_drive.ps1`, `tools/contact_sheet.ps1` | A test run that presses buttons at set times (the engine's `PS3_PAD_FILE` scripted pad) and takes shots; the shots in one labelled image. |
| `tools/fob_wincheck.ps1`, `tools/vk_window_test.c`, `tools/vk_window_check.ps1` | What the window really shows (a capture of the screen, not the game's own image); a bare SDL3 + Vulkan window cleared to magenta. |

Inert for FoB, left in place: `engine/libs/game/inf2_*` and `wws_runner.c`'s PPU hooks (kick-wake, job waits, WAITSTAT). They attach only to the
lift's hook slots, and this lift has none (cheats off). `play.ps1` (inFAMOUS 2's launcher) is not used.

## Build

Needs, all inside this folder and all git-ignored: `tools-cache\` (`tools\fetch_tools.py
--accept-msvc-license`), `deps\` (`tools\fetch_deps.ps1`, then `tools\build_deps.py`), `game\dev_flash`
(`tools\sony_files.py firmware`), `work\venv` (Python 3.12 + pycryptodome) and `eboot\EBOOT_fob100.elf`
(`tools\ps3tool.py decrypt <USRDIR\EBOOT.BIN> <out> --rap <your .rap>`).

```
work\venv\Scripts\python.exe -I tools\rebuild_win.py
```

The game files: `game\dev_hdd0\game\NPUA80657` and `game\disc\PS3_GAME` are junctions to the unpacked package
(`tools\ps3tool.py pkg`), and the `.rap` is in `game\dev_hdd0\home\00000001\exdata`.

## Play / test

```
powershell -File tools\play_fob.ps1
powershell -File tools\play_fob.ps1 -Seconds 75 -ShotAt "8,20,35,50,70"
powershell -File tools\fob_drive.ps1 -Seconds 275 -Steps "203:RY=0@1500;210:RX=0@1500;222:LY=0@3500" -ShotAt "220,230"
```

`fob_drive.ps1` reaches gameplay with no input (~200 s); those steps finish the camera tutorial and walk.

Logs and screenshots: `work\boot\<time>\`.

## Branding (2026-12-19)

Everything the player sees says inFAMOUS: Festival of Blood: the window title (`PS3_TITLE`), the files
(`FestivalOfBlood.exe`: CMake `OUTPUT_NAME`, the target keeps its name; `FestivalOfBloodGame.dll`: `ps3_module.h`,
`tools/build_module.py`), the menu's About page (with "based on the inFAMOUS 2 PC port by Sami Enazi (MIT)" and the
original project's link), the error dialogs, the settings and mods files' headers, the folders under `%APPDATA%`
(`FestivalOfBlood-port`, `FestivalOfBlood-port-HD-textures`), and the mods: a mod's `mod.json` must say
`"game": "fob"` (an inFAMOUS 2 mod is listed as made for another game). Left: upstream's inFAMOUS 2 tools
(`play.ps1`, the installer, the launcher), which FoB does not use, the `inf2_*` source names, and the engine's
unit tests for mods (not built), which still expect inFAMOUS 2.

## Music volume (2026-12-19)

The menu's Music volume row (`engine/libs/game/inf2_music.c`) sets the Wwise "Music" bus's level through three
hooks. FoB's addresses replace inFAMOUS 2's in that file, and `fob/hooks.txt` gives the lift their hook slots
(`tools/rebuild_win.py` passes it while `PORT_CHEATS` is off). Found from the `AK::EventManager` thread name
(its creation at `0x5AEE68`, entry `0x5AEC34`): FoB's Wwise is the same library 0x34310 higher in code and
0x4F300 higher in its globals; the lwmutex calls are the `sys_lwmutex_lock` / `_unlock` stubs (`0x781580` /
`0x7815A0`), and the bus vtable is `0x9E5718` (slot 0 = the destroy hook). The music bus has inFAMOUS 2's id
(`0x11BB02C3`). Checked: the bus is found when `music.psarc` loads, and 0% / 50% reach Wwise (-96.3 dB / -8.0 dB
against the authored -2.0 dB). Not checked by ear.

## Black window (2026-12-19)

On this PC (RX 580, Adrenalin 26.11.2, Windows 11) **no windowed Vulkan swapchain is ever shown**: the game's
window stayed black while its own frames (the `-ShotAt` shots, read from the swapchain image) were fine, and a
bare SDL3 + Vulkan window cleared to magenta (`tools\vk_window_test.c`) is black too, on screen and in a screen
capture, in FIFO / immediate / mailbox, 1–5 images, from the main or a second thread, with the implicit layers
(OBS, Steam overlay, Fossilize) disabled, and fullscreen. `vkQueuePresentKHR` reports success. D3D and GDI
windows show normally, so it is the driver's Vulkan presentation, not the port (a driver update or clean
reinstall may fix it: `tools\vk_window_check.ps1` tells; magenta = fixed).

The way around it, `PS3RECOMP_VK_PRESENT_GDI=1` (`engine/libs/video/vk_gdi_present.inc`), replaces only the five
swapchain entry points: the "swapchain images" are plain device-local images (the blit, the overlay and the
screenshots are unchanged), and the present copies the frame to a host buffer and draws the previous frame
into the window with `SetDIBitsToDevice` (`StretchDIBits` when the window is another size): 0.35 ms a frame at
720p, one frame of latency. FIFO held the game to the refresh, and uncapped the opening ran at 110+ fps (the
logos at 550), so the engine's frame cap (`PS3RECOMP_FPS_CAP`) is set to the display's refresh unless the
player set one (`PS3RECOMP_VK_PRESENT_GDI_VSYNC=0`: no cap). Checked: the window shows the game in a window and
fullscreen (`fob_wincheck.ps1`: brightness 40–44, was 0).

## Performance (2026-12-19)

Bar cutscene, 720p, Ryzen 9 5900X + RX 580, `tools\fob_bench.ps1` (mean of 40–120 s):

| Run | fps |
|---|---|
| Baseline (everything on the SPUs) | 13.2 |
| `PS3_LABEL_WAKE_LR=36B518,36B54C` (the light kicker's polls, FoB addresses) | 13.3 (no gain) |
| GPU SSAO only (it needs the light pass: the SPU SSAO stays) | 13.3 |
| GPU light pass only | 18.9 |
| **GPU light pass + GPU SSAO (the new default)** | **33.0** (1% low 32; the title scene too) |

Before: the main thread slept ~80% of the time waiting for the SPU Light Task Kicker (FoB `0x36B4F0`, state
machine `0x36B128`, main-thread wait `0x36B5A4`: inFAMOUS 2's `0x350C2C` / `0x350864` / `0x350CE0` + 0x1A8C4),
and the five SPU workers spent their busy time in the light job and the SSAO datamods. The Edge Geom Task Kicker
is FoB `0x36CD7C`. Those are the addresses a FoB hook file needs for the PPU-side speed-ups (kick-wake, native job
waits) once gameplay can be measured; the opening is already at the game's pace.

## Next

1. Speed in gameplay (not reachable yet): a FoB `hooks.txt` with the kicker / job-manager addresses above, then
   kick-wake and the native job waits; the native SPU rewrites for the counterpart job modules.
2. Gameplay past the first area (a recorded route with `PS3_PAD_RECORD` / `PS3_PAD_REPLAY` for repeatable
   tests); the `imposter-*.xpps` open failures (`NPUA80657_INSTALL`).
3. A FoB `play.ps1` / Setup (installer, updates). The saves keep the game's own folder name
   (`NPUA80657_INFAMOUS2_0`, chosen by the EBOOT).
4. Cheats: re-find the addresses in `cheats/`.

Never commit game data, the EBOOT, lifted code or builds: `.gitignore` already keeps them out.

## Cutscene skip, keyboard glyphs, mouse look (2026-12-19)

- **Cutscene skip** (`engine/libs/game/inf2_movie_skip.c`): FoB's streaming manager pointer is 0x9F0060 (cancel_request
  0x1F3070 reads `[0x9F804C - 0x7FEC]`), and its request array and count are at manager +0xA0/+0xA4 (inFAMOUS 2: +64/+68).
  Verified: holding the skip button logs `[movie] skipped splash_fob_america.bik` and `fob_logo.bik`. When nothing matches,
  the log dumps the manager's first 256 bytes.
- **Keyboard/Xbox glyphs** (`engine/libs/video/rsx_button_icons.c`): FoB's prompt atlas has the same glyphs (same alpha
  hashes) in another layout. `kBoxesFob` holds the measured boxes and `is_atlas` picks the layout. Verified: the log shows
  `[button icons] prompt atlas found`, and the main menu shows keys.
- **Look tutorial with a mouse**: the mouse is the right stick (stick mode). One steady ~2 s upward sweep, or 8 short flicks,
  each passed "look up" in tests. I/J/K/L hold the camera stick like an analog stick. Direct mouse mode (no stick speed cap)
  needs FoB addresses for inFAMOUS 2's `[mouse]` camera hooks (0x7E0A4, 0x98A00, 0x8D7C8, 0x19609C) in `fob/hooks.txt` plus
  a re-lift. Not done yet.

## Glyph follow-up, closing, bar cutscene, mouse camera mapping (2026-12-19, later)

- **Auto glyphs follow the last device.** This was already in the engine. `resolve()` in `rsx_button_icons.c` picks
  keyboard, PlayStation or Xbox from cellPad's last-used source, and a change re-uploads the atlas and pictures. It
  never worked in FoB only because FoB's atlas wasn't recognised. The test menu script now switches `PS3_BUTTON_ICONS`
  live (`set=PS3_BUTTON_ICONS=xbox`). Verified: "[button icons] xbox" / "keyboard" mid-run.
- **Tutorial controller picture.** FoB's 512x512 DXT5 DualShock picture is `PS3_BTNIMG_PAD_PICTURE`, recognised by an
  FNV of 16 KB of its blocks (0xbbffa6a1; `PS3_BTNIMG_LOG=1` prints every 512 DXT5 hash). For keyboard and Xbox glyphs
  it becomes our own panel (`pad_picture()`): at each control's position on the original, the bound key, mouse or Xbox
  input. The game's yellow marker lands on the right one (verified: mouse in keyboard mode, RS in Xbox mode).
- **Closing.** A normal window close (WM_CLOSE) ends the game in about 3 s, both during the bar cutscene and in
  gameplay. Over RDP, Alt+F4 usually stays on the local PC and the game holds the cursor, so use F2 > Quit game.
- **Bar cutscene skip.** It plays in the engine (no movies/cutscene .bik opens; only movies/tv feeds do), so the movie
  skip can't apply. START during it opens the game's pause menu (Options / Controls / Saved Data) with no skip entry.
  A skip needs FoB's cinematic controller found (strings: CUgcCutsceneManager, UGC_CUTSCENE_SHOT, ugc_cutscene.cpp).
- **Mouse camera (direct mode)**: mapped and built. See the next section.

## Mouse camera, skip ring in the bar scene, logging, ultrawide (2026-12-19, latest)

- **Mouse camera, direct mode** (`engine/libs/game/fob_mouse.c`, five slots in `fob/hooks.txt`). A port of inFAMOUS 2's
  `[mouse]` hooks (`cheats/NOTES.md` "Mouse camera, direct mode"; GitHub #5, #27, #59). The mouse turns the camera by how
  far it moved instead of acting as a stick. It also stays the right stick (cellPad provider 2, "the tee"), so the
  opening's "look up / look left" prompts still pass. FoB's camera code is inFAMOUS 2's, moved:

  | What | FoB 1.00 | inFAMOUS 2 1.04 |
  |---|---|---|
  | free camera input step (same size, +0x18B0 inside) | 0x7F954 | 0x7E0A4 |
  | its right-stick read / rate call (return addresses) | 0x7FDEC / 0x7FFC8 | 0x7E53C / 0x7E718 |
  | free camera driver frame (calls the step at 0x84AC4) | 0x84214 | 0x82964 |
  | aim camera step; stick read / rate call returns | 0x9A374; 0x9A624 / 0x9AD60 | 0x98A00; 0x98CB0 / 0x993EC |
  | stick to target rates (3 callers: free, aim, move) | 0x8F2E8 | 0x8D7C8 |
  | pad camera stick (vtable +0x38; invert at G+0x640/641) | 0x1A6008, G = 0xAB3A70 | 0x19609C, G = 0xA64E20 |
  | free pitch limits / view-speed vector | 0x782F40 / 0x783040 | 0x7442B0 / 0x7443B0 |

  Field offsets match (D+0x1C0/0x1C4/0x1A8/0x180/0x184/0x270, A+0x254/0x258/0x274/0x278). Install checks the two
  tables' values and G, and if they don't match it logs that and leaves the mouse as a stick. The move camera
  (finishers and stuns, inFAMOUS 2 #98) still uses the stick path. Switches: `PS3_MOUSE_CAM_HOOK=0`,
  `PS3_MOUSE_VIEW_LIMIT=1`, `PS3_MOUSE_LOG=1` (2 also logs each stick reader). The game's invert options are read
  through its own pointer each frame and logged when they change.
  Verified in game with the scripted mouse (runs `work\boot\20261219-19*`):
  - Free camera: 0.0008 rad per count, all of it in the same frame.
  - Aiming: 0.000423 rad per count; the aim's stick read (return 0x9A624) is masked.
  - Tutorial: "look up" passes with a small drag (600 counts). "Look left" needs a real swipe: 2500 counts in 1.5 s
    passed, 700–1200 counts didn't. While "look up" is up, the game locks the x axis, so sideways motion does
    nothing then (as in inFAMOUS 2).
- **Saves and test runs.** All test runs used to share the player's saves (`game\gamedata`, slot
  NPUA80657_INFAMOUS2_0), and the test runs autosaved into it (it was at a rooftop with both invert options on).
  `fob_drive.ps1` now uses a fresh `work\test-gamedata` each run (a new game), or `-Save <name>` for a copy of
  `work\test-saves\<name>\` (`rooftop` = a copy of that slot). `play_fob.ps1` honours a preset `PS3_GAMEDATA_ROOT`.
  Loading a save doesn't skip the bar scene: it plays at every launch (about 170 s).
- **Skip ring in the bar scene, fixed.** FoB opens `movies/fob_logo.bik` at about 27 s and keeps it open, held at
  frame 1, through the whole in-engine bar scene. The port's skip ring therefore showed and filled, but skipping did
  nothing. Now the ring only appears while a movie is actually playing (`ms_playing` in `inf2_movie_skip.c`: the
  frame counter moved within the last second). Log lines: "[movie] open/close …" and "… not playing (its file is open):
  no skip ring". The original game can't skip the bar scene either: its pause menu has no skip.
- **Session report (logging for test machines).** `play_fob.ps1` writes everything to `work\boot\<time>\`:
  - `system.txt` (`tools/fob_sysinfo.ps1`): OS build, HAGS, Game Mode, power plan, CPU, RAM, GPUs with driver
    version and date, nvidia-smi, displays with mode, Hz and scaling, controllers. No user or computer names.
  - `launch.txt`: switches, build files and dates, git state, PS3*/SDL_*/GCM_*/RSX_* environment.
  - `settings.ini`: the settings used.
  - `stderr.log`: the engine log, now with `[display]` lines (window size, aspect, fullscreen, display mode @ Hz)
    at start and on every resize, fullscreen or display change.
  - `playlog.tsv` / `hitches.tsv`: per-second fps and hitches.
  - `threads.tsv`: the busiest threads, sampled every 10 s.
  - `summary.txt`: length, how it ended, crash events and the stderr tail, and the fps report.
- **Ultrawide: not yet.** `infamous2_apply_aspect` (`base/infamous2-lle/game_patches.cpp`) checks the inFAMOUS 2 EBOOT
  hash and uses its addresses, so FoB logs "not the EBOOT this was made for" and stays 16:9 (stretched on 21:9).
  It needs those addresses found in FoB.
- **High refresh on NVIDIA.** The GDI present path (the default, needed for the AMD black window) caps fps at the
  display's refresh rate. On NVIDIA try `-VulkanPresent`.
- **RPCS3 "Skip Intro" (FlexBy).** The community `patch.yml` (downloaded to `work\rpcs3\patch.yml`; RPCS3's patch
  API) has it for this EBOOT (PPU-4f5ef92b…). It zeroes the movie-name templates `splash_fob_%s` / `splash_%s` at
  0x812BA0 / 0x812BB0 (data), so `PS3_PATCHES="Skip Intro"` with `PS3_PATCH_YML=<that file>` applies it without a
  re-lift (log: `[patch] "Skip Intro" (FlexBy): 2 write(s)`). Verified: the splash movie is gone and the bar scene
  starts at ~20 s instead of ~27 s. The bar scene itself still plays in full: it's in-engine, not a movie.

## Language note, tutorial mouse, ultrawide camera, bar scene leads (2026-12-19, evening)

- **Game language note.** FoB names its language archives `english(fob)` etc. The menu now strips the suffix
  (`lang_base` / `lang_plain` in `vk_overlay.cpp`), so it no longer falls back to the first archive
  (`brazilian(fob)`). "Auto" shows English when the Windows language (here en-GB) isn't on the disc. The note
  reads "This disc has no UK English: the game runs in English (US)."
- **Camera tutorial picture.** In keyboard-and-mouse mode with the mouse camera on, the picture is just the mouse
  at the right-stick spot, where the game draws its highlight (`PS3_BTNIMG_FULL_PAD=1` = the whole layout).
  Verified in game. Not yet checked: whether later tutorial prompts reuse this picture for other controls.
- **Ultrawide, the game's half: done.** `patches/port/0021-fob-aspect-addresses.patch`: the camera constructor
  0x004AF864 reads width / height through 0x009F98BC / 0x009F98C0 (no other reader); spare word 0x0096FFF0.
  Log: "[patch] aspect 7:3: cameras at 1680:720". **The renderer's half is broken for FoB:** at 21:9 the 3D picture
  is squeezed into a strip in the middle with a ghosted second copy (same with `-SpuLighting`, so not the GPU
  light / SSAO). The composite program is the same as inFAMOUS 2's (136d0d1989147bd8). Next: find which of FoB's
  passes the wide path sizes or samples wrongly (`PS3RECOMP_WIDE_LOG=1`).
- **Bar scene bypass: leads only.** The scene is the in-engine `fob_intro` sequence (it sits with the movie names
  in the game's name table at 0x972E70; no file of that name). No skip flag or debug option in the EBOOT strings.
  RPCS3's "Skip Intro" only removes the splash movie. Next: find the script that plays it (game archives) or
  the code that starts `fob_intro`.
- `fob_drive.ps1 -PlayArgs "-SpuLighting"` passes switches to the launcher.
- **Bar scene fast-forward (tests): `PS3_INTRO_FASTFWD=<k>`** (`inf2_movie_skip.c`, `intro_ffwd`). FoB's game clock
  is at 0x00A7AF20 (tick 0x0008AEC0 = inFAMOUS 2's 0x00089610 + 0x18B0, same layout: +0x00 dt, +0x10 / +0x20 / +0x30
  the scales; the game sets them, e.g. 0 during the splash movie). FoB holds `movies/fob_logo.bik` open but not playing
  for exactly the bar scene; while it does, the two world scales read k instead of 1.0 and are put back after.
  Measured: the bar scene takes 26.9 s at x4 and at x8 (a real-time floor, likely its audio) instead of ~108 s;
  gameplay ("look up") at ~105–110 s instead of ~200 s. The logo animation, the intro montage and the catacomb
  scene play at normal speed. `fob_drive.ps1` uses x4 by default (`-Env "PS3_INTRO_FASTFWD=0"` = off). Not
  checked: how the sped-up scene sounds (dialogue).
- **Player setting:** Settings > Interface > "Opening bar scene": Normal speed / Fast-forward (x4), off by default,
  saved as `PS3_INTRO_FASTFWD` in settings.ini and applied live (`ps3_setting_register` in `inf2_movie_skip.c`;
  switching it off mid-scene puts the scales back). Verified: switched on from the menu mid-scene, the scene sped
  up at once and gameplay started at ~115 s. Test script verb for such rows: `fx=VAR=value`
  (`PS3RECOMP_OVERLAY_MENU_AT`).

## Opening scenes, Xbox tutorial picture, mouse invert X, portable folder (2026-12-19, night)

- **Fast-forward through the Pyre night scene too.** After `fob_logo.bik` closes (the logo played), the fast-forward
  stays on until the player's free camera runs steadily: `fob_mouse.c` counts its frames
  (`fob_mouse_free_frames`). During the scripted shots it runs only a few stray frames, then every frame from the
  catacomb shot where Cole opens the door (~4 s before the controls). The test is 60 frames within 1 s, with a 120 s
  cap. Without the mouse hook (`PS3_MOUSE_CAM_HOOK=0`) there is no end marker, so the Pyre night scene plays at its own pace.
  The game clock's scales stay 1.0 through all the cutscenes (no cutscene flag there), and the free camera reads the
  stick even during the bar scene, so neither marks gameplay.
  Measured (new game): gameplay at ~86 s with x4 and ~80 s with x8, against ~200 s at normal speed. The Pyre night scene
  took 15.7 s at x4 and 12.0 s at x8. The bar scene stays ~27 s at any speed.
  Menu: Interface > "Opening scenes": Normal speed / Fast (x4) / Fastest (x8). `fob_drive.ps1` uses x8.
- **Xbox camera-tutorial picture:** `pad_picture` draws a generic two-grip pad outline (the port's own convex polygons)
  instead of the flat panel, with the buttons in the same places; the game's gold highlight lands on RS. Checked in
  game. Offline renderer for the 512x512 picture: build `padpic.c` against `rsx_button_icons.c` (clang-cl from
  tools-cache; note the texture is stored upside down).
- **Mouse invert:** Controls > "Invert mouse left / right" (`PS3_MOUSE_INVERT_X`, live; cellPad already applied
  it). The game's own camera invert options (its Controls menu, kept in the save) also apply to the mouse, on top of
  these; the user's save slot 0 has both on.
- **Portable folder:** `tools\make_portable.ps1` writes `portable\` (git-ignored), 4.2 GB:
  `bin\` (exe, game dll, SDL3.dll, EBOOT.elf), `game\` (disc, dev_hdd0, dev_flash, gamedata = saves; `-NoSaves`
  leaves them out), `tools\` (launcher and report scripts), `settings-fob.ini` (copied the first time only),
  `Play Festival of Blood.cmd`, `README.txt`. Session logs go to `logs\<time>\`. In the project, `game\disc\PS3_GAME` and
  `game\dev_hdd0\game\NPUA80657` are links to `C:\ClaudeCode\IFoB\work\NPUA80657` (outside the project!), so copying
  the project folder alone would lose the game. The portable folder keeps the files once, under `disc\PS3_GAME`.
  `play_fob.ps1` links `dev_hdd0\game\NPUA80657` to them at launch and removes that link when the game ends (copy the
  folder while the game is closed). Rerun after a rebuild: robocopy copies only what changed. Checked by launching
  from `portable\`. The patch\psarc opens fail there as they do in the project (the PSN package has no patch folder).
  No VC++ runtime DLLs are imported (only system ones), so a fresh PC needs only a Vulkan driver.

## Second test PC, mute, field of view, invert link, window size (2026-12-19, late)

- **RTX 4080 SUPER / Ryzen 9 9950X3D log** (`work\boot\20261219-215724-rtx4080`, 9.6 min, closed normally):
  77.8 fps on average with the cap at 144, 12% of seconds at the cap, a few 0.5-0.7 s hitches (RSX waits,
  semaphores) in the first 3 minutes. Window 1719x1095 on a 3440x1440 display, but the present images stayed
  1280x720 (see below). `work\boot\20261219-214330-portable-test` is a copy of this PC's own portable test.
- **Fast-forward**: off unless set (the code's default is 0; the project's own `settings-fob.ini` has it on from
  testing). All sound fades out while it runs and back after (`cellAudio_host_mute`, a 0.1 s ramp in the mixer;
  stdout says "[cellAudio] sound muted / back").
- **Field of view** (`engine/libs/game/fob_fov.c`): the menu's slider had no effect because the FoB build does not
  compile cheats.cpp. The dofov rules are ported with FoB addresses (camera code +0x302C4 from inFAMOUS 2):
  SetFovNow 0x4ADB9C, SetFovTarget 0x4AD2DC (new hook slots), the aim start 0x9B4DC (new), and the mode frames
  0x84214 / 0x9A374 through fob_mouse.c's hooks. Gameplay cameras only. Checked: 130% visibly wider at the
  tutorial spot.
- **Invert rows = the game's options**: Controls > "Invert camera left / right" and "up / down" now read and set
  the game's own G+0x640 / +0x641 (its Controls menu, kept in the save), live in both directions; they turn the
  camera for the mouse and the sticks. Changing one also turns the port's own mouse-only `PS3_MOUSE_INVERT_*` off.
  Checked: the row set the game's left/right byte (the mouse log saw x 1). Not checked: that the game writes it
  into the save (it should, as it saves its options).
- **Window size** (`vk_gdi_present.inc`): with the GDI present the images never followed the window (no
  "out of date"), so the menu, HUD and picture were drawn at 720p and stretched. The GDI present now reports
  "suboptimal" once the window's size has held for 3 frames, and the images are made again at the window's size.
  Checked: fullscreen made 1440x900 images. The launcher's default is now `PS3RECOMP_VK_PRESENT_GDI=auto`: GDI on
  AMD cards only, a real Vulkan swapchain elsewhere (`-GdiPresent` / `-VulkanPresent` force either). The menu's
  Resolution row is the internal render scale; the output resolution is the window's (F11 = the display's).
- Menu test script verbs added: `full` (as F11), `fx=VAR=value`. The portable folder now carries the .pdb files and
  `hitch_stacks.py` (the session report's freeze stacks).

## RTX swapchain results, menu digits, ultrawide findings (2026-12-19, night 2)

- **RTX 4080 SUPER, the new default display path (a real Vulkan swapchain on NVIDIA)**: `work\boot\20261219-231302`,
  6 min, 132 fps on average, 84% of seconds at the 144 cap (78 fps through GDI before). Maximizing to 3440x1377
  remade the swapchain at that size. `work\boot\20261219-231918`: 21:9 at render scale 2, the same broken picture.
  (`work\boot\20261219-214330` is the same run as `...-214330-portable-test`.)
- **Menu digits**: `add_menu_font` merged ImGui's built-in fixed-width digits over the menu font (inherited from
  the inFAMOUS 2 port), and those digits are larger than Noto Sans / Segoe UI letters ("PS3" with a big 3). Off now
  (`PS3_MENU_FIXED_DIGITS=1` = as before); the fonts' own digits are already one width. The portable folder now
  carries `assets\fonts` (Noto Sans, OFL), so the other PC gets the same face instead of Segoe UI.
- **Ultrawide, where it stands** (runs 20261219-232802 / -233016 / -233056, bar scene, 21:9 window 1680x720):
  the game half works (cameras at 1680:720; the HUD composite 136d0d1989147bd8 is found). The picture: the
  scene's lit surfaces sit in a strip about a third of the width in the middle (x 560..1120), squeezed, while the
  light sprites (candles, neon) are drawn across the full width, repeated. Not the cause: the pause-map rule
  (`PS3RECOMP_WIDE_MAP=0` changes nothing), the HUD pinning, the GPU light/SSAO jobs (`-SpuLighting` same).
  Next lead: which of FoB's render targets the draw engine does not make wide (`eng_fxres_px` / want_kq in
  `rsx_draw_engine.c` ~1640, the backend's `vk_eng_color_target_make` with x scale `s_res.xn/xd`): the lighting
  pass looks like it reads a buffer laid out at the guest's 1280 width.

## Ultrawide fixed (2026-12-20)

Found with a frame dump of every render target (`PS3RECOMP_VK_RT_DUMP=<dir>`, `PS3RECOMP_VK_RT_DUMP_AT=<s>`,
`PS3RECOMP_VK_RT_DUMP_SEQ=<draw>,..`). The G-buffer and light buffer were wide and right; the break was the
HUD rule inherited from inFAMOUS 2, in two ways:
- **Any 1280x720 target counted as "the display".** FoB keeps its lit scene in an offscreen 1280x720 target
  (0x011C0000) and draws into it again after the previous frame's composite. Those draws were pinned into the
  16:9 middle, so the scene shrank by 1.3125 every frame (four times ~ 3x: the squeezed strip, the ghosts, the
  repeated neon). Now only the title's registered display buffers count (`rsx_draw_engine.c`;
  `PS3RECOMP_WIDE_HUD_ANY=1` = as before).
- **FoB's frame ends later than inFAMOUS 2's.** After the inFAMOUS 2 composite (136d0d1989147bd8) FoB draws four
  more full-screen passes into the display buffer (556a3ac362967762, 1fee50e6424f17f9, 49e3754ee5f98516,
  5645f413bc50e132); pinned, the whole picture sat in 16:9 with bars. `patches/port/0022` makes them composites
  too for this EBOOT. Not 5f740845528b0e62: it runs mid-frame, and listing it pinned the hair.
- Checked at 21:9 (1680x720): the bar scene (two shots), gameplay with the tutorial prompt (kept in the middle
  16:9), and 16:9 unchanged. Not checked yet: the pause menu at 21:9, a real 3440x1440 screen, 32:9.
- Diagnostic kept: `PS3RECOMP_WIDE_GAMEONLY=1` widens the game's cameras but keeps the renderer 16:9.

## Long-session logs (2026-12-20)

`play_fob.ps1` now also writes `memory.tsv` (every 30 s: working set, private, paged MB, handles, threads) and turns
on the renderer's `[vram]` line once a minute (`PS3RECOMP_VRAM_LOG=60`: video memory in use, the budget, what the
renderer holds by kind, the texture cache). `summary.txt` gives the start / peak / end of both. A 6-minute run
writes ~0.7 MB of logs, so a few hours stays in the tens of MB.

## Play-session fixes (2026-12-20, second batch)

- **Freezes (sessions 2 and 3):** the main game thread stalled inside `printf` of a per-keypress
  `[cellPad] keyboard: buttons` line to stdout (stdout is not relayed like stderr; once its pipe backs up,
  every write blocks). Session 3's 6.1 s hitch shows it in `hitch_stacks.py`; session 2's permanent freeze
  has the same stdout tail. The line now prints only with `PS3_KEY_LOG=1`, to stderr (`cellPad.c`).
- **Vampire vision at 21:9:** its frames finish with programs not in the composite list, so the frame was
  judged menu-only and went 16:9 with bars. `rsx_draw_engine.c` now also counts as a composite any draw into a
  display buffer that reads a screen-sized offscreen target, in a frame that has drawn 3D
  (`PS3RECOMP_WIDE_AUTOCOMP=0` off). Listed composites also need a 3D frame now (`PS3RECOMP_WIDE_COMP_3D=0`
  off): the post passes run over the Bink movies too, which then stretched. Checked: logos and movies keep bars,
  the bar scene and gameplay fill, the tutorial prompt stays centred. Vampire vision itself not yet re-checked
  (no test save reaches it).
- **Shadow Swarm:** D-pad up is named Shadow Swarm in the remap window; the default wheel-up binding is gone
  (a wheel notch is a tap, the power is held). Its inverted camera is not fixed: each code path that reads the
  camera stick is now logged once (`[mouse] camera stick read from ...`, on by default, `PS3_MOUSE_LOG=-1` none)
  so a session that uses Shadow Swarm names its reader.
- **Discord:** the build compiled inFAMOUS 2's `cheats.cpp`, whose presence used inFAMOUS 2's Discord
  application, art and karma line. Patch 0023 replaces it: no application by default (the "Playing ..." name is
  the application's own); `PS3_DISCORD_APP_ID=<id>` of a Festival of Blood application, `PS3_DISCORD_IMAGE` for
  its picture. Lines: "Exploring New Marais" / "In a cutscene or menu", "Pyre Night".
- **Window size at start:** F2 > Display row (`PS3RECOMP_VK_WINDOW_SIZE`: presets or `max` = maximized).
- **HUD at the screen edges:** F2 > Interface row (`PS3RECOMP_HUD_EDGES=1`, live): in a wide picture, HUD pieces
  in the outer fifth of the 16:9 HUD are pinned at the wide picture's edges (backend `set_hud` 5 / 6). This needed
  `ps3_hud_world_ticked()`, which only inFAMOUS 2's cheats hook called: `fob_mouse.c` now calls it from the free
  and aim camera hooks, so HUD scale works in FoB too. Checked only on the tutorial prompt (stays put); the
  meters and minimap at the edges are untested.
- **Cheats tab:** inFAMOUS 2's cheats are compiled in, but their hook slots (`PORT_CHEATS`) are off because the
  addresses are inFAMOUS 2's; their per-frame work hangs off inFAMOUS 2's Cole update hook, which never runs here.
  Porting means finding each address in this EBOOT (Cole's update, the player and karma/XP fields, power state,
  FOV/LOD/crowd functions), a `fob/hooks.txt` entry each, a re-lift, and replacing the cheats whose inFAMOUS 2
  systems FoB lacks (karma) with FoB's (blood/corruption).

## Cheats (2026-12-20)

FoB now has its own cheats source, `fob/cheats/cheats.cpp` (adapted from the inFAMOUS 2 port's MIT
`cheats/cheats.cpp`); `tools/rebuild_win.py` takes it in place of inFAMOUS 2's, lifts with `fob/hooks.txt` and
`fob/patches.txt`, and patch 0023 (Discord in inFAMOUS 2's file) is retired to `work/retired-patches/` (the Discord
code lives in the FoB file now). Each address was found again in this EBOOT from the shapes the inFAMOUS 2 notes
give (the FoB file's header lists them with the inFAMOUS 2 ones):

| Cheat | FoB address | How found |
|---|---|---|
| Cole's character | `[0x00ABD644]` | the HUD's health/energy reader 0x0C58BC, through its module table |
| Energy fields | +0x1F78 / +0x1F80 | the same reader (inFAMOUS 2 +0x1F68 / +0x1F70) |
| Cole's update | 0x0015FBE8 | the `this -= 0x314` thunk 0x6A54CC; its health regeneration branch |
| SetHealth / ApplyHealthDelta / TakeDamage | 0x37D400 / 0x37D9E0 / 0x37DBD0 | the call chain and offsets +0x7C/+0x64 |
| Super jump / Enemy speed / Hold fire | 0x232F78 / 0x1EA0F4 / 0x1F8DFC | the original instruction words near the moved code (jump: 1 of 4 candidates) |
| Pad ring fix | 0x1A6474 / 0x1A6514 | +0xFF6C like the pad stick; constants at [r2 - 0x7D28] |

Not ported: karma (ranks, boosts, lock), ionic charges, battery, powers, Static Thrusters, lightning colours, saved
spots, crowd density, detail distance. Add XP is listed but unavailable until a run finds the XP
(`PS3_CHEATS_PROBE_XP=<n>`, then `PS3_CHEATS_XP=<hex>`): it is not at inFAMOUS 2's G+0x30 here.

## Play-session fixes (2026-12-20, third batch)

- **Missing rows:** "Window size at start" and "HUD at the screen edges" existed but no menu group listed them
  (`kGroups` in `engine/libs/video/vk_overlay.cpp`); now in Display and Interface.
- **Bloodstained theme** (#C12626), the default when the settings file names none (`vk_overlay_theme.cpp`).
- **Menu footer** shows the keys of the device in use (Button icons setting): Q/E, Esc, F3; LB/RB, B; L1/R1, Circle.
- **HUD scale split the blood meter:** its tail piece (inside the meter's frame) was scaled about its own middle.
  `eng_hs_anchor` (`rsx_draw_engine.c`) now gives a piece inside a corner piece drawn earlier in the frame that
  piece's anchor, and a piece in the top / bottom 15% strip its side's corner; both count for HUD edges too.
  Checked from a player save at 70% and 85% (with edges, 21:9).
- **Shadow Swarm camera:** the game's own Options has "Shadow Swarm horizontal / vertical control" (the test save
  had vertical on Inverted); no port setting needed.
- **Infinite blood:** the energy cheat renamed (the meter Cole's powers spend is his blood).

## Play-session fixes (2026-12-20, fourth batch; not built yet)

- **Trophy / progress text came apart from its shadow (HUD edges):** the game draws a line of text in several
  pieces and only those near the edge were moved. `rsx_draw_engine.c` now makes one edge decision per HUD row: a
  piece on the row of one drawn earlier in the frame, and touching it, moves as that one did.
- **Firstborn boss bar jumped about:** the previous batch's "top / bottom strip" re-anchoring sent the bar's left half
  to the bottom-left corner (and back as it drained). Removed; the meter's tail keeps its frame's anchor by the
  containment rule. Strip pieces already in a corner's third still move to the edge whatever their length.
- **Controls screen showed the mouse:** the pause menu's controller diagram and the camera tutorial share one
  picture; it stays the game's DualShock 3 now (`rsx_button_icons.c`; `PS3_BTNIMG_PAD=1` = the old panel).
- **Show on Discord** hidden (`PS3_MENU_DISCORD=1` lists it); **Mods** hidden (`PS3_MENU_MODS=1`); **Add XP** removed
  (Festival of Blood has no XP); **Supporters** removed from About; the jump / one-hit / enemy speed / hold fire
  cheats show "not working in Festival of Blood yet" (`PS3_CHEATS_UNTESTED=1` offers them).
- **Vampire Vision / staking too bright (not fixed):** white while civilians are in view with Vision on, the proper
  purple once none are (the staking flash is the same thing). Live runs with the player on the dev PC
  (portable\logs\20261220-0402..0415, screenshots work\watch-vv-*) ruled out: render scale (1), Glow (all three
  modes), the signed blend 0xF006 with SRC_ALPHA / ONE_MINUS_SRC_ALPHA (a colour split, now opt-in
  `PS3RECOMP_VK_SIGNED_BLEND_ALPHA=1`, changed nothing; `PS3RECOMP_VK_SIGNED_BLEND=2` neither), the GPU lighting
  (`-SpuLighting`: still white). The 256x256 target at 0x011C0000 also appears without Vision. Next: capture a white
  and a purple frame (RenderDoc or the engine's draw log) at a civilian and diff the passes.
  Done (PS3RECOMP_VK_RT_DUMP + _TRIGGER=<file>, draws.txt per frame; work\rtdump-vv-1..3): two Vision modes.
  No civilians in view: the 1280x720 scene target (0x011C0000-era h59) is plain with alpha 0, and the game refreshes
  the 320x180 vision image (copy of a 512x288 texture, blur, FUNC_ADD_SIGNED blobs). Civilians in view: the game draws
  the Vision look into h59 itself (edges, red skeletons) with alpha 255 everywhere, and skips the vision-image refresh,
  so that image still holds the scene bloom (bright) when the final composite (same shader and constants in both
  modes) reads it. No draws dropped (engine or Vulkan). Next: the composite's and bloom's shaders
  (PS3RECOMP_ENG_SHADER_DUMP) to see what alpha should be in that mode.
  Shaders read (work\shaders-vv): the composite only takes the vision image's .xy as a small UV offset; its light
  comes from the scene, a 512x288 overlay and the bloom. The bloom gets one additive sprite per nearby civilian
  (160x90 target, 4x2 texture). The sprite shader rebuilds counts from that texture (weights 2^32 / 65535) and
  scales the glow by count B / count A over a distance falloff: occlusion-query (ZPASS) counts read from report
  memory as a texture. cellGcmSys answers every ZPASS GET_REPORT with 0xFFFF ("visible"), so the civilians behind
  walls glow at full strength too, and a dozen of them saturate the screen. Test switch PS3_ZPASS_REPORT=<n>
  (0 = all occluded). Real fix: count samples (Vulkan occlusion queries) and write them to the report area.
  Tested (portable\logs\20261220-1350..1402): the sprites read reports 5128/5129 as a 4x2 Y16_X16 texture in main
  memory at IO offset 0x14080 (unnormalised coordinates (2,1) and (2,0)). cellGcmSys kept reports host-side only;
  GET_REPORT now also writes them at the IO offset in main memory, as the RSX does (`PS3_REPORT_MAIN=0` turns it
  off; the report DMA 0x01A8 is tracked). Still white with "visible" answers and with PS3_ZPASS_REPORT=0, where the
  sprites draw nothing (work\rtdump-vv-7: the 160x90 glow target near black). So the ZPASS reports are not the
  cause. The bloom source (320x180, SRC_ALPHA / ZERO) is a 4-tap downsample of the scene colour target (s2) times its
  alpha, already ~200 mean before any sprite. s2's alpha is high when that pass runs but rewritten by the final
  composite (10.6 mean at frame end in both modes), so the end-of-frame dump cannot show it. Next: snapshot s2 (and
  h59) just before the bloom-source draw in a white and a purple frame and find the draw that fills s2's alpha.
  Pipe numbers are not stable between sessions: take the shader dump in the same session as the capture.
  Mid-frame captures (PS3RECOMP_VK_RT_DUMP_MATCH=320x180:302/0; work\rtdump-vv-8..10, logs 20261220-1420..1430):
  the bloom chain is the game's own design -- horizontal blur taps sum to 1.0, vertical to 2.0 (VS rows 462-466 .z),
  so each level doubles; its source must be dim. Just before it the game copies the Vision scene target (MRT slot 3,
  h59/h155) into s2 with SRC_ALPHA / ZERO, so that target's alpha gates the bloom: ~0 in purple frames (black
  source), 255 everywhere in white ones. The alpha tracker (trigger file "watch=<handle>": alpha after each draw into
  it) shows one draw sets it: a MAX-blend (eq 0x8008, ONE/ONE) pass after a fade (ZERO / ONE_MINUS_SRC_ALPHA, 0.8),
  shader col0 * (tex.rgb, luminance(tex)), col0 = (c467.x, c467.x, c467.x, c466.x) * c465.x, geometry from VS rows
  256-263. A Vision mask with trails that should cover the civilians only; in the port it covers the whole screen at
  alpha 1. Next: its vertex count, uploaded VS range and rows 256-263 / 461-467 (draws.txt now logs them for MAX/MIN
  draws) -- stale constants (rows outside the uploaded range) or a full-screen quad.
  Logged (work\rtdump-vv-11): neither -- range 256-468 uploaded, sane constants, meshes of 23-1341 vertices, alpha
  at most 0.25-0.3. The tracker reads back mid-batch, so "after 12298" means "by then": the draws just before it,
  into the mask alone with `blend 0` but alpha factors ZERO/ONE (keep dst alpha), are the suspects. Fix candidate
  (rsx_draw_engine.c, decode render state): SET_SURFACE_COLOR_TARGET = TARGET_1 (target B alone) takes target B's
  blend enable (BLEND_ENABLE_MRT bit 1) and write mask (COLOR_MASK_MRT nibble 1), as on the RSX / RPCS3; the port
  gave attachment 0 target A's. `PS3RECOMP_ENG_TARGET1_STATE=0` = old behaviour; `[target1]` lines in stderr when it
  applies. 0x0220 now re-decodes render state (rsx_draw_delta.inc). Tested (logs 20261220-1447): no `[target1]`
  line -- the mask is drawn with TARGET_0 (sel 0x1), format 8 (A8R8G8B8) at 0x11C0000 all frame; not the cause.
  Tracker read-backs flush the batch, so they are exact per draw -- for draws that reach vk_rtd_after_draw. The jump
  draw (MAX, 27-35 vertices, alpha 0.25 * luminance, tiny on screen) cannot fill the screen; the three draws before
  it (two with COLOR_MASK 0 = stencil marks, then the 0.8 fade) logged no change even where the fade must show, so
  they take another path (vk_dmerge.inc's depth-only twins / indirect runs, PS3_PC_DMERGE) and are folded into the
  jump's reading. The mask's colour holds the whole Vision-styled scene (edges, dark purple) by then
  (work\rtdump-vv-14\2\rt_40*). Next: A/B with PS3_PC_DMERGE=0 (and PS3_PC_DRAWRUN=0) -- white gone = that path.
  Tested (logs 20261220-190207, both =0): still white, same draw sequence (stencil marks, 0.8 fade, MAX draws);
  draw merging is not the cause. That run's tracker capture caught a frame without Vision (no MAX draws).
  A second one (work\rtdump-vv-15\3) did: with merging off the stencil marks and the 0.8 fade (ZERO /
  ONE_MINUS_SRC_ALPHA) still change nothing, and the alpha again reads 255 everywhere right after the first MAX draw
  (13110), RGB kept. RGB kept + alpha 1 everywhere looks like a copy through a format without alpha (X8R8G8B8 read
  as A=1) or an alpha-only clear, between draws. Also noted: vk_eng_clear_color clears all four channels whatever
  CLEAR_SURFACE's channel bits say (sink_clear passes no mask). The tracker now also reads before each draw
  (`watch BEFORE <n>` = changed between draws, image rt_5<n>_..). Not yet run.
- **Fixed 2026-12-20 (cause found).** `watch BEFORE` showed the change between draws; readings after every backend
  entry (`watch GAP <op>`, rsx_vulkan_backend.c vk_gw_* wrappers on the draw-backend table, RT dump only) put it
  right before the first MAX draw, in the draw engine's `eng_composite_note`. FoB's PS3_ASPECT_HUD_AFTER list
  (patches/port/0022) holds 49e3754ee5f98516, a plain constant-colour program -- the same one the Vision mask's
  0.8 fade uses into the offscreen mask (0x011C0000). Taken for the title's composite there, `set_composite(1)`
  made the mask the target of [postfx] AA + sharpening (vk_upscale.inc vk_ip_finish): at the next draw the mask
  went through SMAA / CAS and was copied back with alpha 1 everywhere, so the bloom it gates covered the screen.
  Fix (rsx_draw_engine.c eng_composite_note): a listed program counts only into a registered display buffer, as
  the HUD split already required; `PS3RECOMP_UP_COMP_ANY=1` = old behaviour; one `[engine] [up] a composite
  program into an offscreen target` line. Verified by a self-driven run (logs 20261220-193218): Vision purple with
  civilians highlighted, the real composite's AA / sharpening still on (`[postfx] AA and sharpening` line).
  Staking flash: same path, not seen yet. Self-driving: `work\test-saves\vision-1220` (a copy of the player's
  saves, loads straight into a street with civilians), `PS3_PAD_FILE` R2 = Vision (mouse 4).
  Player confirmed Vision and staking in play. Rolled back after it (not the fix): GET_REPORT's main-memory write is
  now opt-in (`PS3_REPORT_MAIN=1`): always "visible", it let the occlusion-tested light glows (flames, street lamps)
  show through walls; the TARGET_1 blend/mask state (rsx_draw_engine.c) and its 0x0220 delta-map line; the
  `[tiny-tex]` log. The vk_gw_* between-draws wrappers are installed only with PS3RECOMP_VK_RT_DUMP set. Vision
  re-checked purple after the rollback (logs 20261220-194439); the glows through walls: for the player to confirm.

## Setup, first draft; inFAMOUS 2 leftovers removed (2026-12-20)

The upstream Setup (Setup.exe: the wizard and the "living comic" launcher; tools\setup_build.ps1 and its helpers)
retargeted to Festival of Blood. Nothing committed.
- **The game**: NPUA80657 01.00 only (setup_common.ps1 `$script:KnownTitles` / `GameVersion` / `GameName`,
  game_source.py `KNOWN`, SetupWizard.cs `Util.Titles`). Picks: the NPUA80657 folder or the .pkg (no .iso: there is
  no FoB disc here). The PSN copy is its own last version: no update packages (sony_files.py `UPDATES = {}`;
  sony_links.ps1 lists the firmware only); the EBOOT is `eboot\EBOOT_fob100.elf` (what rebuild_win.py reads).
- **Names**: FestivalOfBlood.exe / FestivalOfBloodGame(_v2).dll / .proftext / FestivalOfBlood-engine-win-x64.zip /
  %LOCALAPPDATA% and %APPDATA% `FestivalOfBlood-port`, across tools\ (lines marked "(fob) inFAMOUS 2:" kept).
  The engine's `inf2_*` source names stay.
- **Start script**: tools\play_fob.ps1 for everything (Play Festival of Blood.cmd, Setup.exe --play / --launcher,
  the desktop shortcut "Festival of Blood (PC port)"). New in it: -Fullscreen; settings-fob.ini where there is one,
  else settings.ini (the launcher reads the same one); the shortcut remade when the folder moved; the last line
  "Exited (code 0x...) after n min. Logs: ..." that Setup.exe --play reads.
- **No repository yet**: `Util.Repo` (SetupWizard.cs), `$script:SlimRepo` (slim_tools.ps1, or PORT_REPO), sony_files.py
  `REPO`, module_profile.py: all empty. Setup.exe then works only inside the port's folder, the port's tools
  (engine zip, clang + lld, Python) must be in `setup-files` (else the check stops with that reason: exit 79), the
  "Update to the latest version" link and the update check are hidden. Fill these in with item 5.
- **Launcher art** from FoB's own movies (Launcher.cs LauncherArt, stamp "launcher-art fob-1"): the logo from
  fob_logo.bik at 6.5 s; a 42 s loop of v_101_resurrection.bik from 12 s; stills at 36 / 24 / 42 / 48 s of it.
  Made in 18 s on this PC; the launcher and the wizard checked by screenshot.
- **Options hidden**: the HD texture pack, Discord, the update check (wizard); the launcher's settings table
  (settings_table.json) without Mods, the HD pack, Discord and the updater rows, its last page "About" with the
  FoB port line (as the game's F2 menu).
- **recomplauncher.json**: NPUA80657 (.pkg or folder) + .rap, no disc key; no mods action/folder; logs also in
  work/boot; repo empty; exit-code texts without the inFAMOUS 2 repo.
- **Tested**: `Setup.exe --prepare --game=<NPUA80657 folder> --no-rpcs3 --dry-run`: every check passes (the game
  "inFAMOUS: Festival of Blood [NPUA80657] 01.00 USA PSN (digital) (tested)", firmware, license, DLC) except the
  port's tools, correctly: no setup-files yet. Not tested: a whole install. It needs the setup-files: the engine zip
  (from work\port\build), clang + lld (tools-cache llvm) and python.org's embeddable Python zip (not on this PC: a
  download), via tools\make_slim_assets.py, then tools\slim_assets.json rewritten from its manifest.
- **setup-files (2026-12-20, later)**: python.org's python-3.13.17-embed-amd64.zip downloaded (the player's OK; SHA-256
  matches upstream's pin) into C:\ClaudeCode\IFoB\work\setup-dl; `tools\make_slim_assets.py --engine-dir
  work\port\build --module work\port\build\FestivalOfBloodGame.dll --llvm <stage> --python-zip ... --release
  v0.1.0-draft` -> C:\ClaudeCode\IFoB\work\setup-files-fob (engine zip 5.9 MB, llvm slim 33.7 MB, Python 11.4 MB);
  its slim-manifest.json is now tools\slim_assets.json. The compiler stage (work\setup-dl\llvm-stage) is
  tools-cache\llvm's clang-cl.exe / lld-link.exe copied as clang.exe / lld.exe (the same programs) with a
  LLVM's real LICENSE.TXT since the same evening: llvm/LICENSE.TXT of tag llvmorg-22.1.8 (raw.githubusercontent.com,
  15,141 bytes, Apache 2.0 with LLVM Exceptions; the player's OK) in work\setup-dl\llvm-license, passed as
  --llvm-license; the assets made again (the llvm tar.xz's SHA-256 changed, the engine and Python zips did not) and
  slim_assets.json rewritten. (The test install's own setup-files copy still has the placeholder: it goes with it.) Also missing from this engine zip: DLSS (nvngx_dlss.dll), the FSR 3.1 DLLs, the module profile
  (no PGO), pycryptodome (ps3tool slower): each is a warning, not a failure.
- **A whole install, tested (2026-12-20)**: a clean folder C:\ClaudeCode\IFoB\setup-test\port (the repo's tracked and
  unignored files, Setup.exe, setup-files, and the 3 firmware modules copied into game\dev_flash so nothing came
  from Sony), then `Setup.exe --prepare --game=C:\ClaudeCode\IFoB\work\NPUA80657 --rap=<the .rap> --no-rpcs3`:
  exit 0, "Ready to play" in 12 min (the game copied, the EBOOT unlocked with the .rap by ps3tool, the module
  compiled with the slim clang, no PGO). The built game started through the folder's own play_fob.ps1 on a copy of
  the test save (PS3_GAMEDATA_ROOT): the street at ~36 fps with default settings, Vision purple with R2 held. One
  inFAMOUS 2 check fired on the way (patch1/3/4.psarc_s "missing"): port_paths.ps1 Get-BadUpdateArchives now skips
  a title without USRDIR\patch\psarc. Neither this build nor the dev build has PGO (no FoB profile exists yet: item 3).
  The test folder (~16 GB with the game copy): delete later (item 9).
- **Removed** (all in git): `Play inFAMOUS 2.cmd`, `cheats/` (FoB's are fob/cheats), `supporters.json`,
  tools\update_check.ps1 + update_port.ps1, tools\play.ps1, base\launcher\ (the Tauri launcher) and its two
  workflows, tools\installer\ ("inFAMOUS 2.exe"), tools\launcher\, the full zip's "Install inFAMOUS 2.cmd" and
  "How to install.txt". after_update.py no longer adds inFAMOUS 1's trophies (an inFAMOUS 2 bonus).
- **Still inFAMOUS 2's**: README.md (the setup guide is item 3); tools\make_release_zip.ps1 -Full and
  make_release_zip_linux.py (the full zip, Linux: later); setup.ps1 -Update / run_steps.ps1 -Do update (point at
  the removed updater: dead paths); tools\setup.sh and setup.sh (Linux: later); the engine's F2 > Update page.
- A slip on the way, fixed: a one-pair edit list flattened in PowerShell and replaced single characters in
  tools\setup.ps1 and setup_build.ps1; both restored from git and every edit of this session made again, checked
  line by line against the damaged copies.

## Blood, the UGC powers, F2 options not built (2026-12-21)

The player finished the game (logs work\boot\20261220-231057, 20261221-154933, -164218, -164238: no bugs seen) and
reported: Invincibility works, Infinite blood does nothing. Fixed and checked in self-driven runs on a copy of the
test save (work\boot\20261221-1705..1713; fob/cheats/cheats.cpp):

- **Infinite blood fixed.** The cheat refilled Cole's energy (+0x1F78), which stays full in Festival of Blood. The
  blood meter is in the progress struct G = 0x00AB3A70 (inFAMOUS 2's 0x00A64E20 + 0x4EC50, the same layout):
  G+0x97C, max G+0x980 (58 in the test save), drains ~0.2 a second; the power use 0x0015D148 spends it (through
  0x0015C800) with the energy and the charges (G+0x38, 0 here). The cheat now holds it at the max through the
  game's setter 0x001324A8 (G, f1). Run: on -> 58 held; t:drain=10 with it on -> 58 again within a second; off,
  drain to 20 -> 19.9 and draining. PASS.
- **Unlock the UGC mission powers** (a new button, Cole group; saved with the game). Sticky Rockets = power 34
  "StickyRocket", Cluster Grenades = power 21 "CloudGrenade" (the game's own banner "Sticky Rocket earned" and
  its "Cluster Grenade: hold aim, then press F" tip confirmed both in the run). Powers live as in inFAMOUS 2: one
  word per power at G+0x40 + 4p (1 unlocked, 2 requirement met, 4 bought: owned = 7; 0x20 new), 16 slots at
  G+0x1C0. The game's unlock (the stunt counter 0x0005A960, run from a script once a count reaches its number) sets
  bit 2 (0x00137EB0) then bit 4 (0x00137E48) through SetPowerState 0x00137B20; the cheat does the same, then
  equips both with the game's equip 0x0013759C (G, slot, power). Power names: the EBOOT's name table at
  0x00A37EB8 (Bolt0 = 0 ... Corruption = 94). The player's save had both at 1 (unlocked, not earned).
- **Grenade (R1 + Square) / Rocket (R1 + Triangle)**: new choices that equip any variant this save owns (Festival
  of Blood has no powers menu, and two upgrades share each button): grenade slot 6 = 25 standard / 22 Sticky
  Grenades (60 stakes) / 21 Cluster; rocket slot 4 = 31 standard / 36 Tripwire Rockets / 34 Sticky Rockets. 36 =
  Tripwire is by elimination ("BoloRocket", still locked in the player's save: fewer than 80 stakes); not seen in
  game. An upgrade the save lacks is refused with a notice (run: rocket=1 -> "not unlocked", slot kept). Not
  remembered between sessions (the save keeps the slot).
- On the default controls a grenade is hold L1 (right mouse) + Square (F), a rocket hold L1 + Triangle (Q).
- Test knobs added: PS3_CHEATS_SCAN=1 (the words of Cole and G that change each second), t:powerdump=1 (power
  words and slots), t:ugcpowers=1, t:drain=<blood>; tools: the scratchpad's drive.ps1 (pad script + shots).
- **Unlock the Full Vampire skin** (a toggle, Cole group, remembered): the UGC missions' other reward
  ("u_reward_skin_corrupted"). Skins come from the data's table (i2.xpps: cole_default "New Marais Cole",
  cole_bitten "Infected Cole", cole_corrupted "Full Vampire", cole_jbintro, cole_kessler, cole_gold_amp, each with a
  key and an unlock-flag index). The script property AVAILABLE_SKINS (getter 0x0016FB24; the Options menu's
  "Skin:" row, shown only when more than one skin is offered) offers a skin when 0x0016EFB0 finds its key absent
  from the locked-keys list 0x00B52218 { data, count } (and its DLC flag, if any, set). The player's finished
  save: locked 7A87 (New Marais Cole) and 8047E (Full Vampire). The cheat takes 8047E out on every Cole update.
  Runs 20261221-172808 / -173011 / -173225 (save copy): the Skin row appeared, Full Vampire chosen, the game's
  "change Cole's skin?" prompt (Back, then Yes) reloaded with the pale red-tinged skin; no errors. Not checked:
  a later session with the cheat off while the save wears the skin (the help asks to keep it on).
  Probe knobs: t:powerdump=1 also prints the locked keys; t:skinkey=<key, decimal> removes one.
- Still "not working in Festival of Blood yet": Super jump, One-hit kills, Enemy speed, Enemies hold fire.
- Portable folder updated 2026-12-21 17:35 with all of this (saves kept: hashes equal; backup work\portable-saves-backup\20261221-173520).

**F2 options not built for Festival of Blood** (rows greyed with "Not in this build", or not checked):
- World > Detail distance (render distance): inFAMOUS 2's [lod] camera hooks were never found here.
- World > Crowd density: no population hook (inFAMOUS 2's cheats.cpp hook_ped_spawn).
- World > Advanced > Mesh trimming: tools/spu_patches.txt patches inFAMOUS 2's Edge job (jobmod_d0d15ec83992), not
  in this game's job list.
- Controls > Advanced > Map speed (controller / WASD / mouse) and Alternate map panning: no map hooks.
- Image quality > HD texture pack: no Festival of Blood pack exists (Setup hides its download).
- Not checked in Festival of Blood: Depth of field and Edge blur (the engine finds the game's passes by inFAMOUS
  2's shaders); Far shadow detail should work (the native job 210 runs here).
- Census warning at every start: "PS3_MOUSE_INVERT_Y has NO ROW" (the Controls page lists Invert camera up /
  down; the mouse's own row is not listed). Hidden on purpose: Mods, Show on Discord, Updates.
## Power swaps, the four cheats, remap, F2 rows (2026-12-21, evening)

The player confirmed Infinite blood, the Full Vampire skin and the UGC powers unlock. Then (fob/cheats/cheats.cpp;
self-driven runs on the test save copy, work\boot\20261221-1813.. -1845):
- **Powers rows** (new "Powers" group): Bolt (Alpha / Magnum / Scythe), Blast (Alpha / Punch), Grenade (Alpha /
  Double / Cluster), Rocket (Alpha / Tripwire / Sticky); slots 10 / 5 / 6 / 4; power ids 8 3 6 / 11 15 / 25 22 21 /
  31 36 34. Names are the game's (e_powerk_*, its tips u_brief_tip_*): 22 is "Double Grenade" (guides: Sticky
  Grenades), 36 BoloRocket = "Tripwire Rocket" (confirmed), 6 WideBolt = "Scythe Bolt" (a Festival of Blood tip
  exists; how it is earned is not known). Help text says Festival of Blood has no powers menu.
- **The standard powers were refused** (the player's report): an earned upgrade takes the standard power's
  "bought" bit (07 -> 01), and the game's slot check 0x0013786C swaps any power not owned back within a second
  (run -181337). The cheat now gives the standard power bits 2 and 4 back (0x00137EB0 / 0x00137E48; saved) before
  equipping it. Run -181516: Alpha Grenade / Alpha Blast held, and switching back to Double / Punch works.
- **One-hit kills** works (run -182104: a civilian 150 -> -1 from one bolt). Cole's hits name as source the object
  at Cole+0x3C0 ([src+8]+0xD0 = Cole); inFAMOUS 2's [src+0x1C] is 0 here.
- **Super jump** works another way: the instruction site did nothing and scaling the take-off speed (Cole+0x1588,
  ~630; the physics body [Cole+0x138]+0x18) is undone the next frame. The cheat lowers Cole's gravity (Cole+0x168,
  -1500) to 1/n while he rises after a jump (take-off: the speed from under 100 to over 400), so he goes n times as
  high and falls at the game's gravity. Run -182928, 5x: a 1.9 s rise (0.4 s normally), above the street lamps.
- **Enemy speed / Enemies hold fire** offered again, NOT verified: each is the only match of its inFAMOUS 2 code
  within 128 KB; the speed one is an initializer (0x001EA0C4, a movement block's speed scales = 1.0), so it
  reaches movement that starts after the switch. Frozen: people at the test spot stood / crouched in place (runs
  -183112 vs -183241); no enemies at the test spot. For the player to try.
- Probes added: PS3_CHEATS_JUMPPROBE=1; the damage probe prints a damage object and how its source links to Cole,
  and people's walking speed (the character's +0x1580).
- **Remap menu**: D-pad left / right are not listed (pad_remap.h PRM_N_SHOWN; kept last in prm_rows, their default
  keys 3 / 4 still bound), R2 = "Vampire Sense". The other actions' texts are still inFAMOUS 2's (e.g. D-pad down
  "Ionic Vortex"), to check with the player.
- **F2**: Map speed rows and the HD texture pack row removed (groups, census exemption for V_HDTEX). The census
  warning "PS3_MOUSE_INVERT_Y has NO ROW" fixed (the game-invert rows declare the variables they reset); census:
  "every setting has a row".
- **Mesh trimming** built: Festival of Blood's Edge Geometry job is jobmod_74219ef27a4b_ea2d0, the cull branch at LS
  0xA7F8 (tools/spu_patches.txt; --only jobs,compile). Log "[spu-patch] mesh_trim: ... 1 lifted instruction(s)";
  Off renders normally at the test spot.
- **Depth of field / Edge blur**: the engine finds Festival of Blood's DOF pass (same shader, strength 0.65 in
  gameplay, PS3RECOMP_FX_LOG=1), so On / Off work (a small change, far background). Edge blur's weight is 0 at the
  test spot (nothing to remove there). "Cutscenes" had no game camera signal: fob_mouse.c now marks gameplay from
  the free and aim camera hooks (ps3_title_view_mark); run: "setting 2, on 0, view 1" in gameplay. A cutscene not
  checked.
- **Detail distance and Crowd density** built (fob/cheats/cheats.cpp, "Detail distance ... Crowd density"; two new
  slots in fob/hooks.txt, PPU relift). NOT run by me: the player tests them with the cheats.
  - Detail distance hooks the LOD function itself, 0x004ADBB0 (inFAMOUS 2 0x0047D8EC; its only caller is the
    camera's update 0x004B0584), same code line for line; after it C+0x2B0 x the setting. inFAMOUS 2's governor (RSX
    command ring: quality block 0x00ABCE50, +0x4EC60 from inFAMOUS 2's, so the cursor is 0x00ABCE84 and the halves
    [0x00ABCE70] / [0x00ABCE74]; the walkers' room) and sun-shadow cap (the engine's job 210 runs here) ported as
    they are. The field-of-view fix is done differently: Festival of Blood decides whether the fov rule applies by a
    call (0x002BFEA0), so for that one call the gameplay camera's C+0x29C holds the game's own fov
    (fob_fov.c fob_fov_k(); the view from ps3_title_view).
  - Crowd density hooks the pedestrian spawn update 0x002FAA84 (its entry is a `li r0,384` before the frame) (inFAMOUS 2 0x002E3D98: the same list +0x180 /
    +0x184, 48-byte entries, +0x20 / +0x10, +0x1A44 / +0x1A48). Found from the parked-car update 0x002FD4A8 (the
    only reader of the 19000 radius at 0x009F4070), which put this code +0x17024 above inFAMOUS 2's.
  - Both check the EBOOT's first words at the first game frame and stay off (log "[lod] ... code 0") if they differ.
    PS3_LOD_LOG=1 / PS3_CROWD_LOG=1: log lines to check them.
  - Not ported: PS3_CROWD_EVENTS (tests only in inFAMOUS 2), the engine's population scaling (inf2_pop.c, still
    inFAMOUS 2 addresses: its hook slots are reported missing at start, harmless).
## The player's round on the cheats and settings (2026-12-21, night)

- One-hit kills, Enemy speed and Enemies hold fire do not work in the player's game: no longer offered (the code
  stays in fob/cheats/cheats.cpp; the register list leaves them out).
- Super jump worked but the low gravity of the whole rise made it floaty: now Cole keeps his take-off speed
  (gravity ~0) for (n - 1) v0 / (2|g|) seconds, then the game's own gravity: n times as high, the rise (n + 1) / 2
  times the game's. Run 20261221-19.. (j6, 5x): held 0.84 s at ~588, then the game's arc (~1.2 s up), the fall as
  before.
- Detail distance / Crowd density showed "Not in this build": the appliers were registered only when
  ppu_hook_exists said so, in the cheats' static constructor, before the lifted chunks register their hook slots
  (always 0 then). Now registered always, the slots and the code checked at the first frame. Run j6: "[lod] Detail
  distance at start: Normal", no "NOT available" line. Their effect in play: for the player.
- The power rows' help was cut off: the menu shows a cheat's first 200 characters (vk_overlay_menu.inc
  cheat_brief). Shorter now; every registered cheat's help is under 200.

## PGO for Festival of Blood (2026-12-21, late)

- **tools\pgo_release.ps1 trains FoB now.** inFAMOUS 2's runner (fast.ps1, its new-game steps, work\saves) is gone
  from the train step. A scene is a save of work\test-saves\<name> (one slot each: the game continues it after the
  bar scene, which is trained too at PS3_INTRO_FASTFWD 8). Each run: play_fob.ps1 -Exe build-gen on a fresh copy
  (PS3_GAMEDATA_ROOT, work\pgo-gamedata), muted (PS3_AUDIO_MUTE), shader cache copy work\scratch\vk_cache_pgo,
  -LoadWait 85 s, then -Hold 100 s of a scripted pad loop (42 s: look up, look left, run, turn, jump, aim + bolt,
  melee, finisher, Vampire Sense, drain, strafe, roll, camera), stopped 4 s after a counter dump. Both module
  versions (v3, v2) per scene. The project's venv Python is used (none on PATH).
- **Scenes** (made from the test saves, one slot each): pgo-m1 "1. Here's Bloody Mary!" (the underground tutorial:
  it holds Cole until the camera looks up, then left, so the loop opens with both; without them the first run
  stood still, a steady 885 draws), pgo-m2 "2. Welcome to Pyre Night", pgo-m3 "3. The Barbed Cross", pgo-m5 "5.
  Secrets" (a street with civilians), pgo-m9 "9. Aftermath" (slot 9 of game\gamedata, copied read-only).
- **Result**: work\pgo\fob-rel-20261221-{mod,eng}.profdata, -mod.proftext (52,541 functions, 11.2 MB); the use
  build (work\port\build-pgo, both modules): "every compiled function matched its profile". Logs
  work\logs\pgo-release.log, pgo-m1.log, pgo-merge.log.
- **Measured** (this PC: Ryzen 9 5900X, RX 580; uncapped, muted, alternating builds, scratchpad bench.ps1): the
  mission 5 street (~13,000 draws, CPU-bound) 38.1 -> 41.8 fps (+9.7%), 1% slowest 29.5 -> 27.2 ms (3 rounds each);
  the mission 1 rooftop (~1,400 draws, the GPU's pace) 85.9 -> 86.0 fps: no change where the CPU isn't the limit.
  The street is a training scene; no untrained busy scene was measured.
- **Release assets**: make_slim_assets.py --engine-dir work\port\build-pgo --module-profile ... --release v1.0 ->
  C:\ClaudeCode\IFoB\work\setup-files-fob-1.0 (engine zip 7.0 MB with FestivalOfBloodGame.proftext; total 49.8 MB),
  its manifest copied to tools\slim_assets.json. Setup's side checked: module_profile.py prepare turns the shipped
  text into the same counts (52,541 functions, same total), and a module compiled with it matched every function.
  Not yet checked: a whole Setup install with these assets (the separate-PC test).

## DLSS / FSR 3.1: the SDKs in, but the temporal upscalers never run in FoB (2026-12-22)

- **The SDKs** (the player's OK): NVIDIA DLSS SDK v310.9.16 and AMD FidelityFX (FSR) SDK v2.4.0, only the files the
  build needs, fetched by size from github.com/NVIDIA/DLSS and GPUOpen-LibrariesAndSDKs/FidelityFX-SDK at those tags
  into C:\ClaudeCode\IFoB\work\sdk-dl, then laid out in deps\dlss and deps\fidelityfx-sdk-2.4.0 (git-ignored;
  SOURCE.txt in each). nvngx_dlss.dll (NVIDIA Corporation) and the two amd_fidelityfx_*_vk.dll (Advanced Micro
  Devices): valid Authenticode signatures. The dev engine (work\port\build) rebuilt with both: vk_dlss.cpp and
  vk_ffxup.cpp compiled for real, the DLLs and their licenses beside the exe. Not in the setup-files (not remade).
- **Found on the way: FSR 2.2, FSR 3.1 and DLSS never engage in FoB**, and never did: the F2 "FSR" / "DLSS" /
  "Auto" Upscaler choices silently give FSR 1. All three temporal upscalers need the game's camera each frame
  (rsx_draw_engine.c eng_camera_send -> set_camera -> s_cam, vk_upscale.inc). Its address is PS3_UP_CAMERA, set by
  the port base's game_patches.cpp (patch 0016) to inFAMOUS 2's 0x00A94600; in FoB that memory is no camera, the
  validity check fails and nothing is sent. Run 20261222-002540 (FSR 3.1 chosen, 67% upscale): "AMD FSR API
  loaded; upscalers here: 3.1.6, 2.3.4", but no "[fsr3] context" or "first frame" line, and FSR 1's EASU / RCAS
  pipelines built.
- **Looking for FoB's camera** (inFAMOUS 2's layout, upscale.md section 3: +0x290 slot word, two 96-byte slots at
  +0x2B0 of near, far, tanx, tany, 4 floats, an orthonormal camera->world pose): not at 0x00AE3260 (+0x4EC60, the
  usual data shift; PS3RECOMP_UP_CAMLOG gave no line); no lis/addi or TOC reference near it; a read-only scan of the
  running game's guest memory (scratchpad camscan.py / memmap.py: guest base 0x100000000; heap 0x40000000-0x48000000,
  ~175 MB, RSX 0xC0000000-) found no slot of that layout in 0x00010000-0x10000000 or the heap, twice 3 s apart, Cole
  turning. So FoB's renderer camera has another layout (or another form): real reverse engineering, not a shift.
- **Worse than a fallback**: with Upscaler quality on and the Upscaler at Auto (the default) the engine still
  jittered the frame (Halton, 18 phases) and biased texture mips by -1.59 for a temporal upscaler that never ran, so
  FSR 1 got a shimmering, over-sharp picture.
- **1.0: hidden (the player's call, "Hide them for 1.0")**:
  - patches/port/0023-fob-no-renderer-camera.patch: FoB sets no PS3_UP_CAMERA.
  - engine vk_postfx.c vk_postfx_temporal_ok(): no camera named -> vk_postfx_upscaler() is FSR 1 whatever is saved
    (no jitter, no mip bias); temporal SMAA already needed it (plain SMAA instead).
  - F2 (vk_overlay_menu.inc, vk_overlay_aa.inc): no Upscaler row; Upscaler quality without "DLAA / native (100%)"
    (the shown index skips it); Temporal SMAA moved to the end of the anti-aliasing list (Off, FXAA, SMAA, SMAA +
    MSAA 2x, SMAA + MSAA 4x, Temporal) and cut off, a saved smaat shown as SMAA; kPreset aa Ultra 4 -> 3; a row the
    title hides has no say in the preset match. About: the DLSS / FSR credit lines only where they can run. All
    still built in census mode, so check_settings_parity.py sees every row.
  - check_settings_parity.py fob_trim (TEMPORAL_UPSCALERS = False) leaves the same out of the launchers' table;
    tools/setup_exe/settings_table.json trimmed by it (not regenerated: the committed table predates other menu
    changes, e.g. defaults, Mods and Discord rows; regenerating is its own job), recomplauncher.json by hand (the
    Upscaler row and its preset keys, the 100% and Temporal SMAA choices, both helps).
  - The SDKs moved to work\sdk-off (git-ignored; back to deps\ to build them in again). The engine builds without
    them (vk_dlss.cpp / vk_ffxup.cpp as stubs; no NGX or ffx symbol in the exe); no DLLs beside it.
  - Checked in game (run 20261222-011305, FSR 3.1 + quality + temporal SMAA saved): no jitter or mip bias line,
    no [fsr3] / [dlss] line, "[smaat] not with an upscaler"; F2 Quality as above. Run 20261222-011454: the Ultra
    preset applies (SMAA + MSAA 2x) and shows as Ultra.
  - Release engine rebuilt (work\port\build-pgo, PORT_ENGINE_PGO fob-rel-20261221-eng; 5 changed functions
    compiled without the profile). Committed 8413a05; the setup-files remade from it (setup-files-fob-1.0-r2, log
    work\logs\slim-assets-1.0-r2.log). make_slim_assets still warns that no DLSS / FSR 3.1 DLLs are beside the
    engine: expected for 1.0.
- **Later**: find FoB's camera, set it in 0023, TEMPORAL_UPSCALERS = True, the SDKs back in deps\.

## Before 1.0 (kept up to date)

(2026-12-21: the player confirmed Vampire Vision, staking brightness and the lights through walls fixed for a while,
and all the cheats and F2 rows good: those items are off the list. The portable folder was last updated 2026-12-21
20:24, saves backed up to work\portable-saves-backup\20261221-202459.)

1. Setup for Festival of Blood: first draft done and a whole install tested in a clean folder (above). Left:
   - (done 2026-12-20) LLVM's real LICENSE.TXT in the assets; keep work\setup-dl\llvm-license\LICENSE.TXT for the
     next make_slim_assets.py run (--llvm-license);
   - (done 2026-12-21, see "PGO for Festival of Blood") FoB PGO profiles, in the setup-files of
     C:\ClaudeCode\IFoB\work\setup-files-fob-1.0 (release tag "v1.0"; tools\slim_assets.json rewritten). Train again
     only if the game module or engine changes a lot: functions changed since the profile compile without it;
   - DLSS / FSR 3.1: hidden for 1.0, no DLLs shipped (section above, 2026-12-22). The setup-files remade from
     8413a05: C:\ClaudeCode\IFoB\work\setup-files-fob-1.0-r2 (engine kit 8413a05fa6ba; engine zip 7,027,248
     bytes, F6DDD9F1...; LLVM, Python, module profile and module layout as before), manifest in
     tools\slim_assets.json. These are the files to attach to the v1.0 release; setup-files-fob-1.0 is outdated;
   - the setup-files remade after ANY engine change (engine\: the renderer, libs\game hooks, ...): the engine is
     prebuilt in them, so slim_assets.json's SHA-256 changes. Lift / module-side changes and tools\ scripts need no
     new assets; Setup.exe itself is rebuilt (build.cmd, seconds) only when tools\setup_exe\ changes;
   - the player tests Install in the wizard's own window on a separate PC, shortly before 1.0 (also the first whole
     install with the PGO assets of setup-files-fob-1.0);
   - (done 2026-12-21) README setup guide.
2. inFAMOUS 2 leftovers: removed (above), except README.md and the Linux / full-zip / updater paths listed there.
3. GitHub: github.com/Kenny72/infamous-festival-of-blood-port, created 2026-12-21, PRIVATE until the README is ready
   (empty; git remote "origin"; inFAMOUS 2's stays as "infamous2-upstream"). The first push is one fresh commit on
   a new "main" (an orphan branch: no inFAMOUS 2 history, the user's choice), commit email GitHub's noreply. Done:
   the repo name in Setup (Util.Repo), slim_tools.ps1 SlimRepo, sony_files.py REPO, recomplauncher.json "repo";
   LICENSE has "RedKenny (inFAMOUS: Festival of Blood port)" under Sami Enazi's line. First commit 993786d "Version
   1.0" pushed 2026-12-21 (main, the repo's default branch; inFAMOUS 2's local main renamed infamous2-main, the old
   work branch fob/phase2-retarget kept locally; neither pushed). Left out (.gitignore, kept on disk): inFAMOUS 2's
   screenshots (docs/*.jpg|png, base/docs/screenshots) and shader cache (assets/pipelines). GitHub warned of one
   file over 50 MB (engine/tests/conformance/ppu/golden/ppu_conform.*.txt, 59 MB; the limit is 100 MB). README
   done (2026-12-21/22, pushed; the player's own edits on GitHub too): version 1.0; no Linux / Steam Deck, mods,
   RPCS3 performance, How it works or images; an AI disclosure; DLSS / FSR in the credits only; the RecompLauncher
   install hidden in an HTML comment until RecompLauncher approves the port; the release's Setup.exe install; what
   is needed (the USA PSN copy as .pkg or NPUA80657 folder, and the .rap); Bug Reports; credits led by Sami Enazi
   (repo, PayPal) with a note that they are inherited from his port. Left: the v1.0 release (Setup.exe and the
   setup-files-fob-1.0 assets attached, tag exactly "v1.0"), then public.
   Found on the way: an in-place update by a newer Setup.exe still calls inFAMOUS 2's removed updater (setup.ps1
   -Update / run_steps.ps1 -Do update); the README tells release players to install a new release into a new folder
   and copy game\gamedata and settings.ini. A working update path: before or after 1.0, the player's call.
4. Updates & About page: done 2026-12-21: a "GitHub repository" button (above "Original project"); the lines
   "inFAMOUS: Festival of Blood PC port by RedKenny", "Based on the inFAMOUS 2 PC port by Sami Enazi (MIT License)".
5. Credits for 1.0: done in the README (2026-12-21): the inFAMOUS 2 port and its contributors, ps3recomp, the
   port base, the SPU natives, SIMDe, the library, LLVM, Python and font notices. Testers: none named yet.
6. The user's play-through logs: freezes, hitches, visual bugs.
7. Once public: the player's fresh-folder test, Setup to launch (and on the separate PC); then the port into
   RecompLauncher's catalog (recomplauncher.json is ready: its "repo" set).
8. Later (after 1.0): Discord Rich Presence (needs a Discord application), Mods, a Linux build, the EU PSN version.
9. Reminder (not a release item): delete the Setup test install C:\ClaudeCode\IFoB\setup-test (~16 GB: a game copy, a build, a save
   copy) when the player says so; and C:\ClaudeCode\IFoB\work\setup-dl, setup-files-fob when the assets are remade.
