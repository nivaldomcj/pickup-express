@echo off
rem refrep.bat <name> [<name> ...]: replay each C:\PickupRec\<name>.pxr with the original
rem (C:\PickupRec) and then with our Pickup.exe (C:\PickupStandalone), gtDirect3D, one
rem after the other (start /wait; a replay ends when its input runs out), each from
rem C:\PickupRec\ref.cfg as recorded; pxrec.log kept as C:\PickupRec\<name>-orig.log and
rem <name>-ours.log. PXDBG=1 (and PUX_LOG=1 for our exe) puts the game's log in them, so
rem they name the town ("PathFinder: m_nPositions"). Start it from the desktop (the Run
rem box), not over SSH. ORIGONLY=1 skips our exe, OURSONLY=1 the original; a second
rem replay of the same name overwrites its logs. REPGAME=<PXGAME value> (e.g. all) replays the original with our
rem ported functions substituted (docs/port/game-port.md), its log <name>-orig-game.log.
rem PXDSLOG=1: the DirectSound calls too, kept as <name>-ds-orig[-game].log and
rem <name>-ds-ours.log (docs/game/sound.md).
rem Our exe plays the CD music through real MCI here (PUX_CD=real), as the original,
rem so its MCI and mixer calls compare (docs/game/cd-music.md).
rem REL=sv: PUE1, the Swedish release (10.4): the original in C:\PickupRecSv, with its own
rem scripts, recordings and ref.cfg there, and its settings file C:\Pickup.cfg (PUE1 keeps it
rem there, docs/original/pue1-exe.md).
rem REL=en: PUE2, the English/Swedish release (10.5): the original Pickup2.exe in
rem C:\PickupRecEn, with its own scripts, recordings and ref.cfg there, and its settings file
rem Pickup.cfg in Local Settings\Application Data (PT-BR's folder, another name:
rem docs/original/pue2-exe.md). GAMELANG=<language> starts it with -language <language>
rem (english: english.lang in the folder; without it the game plays Swedish); record and
rem replay with the same GAMELANG (the command line is in the exe's heap, as the environment).
rem Neither has a standalone exe of ours (10.4, 10.5), so only the original replays.
rem DRIVER=<renderer> (default gtDirect3D): a recording replays only with the renderer it
rem was made with (the x87 precision differs): the LAN sessions recorded with gtSoftware.
set RDIR=C:\PickupRec
if "%DRIVER%"=="" set DRIVER=gtDirect3D
set CFG=%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg
if /i "%REL%"=="sv" set RDIR=C:\PickupRecSv
if /i "%REL%"=="sv" set CFG=C:\Pickup.cfg
if /i "%REL%"=="sv" set ORIGONLY=1
if /i "%REL%"=="en" set RDIR=C:\PickupRecEn
if /i "%REL%"=="en" set CFG=%USERPROFILE%\Local Settings\Application Data\Pickup.cfg
if /i "%REL%"=="en" set ORIGONLY=1
rem The list goes to pxgame.txt and PXGAME only names it (the same text in every
rem replay), REPGAME and TAG are cleared before the game starts: the exe's msvcrt copies
rem the environment into its heap, so a different environment moves the heap blocks and
rem the leftovers the original reads (docs/dev/replay.md, 10.4.5).
rem "if defined": a long list expanded twice on one line passes cmd's 8,191 characters.
rem REPFILE=<file>: the list from a file instead (a batch or a half of one, longer than the
rem Run box takes); copied as pxgame.txt.
if not defined REPGAME if not defined REPFILE if exist %RDIR%\pxgame.txt del %RDIR%\pxgame.txt
if defined REPGAME echo %REPGAME%> %RDIR%\pxgame.txt
if defined REPFILE copy /y "%REPFILE%" %RDIR%\pxgame.txt >nul
set REPGAME=
set REPFILE=
set PXGAME=@pxgame.txt
set TAG=
set PXDBG=1
set PUX_LOG=1
set PXLIVE=
set PXSCRIPT=
:next
if "%1"=="" goto :eof
set PXREC=replay:%RDIR%\%1.pxr
if "%OURSONLY%"=="1" goto ours
copy /y %RDIR%\ref.cfg "%CFG%" >nul
cd /d %RDIR%
if exist pxds.log del pxds.log
rem No variable of this script's own reaches the game: msvcrt copies the environment and
rem the command line into the exe's heap, so both keep the recording's exact text.
if /i not "%REL%"=="en" start "" /wait Pickup.exe -driver %DRIVER%
if /i "%REL%"=="en" if "%GAMELANG%"=="" start "" /wait Pickup2.exe -driver %DRIVER%
if /i "%REL%"=="en" if not "%GAMELANG%"=="" start "" /wait Pickup2.exe -driver %DRIVER% -language %GAMELANG%
if exist pxgame.txt set TAG=-game
copy /y pxrec.log %RDIR%\%1-orig%TAG%.log >nul
if exist pxds.log copy /y pxds.log %RDIR%\%1-ds-orig%TAG%.log >nul
set TAG=
if "%ORIGONLY%"=="1" goto skipours
:ours
copy /y C:\PickupRec\ref.cfg "%CFG%" >nul
cd /d C:\PickupStandalone
if exist pxds.log del pxds.log
set PUX_CD=real
start "" /wait Pickup.exe -driver %DRIVER%
set PUX_CD=
copy /y pxrec.log C:\PickupRec\%1-ours.log >nul
if exist pxds.log copy /y pxds.log C:\PickupRec\%1-ds-ours.log >nul
:skipours
shift
goto next
