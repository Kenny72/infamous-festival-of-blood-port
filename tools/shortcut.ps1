# The port folder's own programs, and the desktop shortcut "Festival of Blood (PC port)".
# The programs (New-PortPrograms) are "Festival of Blood Installer.exe" (Setup.exe up to 1.2) under two more names, which
# it goes by when it is started with nothing after its name: "Festival of Blood.exe" plays, "Festival of Blood Launcher.exe" opens the launcher (the settings, PLAY).
# The desktop shortcut opens the launcher. Setup makes one only when its box is ticked (setup_build.ps1 -DesktopShortcut);
# tools\play_fob.ps1 makes it again at a start only when the port's folder was moved (another drive) and the shortcut
# points to a folder that is not there any more. Only for an install whose Setup made one (work\shortcut.txt: the
# shortcut's file name, no path), and never over a shortcut that points to another install that is there.
# (GitHub #75, #110) A shortcut that is gone is never made again: the player deleted or moved it (or this is another
# PC); play_fob.ps1 forgets it (work\shortcut.txt is removed), and likewise when Windows does not let it be written, so a
# start does not try again each time.
# PORT_DESKTOP=<folder>: the desktop folder (tests).

function Get-PortDesktop {
    if ($env:PORT_DESKTOP) { return $env:PORT_DESKTOP }
    [Environment]::GetFolderPath("Desktop")
}

function New-PortShortcut([string]$Root) {
    $name = "Festival of Blood (PC port).lnk"
    $desk = Get-PortDesktop
    New-Item -ItemType Directory -Force $desk | Out-Null
    $lnkPath = Join-Path $desk $name
    $ws = New-Object -ComObject WScript.Shell
    $lnk = $ws.CreateShortcut($lnkPath)
    $setup = @("Festival of Blood Launcher.exe", "Festival of Blood Installer.exe", "Setup.exe", "Festival of Blood.exe" | ForEach-Object { Join-Path $Root $_ } | Where-Object { Test-Path -LiteralPath $_ })[0]
    if ($setup) {
        # the launcher: its PLAY starts play_fob.ps1 the way this shortcut did
        $lnk.TargetPath = $setup
        $lnk.Arguments = "--launcher"
        $lnk.WindowStyle = 1
    } else {
        $lnk.TargetPath = Join-Path $env:WINDIR "System32\WindowsPowerShell\v1.0\powershell.exe"
        # the port's own folder, not a plain-named link the build may go through (play.ps1 finds that itself)
        $lnk.Arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $Root 'tools\play_fob.ps1')`""
        $lnk.WindowStyle = 7
    }
    $lnk.WorkingDirectory = $Root
    $ico = Join-Path $Root "work\icon\app.ico"
    $lnk.IconLocation = if (Test-Path -LiteralPath $ico) { "$ico,0" } else { "$(Join-Path $Root 'work\port\build\FestivalOfBlood.exe'),0" }
    $lnk.Description = "inFAMOUS: Festival of Blood, natively on Windows (your own copy, recompiled)"
    $lnk.Save()
    New-Item -ItemType Directory -Force (Join-Path $Root "work") | Out-Null
    Set-Content -LiteralPath (Join-Path $Root "work\shortcut.txt") -Value $name -Encoding ascii
    $lnkPath
}

# "Festival of Blood.exe" and "Festival of Blood Launcher.exe" from the folder's installer, when they are not that file
# already. An open one is renamed out of the way first, as Update-SetupExe does (the next start of Setup deletes it).
# No installer: nothing to do. The "Festival of Blood" shortcut that Setup
# made here up to 1.2 goes: the program has its place.
function New-PortPrograms([string]$Root) {
    $setup = @("Festival of Blood Installer.exe", "Setup.exe" | ForEach-Object { Join-Path $Root $_ } | Where-Object { Test-Path -LiteralPath $_ })[0]
    if (-not $setup) { return }
    $want = (Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash
    foreach ($n in "Festival of Blood", "Festival of Blood Launcher") {
        $exe = Join-Path $Root "$n.exe"; $old = Join-Path $Root "$n.old.exe"
        try {
            if (Test-Path -LiteralPath $exe) {
                if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -eq $want) { continue }
                if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Force -ErrorAction Stop }
                Move-Item -LiteralPath $exe -Destination $old -ErrorAction Stop
            }
            try { Copy-Item -LiteralPath $setup -Destination $exe -ErrorAction Stop }
            catch { if (Test-Path -LiteralPath $old) { Move-Item -LiteralPath $old -Destination $exe -Force -ErrorAction SilentlyContinue }; throw }
            "  $n.exe"
            if (Test-Path -LiteralPath $old) { try { Remove-Item -LiteralPath $old -Force -ErrorAction Stop } catch { } }
        } catch { "  $n.exe was not made ($($_.Exception.Message))" }
    }
    $lnk = Join-Path $Root "Festival of Blood.lnk"
    if ((Test-Path -LiteralPath $lnk) -and (Test-Path -LiteralPath (Join-Path $Root "Festival of Blood.exe"))) { Remove-Item -LiteralPath $lnk -Force -ErrorAction SilentlyContinue }
}

# At a start: the shortcut again when it points nowhere (the folder was moved). A shortcut that is gone stays gone.
function Update-PortShortcut([string]$Root) {
    $mark = Join-Path $Root "work\shortcut.txt"
    if (-not (Test-Path -LiteralPath $mark)) { return }
    try {
        $name = ([string](Get-Content -LiteralPath $mark -TotalCount 1)).Trim()
        if (-not $name) { return }
        $lnkPath = Join-Path (Get-PortDesktop) $name
        if (-not (Test-Path -LiteralPath $lnkPath)) {   # deleted or moved by the player, or another PC: not made again
            Remove-Item -LiteralPath $mark -Force -ErrorAction SilentlyContinue
            return
        }
        $lnk = (New-Object -ComObject WScript.Shell).CreateShortcut($lnkPath)
        if ($lnk.Arguments -match '-File\s+"([^"]+)"') {
            $t = $Matches[1]
            if ($t -ieq (Join-Path $Root "tools\play_fob.ps1")) { return }   # ours
            if (Test-Path -LiteralPath $t) { return }                     # another install's, which is there: left alone
        } elseif ($lnk.Arguments -match '^\s*--launcher' -and $lnk.TargetPath -match '\\(Setup|Festival of Blood( Launcher| Installer)?)\.exe$') {
            $t = $lnk.TargetPath                                          # the launcher's shortcut
            if ((Split-Path -Parent $t) -ieq $Root -and (Test-Path -LiteralPath $t)) { return }   # ours
            if (Test-Path -LiteralPath $t) { return }                     # another install's, which is there: left alone
        } else { return }                                               # not a port shortcut: left alone
        $p = New-PortShortcut $Root
        "The desktop shortcut starts the game from here now ($p)."
    } catch {
        Remove-Item -LiteralPath $mark -Force -ErrorAction SilentlyContinue   # not tried again at every start
        "The desktop shortcut could not be made again ($($_.Exception.Message)); the game starts the same."
    }
}
