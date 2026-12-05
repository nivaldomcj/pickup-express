@echo off
rem PickUp Express, from your own copy of the game (Windows 10 or 11, 64-bit):
rem   install.cmd <your copy of the game> <output folder>
rem scripts\install.ps1 does the work; this runs it whatever the PowerShell script policy.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\install.ps1" %*
exit /b %ERRORLEVEL%
