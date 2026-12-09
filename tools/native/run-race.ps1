<#
A scripted pux-game run on Windows, for the test machines (8.3), the counterpart of
the shell lines used on Linux and macOS: the game with its own settings folder, the
input script, frames saved as PPM, its log; waits for it, then prints the exit code,
the time, the renderer's GL line and the frame rates (GTGL_LOG).

    powershell -NoProfile -ExecutionPolicy Bypass -File run-race.ps1 `
        -Game C:\x\out\pux-game.exe -Out C:\x\run1 -Script C:\x\repo\tools\native\express-end.txt `
        [-Shots 400:menu,4000:race,9500:end] [-Visible] [-Folder <game folder>] [-Options '-language english']

Hidden by default (PUX_HIDDEN=1: no sound, the desktop untouched); -Visible shows it,
with sound. Started over SSH the window has no desktop to show on: a visible run needs
the user's session (a scheduled task, or the user).
#>
param(
    [Parameter(Mandatory = $true)][string]$Game,
    [Parameter(Mandatory = $true)][string]$Out,
    [Parameter(Mandatory = $true)][string]$Script,
    [string]$Shots = '400:menu,4000:race,9500:end',
    [string]$Folder = '',
    [string]$Options = '',  # the game's options after the folder (PUE2: -language english)
    [switch]$Visible,
    [int]$TimeoutSec = 900
)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path (Join-Path $Out 'settings') | Out-Null
$env:GTGL_LOG = '1'
$env:PUX_SETTINGS_DIR = Join-Path $Out 'settings'
$env:PUX_SCRIPT = $Script
$env:PUX_SHOT = (($Shots -split ',') | ForEach-Object { $f, $n = $_ -split ':', 2; "${f}:$(Join-Path $Out "$n.ppm")" }) -join ','
if ($Visible) { Remove-Item Env:PUX_HIDDEN -ErrorAction SilentlyContinue } else { $env:PUX_HIDDEN = '1' }
$log = Join-Path $Out 'err.txt'
$start = @{ FilePath = $Game; PassThru = $true; NoNewWindow = $true
            RedirectStandardOutput = (Join-Path $Out 'out.txt'); RedirectStandardError = $log }
$argv = @()
if ($Folder) { $argv += $Folder }
if ($Options) { $argv += ($Options -split ' ') }
if ($argv.Count) { $start.ArgumentList = $argv }
$t = Get-Date
$p = Start-Process @start
$null = $p.Handle  # keeps the exit code readable after the process ends
if (-not $p.WaitForExit($TimeoutSec * 1000)) { $p.Kill(); Write-Output "KILLED after $TimeoutSec s" }
Write-Output ("exit {0} after {1} s" -f $p.ExitCode, [int]((Get-Date) - $t).TotalSeconds)
Get-Content $log | Where-Object { $_ -match 'GL:|error|Error|fail|vsync has|sound:' } | Select-Object -First 8
$fps = Get-Content $log | ForEach-Object { if ($_ -match 'frame \d+: .* (\d+) fps') { $Matches[1] } }
Write-Output ("fps every 500 frames: " + ($fps -join ' '))
Write-Output ("frames saved: " + @(Get-Content $log | Where-Object { $_ -match 'frame saved' }).Count)
