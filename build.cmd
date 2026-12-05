@echo off
rem PickUp Express packages that carry the game, made on Windows from your own copy:
rem   build.cmd --target=windows --source=<your copy> [--output=<folder>]
rem scripts\build.ps1 does the work; this runs it whatever the PowerShell script policy.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" %*
exit /b %ERRORLEVEL%
