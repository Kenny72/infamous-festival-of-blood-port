@echo off
rem Double-click to play without RecompLauncher (Steam and Playnite can start this file too): it only starts the game
rem that was built from your copy, work\port\build\FestivalOfBlood.exe.
if not exist "%~dp0work\port\build\FestivalOfBlood.exe" goto notbuilt
rem the same folder for its shader cache as when RecompLauncher starts it, and the same line about updates in the F2 menu
set "RECOMPLAUNCHER=1"
start "" /D "%~dp0work\port\build" "%~dp0work\port\build\FestivalOfBlood.exe"
exit /b 0

:notbuilt
echo The game is not built yet: set it up in RecompLauncher first.
pause
exit /b 80
