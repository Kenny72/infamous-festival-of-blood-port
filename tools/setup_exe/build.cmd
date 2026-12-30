@echo off
rem Builds "Festival of Blood Installer.exe" (the beginner Setup wizard, Setup.exe up to 1.2) into the repo root with the C# compiler that
rem ships with Windows (.NET Framework 4, C# 5). Double-click it or run it from anywhere.
setlocal
set "CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%CSC%" set "CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
if not exist "%CSC%" goto nocsc
cd /d "%~dp0"
rem The fonts (SIL Open Font License, ..\..\assets\fonts\README.md) go inside the exe so it looks the same on every
rem Windows edition and under Wine/Proton. A missing one only warns: Setup then uses the Windows font it replaced.
set "FONTRES="
for %%n in (NotoSans\NotoSans-Regular.ttf NotoSans\NotoSans-Bold.ttf NotoSans\NotoSans-SemiBold.ttf) do call :font %%n
rem The languages (..\..\assets\lang\README.md), so the window can be read in one before anything is downloaded.
set "LANGRES="
for %%n in (fr de it es-es es-419 pt-pt pt-br nl pl ru ko ja zh-s) do call :lang %%n
rem setup.manifest: runs as the player (asInvoker), Windows 10/11, DPI aware. The version information comes from
rem the [assembly: ...] lines at the top of SetupWizard.cs. No packing or obfuscation: the exe is what csc writes.
"%CSC%" /nologo /target:winexe /optimize+ /warn:4 /unsafe /highentropyva+ /win32manifest:setup.manifest /win32icon:..\setup.ico /resource:..\setup.ico,setup.ico "/out:..\..\Festival of Blood Installer.exe" /r:System.dll /r:System.Core.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.Web.Extensions.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll /resource:settings_table.json,settings_table.json %FONTRES% %LANGRES% SetupWizard.cs Launcher.cs Look.cs LauncherSettings.cs Lang.cs
if errorlevel 1 exit /b 1
for %%f in ("%~dp0..\..\Festival of Blood Installer.exe") do echo Built "%%~ff"
exit /b 0
:font
if exist "..\..\assets\fonts\%1" (set "FONTRES=%FONTRES% /resource:..\..\assets\fonts\%1,%~nx1") else echo warning: font %1 missing, the installer will use the Windows font
exit /b 0
:lang
if exist "..\..\assets\lang\%1.txt" (set "LANGRES=%LANGRES% /resource:..\..\assets\lang\%1.txt,lang.%1.txt") else echo warning: language %1 missing, the installer will not offer it translated
exit /b 0
:nocsc
echo The .NET Framework 4 C# compiler was not found.
exit /b 1
