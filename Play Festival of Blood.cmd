@echo off
rem Double-click to play inFAMOUS: Festival of Blood (bring-up build). Logs: work\boot\<time>\
rem Options: -Seconds 90 (a test run), -ShotAt "10,30" (screenshots), -Verbose
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\play_fob.ps1" %*
pause
