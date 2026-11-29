@echo off
rem pxrec.bat record^|replay ^<file^> [input script] [driver]: the game copy in C:\PickupRec
rem (original Cc.dll) with the pxrec DINPUT.dll proxy (docs/replay.md)
set PXREC=%1:%2
set PXSCRIPT=
if not "%3"=="" if not "%3"=="-" set PXSCRIPT=%3
set DRV=%4
if "%DRV%"=="" set DRV=gtDirect3D
cd /d C:\PickupRec
start "" Pickup.exe -driver %DRV%
