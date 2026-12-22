# fob_bench.ps1 - one timed Festival of Blood run, and its frame rate per 10 s from the engine's own counter
# (stderr "[cellPad] C4 10 s: <n> frames"). The opening: logos to ~30 s, the bar cutscene ~30-130 s.
#   powershell -File tools\fob_bench.ps1 -Label base -Seconds 120
#   powershell -File tools\fob_bench.ps1 -Label lw -Seconds 120 -Env "PS3_LABEL_WAKE_LR=36B518,36B54C"
# Prints one line: <label>: fps per 10 s window, and the mean of the bar-scene windows (40-120 s).
param([string]$Label = "run", [int]$Seconds = 120, [string]$Env = "", [string]$ShotAt = "")
$ErrorActionPreference = "Stop"
foreach ($kv in ($Env -split ";" | Where-Object { $_ })) {
    $k, $v = $kv -split "=", 2
    Set-Item -Path "Env:$k" -Value $v
}
$out = & (Join-Path $PSScriptRoot "play_fob.ps1") -Seconds $Seconds -ShotAt $ShotAt
$logDir = ($out | Where-Object { $_ -like "Logs: *" }) -replace "^Logs: ", ""
$fps = @(Select-String -Path (Join-Path $logDir "stderr.log") -Pattern "\[cellPad\] C4 10 s: (\d+) frames" |
         ForEach-Object { [int]$_.Matches[0].Groups[1].Value / 10.0 })
$bar = @($fps | Select-Object -Skip 4 -First 8)
$mean = if ($bar.Count) { ($bar | Measure-Object -Average).Average } else { 0 }
"{0}: {1}  | bar mean {2:N1} fps  ({3})" -f $Label, ($fps -join " "), $mean, $logDir
