@echo off
rem netrep.bat <name>: replays <name>.pxr (netrec.bat's) alone with PXNETLOG=1 and gtSoftware,
rem from ref.cfg; keeps the logs as <name>-*-replay.log (10.5.3).
copy /y C:\PickupRecEn\ref.cfg "%USERPROFILE%\Local Settings\Application Data\Pickup.cfg" >nul
set PXNETLOG=1
call c:\tools\pxrec.bat replay C:\PickupRecEn\%1.pxr - gtSoftware C:\PickupRecEn
:wait
ping -n 3 127.0.0.1 >nul
tasklist | find /i "Pickup2.exe" >nul
if not errorlevel 1 goto wait
copy /y C:\PickupRecEn\pxrec.log C:\PickupRecEn\%1-pxrec-replay.log >nul
copy /y C:\PickupRecEn\pxlink.log C:\PickupRecEn\%1-pxlink-replay.log >nul
copy /y C:\PickupRecEn\pxnet.log C:\PickupRecEn\%1-pxnet-replay.log >nul
