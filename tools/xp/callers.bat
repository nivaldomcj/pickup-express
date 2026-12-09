@echo off
rem callers.bat <name> [<name> ...]: replay each <name>.pxr with the original alone and no
rem PXGAME, so pxrec compares the rand and clock callers too (refrep.bat sets PXGAME, and with
rem it set pxrec compares no callers: docs/dev/replay.md); PXDBG=1; the log <name>-callers.log.
rem REL=sv (C:\PickupRecSv, PUE1) and REL=en (C:\PickupRecEn, PUE2) as refrep.bat, with the
rem same GAMELANG and DRIVER. DIR=<folder> runs the game from another folder (the original
rem PUE2 on our Cc.dll: C:\PickupEnOur, a name as long as C:\PickupRecEn), the recordings
rem and ref.cfg staying in the release's folder. Start it from the desktop (the Run box).
set RDIR=C:\PickupRec
set CFG=%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg
set EXE=Pickup.exe
if "%DRIVER%"=="" set DRIVER=gtDirect3D
if /i "%REL%"=="sv" set RDIR=C:\PickupRecSv
if /i "%REL%"=="sv" set CFG=C:\Pickup.cfg
if /i "%REL%"=="en" set RDIR=C:\PickupRecEn
if /i "%REL%"=="en" set CFG=%USERPROFILE%\Local Settings\Application Data\Pickup.cfg
if /i "%REL%"=="en" set EXE=Pickup2.exe
if "%DIR%"=="" set DIR=%RDIR%
set PXGAME=
set PXDBG=1
set PXLIVE=
set PXSCRIPT=
cd /d %DIR%
:next
if "%1"=="" goto :eof
copy /y %RDIR%\ref.cfg "%CFG%" >nul
set PXREC=replay:%RDIR%\%1.pxr
if "%GAMELANG%"=="" start "" /wait %EXE% -driver %DRIVER%
if not "%GAMELANG%"=="" start "" /wait %EXE% -driver %DRIVER% -language %GAMELANG%
copy /y pxrec.log %RDIR%\%1-callers.log >nul
shift
goto next
