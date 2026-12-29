# make_portable.ps1 - one folder with everything a launch needs, to copy to another PC for testing:
#   portable\
#     bin\FestivalOfBlood.exe        double-click to play (it sets itself up through tools\play_fob.ps1)
#     settings-fob.ini               the settings menu's file (copied from the project, if there is one)
#     bin\                           the build: FestivalOfBlood.exe, FestivalOfBloodGame.dll, SDL3.dll, EBOOT.elf
#     game\                          the game's files (disc, dev_hdd0, dev_flash) and the saves (gamedata)
#     tools\                         the launcher and its report scripts
#     logs\<time>\                   each session's logs (copy these back for a report)
# Game files and builds: never in git (portable\ is in .gitignore). Run it again after a rebuild: only changed files
# are copied (robocopy). The game's files are kept once: the second place the game looks for them
# (game\dev_hdd0\game\NPUA80657, the same files as game\disc\PS3_GAME) is a link play_fob.ps1 makes at launch and
# takes away when the game ends, so copying the folder never copies them twice.
#   powershell -File tools\make_portable.ps1                 (to .\portable)
#   powershell -File tools\make_portable.ps1 -Out D:\FoB     (anywhere)
#   ... -NoSaves                                             (without game\gamedata: a new game on the other PC)
#   ... -Build work\port\build-cpu                          (another build than work\port\build)
param([string]$Out = "", [switch]$NoSaves, [string]$Build = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $Out) { $Out = Join-Path $root "portable" }
$build = $(if ($Build) { (Resolve-Path -LiteralPath $Build).Path } else { Join-Path $root "work\port\build" })
$need = @((Join-Path $build "FestivalOfBlood.exe"), (Join-Path $build "FestivalOfBloodGame.dll"), (Join-Path $build "SDL3.dll"),
          (Join-Path $root "work\EBOOT.elf"), (Join-Path $root "game\disc\PS3_GAME\USRDIR"))
foreach ($p in $need) { if (-not (Test-Path -LiteralPath $p)) { throw "missing: $p (build first: tools\rebuild_win.py)" } }

function Copy-Tree([string]$from, [string]$to, [string[]]$more) {
    # /E sub-folders, /XJ no links followed (each place below is copied from where its files really are),
    # /R:1 /W:1 no long retries; robocopy's exit codes below 8 are success
    & robocopy $from $to /E /XJ /R:1 /W:1 /NFL /NDL /NJH /NJS /NP @more | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed ($LASTEXITCODE): $from -> $to" }
}
New-Item -ItemType Directory -Force $Out | Out-Null
"Making $Out"

# the build
$bin = Join-Path $Out "bin"
New-Item -ItemType Directory -Force $bin | Out-Null
# (the .pdb files: tools\hitch_stacks.py names the functions in the session report's worst freezes)
foreach ($f in "FestivalOfBlood.exe", "FestivalOfBloodGame.dll", "SDL3.dll", "FestivalOfBlood.pdb", "FestivalOfBloodGame.pdb") { Copy-Item -LiteralPath (Join-Path $build $f) -Destination $bin -Force }
# the upscalers beside the exe, each with its license (rebuild_win.py ENGINE_FILES), where the build has them
foreach ($f in "nvngx_dlss.dll", "nvngx_dlss_LICENSE.txt", "amd_fidelityfx_loader_vk.dll", "amd_fidelityfx_upscaler_vk.dll", "amd_fidelityfx_LICENSE.md",
               "libxess.dll", "libxess_LICENSE.txt", "libxess_third-party-programs.txt") {
    if (Test-Path -LiteralPath (Join-Path $build $f)) { Copy-Item -LiteralPath (Join-Path $build $f) -Destination $bin -Force }
}
Copy-Item -LiteralPath (Join-Path $root "work\EBOOT.elf") -Destination $bin -Force
"  bin: the build"

# the game's files: the disc folder from where it really is (game\disc\PS3_GAME is a link), the rest as it is
$g = Join-Path $root "game"; $og = Join-Path $Out "game"
$disc = (Get-Item -LiteralPath (Join-Path $g "disc\PS3_GAME")).Target
$discSrc = $(if ($disc) { @($disc)[0] } else { Join-Path $g "disc\PS3_GAME" })
"  game\disc\PS3_GAME (from $discSrc; the first time takes a few minutes)"
Copy-Tree $discSrc (Join-Path $og "disc\PS3_GAME") @()
Get-ChildItem -LiteralPath (Join-Path $g "disc") -Directory | Where-Object { $_.Name -ne "PS3_GAME" } |
    ForEach-Object { Copy-Tree $_.FullName (Join-Path $og ("disc\" + $_.Name)) @() }
"  game\dev_hdd0, game\dev_flash"
Copy-Tree (Join-Path $g "dev_hdd0") (Join-Path $og "dev_hdd0") @()   # (the NPUA80657 link is left out: /XJ)
Copy-Tree (Join-Path $g "dev_flash") (Join-Path $og "dev_flash") @()
# the saves the first time only (as settings-fob.ini): an update never writes over the portable folder's own saves,
# which the other PC has been playing on (2026-12-20)
$haveSaves = @(Get-ChildItem -LiteralPath (Join-Path $og "gamedata") -Recurse -File -ErrorAction SilentlyContinue).Count -gt 0
if ($haveSaves) { "  game\gamedata: the portable folder's own saves, kept" }
elseif (-not $NoSaves -and (Test-Path -LiteralPath (Join-Path $g "gamedata"))) {
    "  game\gamedata (your saves, the first time only)"
    Copy-Tree (Join-Path $g "gamedata") (Join-Path $og "gamedata") @()
} else { New-Item -ItemType Directory -Force (Join-Path $og "gamedata") | Out-Null }

# the menu's fonts (assets\fonts: Noto Sans, SIL Open Font License; the exe looks for assets\fonts above it)
Copy-Tree (Join-Path $root "assets\fonts") (Join-Path $Out "assets\fonts") @()
"  assets\fonts (the menu's font)"
# the menu's and the launcher's languages
Copy-Tree (Join-Path $root "assets\lang") (Join-Path $Out "assets\lang") @()
"  assets\lang (the languages of the menu and the launcher)"
# the launcher
$ot = Join-Path $Out "tools"
New-Item -ItemType Directory -Force $ot | Out-Null
foreach ($f in "play_fob.ps1", "setting_defaults.txt", "fob_sysinfo.ps1", "window_shot.ps1", "playlog_report.py", "hitch_stacks.py") {
    if (Test-Path -LiteralPath (Join-Path $PSScriptRoot $f)) { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination $ot -Force }
}
$ini = Join-Path $root "settings-fob.ini"
if ((Test-Path -LiteralPath $ini) -and -not (Test-Path -LiteralPath (Join-Path $Out "settings-fob.ini"))) {
    Copy-Item -LiteralPath $ini -Destination $Out   # once: the other PC's own settings are kept after that
    "  settings-fob.ini (your settings, the first time only)"
}
$toml = Join-Path $root "input.toml"
if ((Test-Path -LiteralPath $toml) -and -not (Test-Path -LiteralPath (Join-Path $bin "input.toml"))) { Copy-Item -LiteralPath $toml -Destination $bin }
# no .cmd any more (2026-12-22): bin\FestivalOfBlood.exe starts by itself; an older folder's .cmd is taken away
$oldCmd = Join-Path $Out "Play Festival of Blood.cmd"
if (Test-Path -LiteralPath $oldCmd) { Remove-Item -LiteralPath $oldCmd -Force }
@'
inFAMOUS: Festival of Blood - test build (not for sharing: it holds the game's files)

Play: double-click bin\FestivalOfBlood.exe. Settings: F2 in game (saved in settings-fob.ini).
Logs: each session writes logs\<date-time>\ (system.txt, stderr.log, summary.txt, ...). Copy that folder back
for a report; it holds no user or computer names.
Saves: game\gamedata.
Needs: Windows 10/11 x64 and a Vulkan graphics driver. The window uses a Vulkan swapchain, except on AMD cards
(GDI there, for a driver's black-window problem). If the window stays black, run this in the folder (PowerShell):
  powershell -ExecutionPolicy Bypass -File tools\play_fob.ps1 -GdiPresent
and to force the swapchain on an AMD card: -VulkanPresent instead.
'@ | Set-Content -LiteralPath (Join-Path $Out "README.txt") -Encoding ascii
$size = (Get-ChildItem -LiteralPath $Out -Recurse -File -Attributes !ReparsePoint | Measure-Object Length -Sum).Sum
"Done: {0:N1} GB in {1}" -f ($size / 1GB), $Out
