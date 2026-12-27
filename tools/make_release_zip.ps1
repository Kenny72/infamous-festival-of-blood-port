# The RecompLauncher zip of a release, FestivalOfBlood-port-v<version>-Windows-x64.zip: the port the way Setup.exe
# downloads it (this repository at one commit, with the engine in engine\ and the port base in base\ since
# v0.5.0), with Setup.exe (as "Festival of Blood.exe", "... Launcher.exe" and "... Installer.exe"), port-version.txt and recomplauncher.json at the top.
# RecompLauncher installs the zip, runs that program with --prepare (the build, from the player's own copy) and then with --play.
# Only committed files go in (git archive, LF line ends as in GitHub's own ZIP files). It never holds a game
# file or firmware (refused if one is found), nor the development repository's own files (PLAN.md,
# research\, patches\toolkit\: make the zip from the public repository's commit). Attach it to the GitHub
# release next to Setup.exe.
# (fob 1.3) RecompLauncher wants everything its setup step needs in the release file, so the three tool files of
# tools\slim_assets.json (the engine with the game's profile, clang + lld, Python) are inside too, in setup-files\, as published (size and
# SHA-256 checked here and again on the player's PC): Setup looks there before it downloads. tools\ps3tool.py stays in as well (it
# is in the public repository anyway; fetching it stopped an install when GitHub answered 503). Only Sony's system
# software is downloaded. -ToolsFrom names the folders.
#   tools\make_release_zip.ps1 -Version 1.3.0 -SetupExe <Setup.exe built from the same commit> -ToolsFrom <folder>[,<folder>] [-RequireSigned]
#       [-Repo <a clone of Kenny72/infamous-festival-of-blood-port>] [-Commit HEAD] [-Out <folder>]
# -Full makes the other Windows zip instead, FestivalOfBlood-port-v<version>-Windows-full.zip, for players who install by hand:
#   tools\make_release_zip.ps1 -Full -Version 0.6.4 -ToolsFrom <folder>[,<folder>] -Repo <clone> [-WithPs3Tool]
# -Launcher <folder with inFAMOUS 2.exe and SDL3.dll, from tools\installer\build.cmd of the same commit> puts the port's
# own installer and launcher in, as the first thing to click. -LauncherSha256 <the scanned exe's> goes with it: another
# exe is refused (the build is reproducible: the same source gives the same file). Without -Launcher the zip has only the script way.
# no Setup.exe ("Install inFAMOUS 2.cmd" opens tools\setup.ps1, a script), and the four tool files of
# tools\slim_assets.json are inside, in setup-files\, as published (size and SHA-256 checked here and again on the
# player's PC). tools\ps3tool.py is left out like in every release zip: Setup gets that one file from the port's GitHub
# (-WithPs3Tool puts it in: a local test without any download, not for a release). Plus the
# license texts (licenses\), the links to Sony's files (made from tools\sony_files.py) and "How to install.txt".
# Nothing of Sony's, no game file. The RecompLauncher zip stays the one above (it needs Setup.exe).
# Setup.exe is not code-signed: an unsigned exe is what a release carries, and it is taken as it is (one line
# says so). -RequireSigned refuses an unsigned one, for the day the releases are signed. A signature Windows
# does not accept is always refused.
param(
    [Parameter(Mandatory = $true)][string]$Version,
    [string]$SetupExe = "",
    [switch]$RequireSigned,
    [switch]$Full,
    [string[]]$ToolsFrom = @(),
    [switch]$WithPs3Tool,
    [string]$Launcher = "",
    [string]$LauncherSha256 = "",
    [string]$Repo = (Split-Path -Parent $PSScriptRoot),
    [string]$Commit = "HEAD",
    [string]$Out = ""
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$Version = $Version.TrimStart('v')
$Repo = (Resolve-Path $Repo).Path
if (-not $Out) { $Out = Join-Path $Repo "work\release" }
$name = "FestivalOfBlood-port-v$Version-Windows-$(if ($Full) { 'full' } else { 'x64' })"
if (-not $Full -and -not $SetupExe) { throw "-SetupExe <Setup.exe built from the same commit> is needed (or -Full: the zip without it)" }
if ($Launcher) {
    if (-not $Full) { throw "-Launcher goes with -Full" }
    if ($LauncherSha256 -notmatch '^[0-9a-fA-F]{64}$') { throw "-Launcher needs -LauncherSha256 <the SHA-256 of the inFAMOUS 2.exe that was scanned>" }
    $h = (Get-FileHash -LiteralPath (Join-Path $Launcher "inFAMOUS 2.exe") -Algorithm SHA256).Hash
    if ($h -ne $LauncherSha256) { throw "inFAMOUS 2.exe in $Launcher is not the scanned one: it has SHA-256 $($h.ToLower()), not $($LauncherSha256.ToLower())" }
}
if ($Full -and $SetupExe) { throw "-Full makes a zip without Setup.exe: no -SetupExe" }

function GitOut([string]$Dir, [string[]]$GitArgs) {
    $r = & git -C $Dir @GitArgs
    if ($LASTEXITCODE) { throw "git -C $Dir $($GitArgs -join ' ') failed" }
    $r
}
# git archive of one commit, unpacked into $Dst
function Unpack([string]$Dir, [string]$Rev, [string]$Dst, [string]$What) {
    $tmp = Join-Path $Out "$name.part.zip"
    Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
    & git -c core.autocrlf=false -c core.eol=lf -C $Dir archive --format=zip -o $tmp $Rev
    if ($LASTEXITCODE -or -not (Test-Path $tmp)) { throw "git archive of $What ($Rev in $Dir) failed: is that commit in this repository?" }
    New-Item -ItemType Directory -Force $Dst | Out-Null
    [System.IO.Compression.ZipFile]::ExtractToDirectory($tmp, $Dst)
    Remove-Item -LiteralPath $tmp
    "  $What`: $Rev"
}

$script:sha = (GitOut $Repo @("rev-parse", "$Commit^{commit}")).Trim()
foreach ($f in "recomplauncher.json", "tools/setup_common.ps1", "tools/setup_checks.ps1", "tools/setup_build.ps1", "tools/play_fob.ps1",
               "engine/CMakeLists.txt", "engine/LICENSE", "base/LICENSE", "base/infamous2-lle/CMakeLists.txt") {
    # Windows PowerShell turns a native program's stderr into an error under "Stop"
    $eap = $ErrorActionPreference; $ErrorActionPreference = "Continue"
    try { & git -C $Repo cat-file -e "$($script:sha):$f" 2>$null } finally { $ErrorActionPreference = $eap }
    if ($LASTEXITCODE) { throw "$f is not in $($script:sha)" }
}
if (-not $Full) {
$exeBytes = [System.IO.File]::ReadAllBytes((Resolve-Path $SetupExe).Path)
# (a UTF-16 string of the exe: at an even or an odd byte offset, as the compiler laid it out)
if ([System.Text.Encoding]::Unicode.GetString($exeBytes).IndexOf("--prepare") -lt 0 -and
    [System.Text.Encoding]::Unicode.GetString($exeBytes, 1, $exeBytes.Length - 1).IndexOf("--prepare") -lt 0) { throw "$SetupExe has no --prepare: build it from this commit (tools\setup_exe\build.cmd)" }
# its version information (Explorer > Properties > Details) should name this release
$fv = (Get-Item -LiteralPath (Resolve-Path $SetupExe).Path).VersionInfo.FileVersion
# (a refresh of a release counts up the fourth number: 0.6.4.7 = v0.6.4's refresh 7)
if ($fv -ne $Version -and $fv -notmatch ('^' + [regex]::Escape($Version) + '\.\d+$')) { Write-Warning "Setup.exe says version $fv, not $($Version): set AssemblyVersion/FileVersion/InformationalVersion at the top of tools\setup_exe\SetupWizard.cs (and setup.manifest) and build it again" }
# the zip carries the same Setup.exe as the release (not code-signed)
$sig = Get-AuthenticodeSignature -LiteralPath (Resolve-Path $SetupExe).Path
if ($sig.Status -eq "Valid") { $signedBy = "  Setup.exe signed by $($sig.SignerCertificate.Subject)" }
elseif ($sig.Status -eq "NotSigned") {
    if ($RequireSigned) { throw "$SetupExe is not signed (-RequireSigned)" }
    $signedBy = "  Setup.exe: not code-signed (as every release so far)"
}
else { throw "$SetupExe has a signature Windows does not accept ($($sig.Status): $($sig.StatusMessage)): not for a release" }
} else { $signedBy = "  no Setup.exe in this one" }

New-Item -ItemType Directory -Force $Out | Out-Null
$stage = Join-Path $Out $name
if (Test-Path $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
"$name.zip"
$signedBy
Unpack $Repo $script:sha $stage "the port (with engine\ and base\)"
# the development repository's own files never go out (tools\publish_export.ps1 leaves them out of the public one)
foreach ($p in "PLAN.md", "research", "patches\toolkit", "tools\publish_export.ps1") {
    if (Test-Path -LiteralPath (Join-Path $stage $p)) { throw "$p is in $($script:sha): make the zip from the public repository's commit (-Repo <its clone>)" }
}
# upstream ps3recomp's fw_spu\ (decrypted PS3 firmware modules and code lifted from them) left the engine
# before v0.4.1 (nothing in this port's build read it); a release never carries firmware
if (Test-Path -LiteralPath (Join-Path $stage "engine\fw_spu")) { throw "engine\fw_spu (PS3 firmware modules) is in $($script:sha): not for a release" }
# The decryptor stays in RecompLauncher's zip (fob 1.3); the full zip leaves it out unless -WithPs3Tool. The example key lists: out
foreach ($own in @(Get-ChildItem -LiteralPath (Join-Path $stage "tools") -File -Filter "ps3tool*" -ErrorAction SilentlyContinue) +
                 @(Get-Item -LiteralPath (Join-Path $stage "tools\keys\disc_keys.example.json") -ErrorAction SilentlyContinue)) {
    if (-not $own) { continue }
    if ((-not $Full -or $WithPs3Tool) -and $own.Name -eq "ps3tool.py") { "  kept: tools\ps3tool.py"; continue }
    "  left out: $($own.FullName.Substring($stage.Length + 1))"
    Remove-Item -LiteralPath $own.FullName -Force
}
if (-not $Full) {
    # Setup.exe under the game's name: RecompLauncher takes a program called "setup" for an installer, which it never
    # starts by itself, and it wants one program that builds the game and then plays it (recomplauncher.json)
    $prog = "Festival of Blood.exe"
    Copy-Item -LiteralPath (Resolve-Path $SetupExe).Path (Join-Path $stage $prog)
    # and as the other two programs of a folder Setup made (tools\shortcut.ps1 New-PortPrograms), so the zip is the same
    # folder for everyone. RecompLauncher passes over the installer: recomplauncher.json names the program above.
    foreach ($n in "Festival of Blood Launcher.exe", "Festival of Blood Installer.exe") { Copy-Item -LiteralPath (Resolve-Path $SetupExe).Path (Join-Path $stage $n) }
    $man = Get-Content -LiteralPath (Join-Path $stage "tools\slim_assets.json") -Raw | ConvertFrom-Json
    if ($man.setup -and (Get-FileHash -LiteralPath (Join-Path $stage $prog) -Algorithm SHA256).Hash -ne $man.setup.sha256) { throw "$SetupExe is not the Setup.exe tools\slim_assets.json names" }
    $set = Join-Path $stage "setup-files"
    New-Item -ItemType Directory -Force $set | Out-Null
    $at = @{}
    foreach ($a in $man.assets) {
        $ok = @($ToolsFrom | ForEach-Object { Join-Path $_ $a.name } | Where-Object { (Test-Path -LiteralPath $_) -and (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash -eq $a.sha256 })[0]
        if (-not $ok) { throw "$($a.name) with the manifest's SHA-256 is in none of: $($ToolsFrom -join ', ') (-ToolsFrom)" }
        Copy-Item -LiteralPath $ok -Destination $set
        $at[$a.role] = Join-Path $set $a.name
        "  setup-files\$($a.name): $([math]::Round($a.size / 1MB, 1)) MB, SHA-256 as published"
    }
    # their license texts: Python's and LLVM's from the files themselves, the engine's libraries' from tools\full_zip
    $lic = Join-Path $stage "licenses"
    New-Item -ItemType Directory -Force $lic | Out-Null
    Copy-Item -Path (Join-Path $stage "tools\full_zip\licenses\*.txt") -Destination $lic
    $z = [IO.Compression.ZipFile]::OpenRead($at.python)
    try { [IO.Compression.ZipFileExtensions]::ExtractToFile(@($z.Entries | Where-Object { $_.FullName -eq "LICENSE.txt" })[0], (Join-Path $lic "Python.txt"), $true) } finally { $z.Dispose() }
    & (Join-Path $env:WINDIR "System32\tar.exe") -xf $at.toolchain -C $lic LICENSE.TXT
    if ($LASTEXITCODE -or -not (Test-Path -LiteralPath (Join-Path $lic "LICENSE.TXT"))) { throw "no LICENSE.TXT in $(Split-Path -Leaf $at.toolchain)" }
    Move-Item -LiteralPath (Join-Path $lic "LICENSE.TXT") -Destination (Join-Path $lic "LLVM.txt") -Force
}
else { . (Join-Path $PSScriptRoot "full_zip\fill_stage.ps1"); $script:LauncherFiles = @{}; Add-FullZipFiles $stage $ToolsFrom ([bool]$WithPs3Tool) $Launcher }
# the same lines Setup.exe writes after its own download (its update compares them with GitHub)
[System.IO.File]::WriteAllText((Join-Path $stage "port-version.txt"),
    # ("Full zip", not "Release": update_check.ps1 then compares the commit, so a refresh of the same version shows up)
    "$(if ($Full) { 'Full zip' } else { 'Release' }) v$Version ($name.zip)`r`nKenny72/infamous-festival-of-blood-port $($script:sha)`r`n")

# never a game file, firmware or key (the repository holds none; this makes sure)
$game = '\.(elf|self|sprx|prx|pkg|rap|edat|sdat|pup|iso)$|\.psarc|(^|\\)(EBOOT\.BIN|PARAM\.SFO|TROPHY\.TRP|TROPUSR\.DAT|TROPCONF\.SFM)$|(^|\\)TROP_?\d*\.SFM$|(^|\\)recomp_achievements[^\\]*\.json$'
$bad = Get-ChildItem -LiteralPath $stage -Recurse -File | Where-Object { $_.FullName.Substring($stage.Length + 1) -match $game }
if ($bad) { $bad | ForEach-Object { "  GAME FILE: $($_.FullName.Substring($stage.Length + 1))" }; throw "game files in the zip: nothing made" }
$json = Get-Content -LiteralPath (Join-Path $stage "recomplauncher.json") -Raw | ConvertFrom-Json
foreach ($p in $(if ($Full) { @() } else { @($json.start.program) + @($json.prepare.program) })) {
    if (-not (Test-Path -LiteralPath (Join-Path $stage $p))) { throw "recomplauncher.json starts $p, which is not in the zip" }
}
# its settings are the F2 menu's (the table Setup.exe's launcher is built from): tools\make_rl_settings.py makes them
$py = @((Join-Path $Repo "work\venv\Scripts\python.exe"), (Join-Path (Split-Path -Parent $PSScriptRoot) "work\venv\Scripts\python.exe") | Where-Object { Test-Path -LiteralPath $_ })[0]
if (-not $py) { $py = (Get-Command python -ErrorAction SilentlyContinue).Source }
if ($py) {
    & $py -I (Join-Path $stage "tools\make_rl_settings.py") --check --root $stage
    if ($LASTEXITCODE) { throw "recomplauncher.json's settings are not the F2 table's: run python -I tools\make_rl_settings.py and commit" }
} else { Write-Warning "no python here: recomplauncher.json's settings were not checked against the F2 table" }

if ($Full) {
    Remove-Item -LiteralPath (Join-Path $stage "recomplauncher.json")   # (it starts Setup.exe: RecompLauncher uses the other zip)
    $exes = @(Get-ChildItem -LiteralPath $stage -Recurse -File -Force | Where-Object { $_.Extension -in ".exe", ".dll", ".scr", ".com", ".msi" })
    # the launcher's two files, at the top and as just copied; no other program
    $exes = @($exes | Where-Object { $n = $_.FullName.Substring($stage.Length + 1); -not ($LauncherFiles[$n] -and (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash -eq $LauncherFiles[$n]) })
    if ($exes) { $exes | ForEach-Object { "  PROGRAM: $($_.FullName.Substring($stage.Length + 1))" }; throw "programs outside setup-files' archives: nothing made" }
}
$zip = Join-Path $Out "$name.zip"
Remove-Item -LiteralPath $zip -ErrorAction SilentlyContinue
# Entry by entry with "/" in the names: Windows PowerShell's ZipFile.CreateFromDirectory writes "\", which the
# ZIP format does not allow (other unzippers make files named "tools\play.ps1")
$fs = [System.IO.File]::Open($zip, [System.IO.FileMode]::CreateNew)
$za = New-Object System.IO.Compression.ZipArchive($fs, [System.IO.Compression.ZipArchiveMode]::Create)
# Every entry dated 26 hours ago (GitHub #21/#22): a ZIP's times have no time zone, so this PC's local times came
# out hours in the FUTURE west of it, and ninja then re-ran CMake until it gave up ("build.ninja still dirty").
$stamp = [DateTimeOffset]::Now.AddHours(-26)
try {
    foreach ($f in Get-ChildItem -LiteralPath $stage -Recurse -File -Force) {
        $rel = $f.FullName.Substring($stage.Length + 1).Replace('\', '/')
        $f.LastWriteTime = $stamp.LocalDateTime     # the staged copy (an entry takes its file's time)
        $lv = if ($rel -match '^setup-files/.+\.(zip|whl|xz)$') { "NoCompression" } else { "Optimal" }   # (archives already)
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($za, $f.FullName, $rel, [System.IO.Compression.CompressionLevel]::$lv)
    }
} finally { $za.Dispose(); $fs.Dispose() }
Remove-Item -LiteralPath $stage -Recurse -Force
$z = [System.IO.Compression.ZipFile]::OpenRead($zip)
try {
    $names = @($z.Entries | ForEach-Object { $_.FullName })
    $top = @($names | Where-Object { $_ -notmatch '/' })
} finally { $z.Dispose() }
if ($names | Where-Object { $_ -match '\\' }) { throw "$zip has entries with a backslash" }
foreach ($f in $(if ($Full) { "Install inFAMOUS 2.cmd", "How to install.txt", "Sony files - download links.txt", "port-version.txt" } else { "recomplauncher.json", $prog, "port-version.txt" })) { if ($top -notcontains $f) { throw "$f is not at the top of $zip" } }
foreach ($f in @("engine/CMakeLists.txt", "base/infamous2-lle/CMakeLists.txt") + $(if ($Full) { @() } else { @("tools/ps3tool.py") + @($man.assets | ForEach-Object { "setup-files/$($_.name)" }) })) { if ($names -notcontains $f) { throw "$f is not in $zip" } }
"  $($names.Count) files, $([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB, at the top: $($top -join ', ')"
"  sha256 $((Get-FileHash $zip -Algorithm SHA256).Hash.ToLower())"
$zip
