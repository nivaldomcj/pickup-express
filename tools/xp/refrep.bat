@echo off
rem refrep.bat <name> [<name> ...]: replay each C:\PickupRec\<name>.pxr with the original
rem (C:\PickupRec) and then with our Pickup.exe (C:\PickupStandalone), gtDirect3D, one
rem after the other (start /wait; a replay ends when its input runs out), each from
rem C:\PickupRec\ref.cfg as recorded; pxrec.log kept as C:\PickupRec\<name>-orig.log and
rem <name>-ours.log. PXDBG=1 (and PUX_LOG=1 for our exe) puts the game's log in them, so
rem they name the town ("PathFinder: m_nPositions"). Start it from the desktop (the Run
rem box), not over SSH. ORIGONLY=1 skips our exe, OURSONLY=1 the original; a second
rem replay of the same name overwrites its logs. REPGAME=<PXGAME value> (e.g. all) replays the original with our
rem ported functions substituted (docs/game-port.md), its log <name>-orig-game.log.
rem PXDSLOG=1: the DirectSound calls too, kept as <name>-ds-orig[-game].log and
rem <name>-ds-ours.log (docs/sound.md).
rem Our exe plays the CD music through real MCI here (PUX_CD=real), as the original,
rem so its MCI and mixer calls compare (docs/cd-music.md).
set CFG=%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg
set PXGAME=%REPGAME%
set TAG=
if not "%REPGAME%"=="" set TAG=-game
set PXDBG=1
set PUX_LOG=1
set PXLIVE=
set PXSCRIPT=
:next
if "%1"=="" goto :eof
set PXREC=replay:C:\PickupRec\%1.pxr
if "%OURSONLY%"=="1" goto ours
copy /y C:\PickupRec\ref.cfg "%CFG%" >nul
cd /d C:\PickupRec
if exist pxds.log del pxds.log
start "" /wait Pickup.exe -driver gtDirect3D
copy /y pxrec.log C:\PickupRec\%1-orig%TAG%.log >nul
if exist pxds.log copy /y pxds.log C:\PickupRec\%1-ds-orig%TAG%.log >nul
if "%ORIGONLY%"=="1" goto skipours
:ours
copy /y C:\PickupRec\ref.cfg "%CFG%" >nul
cd /d C:\PickupStandalone
if exist pxds.log del pxds.log
set PUX_CD=real
start "" /wait Pickup.exe -driver gtDirect3D
set PUX_CD=
copy /y pxrec.log C:\PickupRec\%1-ours.log >nul
if exist pxds.log copy /y pxds.log C:\PickupRec\%1-ds-ours.log >nul
:skipours
shift
goto next
