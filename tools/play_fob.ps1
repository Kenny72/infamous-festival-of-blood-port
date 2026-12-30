# play_fob.ps1 - start the Festival of Blood build (work\port\build\FestivalOfBlood.exe, or bin\ in the portable folder).
#
# Festival of Blood's own start script (inFAMOUS 2's tools\play.ps1, with its disc layout, psarc checks and default
# hooks, is gone): Setup.exe --play / --launcher (the desktop shortcut) start it, and FestivalOfBlood.exe started with no
# arguments (a double-click, the port folder's Festival of Blood.exe, Steam, Playnite) runs it hidden as
# -Attach <its pid> -EnvFile <file> (patches/port 0024, main.cpp bare_start): everything below runs the same, but the
# game is not started here: its variables, the ELF and its log files go to the file, it takes them, and this script
# watches it as it watches a game it starts (threads.tsv, memory.tsv, summary.txt). It passes the engine's generic settings plus the two SPU jobs moved to the GPU, retargeted
# to Festival of Blood: the light pass and SSAO, ~13 -> ~33 fps in the bar scene.
# -SpuLighting keeps both on the SPUs (slower; the reference look).
#
# The game's files (made once, see PHASE1_FINDINGS.md):
#   game\dev_hdd0\game\NPUA80657   the unpacked PSN package (a junction to ..\work\NPUA80657)
#   game\disc\PS3_GAME             the same folder, as the boot volume
#   game\dev_hdd0\home\00000001\exdata\<CONTENT_ID>.rap   your license
#
#   powershell -File tools\play_fob.ps1                 play (a window)
#   powershell -File tools\play_fob.ps1 -Seconds 90     a test run: stopped after 90 s
# Logs: work\boot\<time>\, or logs\<time>\ in the portable folder (tools\make_portable.ps1); copy it back for a report
#   system.txt     this PC: Windows, CPU, RAM, GPUs and drivers, every display's mode and refresh, scaling, HAGS,
#                  power plan, RDP, controllers (tools\fob_sysinfo.ps1; no user or computer names)
#   launch.txt     this launcher's switches, the environment it gave the game, the build's files and their dates
#   settings.ini   a copy of the settings file as the game started
#   playlog.tsv    a line a second: fps, frame-time p50/p99/max, slow frames; HITCH lines for frames over 50 ms;
#                  F9 in the game writes a MARK ("that felt bad")
#   threads.tsv    the busiest threads' CPU use every 10 s
#   memory.tsv     every 30 s: the game's RAM (working set, private), handles, threads -- a slow leak over a long
#                  session; summary.txt gives start / peak / end. The [vram] lines in stderr.log (once a minute,
#                  PS3RECOMP_VRAM_LOG): video memory in use, the budget, and what the renderer holds
#   stdout.log / stderr.log   the game's own output (the [display] lines: window, display mode, refresh, aspect)
#   summary.txt    at exit: the run's length and exit code, the play log's summary (tools\playlog_report.py),
#                  and for a crash the Windows error report's module and offset, plus stderr's last lines
#   powershell -File tools\play_fob.ps1 -Seconds 90 -ShotAt 20,45,80   ... with screenshots (work\boot\<time>\shot_<s>.png)
# A variable already set in this shell wins over the defaults below (tools\fob_bench.ps1 -Env uses that).
param(
    [int]$Seconds = 0,
    [string]$ShotAt = "",   # seconds, comma-separated (an int[] arrives as one number through -File)
    [string]$Exe = "",
    [switch]$Verbose,
    [switch]$SpuLighting,
    [switch]$VulkanPresent, # a Vulkan swapchain for the window on any card (default: GDI on AMD cards only, see below)
    [switch]$GdiPresent,    # the window through GDI on any card
    [switch]$ShotReq,       # serve the game's own image on request without -ShotAt (tools\fob_wincheck.ps1)
    [switch]$Fullscreen,    # start in fullscreen (Setup.exe --play adds it in RecompLauncher's Big Picture mode)
    [int]$Attach = 0,       # the game's process id: it started itself with no arguments (see above)
    [string]$EnvFile = ""   # with -Attach: where the game's variables go
)
$ErrorActionPreference = "Stop"
if ($Attach -and -not $EnvFile) { throw "-Attach needs -EnvFile" }
$root = Split-Path -Parent $PSScriptRoot
if ($Attach -and -not $Exe) { $Exe = (Get-Process -Id $Attach).Path }   # the exe that started: the build it is in
$game = Join-Path $root "game"
# the portable folder (tools\make_portable.ps1): the build in bin\, logs in logs\; the project: work\
$portable = Test-Path -LiteralPath (Join-Path $root "bin\FestivalOfBlood.exe")
if (-not $Exe) { $Exe = $(if ($portable) { Join-Path $root "bin\FestivalOfBlood.exe" } else { Join-Path $root "work\port\build\FestivalOfBlood.exe" }) }
$elf = $(if ($portable) { Join-Path $root "bin\EBOOT.elf" } else { Join-Path $root "work\EBOOT.elf" })
# The game looks for its files in two places (game\disc\PS3_GAME, game\dev_hdd0\game\<title ID>): the same files.
# When only one is there (the portable folder keeps them once), the other is made a link to it for this session and
# taken away when the game ends (so copying the folder never copies the game twice).
$madeLink = $null
$discDir = Join-Path $game "disc\PS3_GAME"
# which version it is: the title ID in the copy's PARAM.SFO (the game asks for it too: its languages and folders follow it)
$titleId = "NPUA80657"
foreach ($t in "NPUA80657", "NPEA00322") {
    foreach ($d in $discDir, (Join-Path $game "dev_hdd0\game\$t")) {
        $sfo = Join-Path $d "PARAM.SFO"
        if ((Test-Path -LiteralPath $sfo) -and [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($sfo)).Contains($t)) { $titleId = $t }
    }
}
$hddDir = Join-Path $game "dev_hdd0\game\$titleId"
foreach ($pair in @(@($hddDir, $discDir), @($discDir, $hddDir))) {
    $link, $real = $pair
    if (-not (Test-Path -LiteralPath $link) -and (Test-Path -LiteralPath (Join-Path $real "USRDIR"))) {
        New-Item -ItemType Directory -Force (Split-Path -Parent $link) | Out-Null
        New-Item -ItemType Junction -Path $link -Target $real | Out-Null
        $madeLink = $link
        break
    }
}
foreach ($p in $Exe, $elf, (Join-Path $game "dev_hdd0\game\$titleId\USRDIR\EBOOT.BIN")) {
    if (-not (Test-Path -LiteralPath $p)) { throw "missing: $p (build first: tools\rebuild_win.py)" }
}
# a folder Setup made: the desktop shortcut again when the folder was moved (tools\shortcut.ps1, work\shortcut.txt)
if (Test-Path -LiteralPath (Join-Path $root "work\shortcut.txt")) { try { . (Join-Path $PSScriptRoot "shortcut.ps1"); Update-PortShortcut $root } catch {} }
$out = Join-Path $root ($(if ($portable) { "logs\" } else { "work\boot\" }) + (Get-Date -Format "yyyyMMdd-HHmmss"))
New-Item -ItemType Directory -Force $out | Out-Null

$vars = @{
    PS3_VFS_ROOT                = "$game\disc"
    PS3_HDD0_ROOT               = "$game\dev_hdd0"
    PS3_DEV_FLASH               = "$game\dev_flash"
    PS3_GAMEDATA_ROOT           = $(if ($env:PS3_GAMEDATA_ROOT) { $env:PS3_GAMEDATA_ROOT } else { "$game\gamedata" })   # saves; fob_drive.ps1 sets its own
    PS3_TITLE                   = "inFAMOUS: Festival of Blood"
    GCM_SEMA_ACQUIRE            = "1"
    GCM_SEMA_ACQUIRE_MS         = "200"
    GCM_PARK_GRACE_MS           = "1000"
    PS3RECOMP_VK_WINDOW         = "1"
    PS3RECOMP_VK_GUEST_PROGRAMS = "1"
    PS3_VERBOSE                 = $(if ($Verbose) { "1" } else { "0" })
    # the settings file: settings-fob.ini where there is one (the project, the portable folder), else settings.ini (a
    # folder Setup made: the launcher, Setup.exe --launcher, edits that one)
    PS3_OVERLAY_INI             = $(if (Test-Path -LiteralPath (Join-Path $root "settings-fob.ini")) { Join-Path $root "settings-fob.ini" } else { Join-Path $root "settings.ini" })
    # the port's own defaults, below the settings file: 1080p (the engine's is 720p). The engine still starts small
    # graphics cards at 720p by itself (vk_overlay_lowend.inc). tools\check_settings_parity.py reads this line.
    PS3_OVERLAY_DEFAULTS        = ("PS3RECOMP_RENDER_SCALE=1.5")
    SDL_GAMECONTROLLER_USE_BUTTON_LABELS = "0"
    # the game's own last image on request (tools\window_shot.ps1), test runs only: it makes the swapchain readable
    # (TRANSFER_SRC), and with that usage AMD's Windows driver shows a black window (2026-12-19, RX 580, 26.11.2)
    PS3RECOMP_SHOT_REQ          = $(if ($ShotAt -or $ShotReq) { Join-Path $out "shotreq" } else { "" })
    # the SPU light job (jobmod_faff3c1dc9a7, image 226) and SSAO job (image 225) on the GPU: gpu_light.c / gpu_ssao.c
    PS3RECOMP_ENG_GPU_LIGHT     = $(if ($SpuLighting) { "" } else { "07000B80:07384B80" })
    PS3RECOMP_ENG_GPU_SSAO      = $(if ($SpuLighting) { "" } else { "0F800000" })
    # the window's frames through GDI (engine/libs/video/vk_gdi_present.inc): on the RX 580 / Adrenalin 26.11.2 PC no
    # windowed Vulkan swapchain is ever shown (black window); capped at the display's refresh, as FIFO was
    # "auto" (2026-12-19): GDI on AMD cards only; NVIDIA and others get a real swapchain (the RTX 4080 log ran GDI fine,
    # but a swapchain costs no readback). The GDI images follow the window's size since then (no 720p stretch).
    PS3RECOMP_VK_PRESENT_GDI    = $(if ($VulkanPresent) { "" } elseif ($GdiPresent) { "1" } else { "auto" })
    # the session's frame record (engine: rsx_vulkan_backend.c, PS3RECOMP_PLAYLOG), light enough to leave on
    PS3RECOMP_PLAYLOG           = (Join-Path $out "playlog.tsv")
    # video memory once a minute ([vram] in stderr.log): growth over a long session (vk_vram.inc)
    PS3RECOMP_VRAM_LOG          = "60"
}

if ($Fullscreen) { $vars["PS3RECOMP_VK_FULLSCREEN"] = "1" }
# [autopreset] The game measures this PC and picks the Quality preset (engine vk_overlay_autopreset.inc) only in the
# first session of a new install, and only when no setting was changed: one line of the settings file that is not the
# default (RecompLauncher and our launcher write there too, or the player by hand) and it never runs. The defaults are
# tools\setting_defaults.txt (made from the F2 menu's table). Written into the settings file: "run" until it was done.
function Test-AutoPreset([string]$Ini) {
    $lines = @(if (Test-Path -LiteralPath $Ini) { [IO.File]::ReadAllLines($Ini) })
    $have = [ordered]@{}
    foreach ($l in $lines) { if ($l -match '^\s*([^#;\[=\s][^=]*?)\s*=\s*"?(.*?)"?\s*$') { $have[$Matches[1]] = $Matches[2] } }
    $state = $have["PS3_AUTO_PRESET"]
    if ($state -and $state -ne "run") { return }                       # done, or turned off
    $why = $null
    # a save without a "run" line: a player from an earlier version, or an install that got its files from another one
    if (-not $state -and @(Get-ChildItem -LiteralPath (Join-Path $vars.PS3_GAMEDATA_ROOT "dev_hdd0\home\00000001\savedata") -Directory -ErrorAction SilentlyContinue).Count) { $why = "there are saves already" }
    $def = @{}
    $table = Join-Path $PSScriptRoot "setting_defaults.txt"
    if (Test-Path -LiteralPath $table) { foreach ($l in [IO.File]::ReadAllLines($table)) { if ($l -match '^([^#=]+)=(.*)$') { $def[$Matches[1]] = $Matches[2] } } }
    else { $why = "no list of the defaults" }
    # lines that Setup or this script writes by itself
    $own = "PS3_AUTO_PRESET", "PS3_ENGLISH_AUDIO_OFF", "PS3_DISCORD", "PS3_UPDATE_CHECK", "PS3_HDTEX"
    $inv = [Globalization.CultureInfo]::InvariantCulture; $num = [Globalization.NumberStyles]::Float
    foreach ($k in $have.Keys) {
        if ($why) { break }
        if ($own -contains $k) { continue }
        $v = $have[$k]; $a = 0.0; $b = 0.0
        if (-not $v -or ($def.ContainsKey($k) -and $v -eq $def[$k])) { continue }
        if ($def.ContainsKey($k) -and [double]::TryParse($v, $num, $inv, [ref]$a) -and [double]::TryParse($def[$k], $num, $inv, [ref]$b) -and [Math]::Abs($a - $b) -lt 0.0001) { continue }
        $why = "$k is not at its default"
    }
    $new = $(if ($why) { "done" } else { "run" })
    if ($new -ne $state) {
        $keep = @($lines | Where-Object { $_ -notmatch '^\s*PS3_AUTO_PRESET\s*=' })
        [IO.File]::WriteAllLines($Ini, [string[]]($keep + "PS3_AUTO_PRESET=$new"), (New-Object Text.UTF8Encoding $false))
    }
    if ($why) { "Automatic preset: not used ($why)" } else { "Automatic preset: every setting is at its default, the game measures this PC in the first play" }
}
if ($Seconds -gt 0 -or $ShotAt -or $env:PS3_PAD_FILE) {
    if (-not $env:PS3_AUTO_PRESET) { $vars["PS3_AUTO_PRESET"] = "0" }   # a test run never measures or changes the settings
} else {
    try { Test-AutoPreset $(if ($env:PS3_OVERLAY_INI) { $env:PS3_OVERLAY_INI } else { $vars.PS3_OVERLAY_INI }) } catch { "automatic preset: $($_.Exception.Message)" }
}
# RecompLauncher: a game writes only in its own folder, caches under recompdata\cache (its backups leave those out).
# Everywhere else the shader cache stays in %LOCALAPPDATA%\ps3recomp.
if ($env:RECOMPLAUNCHER -eq "1" -and -not $env:PS3RECOMP_VK_SHADER_CACHE) {
    $vars["PS3RECOMP_VK_SHADER_CACHE"] = Join-Path $(if ($env:RECOMPLAUNCHER_DATA) { $env:RECOMPLAUNCHER_DATA } else { Join-Path $root "recompdata" }) "cache\shader_cache"
}

# (1.3) A language chosen outside the game (RecompLauncher's settings, settings.ini by hand) also turns the game's own
# "only English audio" option off, as the F2 menu and our launcher do (PS3_ENGLISH_AUDIO_OFF, engine
# fob_english_audio.c). Chosen = other than at the end of the last session (work\language.txt), so turning the option
# on again in the game holds.
$langNote = Join-Path $root "work\language.txt"
function Get-ChosenLanguage {
    $f = [Environment]::GetEnvironmentVariable("PS3_OVERLAY_INI"); if (-not $f) { $f = $vars.PS3_OVERLAY_INI }
    $v = @{ PS3_LANG = "auto"; PS3_VOICE_LANG = "same"; PS3_ENGLISH_AUDIO_OFF = "" }
    if (Test-Path -LiteralPath $f) {
        foreach ($l in [IO.File]::ReadAllLines($f)) { if ($l -match '^\s*(PS3_LANG|PS3_VOICE_LANG|PS3_ENGLISH_AUDIO_OFF)\s*=\s*"?([^"]*?)"?\s*$') { $v[$Matches[1]] = $Matches[2] } }
    }
    @{ File = $f; Now = "$($v.PS3_LANG) $($v.PS3_VOICE_LANG)"; Off = $v.PS3_ENGLISH_AUDIO_OFF }
}
if (-not $portable) {
    try {
        $c = Get-ChosenLanguage
        $was = $(if (Test-Path -LiteralPath $langNote) { [IO.File]::ReadAllText($langNote).Trim() } else { $(if ($c.Off) { $c.Now } else { "auto same" }) })
        if ($c.Now -ne $was -and $c.Off -ne "1") {
            $t = $(if (Test-Path -LiteralPath $c.File) { [IO.File]::ReadAllText($c.File) } else { "" })
            $t = [regex]::Replace($t, '(?m)^\s*PS3_ENGLISH_AUDIO_OFF\s*=.*(\r?\n|$)', '')
            if ($t -and -not $t.EndsWith("`n")) { $t += "`r`n" }
            [IO.File]::WriteAllText($c.File, $t + "PS3_ENGLISH_AUDIO_OFF=1`r`n", (New-Object Text.UTF8Encoding $false))
        }
    } catch { "language note: $($_.Exception.Message)" }
}

# The game inherits these (this PowerShell's own environment: gone when it ends). Its output goes straight into the
# two log files as it comes (Start-Process redirects to files): nothing piles up in memory over a long session.
foreach ($k in $vars.Keys) {
    if ($null -ne [Environment]::GetEnvironmentVariable($k) -and ($k -like "PS3RECOMP_ENG_GPU_*" -or $k -eq "PS3RECOMP_VK_PRESENT_GDI" -or $k -eq "PS3_OVERLAY_INI")) { continue }   # set by the caller (tests: a scratch menu file)
    $v = [string]$vars[$k]
    if ($v) { Set-Item -Path "Env:$k" -Value $v } else { Remove-Item -Path "Env:$k" -ErrorAction SilentlyContinue }
}

# --- the session's report files (before the start: the game's own logs follow) ---
try { & (Join-Path $PSScriptRoot "fob_sysinfo.ps1") -Out (Join-Path $out "system.txt") } catch { "system.txt not written: $_" }
$ini = [Environment]::GetEnvironmentVariable("PS3_OVERLAY_INI")
if ($ini -and (Test-Path -LiteralPath $ini)) { Copy-Item -LiteralPath $ini -Destination (Join-Path $out "settings.ini") -ErrorAction SilentlyContinue }
$launch = New-Object System.Collections.Generic.List[string]
$launch.Add(("Started {0:yyyy-MM-dd HH:mm:ss zzz}; switches: Seconds={1} ShotAt='{2}' SpuLighting={3} VulkanPresent={4} GdiPresent={6} Verbose={5}" -f (Get-Date), $Seconds, $ShotAt, [bool]$SpuLighting, [bool]$VulkanPresent, [bool]$Verbose, [bool]$GdiPresent))
foreach ($f in @($Exe, (Join-Path (Split-Path -Parent $Exe) "FestivalOfBloodGame.dll"), $elf)) {
    if (Test-Path -LiteralPath $f) { $i = Get-Item -LiteralPath $f; $launch.Add(("file {0}: {1:N0} bytes, {2:yyyy-MM-dd HH:mm:ss}" -f $i.Name, $i.Length, $i.LastWriteTime)) }
}
$git = Get-Command git -ErrorAction SilentlyContinue
if ($git -and (Test-Path (Join-Path $root ".git"))) {
    $eap = $ErrorActionPreference; $ErrorActionPreference = "Continue"
    try {
        $head = & git -C $root log -1 --format="%h %cd" --date=iso 2>$null; $br = & git -C $root rev-parse --abbrev-ref HEAD 2>$null
        $dirty = @(& git -C $root status --porcelain 2>$null).Count
        $launch.Add("source: branch $br, commit $head, $dirty changed file(s) not committed")
    } catch {} finally { $ErrorActionPreference = $eap }
}
$launch.Add("environment given to the game (PS3*, SDL*, plus anything set before this launcher):")
Get-ChildItem Env: | Where-Object { $_.Name -like "PS3*" -or $_.Name -like "SDL_*" -or $_.Name -like "GCM_*" -or $_.Name -like "RSX_*" } |
    Sort-Object Name | ForEach-Object { $launch.Add(("  {0}={1}" -f $_.Name, $_.Value)) }
[System.IO.File]::WriteAllLines((Join-Path $out "launch.txt"), $launch)

"Starting $Exe"
"Logs: $out"
if ($Attach) {
    # The game waits for this file (main.cpp bare_start): written whole, then renamed into place. It sets these
    # variables, opens its own stdout.log / stderr.log here and goes on in its folder, as a start below would.
    $p = [System.Diagnostics.Process]::GetProcessById($Attach)
    $null = $p.Handle   # held from now on, so its exit code can be read after it ends
    $lines = @(foreach ($k in $vars.Keys) { $v = [Environment]::GetEnvironmentVariable($k); if ($v) { "$k=$v" } })
    $lines += "PS3_START_ELF=$elf", "PS3_START_DIR=$(Split-Path -Parent $Exe)",
              "PS3_START_STDOUT=$(Join-Path $out 'stdout.log')", "PS3_START_STDERR=$(Join-Path $out 'stderr.log')", "END"
    [System.IO.File]::WriteAllLines("$EnvFile.part", [string[]]$lines, (New-Object System.Text.UTF8Encoding $false))
    Move-Item -Force -LiteralPath "$EnvFile.part" -Destination $EnvFile
} else {
    $p = Start-Process -FilePath $Exe -ArgumentList "`"$elf`"" -WorkingDirectory (Split-Path -Parent $Exe) -PassThru `
            -RedirectStandardOutput (Join-Path $out "stdout.log") -RedirectStandardError (Join-Path $out "stderr.log")
    $null = $p.Handle   # keeps the exit code readable after the process ends
}
$t0 = Get-Date
$shots = @($ShotAt -split "[,; ]+" | Where-Object { $_ } | ForEach-Object { [int]$_ } | Sort-Object)
foreach ($s in $shots) {
    $left = $s - ((Get-Date) - $t0).TotalSeconds
    if ($left -gt 0 -and $p.WaitForExit([int]($left * 1000))) { break }
    if ($p.HasExited) { break }
    & (Join-Path $PSScriptRoot "window_shot.ps1") -ProcessId $p.Id -Out (Join-Path $out ("shot_{0:D3}.png" -f $s)) -ReqFile $vars.PS3RECOMP_SHOT_REQ
}
# Wait, sampling the busiest threads' CPU every 10 s (threads.tsv: which thread limits the frame rate).
$tw = [System.IO.StreamWriter]::new((Join-Path $out "threads.tsv"))
$tw.WriteLine("t_s`thost_tid`tcpu_pct")
# memory.tsv every 30 s (RAM in MB; a slow leak shows as a climb that a loading screen does not bring back)
$mw = [System.IO.StreamWriter]::new((Join-Path $out "memory.tsv"))
$mw.WriteLine("t_s`tworking_set_mb`tprivate_mb`tpaged_mb`thandles`tthreads")
$mem = New-Object System.Collections.Generic.List[object]; $memNext = 0
$prev = @{}; $prevT = Get-Date; $killed = $false
while (-not $p.HasExited) {
    $step = 10000
    if ($Seconds -gt 0) {
        $left = $Seconds - ((Get-Date) - $t0).TotalSeconds
        if ($left -le 0) { "Stopping the test run after $Seconds s"; $killed = $true; $p.Kill(); $p.WaitForExit(); break }
        $step = [int][Math]::Min($step, [Math]::Max(1, $left * 1000))
    }
    if ($p.WaitForExit($step)) { break }
    try {
        $p.Refresh(); $now = Get-Date; $wall = ($now - $prevT).TotalMilliseconds; $cur = @{}
        foreach ($th in $p.Threads) { try { $cur[$th.Id] = $th.TotalProcessorTime.TotalMilliseconds } catch {} }
        if ($prev.Count) {
            $ts = [int]($now - $t0).TotalSeconds
            $rows = foreach ($id in $cur.Keys) { [pscustomobject]@{ id = $id; pct = 100.0 * ($cur[$id] - $(if ($prev.ContainsKey($id)) { $prev[$id] } else { 0 })) / $wall } }
            foreach ($r in ($rows | Where-Object { $_.pct -ge 5 } | Sort-Object pct -Descending | Select-Object -First 12)) { $tw.WriteLine(("{0}`t{1}`t{2:F0}" -f $ts, $r.id, $r.pct)) }
            $tw.Flush()
        }
        $prev = $cur; $prevT = $now
        $ms = [int]($now - $t0).TotalSeconds
        if ($ms -ge $memNext) {
            $memNext = $ms + 30
            $r = [pscustomobject]@{ t = $ms; ws = $p.WorkingSet64 / 1MB; pv = $p.PrivateMemorySize64 / 1MB; pg = $p.PagedMemorySize64 / 1MB
                                    h = $p.HandleCount; th = $p.Threads.Count }
            $mem.Add($r)
            $mw.WriteLine(("{0}`t{1:F0}`t{2:F0}`t{3:F0}`t{4}`t{5}" -f $r.t, $r.ws, $r.pv, $r.pg, $r.h, $r.th)); $mw.Flush()
        }
    } catch {}
}
$tw.Close(); $mw.Close()
$t1 = Get-Date
"Exit code: 0x{0:X8}" -f $p.ExitCode

# --- summary.txt: how the run ended, the play log's summary, and for a crash what Windows recorded ---
$sum = New-Object System.Collections.Generic.List[string]
$sum.Add(("Run: {0:N0} s, exit code 0x{1:X8}{2}" -f ($t1 - $t0).TotalSeconds, $p.ExitCode, $(if ($killed) { " (stopped by -Seconds)" } elseif ($p.ExitCode -eq 0) { " (closed normally)" } else { " (ended with an error)" })))
if (-not $killed -and $p.ExitCode -ne 0) {
    $ev = Get-WinEvent -FilterHashtable @{ LogName = "Application"; Id = 1000, 1001, 1002; StartTime = $t0.AddSeconds(-5) } -ErrorAction SilentlyContinue |
        Where-Object { $_.Message -match "FestivalOfBlood" } | Select-Object -First 3
    foreach ($e in @($ev)) { if ($e) { $sum.Add(("Windows event {0} at {1:HH:mm:ss}:" -f $e.Id, $e.TimeCreated)); ($e.Message -split "`r?`n" | Select-Object -First 14) | ForEach-Object { $sum.Add("    $_") } } }
    $sum.Add("stderr's last lines:")
    Get-Content -LiteralPath (Join-Path $out "stderr.log") -Tail 60 -ErrorAction SilentlyContinue | ForEach-Object { $sum.Add("    $_") }
}
if ($mem.Count -ge 2) {
    $m0 = $mem[[Math]::Min(2, $mem.Count - 1)]; $mN = $mem[$mem.Count - 1]
    $pk = $mem | Sort-Object pv -Descending | Select-Object -First 1
    $sum.Add(("Memory (memory.tsv; private MB): {0:F0} at {1} s, peak {2:F0} at {3} s, last {4:F0} at {5} s; handles {6} -> {7}" -f
              $m0.pv, $m0.t, $pk.pv, $pk.t, $mN.pv, $mN.t, $m0.h, $mN.h))
}
$vr = Select-String -LiteralPath (Join-Path $out "stderr.log") -Pattern '^\[vram\] frame \d+: GPU memory \d+ MB, driver: (\d+) MB in use of a (\d+) MB budget.*this backend (\d+) MB' -ErrorAction SilentlyContinue
if ($vr) {
    $vv = @($vr | ForEach-Object { [int]$_.Matches[0].Groups[1].Value }); $vb = @($vr | ForEach-Object { [int]$_.Matches[0].Groups[3].Value })
    $sum.Add(("Video memory ([vram] lines, MB in use of a {0} MB budget): first {1}, peak {2}, last {3}; the renderer's own: first {4}, peak {5}, last {6} ({7} samples)" -f
              $vr[-1].Matches[0].Groups[2].Value, $vv[0], ($vv | Measure-Object -Maximum).Maximum, $vv[-1], $vb[0], ($vb | Measure-Object -Maximum).Maximum, $vb[-1], $vv.Count))
}
$py = $null
foreach ($c in @((Join-Path $root "work\venv\Scripts\python.exe"), "py", "python")) {
    $cmd = Get-Command $c -ErrorAction SilentlyContinue
    if ($cmd) { $eap = $ErrorActionPreference; $ErrorActionPreference = "Continue"; $ok = $false
                try { & $cmd.Source -c "print(1)" 2>$null | Out-Null; $ok = $LASTEXITCODE -eq 0 } catch {} finally { $ErrorActionPreference = $eap }
                if ($ok) { $py = $cmd.Source; break } }
}
if ($py -and (Test-Path -LiteralPath (Join-Path $out "playlog.tsv"))) {
    $cap = 0
    $capLine = Select-String -LiteralPath (Join-Path $out "stderr.log") -Pattern 'frame cap (off|[\d.]+)' -ErrorAction SilentlyContinue | Select-Object -Last 1
    if ($capLine) { $c = $capLine.Matches[0].Groups[1].Value; $cap = $(if ($c -eq 'off') { 0 } else { [double]$c }) }
    $eap = $ErrorActionPreference; $ErrorActionPreference = "Continue"
    try { & $py -I (Join-Path $PSScriptRoot "playlog_report.py") $out --cap ([string]$cap) 2>&1 | Out-Null } catch {} finally { $ErrorActionPreference = $eap }
    $rep = Join-Path $out "summary.txt"
    if (Test-Path -LiteralPath $rep) { $sum.Add(""); $sum.Add("Play log summary (tools\playlog_report.py):"); Get-Content -LiteralPath $rep | ForEach-Object { $sum.Add("    $_") } }
} elseif (-not $py) { $sum.Add("(no Python here: the play log's summary is made later from playlog.tsv)") }
[System.IO.File]::WriteAllLines((Join-Path $out "summary.txt"), $sum)
if ($madeLink) {   # only the link this session made, never a real folder
    $li = Get-Item -LiteralPath $madeLink -ErrorAction SilentlyContinue
    if ($li -and $li.LinkType -eq "Junction") { [System.IO.Directory]::Delete($madeLink, $false) }
}
if (-not $portable) { try { [IO.File]::WriteAllText($langNote, (Get-ChosenLanguage).Now + "`r`n") } catch {} }
# The report's texts without the player's Windows user name (they go into public bug reports), as Setup's own log
# (SetupWizard.cs NoName): both slashes, the whole folder name only.
if ($env:USERPROFILE -and $env:USERPROFILE.Length -gt 3) {
    $me = [regex]::Escape($env:USERPROFILE.TrimEnd('\')) -replace '\\\\', '[\\/]+'
    foreach ($q in @(Get-ChildItem -LiteralPath $out -File | Where-Object { $_.Extension -in ".log", ".txt", ".tsv", ".ini" } | ForEach-Object { $_.FullName })) {
        try {
            $t = [IO.File]::ReadAllText($q)
            $n = [regex]::Replace($t, "$me(?![\w.-])", '%USERPROFILE%', 'IgnoreCase')
            if ($n -ne $t) { [IO.File]::WriteAllText($q, $n, (New-Object Text.UTF8Encoding $false)) }
        } catch { }
    }
}
"Session report: $out"
# the last line, as Setup.exe --play reads it (tools\setup_exe\SetupWizard.cs: the exit code and the session folder)
"Exited (code 0x{0:X8}) after {1} min. Logs: {2}" -f $p.ExitCode, [int]((Get-Date) - $t0).TotalMinutes, $out
