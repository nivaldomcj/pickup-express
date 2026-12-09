@echo off
rem snap.bat <name> <script> [n]: record <script>.txt into <name>.pxr with PXSNAP=<n> (default
rem 6000: the first n vehicle updates snapshot for the offline checks, docs/dev/replay.md), from
rem ref.cfg, through pxrec.bat (the game ends with the script's way out). REL=sv / REL=en take
rem the release's folder as refrec.bat does (C:\PickupRecSv, C:\PickupRecEn).
set RDIR=C:\PickupRec
set CFG=%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg
if /i "%REL%"=="sv" set RDIR=C:\PickupRecSv
if /i "%REL%"=="sv" set CFG=C:\Pickup.cfg
if /i "%REL%"=="en" set RDIR=C:\PickupRecEn
if /i "%REL%"=="en" set CFG=%USERPROFILE%\Local Settings\Application Data\Pickup.cfg
set N=%3
if "%N%"=="" set N=6000
copy /y %RDIR%\ref.cfg "%CFG%" >nul
set PXSNAP=%N%
set N=
call c:\tools\pxrec.bat record %RDIR%\%1.pxr %RDIR%\%2.txt - %RDIR%
