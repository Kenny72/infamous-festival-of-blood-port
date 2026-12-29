# (2026-12-07, work/maps/static-pgo/DESIGN.md) The MODULE profile ships too now: players' Setup never trains. After the
# merge this script writes <Out>-mod.proftext (tools\module_profile.py export: names, control-flow hashes and counts
# only), which goes into the engine zip: make_slim_assets.py ... --module-profile <Out>-mod.proftext. Train on the
# release's final lift (the players' lift is the same, byte for byte). PORT_TRAIN_PGO=0 = no training: the plain
# engine -> work\port\build-rel-eng and no module profile.
# Dev-side PGO training for both halves of the game (inf2-perf, 2026-11-27): the ENGINE profile can go into a
# release's prebuilt engine (PORT_ENGINE_PGO: ours, no game code in it); the MODULE profile (counts only) goes into
# the engine zip since 2026-12-07 (above; before, players trained their own: tools\pgo_train.ps1, now PORT_TRAIN_PGO=1).
#   powershell -File tools\pgo_release.ps1 [-Scenes opening,m06-evolution,...] [-Weights 2,4,...] [-Hold 100]
#                                          [-Out work\pgo\<name>] [-Use engine|both] [-SkipGen] [-SkipTrain] [-SkipUse]
#   Scene "flight" (2026-12-01): the thrusters flight route on a test save (main checkout work\scratch_rtfix\fly-test-1128.steps)
#   1. gen build: rebuild_win.py --only compile with PORT_PGO=gen and PORT_ENGINE_PGO=gen -> work\port\build-gen
#   2. one run per scene with that build (through tools\with_game_lock.ps1; one game at a time):
#      opening = tools\fast_combat.steps (a new game: title, montage, tutorial combat);
#      any other name = a checkpoint save in the main checkout's work\saves\<name>\gamedata (the game plays on from the save, no pad;
#      a copy of the save, the library is never written). The counters are written every 15 s
#      (PS3_PGO_DUMP_AT): the module's to LLVM_PROFILE_FILE, the engine's to PS3_PGO_ENGINE_FILE.
#   3. llvm-profdata merge per binary, <Out>-mod.profdata and <Out>-eng.profdata, each scene weighted so every
#      scene's total counts come out about equal. (specs, 2026-12-07) Default -Weights auto: the weights come from
#      each scene's own counts (llvm-profdata show's "Total count", per binary): weight = 8 x the largest scene's
#      total / this scene's total. Fixed weights (the old way, e.g. -Weights 2,4,4,16,3) were set for one run's
#      lengths; how many frames a scene plays in its fixed seconds follows whatever else the PC is doing, so the
#      mix drifted with the PC's load. Counts do not. One merged profile for both binaries is
#      NOT used: the hot/cold cut comes from the whole profile's totals, and the engine's counts (~3x the
#      module's in the opening) would make the module's game logic look colder.
#   4. use build. -Use engine (the default: what a release ships): PORT_ENGINE_PGO=use:<Out>-eng.profdata only, the
#      module plain -> work\port\build-pgo-eng. Its engine goes into the release's slim assets:
#      python -I tools\make_slim_assets.py --engine-dir work\port\build-pgo-eng --module work\port\build-pgo-eng\FestivalOfBloodGame.dll ...
#      -Use both (dev comparisons): PORT_PGO=use:<Out>-mod.profdata as well -> work\port\build-pgo
# Every run uses a copy of the shader cache (PS3RECOMP_VK_SHADER_CACHE; default work\scratch\vk_cache_run, which
# must exist): never the player's %LOCALAPPDATA% cache.
# Measured (29abb059, 2026-11-27, 13600K, fps runs alternating build by build): engine + module PGO m08 +4.4%, m07
# +12.7%, m04 (not trained) +11.7%; the engine alone m08 +0.5%, m07 +4.5%. Details: the commit adding this file.
# End to end (this script, defaults, 2026-11-27): 15 minutes with an up-to-date build-gen (a fresh one adds a full
# compile); its build-pgo-eng engine at m07 161.0 -> 167.9 fps
# (+4.3%, 1% lows 151.6 -> 159.7, 3 alternating rounds). m08's weight 16 was set for a 66 s training run; in this
# run m08 played its full ~100 s like the others, so 4 would even it out (not measured yet).
# (2026-12-14) BOTH module versions are trained: the normal one (v3, AVX2) and the older-CPU one (v2, SSE4.2). About 3,000
# functions have other control flow in the v2 compile, so counts trained on v3 alone did not fit them and they compiled
# without any. Each scene runs once a version (PS3_MODULE_ISA), the two profiles are merged: one function name holds one
# record per control-flow hash, and each compile takes the one that fits. The engine's counts come from the v3 runs.
# -Isa v3 = as before. -Use both builds both modules. Check: tools\module_profile.py check [--isa v2].
# (fob, 2026-12-21) Festival of Blood's training: inFAMOUS 2's runner (tools\fast.ps1, its new-game steps and
# work\saves checkpoints) does not fit FoB. A scene here is a save of work\test-saves\<name> (one slot each, so the
# game continues exactly that save after the opening bar scene, which every start plays: it is trained too, at
# PS3_INTRO_FASTFWD 8). The run starts tools\play_fob.ps1 -Exe <the gen build> on a fresh copy of the save
# (PS3_GAMEDATA_ROOT; never the player's saves), a copy of the shader cache, muted (PS3_AUDIO_MUTE), and drives a
# scripted pad (PS3_PAD_FILE) through -Route: run, turn, jump, aim and shoot, melee, drain, Vampire Sense, roll,
# for -Hold seconds of play after -LoadWait seconds of start-up. It is stopped just after a counter dump
# (PS3_PGO_DUMP_AT every 15 s), so the profiles are whole. The default scenes:
#   pgo-m1 "1. Here's Bloody Mary!", pgo-m2 "2. Welcome to Pyre Night", pgo-m3 "3. The Barbed Cross",
#   pgo-m5 "5. Secrets" (a street with civilians), pgo-m9 "9. Aftermath" (made from the test saves, 2026-12-21).
# (fob 1.5) -City: the scenes played with the city drawn by the graphics card (PS3_PC_CITY=1), the others without, so
# that both ways have counts (code without any is compiled as never used). Checked in the run's log.
# Logs: work\boot\<time>\ like every play_fob.ps1 run.
param(
    [string[]]$Scenes = @("pgo-m1", "pgo-m2", "pgo-m3", "pgo-m5", "pgo-m9"),
    [int]$LoadWait = 85,
    [string[]]$Weights = @("auto"),
    [int]$Hold = 100,
    [string]$Out = "",
    [string]$ShaderCache = "",
    [ValidateSet("engine", "both")][string]$Use = "engine",
    [string[]]$Isa = @("v3", "v2"),
    [string[]]$City = @("pgo-m3", "pgo-m5"),
    [switch]$SkipGen, [switch]$SkipTrain, [switch]$SkipUse
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if ($Scenes.Count -eq 1 -and $Scenes[0] -match ',') { $Scenes = $Scenes[0] -split ',' }
# (2026-12-01) through powershell -File a list arrives as one "2,4,4" string, like -Scenes
if ($Weights.Count -eq 1 -and $Weights[0] -match ',') { $Weights = $Weights[0] -split ',' }
if ($Isa.Count -eq 1 -and $Isa[0] -match ',') { $Isa = $Isa[0] -split ',' }
if ($City.Count -eq 1 -and $City[0] -match ',') { $City = $City[0] -split ',' }
if (@($Isa | Where-Object { $_ -notin "v3", "v2" }).Count -or $Isa[0] -ne "v3") { throw "-Isa is v3 or v3,v2" }
$autoW = $Weights.Count -eq 1 -and $Weights[0] -eq "auto"
if (-not $autoW) {
    $Weights = @($Weights | ForEach-Object { [int]$_ })
    if ($Weights.Count -ne $Scenes.Count) { throw "-Weights needs one weight per scene ($($Scenes.Count)), or auto" }
}
$pd = Join-Path $root "work\pgo"; New-Item -ItemType Directory -Force $pd | Out-Null
if (-not $Out) { $Out = Join-Path $pd ("rel-{0:yyyyMMdd}" -f (Get-Date)) }
# (2026-12-01) an absolute path: the use build runs from the build folder, where a relative -Out named nothing
$Out = [System.IO.Path]::GetFullPath((Join-Path (Get-Location) $Out))
if (-not $ShaderCache) { $ShaderCache = Join-Path $root "work\scratch\vk_cache_run" }
$trainPgo = $env:PORT_TRAIN_PGO -ne "0"
if ($trainPgo -and -not (Test-Path $ShaderCache)) { throw "no shader cache copy at $ShaderCache (copy one there; never point this at the player's cache)" }
# (fob) the project's own Python (none on PATH)
$py = Join-Path $root "work\venv\Scripts\python.exe"; if (-not (Test-Path $py)) { $py = "python" }
$llp = Join-Path ([string](& $py -I -c "import sys; sys.path.insert(0, r'$PSScriptRoot'); import port_paths; print(port_paths.get('llvm'))")).Trim() "bin\llvm-profdata.exe"
# the game lock, fast.ps1 and the checkpoint saves of the MAIN checkout (a worktree's own work\game.lock locks nothing others see)
$main = Split-Path -Parent ([string](& git -C $root rev-parse --path-format=absolute --git-common-dir)).Trim()
$lock = Join-Path $main "tools\with_game_lock.ps1"
$psx = "powershell"

function Invoke-Build([string]$Dir, [string]$Pgo, [string]$EnginePgo, [bool]$V2 = $false) {
    # each module version is a lock job of its own, so a short job of someone else can go in between
    foreach ($part in $(if ($V2) { "compile v3", "module v2" } else { "compile v3" })) {
        $only, $ver = $part -split ' '
        $cmd = "Set-Location '$root'; " +
               "foreach (`$k in 'PORT_PGO','PORT_ENGINE_PGO','PORT_PGO_NAMES') { Remove-Item env:`$k -ErrorAction SilentlyContinue }; " +
               "`$env:PORT_BUILD = '$root\work\port\$Dir'; `$env:PORT_ENGINE_BUILD = '$root\work\port\$Dir'; " +
               "`$env:PORT_PGO = '$Pgo'; `$env:PORT_ENGINE_PGO = '$EnginePgo'; `$env:PORT_MODULE_ISA = '$ver'; " +
               "& '$py' -I tools\rebuild_win.py --only $only; if (`$LASTEXITCODE) { throw 'build failed' }"
        & $psx -NoProfile -ExecutionPolicy Bypass -File $lock -Who "pgo_release build $Dir $ver" -Cmd $cmd
        if ($LASTEXITCODE) { throw "build $Dir ($ver) failed" }
    }
}

if (-not $trainPgo) {
    "pgo_release: no training (PORT_TRAIN_PGO=0): the plain engine, and players' Setup gets no module profile"
    if (-not $SkipUse) { Invoke-Build "build-rel-eng" "" "" }
    "  done: $root\work\port\build-rel-eng\FestivalOfBlood.exe -> python -I tools\make_slim_assets.py --engine-dir work\port\build-rel-eng --module work\port\build-rel-eng\FestivalOfBloodGame.dll ..."
    exit 0
}
if (-not $SkipGen) { Invoke-Build "build-gen" "gen" "gen" ($Isa -contains "v2") }
$exe = Join-Path $root "work\port\build-gen\FestivalOfBlood.exe"

if (-not $SkipTrain) {
    if (Get-Process FestivalOfBlood -ErrorAction SilentlyContinue) { throw "a game is already running: close it first" }
    # the scripted pad: <seconds into the loop>:<what is held>, repeated for -Hold seconds. It opens by looking up and
    # left: the mission 1 tutorial (pgo-m1) holds Cole until the camera has looked up, then left (it had stood there
    # the whole first training run, 2026-12-21); elsewhere it is a camera move.
    $route = @("0:RY=20", "2:", "3:RX=20", "5:", "6:RX=20", "7.5:", "8:LY=0", "12:LY=0 RX=210", "15:LY=0 CROSS",
               "15.4:LY=0", "16.5:L1", "17:L1 R1", "17.4:L1", "17.8:L1 R1", "18.2:L1", "18.6:L1 R1", "19:L1",
               "19.6:", "20:SQUARE", "20.2:", "20.6:SQUARE", "20.8:", "21.2:SQUARE", "21.4:", "22:TRIANGLE", "22.2:",
               "23:R2", "26:", "27:LY=0 RX=50", "30:LY=0 CROSS", "30.4:LY=0", "32:L2", "32.3:", "33:LX=30 LY=70",
               "36:CIRCLE", "36.3:", "37:RX=220 RY=90", "39:", "40:LY=0 CROSS", "40.3:LY=0 CROSS", "42:")
    $loop = 42.0
    $events = @(foreach ($r in $route) { $t, $b = $r -split ":", 2; [pscustomobject]@{ T = [double]$t; B = $b } })
    $padf = Join-Path $root "work\pgo-pad.txt"
    $tg = Join-Path $root "work\pgo-gamedata"
    $dumpEvery = 15; $dump = (@(for ($t = 30; $t -lt 1800; $t += $dumpEvery) { $t }) -join ',')
    function Set-PgoPad([string]$text) {   # the game reads the file on every poll: share it, retry a collision
        $bytes = [System.Text.Encoding]::ASCII.GetBytes($text)
        for ($k = 0; $k -lt 50; $k++) {
            try { $f = [System.IO.File]::Open($padf, "Create", "Write", "ReadWrite"); $f.Write($bytes, 0, $bytes.Length); $f.Close(); return }
            catch { Start-Sleep -Milliseconds 5 }
        }
    }
    foreach ($s in $Scenes) {
        $src = Join-Path $root "work\test-saves\$s"
        if (-not (Test-Path -LiteralPath $src)) { throw "no scene save $src" }
        foreach ($i in $Isa) {
            $sfx = $(if ($i -eq "v3") { "" } else { "-$i" })
            $mod = Join-Path $pd "$s$sfx-mod.profraw"; $eng = Join-Path $pd "$s$sfx-eng.profraw"
            Remove-Item $mod, $eng -ErrorAction SilentlyContinue
            if (Test-Path -LiteralPath $tg) { Remove-Item -LiteralPath $tg -Recurse -Force }
            $sd = Join-Path $tg "dev_hdd0\home\00000001\savedata"
            New-Item -ItemType Directory -Force $sd | Out-Null
            Copy-Item -Path (Join-Path $src "*") -Destination $sd -Recurse -Force
            Set-PgoPad ""
            $envs = @{ PS3_PAD_FILE = $padf; PS3_GAMEDATA_ROOT = $tg; PS3_INTRO_FASTFWD = "8"; PS3_AUDIO_MUTE = "1";
                       PS3_MODULE_ISA = $i; PS3RECOMP_VK_SHADER_CACHE = $ShaderCache; LLVM_PROFILE_FILE = $mod;
                       PS3_PGO_ENGINE_FILE = $eng; PS3_PGO_DUMP_AT = $dump;
                       PS3_PC_CITY = $(if ($City -contains $s) { "1" } else { "0" }) }
            $old = @{}; foreach ($k in $envs.Keys) { $old[$k] = [Environment]::GetEnvironmentVariable($k); Set-Item "Env:$k" $envs[$k] }
            $t0 = Get-Date
            $job = Start-Process powershell -WindowStyle Hidden -PassThru -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass',
                       '-File', (Join-Path $root "tools\play_fob.ps1"), '-Exe', $exe)
            foreach ($k in $envs.Keys) { if ($null -eq $old[$k]) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue } else { Set-Item "Env:$k" $old[$k] } }
            $g = $null
            for ($k = 0; $k -lt 60 -and -not $g; $k++) {
                Start-Sleep 1
                $g = Get-Process FestivalOfBlood -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -gt $t0 } | Select-Object -First 1
            }
            if (-not $g) { throw "train ${s} ${i}: the game did not start" }
            $gt0 = $g.StartTime
            $log = (Get-ChildItem (Join-Path $root "work\boot") -Directory | Where-Object { $_.CreationTime -gt $t0.AddSeconds(-2) } |
                    Sort-Object CreationTime | Select-Object -First 1).FullName
            "  train $s ($i): pid $($g.Id), log $log"
            Start-Sleep -Milliseconds ([int][math]::Max(0, ($LoadWait - ((Get-Date) - $gt0).TotalSeconds) * 1000))
            $tl = Get-Date
            $cyc = 0
            :play while ($true) {
                foreach ($e in $events) {
                    $at = $cyc * $loop + $e.T
                    $el = ((Get-Date) - $tl).TotalSeconds
                    if ($el -ge $Hold) { break play }
                    if ($at -gt $el) { Start-Sleep -Milliseconds ([int](($at - $el) * 1000)) }
                    if ($g.HasExited) { break play }
                    Set-PgoPad $e.B
                }
                $cyc++
            }
            Set-PgoPad ""
            if ($g.HasExited) { throw "train ${s} ${i}: the game exited early (log $log)" }
            # stop 4 s after the next counter dump, so no write is cut off
            $el = ((Get-Date) - $gt0).TotalSeconds
            $next = 30 + [math]::Ceiling([math]::Max(0, $el + 1 - 30) / $dumpEvery) * $dumpEvery
            Start-Sleep -Milliseconds ([int](($next + 4 - $el) * 1000))
            Stop-Process -Id $g.Id -ErrorAction SilentlyContinue
            $job.WaitForExit(60000) | Out-Null
            foreach ($f in $mod, $eng) {
                & $llp show $f *> $null
                if ($LASTEXITCODE) { throw "$f is missing or unreadable (run the scene again)" }
            }
            # the run must have used the version it trains (a missing v2 dll would train v3 twice, silently)
            $ranV2 = [bool](Select-String -Path (Join-Path $log "stderr.log") -Pattern "\[cpu\] game module for x86-64-v2" -Quiet)
            if ($City -contains $s -and -not (Select-String -Path (Join-Path $log "stderr.log") -Pattern "\[city\] \d+ pipelines" -Quiet)) { throw "train ${s} ${i}: the city was not drawn by the graphics card" }
            if ($ranV2 -ne ($i -eq "v2")) { throw "train ${s} ${i}: the run did not use the $i module (its stderr.log's [cpu] lines)" }
        }
    }
    if (Test-Path -LiteralPath $tg) { Remove-Item -LiteralPath $tg -Recurse -Force }
    Remove-Item -LiteralPath $padf -ErrorAction SilentlyContinue
}

foreach ($b in "mod", "eng") {
    $names = @($Scenes); if ($b -eq "mod" -and $Isa -contains "v2") { $names += @($Scenes | ForEach-Object { "$_-v2" }) }
    $files = @($names | ForEach-Object { Join-Path $pd "$_-$b.profraw" })
    if ($autoW) {
        # (specs) equal totals per scene from the counts themselves (what ran), never from how long a scene ran
        $tot = @(foreach ($f in $files) {
            $m = (& $llp show $f | Select-String 'Total count:\s*(\d+)' | Select-Object -First 1)
            if (-not $m) { throw "no total count in $f" }
            [double]$m.Matches[0].Groups[1].Value
        })
        $mx = ($tot | Measure-Object -Maximum).Maximum
        $w = @(foreach ($t in $tot) { [int][math]::Max(1, [math]::Min(1000, [math]::Round(8 * $mx / [math]::Max($t, 1)))) })
        "  $b weights (auto, equal totals): " + ((0..($names.Count - 1) | ForEach-Object { "$($names[$_]) $($w[$_])" }) -join ", ")
    } else { $w = @($Weights); if ($names.Count -gt $Scenes.Count) { $w += @($Weights) } }
    $in = @(for ($i = 0; $i -lt $names.Count; $i++) { "--weighted-input=$($w[$i]),$($files[$i])" })
    & $llp merge -o "$Out-$b.profdata" @in
    if ($LASTEXITCODE) { throw "merge $b failed" }
    "  $Out-$b.profdata: " + ((& $llp show "$Out-$b.profdata" | Select-String 'Total functions|Total count') -join '; ')
}

# (2026-12-07) the module profile players get, in text form (checked: names, hashes, counts only)
& $py -I (Join-Path $PSScriptRoot "module_profile.py") export --profdata "$Out-mod.profdata" --out "$Out-mod.proftext" --llvm-profdata $llp
if ($LASTEXITCODE) { throw "module profile export failed" }
if ($Use -eq "both") { $useDir = "build-pgo"; $modPgo = "use:$Out-mod.profdata" } else { $useDir = "build-pgo-eng"; $modPgo = "" }
if (-not $SkipUse) { Invoke-Build $useDir $modPgo "use:$Out-eng.profdata" ($Use -eq "both" -and $Isa -contains "v2") }
"  done: $root\work\port\$useDir\FestivalOfBlood.exe (profiles $Out-mod.profdata / -eng.profdata)"
"  release assets: python -I tools\make_slim_assets.py --engine-dir work\port\$useDir --module work\port\$useDir\FestivalOfBloodGame.dll --module-profile $Out-mod.proftext ..."

