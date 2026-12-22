# vk_window_check.ps1 - run work\bin\vk_window_test.exe (tools\build_vk_window_test.ps1) with the given arguments for
# 6 s, capture its window from the screen and print its centre pixel: magenta (255,0,255) = Vulkan windows are shown.
#   powershell -File tools\vk_window_check.ps1 -TestArgs "6 second immediate 1"
param([string]$TestArgs = "6", [string]$Env = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
foreach ($kv in ($Env -split ";" | Where-Object { $_ })) { $k, $v = $kv -split "=", 2; Set-Item -Path "Env:$k" -Value $v }
if (-not ("WinFront5" -as [type])) {
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class WinFront5 { [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c); }
"@
}
Add-Type -AssemblyName System.Drawing
$exe = Join-Path $root "work\bin\vk_window_test.exe"
$log = Join-Path $root "work\bin\vkc.txt"; $png = Join-Path $root "work\bin\vkc.png"
$p = Start-Process $exe -ArgumentList $TestArgs -PassThru -RedirectStandardOutput $log
Start-Sleep 3; $p.Refresh()
[WinFront5]::ShowWindow($p.MainWindowHandle, 9) | Out-Null; [WinFront5]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 800
& (Join-Path $PSScriptRoot "window_shot.ps1") -ProcessId $p.Id -Out $png -Method screen | Out-Null
$p.WaitForExit()
$b = [System.Drawing.Bitmap]::FromFile($png); $c = $b.GetPixel([int]($b.Width / 2), [int]($b.Height / 2)); $b.Dispose()
"[{0}] {1} | centre {2},{3},{4}" -f $TestArgs, ((Get-Content $log) -join " | "), $c.R, $c.G, $c.B
