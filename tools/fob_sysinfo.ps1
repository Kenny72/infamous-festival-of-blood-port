# fob_sysinfo.ps1 - write a snapshot of this PC for a test session's report (system.txt).
#
#   powershell -File tools\fob_sysinfo.ps1 -Out <file>
#
# For runs on other machines (an NVIDIA PC, an ultrawide screen, a high refresh rate): what the logs alone
# do not say. No user name, computer name or serial numbers are written.
param([Parameter(Mandatory = $true)][string]$Out)
$ErrorActionPreference = "Continue"
Add-Type -AssemblyName System.Windows.Forms -ErrorAction SilentlyContinue
$L = New-Object System.Collections.Generic.List[string]
function Add([string]$s) { $L.Add($s) }
function Try-Get([scriptblock]$b) { try { & $b } catch { $null } }

Add ("inFAMOUS: Festival of Blood port - system snapshot, {0:yyyy-MM-dd HH:mm:ss zzz}" -f (Get-Date))
Add ""

# --- Windows ---
$os = Try-Get { Get-CimInstance Win32_OperatingSystem }
if ($os) { Add ("OS: {0} {1} (build {2}), {3}" -f $os.Caption, $os.Version, $os.BuildNumber, $os.OSArchitecture) }
$ubr = Try-Get { (Get-ItemProperty "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion").UBR }
$disp = Try-Get { (Get-ItemProperty "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion").DisplayVersion }
if ($ubr -or $disp) { Add ("    release {0}, update revision {1}" -f $disp, $ubr) }
$hags = Try-Get { (Get-ItemProperty "HKLM:\SYSTEM\CurrentControlSet\Control\GraphicsDrivers" -Name HwSchMode -ErrorAction Stop).HwSchMode }
Add ("Hardware-accelerated GPU scheduling: {0}" -f $(if ($hags -eq 2) { "on" } elseif ($hags -eq 1) { "off" } else { "not set (driver default)" }))
$gm = Try-Get { (Get-ItemProperty "HKCU:\Software\Microsoft\GameBar" -Name AutoGameModeEnabled -ErrorAction Stop).AutoGameModeEnabled }
Add ("Game Mode: {0}" -f $(if ($gm -eq 0) { "off" } else { "on (default)" }))
$pw = Try-Get { (powercfg /getactivescheme) -join " " }
if ($pw) { Add ("Power plan: " + ($pw -replace '^.*\((.*)\).*$', '$1')) }
Add ("Remote session (RDP): {0}" -f $(if ([System.Windows.Forms.SystemInformation]::TerminalServerSession) { "yes" } else { "no" }))
Add ""

# --- CPU and memory ---
$cpu = Try-Get { Get-CimInstance Win32_Processor | Select-Object -First 1 }
if ($cpu) { Add ("CPU: {0}, {1} cores / {2} threads, {3} MHz max" -f $cpu.Name.Trim(), $cpu.NumberOfCores, $cpu.NumberOfLogicalProcessors, $cpu.MaxClockSpeed) }
$cs = Try-Get { Get-CimInstance Win32_ComputerSystem }
if ($cs) { Add ("RAM: {0:N1} GB" -f ($cs.TotalPhysicalMemory / 1GB)) }
if ($os) { Add ("RAM free now: {0:N1} GB" -f ($os.FreePhysicalMemory * 1KB / 1GB)) }
$sticks = Try-Get { Get-CimInstance Win32_PhysicalMemory }
if ($sticks) { Add ("RAM modules: {0} x, {1} MHz" -f @($sticks).Count, (@($sticks | ForEach-Object { $_.ConfiguredClockSpeed }) | Sort-Object -Unique) -join "/") }
Add ""

# --- GPUs (the driver's memory size from the registry: WMI's AdapterRAM stops at 4 GB) ---
$vcs = Try-Get { Get-CimInstance Win32_VideoController }
$regGpu = @{}
Try-Get {
    Get-ChildItem "HKLM:\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}" -ErrorAction SilentlyContinue |
        Where-Object { $_.PSChildName -match '^\d{4}$' } | ForEach-Object {
            $pp = Get-ItemProperty $_.PSPath -ErrorAction SilentlyContinue
            if ($pp.DriverDesc) { $regGpu[$pp.DriverDesc] = $pp."HardwareInformation.qwMemorySize" }
        }
} | Out-Null
foreach ($v in @($vcs)) {
    if (-not $v) { continue }
    $mem = $regGpu[$v.Name]
    $memS = $(if ($mem) { "{0:N0} MB" -f ([double]$mem / 1MB) } else { "{0:N0} MB (WMI)" -f ($v.AdapterRAM / 1MB) })
    Add ("GPU: {0}" -f $v.Name)
    Add ("    driver {0}, dated {1:yyyy-MM-dd}, memory {2}, video processor '{3}'" -f $v.DriverVersion, $v.DriverDate, $memS, $v.VideoProcessor)
    if ($v.CurrentHorizontalResolution) { Add ("    desktop {0}x{1} @ {2} Hz, {3}-bit" -f $v.CurrentHorizontalResolution, $v.CurrentVerticalResolution, $v.CurrentRefreshRate, $v.CurrentBitsPerPixel) }
}
$nvsmi = Join-Path $env:SystemRoot "System32\nvidia-smi.exe"
if (Test-Path $nvsmi) {
    $q = Try-Get { & $nvsmi --query-gpu=name,driver_version,memory.total,pcie.link.gen.current,pcie.link.width.current,power.limit --format=csv,noheader 2>$null }
    if ($q) { Add ("nvidia-smi: " + ($q -join "; ")) }
}
Add ""

# --- Displays (sizes in pixels: this process is made DPI-aware first; each display's refresh rate is in the
#     game's own [display] lines in stderr.log, from SDL) ---
Try-Get {
    Add-Type -ErrorAction Stop -Name FobDpi -Namespace Fob -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();'
    [void][Fob.FobDpi]::SetProcessDPIAware()
} | Out-Null
foreach ($sc in @([System.Windows.Forms.Screen]::AllScreens)) {
    if (-not $sc) { continue }
    $b = $sc.Bounds
    Add ("Display {0}: {1}x{2} at {3},{4}, {5}-bit, aspect {6:N3}{7}" -f $sc.DeviceName.TrimStart('\', '.'), $b.Width, $b.Height, $b.X, $b.Y,
        $sc.BitsPerPixel, ($b.Width / [double][Math]::Max(1, $b.Height)), $(if ($sc.Primary) { " (primary)" } else { "" }))
}
$mons = Try-Get { Get-CimInstance -Namespace root\wmi -ClassName WmiMonitorID -ErrorAction Stop }
foreach ($m in @($mons)) {
    if (-not $m) { continue }
    $nm = -join ($m.UserFriendlyName | Where-Object { $_ } | ForEach-Object { [char]$_ })
    $mk = -join ($m.ManufacturerName | Where-Object { $_ } | ForEach-Object { [char]$_ })
    Add ("Monitor: {0} {1}" -f $mk, $nm)
}
$dpi = Try-Get { (Get-ItemProperty "HKCU:\Control Panel\Desktop\WindowMetrics" -Name AppliedDPI -ErrorAction Stop).AppliedDPI }
if ($dpi) { Add ("Windows scaling: {0}% (primary display)" -f [int]($dpi * 100 / 96)) }
Add ""

# --- Controllers seen by Windows ---
$pads = Try-Get { Get-PnpDevice -PresentOnly -ErrorAction Stop | Where-Object { $_.Class -in "HIDClass", "XnaComposite", "XboxComposite" -and $_.FriendlyName -match "game|controller|xbox|wireless|dualshock|dualsense" } }
if ($pads) { foreach ($d in @($pads)) { Add ("Controller device: {0} ({1})" -f $d.FriendlyName, $d.Status) } } else { Add "Controller devices: none named as such" }

[System.IO.File]::WriteAllLines($Out, $L)
