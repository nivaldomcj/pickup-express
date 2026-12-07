@echo off
rem pxrec.bat record^|replay ^<file^> [input script] [driver] [folder] [option]: the game in
rem [folder] (default C:\PickupRec: the original exe and Cc.dll; C:\PickupStandalone: our
rem Pickup.exe; C:\PickupAll: our Pickup.exe and Cc.dll) with the pxrec DINPUT.dll proxy
rem (docs/dev/replay.md); [option] goes to the game (e.g. -windowed). "-" skips an argument.
rem PUE1 (the Swedish release, 10.4): [folder] C:\PickupRecSv.
set PXREC=%1:%2
set PXSCRIPT=
if not "%3"=="" if not "%3"=="-" set PXSCRIPT=%3
set DRV=%4
if "%DRV%"=="" set DRV=gtDirect3D
if "%DRV%"=="-" set DRV=gtDirect3D
set DIR=%5
if "%DIR%"=="" set DIR=C:\PickupRec
if "%DIR%"=="-" set DIR=C:\PickupRec
cd /d %DIR%
start "" Pickup.exe -driver %DRV% %6
