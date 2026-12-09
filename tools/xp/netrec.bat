@echo off
rem netrec.bat <name>: PUE2 (C:\PickupRecEn) recorded by pxrec into <name>.pxr with PXNETLOG=1 and
rem gtSoftware (the menus drawn), from ref.cfg; played live (a LAN session, 10.5.3). When the game
rem has quit, its logs are kept as <name>-pxrec.log, -pxlink.log and -pxnet.log (netrep.bat's
rem replay writes the same pxrec.log, pxlink.log and pxnet.log).
copy /y C:\PickupRecEn\ref.cfg "%USERPROFILE%\Local Settings\Application Data\Pickup.cfg" >nul
set PXNETLOG=1
call c:\tools\pxrec.bat record C:\PickupRecEn\%1.pxr - gtSoftware C:\PickupRecEn
:wait
ping -n 3 127.0.0.1 >nul
tasklist | find /i "Pickup2.exe" >nul
if not errorlevel 1 goto wait
copy /y C:\PickupRecEn\pxrec.log C:\PickupRecEn\%1-pxrec.log >nul
copy /y C:\PickupRecEn\pxlink.log C:\PickupRecEn\%1-pxlink.log >nul
copy /y C:\PickupRecEn\pxnet.log C:\PickupRecEn\%1-pxnet.log >nul
