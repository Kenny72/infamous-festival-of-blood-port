# fob_drive.ps1 - a test run that presses buttons: the engine's scripted pad (PS3_PAD_FILE, engine/libs/input/cellPad.c)
# gets each step's buttons at its time and holds them for -Hold ms (then nothing), with screenshots on the way.
#   powershell -File tools\fob_drive.ps1 -Seconds 240 -Steps "150:START;165:CROSS;180:CROSS" -ShotAt "148,160,175,190"
# A step is <seconds>:<buttons> (space-separated: UP DOWN LEFT RIGHT CROSS CIRCLE SQUARE TRIANGLE L1 R1 L2 R2 L3 R3
# START SELECT, LX=n LY=n RX=n RY=n with 0-255, centre 128). <seconds>:<buttons>@<ms> holds that step for <ms>.
# Logs, pad.txt and the shots: work\boot\<time>\ (the newest folder). Saves: a fresh empty root each run (a new game),
# or -Save <name> = a copy of work\test-saves\<name>\ (never the player's game\gamedata).
param([int]$Seconds = 240, [string]$Steps = "", [string]$ShotAt = "", [int]$Hold = 150, [string]$Env = "", [string]$Save = "", [string]$PlayArgs = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
foreach ($kv in ($Env -split ";" | Where-Object { $_ })) { $k, $v = $kv -split "=", 2; Set-Item -Path "Env:$k" -Value $v }
# The opening scenes at 8x (engine: PS3_INTRO_FASTFWD, inf2_movie_skip.c): gameplay from ~80 s instead of
# ~200 s. -Env "PS3_INTRO_FASTFWD=0" = the game's own pace.
if (-not $env:PS3_INTRO_FASTFWD) { $env:PS3_INTRO_FASTFWD = "8" }
# Test runs never touch the player's saves (game\gamedata): an empty save root each run = a new game every time,
# unless -Env names one (PS3_GAMEDATA_ROOT=...).
if (-not $env:PS3_GAMEDATA_ROOT) {
    $tg = Join-Path $root "work\test-gamedata"
    if (Test-Path -LiteralPath $tg) { Remove-Item -LiteralPath $tg -Recurse -Force }
    $sd = Join-Path $tg "dev_hdd0\home\00000001\savedata"
    New-Item -ItemType Directory -Force $sd | Out-Null
    if ($Save) {   # -Save <name>: a copy of work\test-saves\<name>\* (save folders NPUA80657_INFAMOUS2_*), so the run starts there
        $src = Join-Path $root "work\test-saves\$Save"
        if (-not (Test-Path -LiteralPath $src)) { throw "no test save: $src" }
        Copy-Item -Path (Join-Path $src "*") -Destination $sd -Recurse -Force
    }
    $env:PS3_GAMEDATA_ROOT = $tg
}
$pad = Join-Path $root "work\pad_drive.txt"
function Set-Pad([string]$text) {   # the game reads the file on every poll: share it, retry a collision
    $bytes = [System.Text.Encoding]::ASCII.GetBytes($text)
    for ($i = 0; $i -lt 50; $i++) {
        try {
            $f = [System.IO.File]::Open($pad, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write, [System.IO.FileShare]::ReadWrite)
            $f.Write($bytes, 0, $bytes.Length); $f.Close(); return
        } catch { Start-Sleep -Milliseconds 5 }
    }
    throw "could not write $pad"
}
Set-Pad ""
$env:PS3_PAD_FILE = $pad
$plan = @()
foreach ($s in ($Steps -split ";" | Where-Object { $_.Trim() })) {
    $t, $b = $s.Trim() -split ":", 2
    $ms = $Hold
    if ($b -match "^(.*)@(\d+)$") { $b = $Matches[1]; $ms = [int]$Matches[2] }
    $plan += [pscustomobject]@{ T = [double]$t; Kind = "press"; Buttons = $b.Trim(); Ms = $ms }
}
foreach ($s in ($ShotAt -split "[,; ]+" | Where-Object { $_ })) { $plan += [pscustomobject]@{ T = [double]$s; Kind = "shot"; Buttons = ""; Ms = 0 } }
$plan = $plan | Sort-Object T, Kind
$launch = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot "play_fob.ps1"), '-Seconds', "$Seconds", '-ShotReq')
$launch += @($PlayArgs -split ' ' | Where-Object { $_ })   # -PlayArgs "-SpuLighting -VulkanPresent": launcher switches
$job = Start-Process powershell -WindowStyle Hidden -PassThru -ArgumentList $launch
$t0 = Get-Date
Start-Sleep 3
$d = (Get-ChildItem -Directory (Join-Path $root "work\boot") | Where-Object { $_.Name -match "^\d{8}-\d{6}$" } | Sort-Object Name | Select-Object -Last 1).FullName
foreach ($p in $plan) {
    $left = $p.T - ((Get-Date) - $t0).TotalSeconds
    if ($left -gt 0) { Start-Sleep -Milliseconds ([int]($left * 1000)) }
    $g = Get-Process FestivalOfBlood -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $g) { "the game ended at {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds; break }
    if ($p.Kind -eq "press") {
        Set-Pad $p.Buttons
        Start-Sleep -Milliseconds $p.Ms
        Set-Pad ""
        "{0,6:N1} s  pressed {1}" -f ((Get-Date) - $t0).TotalSeconds, $p.Buttons
    } else {
        $o = Join-Path $d ("shot_{0:D3}.png" -f [int]$p.T)
        # a failed shot (GDI+ "generic error" while the window is busy) must not end the run and leave the game running
        try { & (Join-Path $PSScriptRoot "window_shot.ps1") -ProcessId $g.Id -Out $o -ReqFile (Join-Path $d "shotreq") | Out-Null
              "{0,6:N1} s  shot {1}" -f ((Get-Date) - $t0).TotalSeconds, (Split-Path -Leaf $o) }
        catch { "{0,6:N1} s  shot {1} FAILED: {2}" -f ((Get-Date) - $t0).TotalSeconds, (Split-Path -Leaf $o), $_.Exception.Message }
    }
}
$job.WaitForExit()
"Logs: $d"
