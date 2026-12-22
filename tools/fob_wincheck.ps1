# fob_wincheck.ps1 - does the game WINDOW show the picture? One run: the window as the screen shows it (CopyFromScreen,
# the window brought to the front first) and the game's own image (PS3RECOMP_SHOT_REQ) at -At seconds, with the
# mean brightness (0-255) of each. A black window next to a lit game image = the present does not reach the screen.
#   powershell -File tools\fob_wincheck.ps1 -Label base
#   powershell -File tools\fob_wincheck.ps1 -Label imm -Env "PS3RECOMP_VK_PRESENT=immediate"
param([string]$Label = "run", [int]$At = 40, [string]$Env = "", [switch]$GameImage)   # -GameImage: also the game's image
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
foreach ($kv in ($Env -split ";" | Where-Object { $_ })) { $k, $v = $kv -split "=", 2; Set-Item -Path "Env:$k" -Value $v }
Add-Type -AssemblyName System.Drawing
if (-not ("WinFront" -as [type])) {
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class WinFront {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
}
"@
}
function Get-Brightness([string]$png) {
    $b = [System.Drawing.Bitmap]::FromFile($png); $s = 0.0; $n = 0
    for ($y = 8; $y -lt $b.Height; $y += 16) { for ($x = 8; $x -lt $b.Width; $x += 16) {
        $c = $b.GetPixel($x, $y); $s += 0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B; $n++ } }
    $b.Dispose(); [Math]::Round($s / [Math]::Max(1, $n), 1)
}
$a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot "play_fob.ps1"), '-Seconds', ($At + 8))
if ($GameImage) { $a += '-ShotReq' }
$job = Start-Process powershell -WindowStyle Hidden -PassThru -ArgumentList $a
Start-Sleep $At
$g = Get-Process FestivalOfBlood -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $g) { "${Label}: the game is not running"; return }
$d = (Get-ChildItem -Directory (Join-Path $root "work\boot") | Where-Object { $_.Name -match "^\d{8}-\d{6}$" } | Sort-Object Name | Select-Object -Last 1).FullName
[WinFront]::ShowWindow($g.MainWindowHandle, 9) | Out-Null; [WinFront]::SetForegroundWindow($g.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 700
& (Join-Path $PSScriptRoot "window_shot.ps1") -ProcessId $g.Id -Out "$d\win_screen.png" -Method screen | Out-Null
$gi = "-"
if ($GameImage) {
    & (Join-Path $PSScriptRoot "window_shot.ps1") -ProcessId $g.Id -Out "$d\win_game.png" -ReqFile "$d\shotreq" | Out-Null
    $gi = Get-Brightness "$d\win_game.png"
}
"{0}: window {1}  game image {2}  ({3})" -f $Label, (Get-Brightness "$d\win_screen.png"), $gi, $d
$job.WaitForExit()
