# Festival of Blood Installer.exe: one Install button

(The program was called Setup.exe up to version 1.2, and this page still calls it that for short.)

`Setup.exe` is the beginner's way in: one window, one big **Install** button, one progress bar, then
**Play**. It wraps the repo's own PowerShell setup and does not redo it.

What Install does, in order. It asks nothing it can find out itself:

1. **The port's files.** If Setup.exe was downloaded on its own (no `tools\setup_common.ps1` beside it), it
   downloads the port from GitHub as one ZIP file, with no git: the port at the newest commit of `main`,
   with the engine (`engine\`) and the port base (`base\`) in it.

   It goes into a folder next to Setup.exe (else `%LOCALAPPDATA%\FestivalOfBlood-port`), about 40 MB. Then
   Setup.exe copies itself in.
2. **The game, and RPCS3 if it is there.** RPCS3 is optional:
   - the game: `--disc` (or `--game`), the `game\disc` of an earlier install, RPCS3's game list; else the window
     asks for the `NPUA80657` folder or the `.pkg`
   - the license (`.rap`): next to the game or in RPCS3's `exdata`; else the window asks for it
   - RPCS3 (looked for: the saved choice, a running RPCS3, next to Setup.exe, the user's Desktop, Downloads
     and Documents, Program Files, the top of each drive): its firmware files are copied instead of downloaded
   - without RPCS3, `tools\setup_build.ps1` downloads the PS3 system software 4.93 (197 MB, of which three modules
     are kept) from Sony's own servers (`tools\sony_files.py`) and unpacks it with `tools\ps3tool.py`, which also
     decrypts the EBOOT and the three modules (`tools\decrypt.ps1`: ps3tool first, RPCS3 when ps3tool cannot)
3. **The checks** of `tools\setup_common.ps1`. A one-line reason appears only for what the player must
   fix: a PC that can't run the port, a folder that isn't the game, or a missing license.
4. **The build:** `tools\setup_build.ps1 -Cleanup`. It gets the port's tools (`tools\slim_tools.ps1`, about 50 MB,
   listed with their SHA-256 in `tools\slim_assets.json`): from `setup-files\` when the port came as the release's
   zip, else from this repository's releases. They are the prebuilt engine with the game's profile, clang + lld 22.1.8 and
   an embeddable Python 3.13. Nothing is installed and no admin rights are needed. Then it translates the player's own
   EBOOT, compiles it into the game module beside the engine and deletes the build's leftovers
   (`tools\setup_cleanup.ps1`).
5. **Play.**

## The optimised build

The game module is compiled with a profile (PGO) that was made once on the port's own PC and is shipped inside the
engine's zip, so every install gets the optimised build and nothing plays by itself during Setup. Training on the
player's own PC (`--pgo`, `setup_build.ps1 -Pgo`, `tools\pgo_train.ps1`) is inFAMOUS 2's older way and is not used here.

**Updating:** run the newest `Setup.exe`, either in the game folder or next to it, and press Install
(or "Update to the latest version" under Play). On a folder that already has the port, Install:

1. **Backs up** the saves (`game\gamedata\dev_hdd0\home\00000001\savedata`), `input.toml`,
   `config.local.json` and the game as it is (exe + `SDL3.dll`, or an older one's `SDL2.dll`). They go to
   `%LOCALAPPDATA%\FestivalOfBlood-port\save-backups\<time>\`, not `%TEMP%`, and the newest 3 are kept.
2. **Gets the newest code.** It asks GitHub (1 API call) and downloads only if the port commit differs
   from `port-version.txt`.
   - The port's own files are overwritten in place and nothing is deleted. `game\`, `work\`, `play\`
     and the other player and build folders are never written, and nothing is written through a
     link (`game\disc` can be one).
   - `engine\` and `base\` are replaced whole (a file deleted upstream must not stay behind: the
     engine's CMake builds every file in its folders): set aside first, and never when a link is
     inside them.
   - A git clone is left to `git pull`.
3. **Builds** with the normal flow.
4. **Restores, built or not.** If the new game was not built, the old exe and its SDL DLL go back, so
   the player can always play. The saves are copied back: missing ones are added and older ones
   overwritten, but a save newer than the backup stays.

**Details** (bottom left) shows the log, which is also written to `work\setup.log`. After a
failure, **Copy log** copies it for a bug report (also written to `%TEMP%\FestivalOfBlood-port-setup-failed.log`).
A bug in Setup itself (an exception it did not expect) is said with its type and where it happened
("Setup ran into a bug (NullReferenceException in ...)"), and its whole stack trace goes into the log;
one that ends the window writes `%TEMP%\FestivalOfBlood-port-setup-crash.log` (GitHub #169).

## Build it

Run `tools\setup_exe\build.cmd` (double-click works). It uses the C# compiler that ships with
Windows (`%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe`, .NET Framework 4.5+) and writes
`Festival of Blood Installer.exe` to the repo root, with `tools\setup.ico` as its icon. That compiler is C# 5: no `$""`, no
`=>` members, no `?.` and no `nameof`. The exe carries full version information (the `[assembly: ...]` lines
at the top of `SetupWizard.cs`: keep the version in step with the release) and the manifest
`setup.manifest` (runs as the player, never as admin; Windows 10/11; DPI aware). It is not packed or
obfuscated.

Setup runs the port's scripts with `powershell -NoProfile -ExecutionPolicy RemoteSigned -File <script>`
(no inline `-Command` code): `tools\setup_checks.ps1` for the checks, `tools\setup_build.ps1` for the build
and `tools\play_fob.ps1` for Play. The policy is this process's only, so it also works on a PC left at Windows'
default (Restricted). The files Setup downloads and unpacks itself carry no "downloaded from the internet"
mark. A release ZIP downloaded with a browser and unpacked with Explorer does carry the mark, which
RemoteSigned refuses: Setup then stops at the checks and says how to unblock the ZIP (Properties > Unblock),
exit code 83 under `--prepare`.

`Setup.exe` is not committed: it is attached to a GitHub Release (see the next section).

GitHub Actions builds it the same way: `.github/workflows/setup-exe.yml` runs `build.cmd` on GitHub's own Windows
machine for every change to these files, and keeps the exe as the run's artifact.

## Releases

Setup.exe is **not code-signed** (signing a program costs money). Windows SmartScreen or an antivirus may warn
about a new, unsigned file: the README's FAQ says what to click and links the release's VirusTotal scan.

1. Set the version at the top of `SetupWizard.cs` (the three `[assembly: ...Version]` lines) and in
   `setup.manifest`. Commit and push `main`.
2. Build it: `tools\setup_exe\build.cmd`, and put its size and SHA-256 under "setup" in `tools/slim_assets.json`.
3. The zip (the exe is not in it):

   ```
   tools\make_release_zip.ps1 -Version <version> -ToolsFrom <folder with the tool files>
   ```

4. Publish the release on GitHub (tag `v<version>`) with that exe, named `FestivalOfBlood-Installer.exe` (GitHub
   turns spaces into dots), and that zip. A tool file of
   `tools/slim_assets.json` goes with it only when it changed (each entry names the release it is on).

## One program, three names

In the port's folder this program is `Festival of Blood Installer.exe`, and `tools\shortcut.ps1` (`New-PortPrograms`)
puts two copies of it beside that. Started without any
switch, the program goes by its file name: `Festival of Blood.exe` starts the game and stays until it ends, `Festival of
Blood Launcher.exe` opens the launcher, and any other name is Setup. An update removes a Setup.exe of 1.2. Before the game is built, all three are Setup.

## Test switches

| Switch | What it does |
|---|---|
| `--test-build` | press Install right away |
| `--rpcs3 <folder>`, `--disc <folder>` (or `--game <folder>`) | use these instead of looking |
| `--no-rpcs3` (or `PORT_SETUP_NO_RPCS3=1`) | do not look for RPCS3 nor use it: everything from Sony's servers and ps3tool |
| `--folder <folder>` | where a downloaded-alone Setup.exe puts the port |
| `--desktop-shortcut` / `--no-shortcut` | "Put a shortcut on the desktop" starts ticked / unticked (else: ticked only when this install has one) |
| `--no-cleanup` | keep the build tools and files afterwards |
| `--exit-when-done` | close after the build. The exit code is 0 for built, 1 for stopped and 2 for closed early. |
| `--page done` / `--page ask` | show the Play screen / the "Where is your game folder?" dialog (for screenshots) |
| `--page working` / `--page failed` | show the build screen (step, bar, time left) / the failed screen, with made-up text; nothing runs (for screenshots) |
| `PORT_SETUP_SCALE=1.25` (environment) | draw Setup and the launcher as at that Windows display scaling (still fitted to the screen), to check the 125% / 150% layouts |
| `PORT_LAUNCHER_PAGE=3` (environment) | the launcher opens on that settings page (0 = the first), for screenshots |
| `--launcher [--folder <port folder>]` | the game launcher (`Launcher.cs`; `Festival of Blood Launcher.exe` and the desktop shortcut open it) for that folder or Setup.exe's own; the wizard when the game is not built there. It shows no pictures; an older version's `work\launcher_art` (art it took from the game's videos) is deleted at its start |
| `--test-fail-build` | make the build fail on purpose at step 2 (no license flag), to check that the old game and the saves come back |
| `PORT_SETUP_API`, `PORT_SETUP_CODELOAD` (environment) | a stand-in for `https://api.github.com` and `https://codeload.github.com` (e.g. `http://127.0.0.1:8765`), to test the download and the update with a local copy of a commit |
| `PORT_SETUP_TEST_THROW=update` / `api` (environment) | a NullReferenceException in the update's download (`update`) or in the question to GitHub (`api`), to check how Setup reports a bug of its own |

## RecompLauncher: `--prepare` and `--play`

[RecompLauncher](https://recomplauncher.com) installs the port from the release's
`FestivalOfBlood-port-v<version>-Windows-x64.zip` (made by `tools\make_release_zip.ps1`: the port at the release's
commit, with `engine\` and `base\`, the tools in `setup-files\`, and `port-version.txt`, `recomplauncher.json` and
the two starters of `tools\rl_zip\` at the top). None of the three programs is in that zip: `recomplauncher.json` runs
`RecompLauncher.cmd`, which runs the script `tools\recomplauncher.ps1` with the same `--prepare` and `--play` as below,
the same lines, logs and exit codes (a change here belongs in both). `Play Festival of Blood.cmd` starts the
built game without RecompLauncher. The programs' own switches, both without a window:

- `Setup.exe --prepare --disc <game folder> [--rpcs3 <folder>]` (`--game` works as well as `--disc`) is the launcher's setup step, after the player
  picks their game folder. It does what Install does after the download:
  - finds RPCS3 the same way (optional; `--no-rpcs3`)
  - runs the same checks
  - backs up an existing game and its saves
  - runs `tools\setup_build.ps1 -Cleanup` (no desktop shortcut)

  It prints `progress <0..1> <text>` lines, writes the whole log to `play\setup.log`, and after a build writes
  `work\launcher-built.txt` (a copy of `port-version.txt`) and `work\launcher-built-with.txt` (the copy and the
  options it was built from; recomplauncher.json's `prepare.done`). Both are removed before a build starts.
  - Every switch with a file also takes the launcher's one-argument form: `--game=<path>`, `--rap=<file>`,
    (recomplauncher.json passes optional files that way, so an empty one is left out whole).
  - No `--game`: the game this folder keeps (`game\disc`, which the build copies in), as `--update` does.
    RecompLauncher runs the step that way when the player's copy is gone (`keeps_copy`).
  - Built already from this port version, this copy (or the kept one) and the same `--pgo`: it prints
    `progress 1 Already built` and ends with 0 (the launcher runs the step after every update and when an option
    changes).
  - A wrong pick prints `wrong-input <id> <reason>` before it stops (`game` for codes 71/72, `rap` for 85, `firmware` for 86): RecompLauncher's setup screen goes back to that row.
- `Setup.exe --play [play_fob.ps1's options]` is the launcher's Play button. It runs `tools\play_fob.ps1` without a
  console window, and adds `-Fullscreen` when `RECOMPLAUNCHER_MODE` is `bigpicture`. play_fob.ps1's lines go to
  `play\launcher.log`, followed by the last 150 lines of the session's `stderr.log`. It ends with the game's own
  exit code (0 for a normal quit). If the port was updated after the game was built, the log says so.
- Started by RecompLauncher (`RECOMPLAUNCHER=1`) with no switch (the player skipped its Easy Setup), the window's
  Update / Repair only builds: it downloads nothing, since the launcher installs every release itself.
- `--dry-run` with either one does everything up to the build or the start, then stops. Nothing is built or
  started. Setup.exe has no console, so pipe it to see the lines: `Setup.exe --prepare --dry-run --disc <folder> | more`.

The updater (F2 > Update in the game, `tools\update_check.ps1`, which builds its own Setup.exe from
`tools\setup_exe` into `work\update\setup` with the same compiler as build.cmd):

- `Setup.exe --update --folder <port folder> [--to v0.5.1] [--disc <game folder>] [--rpcs3 <folder>]` opens the
  window and does at once what "Update to the latest version" does: saves backed up, the newest port over the
  folder, the build, the saves reapplied; the last line says "Updated to v0.5.1", then Play. One Setup per
  port folder (the lock is the folder's, wherever this Setup.exe is).
- `--update --no-window [--dry-run] [--pgo]`: the same without a window (tests, scripts), its log in `play\update.log`,
  `--prepare`'s progress lines and exit codes; `--dry-run` downloads and checks, then stops before the build.
  The game folder is `--disc`, else the `game\disc` link.
- An update keeps the time of every port, engine and port-base file that did not change, and gives a changed
  one the current time (a ZIP's times are the commit's), so the build files Setup keeps rebuild only what changed.

Both put themselves in a job object that Windows closes with them. When the launcher stops Setup.exe, the
build or the game stops too. Exit codes (`recomplauncher.json`'s `exit_codes` has the player's message for each):

| Code | Meaning |
|---|---|
| 69 | Setup is already running in this folder |
| 70 | the port's files are not next to Setup.exe |
| 71 | no game there: not a title folder (`PARAM.SFO` + `USRDIR\EBOOT.BIN`) or a `.pkg` |
| 72 | not a supported copy (only NPUA80657 01.00 is) |
| 73 | (not used since RPCS3 became optional) |
| 74 | (not used since RPCS3 became optional) |
| 75 | the PS3 firmware files are missing |
| 76 | (not used since RPCS3 became optional) |
| 77 | this PC can't run the port (64-bit Windows, SSE4.2, Vulkan) |
| 78 | the port's folder is on a network drive |
| 79 | the checks or the build failed (`play\setup.log`) |
| 80 | `--play`: the game is not built yet |
| 82 | `--play`: play_fob.ps1 could not run |
| 83 | Windows marked the port's scripts as downloaded from the internet (a ZIP unpacked without Unblock) |
| 85 | the license (`.rap`) is missing |
| 86 | `--firmware`: not the PS3 system software 4.93 |

## Known limits

- Setup.exe is not code-signed (see *Releases*), so Windows SmartScreen says "Windows protected your
  PC" on the first start. Click **More info**, then **Run anyway**. A few machine-learning virus scanners on
  VirusTotal flagged v0.4.1's unsigned exe (false positives).
- The port's folder must be on a local NTFS (or ReFS) drive, because the game's two folders are
  joined by a junction while it runs. FAT32/exFAT drives (USB sticks, many external disks) and network drives can't hold
  one; Windows then fails with only "Incorrect function" (GitHub issue #2). So a downloaded-alone
  Setup.exe on such a drive installs into `%LOCALAPPDATA%\FestivalOfBlood-port` instead and says so in the log.
  The checks (`Get-SetupChecks`) stop with a plain reason when the folder was chosen by hand (`--folder`,
  or Setup.cmd in such a folder). A game folder on a network drive is refused the same way.
- The first build downloads about 50 MB of tools (none from the release's zip) and 197 MB from Sony. The tools and the build
  files stay so an update builds only what changed. `--prepare` (RecompLauncher) deletes them.
- GitHub's API answers 60 questions an hour per network without a sign-in. Setup asks 3 per download.
- Only one Setup runs per folder at a time.
