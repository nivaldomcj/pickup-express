@echo off
rem refrec.bat <name> [<name> ...]: record each C:\PickupRec\<name>.txt script into
rem C:\PickupRec\<name>.pxr with the original (C:\PickupRec, gtDirect3D), one after the
rem other (start /wait), each from the same settings file (C:\PickupRec\ref.cfg: the
rem game rewrites its settings on exit, reversing its lists); pxrec.log kept as
rem <name>-rec.log. Start it from the desktop (the Run box), not over SSH (docs/dev/replay.md).
rem RECGAME=<PXGAME value> (e.g. all) records with our ported functions substituted in the
rem original (docs/port/game-port.md), as refrep.bat's REPGAME replays. RECDIR=C:\PickupStandalone
rem records our Pickup.exe there instead (its own pxrec DINPUT.dll beside it), playing the
rem real CD as refrep.bat's replays of it do (PUX_CD=real); the files stay in C:\PickupRec.
rem REL=sv: PUE1, the Swedish release (10.4): the original in C:\PickupRecSv, with its own
rem scripts, recordings and ref.cfg there, and its settings file C:\Pickup.cfg (PUE1 keeps it
rem there, docs/original/pue1-exe.md).
set RDIR=C:\PickupRec
set CFG=%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg
if /i "%REL%"=="sv" set RDIR=C:\PickupRecSv
if /i "%REL%"=="sv" set CFG=C:\Pickup.cfg
set PXGAME=%RECGAME%
set PXDBG=
set PXLIVE=
set DIR=%RDIR%
if not "%RECDIR%"=="" set DIR=%RECDIR%
if not "%RECDIR%"=="" set PUX_CD=real
cd /d %DIR%
:next
if "%1"=="" goto :eof
copy /y %RDIR%\ref.cfg "%CFG%" >nul
set PXREC=record:%RDIR%\%1.pxr
set PXSCRIPT=%RDIR%\%1.txt
start "" /wait Pickup.exe -driver gtDirect3D
copy /y pxrec.log %RDIR%\%1-rec.log >nul
shift
goto next
