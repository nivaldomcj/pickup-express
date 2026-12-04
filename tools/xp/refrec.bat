@echo off
rem refrec.bat <name> [<name> ...]: record each C:\PickupRec\<name>.txt script into
rem C:\PickupRec\<name>.pxr with the original (C:\PickupRec, gtDirect3D), one after the
rem other (start /wait), each from the same settings file (C:\PickupRec\ref.cfg: the
rem game rewrites its settings on exit, reversing its lists); pxrec.log kept as
rem <name>-rec.log. Start it from the desktop (the Run box), not over SSH (docs/replay.md).
rem RECGAME=<PXGAME value> (e.g. all) records with our ported functions substituted in the
rem original (docs/game-port.md), as refrep.bat's REPGAME replays. RECDIR=C:\PickupStandalone
rem records our Pickup.exe there instead (its own pxrec DINPUT.dll beside it), playing the
rem real CD as refrep.bat's replays of it do (PUX_CD=real); the files stay in C:\PickupRec.
set CFG=%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg
set PXGAME=%RECGAME%
set PXDBG=
set PXLIVE=
set DIR=C:\PickupRec
if not "%RECDIR%"=="" set DIR=%RECDIR%
if not "%RECDIR%"=="" set PUX_CD=real
cd /d %DIR%
:next
if "%1"=="" goto :eof
copy /y C:\PickupRec\ref.cfg "%CFG%" >nul
set PXREC=record:C:\PickupRec\%1.pxr
set PXSCRIPT=C:\PickupRec\%1.txt
start "" /wait Pickup.exe -driver gtDirect3D
copy /y pxrec.log C:\PickupRec\%1-rec.log >nul
shift
goto next
