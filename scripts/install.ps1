<#
PickUp Express, from your own copy of the game (Windows 10 or 11, 64-bit).

    install.cmd <your copy of the game> <output folder>
    (or: powershell -ExecutionPolicy Bypass -File scripts\install.ps1 <copy> <output folder>)

Your copy: the CD's drive or folder, or an installed copy, or a disc image:
.cue with its .bin (or other files), CloneCD .ccd with its .img, or .iso. Only an
image with the audio tracks (.cue/.bin, CloneCD) gives the CD music, written into
the game folder as FLAC (lossless, about 200 MB). Today the
port plays the Brazilian release (Gugu Games, 2002), the Swedish PickUp
Express (2000) and PickUp Express 2 (English/Swedish, 2001; Swedish unless started
with -language english, as the original).

The script builds our programs from this repository. The first time it downloads
the compiler (llvm-mingw), CMake and Ninja into build-tools\ (about 250 MB to
download, 860 MB unpacked, each checked against its SHA-256), and SDL3's source during the build. Then it makes
the game folder from your copy (pux-install) and lays out <output folder>:
PickUpExpress.exe (the game: our pux-game.exe, named apart from the original's
Pickup.exe), game\ (without the original's exe: its data as pux-exe.dat),
pux-relay.exe, the licenses (LICENSE, THIRD-PARTY-LICENSES.md) and a shortcut
"PickUp Express".
Nothing of the game is in this repository; your copy is only read.

PUX_BUILD_DIR: where to build (default: build-release in the repository).
-Music flac|wav|none: the CD music as FLAC (the default), as WAV (the disc's
samples, about 300 MB) or none (pux-install --music=...; -NoMusic is none);
-NoShortcut: no shortcut (its target is an absolute path). build.ps1 uses
-NoShortcut for a package (8.4).
docs/port/install.md has the details.
#>
param(
    [Parameter(Mandatory = $true, Position = 0)][string]$Copy,
    [Parameter(Mandatory = $true, Position = 1)][string]$Out,
    [ValidateSet('flac', 'wav', 'none')][string]$Music = 'flac',
    [switch]$NoMusic,
    [switch]$NoShortcut
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'  # Invoke-WebRequest is slow with its progress bar
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Root = Split-Path -Parent $PSScriptRoot  # the repository (this is scripts\install.ps1)
$Tools = Join-Path $Root 'build-tools'
$Build = if ($env:PUX_BUILD_DIR) { $env:PUX_BUILD_DIR } else { Join-Path $Root 'build-release' }

function Die([string]$m) { Write-Host "install: $m" -ForegroundColor Red; exit 1 }

if (-not (Test-Path -LiteralPath $Copy)) { Die "${Copy}: not found" }
if ((Test-Path -LiteralPath $Out) -and (Get-ChildItem -LiteralPath $Out -Force | Select-Object -First 1)) {
    Die "${Out}: exists and is not empty"
}
if (-not [Environment]::Is64BitOperatingSystem) { Die 'a 64-bit Windows is needed' }

# ---- the tools: pinned releases, downloaded once ----
$Pinned = @(
    @{ Name = 'llvm-mingw'; Dir = 'llvm-mingw-20261202-ucrt-x86_64'; Exe = 'bin\x86_64-w64-mingw32-clang++.exe'; Into = '.'
       Url = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/llvm-mingw-20261202-ucrt-x86_64.zip'
       Sha = '89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158' },
    @{ Name = 'CMake'; Dir = 'cmake-4.5.1-windows-x86_64'; Exe = 'bin\cmake.exe'; Into = '.'
       Url = 'https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip'
       Sha = 'bfe6eadb245dc8213e0d3feea316b520cb2aae92f5667ffd76059ba6b05c430c' },
    @{ Name = 'Ninja'; Dir = 'ninja-1.13.2'; Exe = 'ninja.exe'; Into = 'ninja-1.13.2'
       Url = 'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip'
       Sha = '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65' }
)
function Get-Tool($t) {
    $exe = Join-Path (Join-Path $Tools $t.Dir) $t.Exe
    if (Test-Path -LiteralPath $exe) { return $exe }
    New-Item -ItemType Directory -Force -Path $Tools | Out-Null
    $zip = Join-Path $Tools ($t.Dir + '.zip')
    Write-Host "Downloading $($t.Name) ..."
    Invoke-WebRequest -Uri $t.Url -OutFile $zip -UseBasicParsing
    $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $zip).Hash.ToLower()
    if ($h -ne $t.Sha) { Remove-Item -LiteralPath $zip; Die "$($t.Name): the download's SHA-256 is $h, not the one expected" }
    $into = Join-Path $Tools $t.Into
    New-Item -ItemType Directory -Force -Path $into | Out-Null
    if (Get-Command tar.exe -ErrorAction SilentlyContinue) {
        & tar.exe -xf $zip -C $into  # Windows 10's bsdtar: much faster than Expand-Archive
        if ($LASTEXITCODE) { Die "$($t.Name): could not unpack $zip" }
    } else {
        Expand-Archive -LiteralPath $zip -DestinationPath $into -Force
    }
    Remove-Item -LiteralPath $zip
    if (-not (Test-Path -LiteralPath $exe)) { Die "$($t.Name): not where expected after unpacking ($exe)" }
    return $exe
}
$clang = Get-Tool $Pinned[0]
$cmake = Get-Tool $Pinned[1]
$ninja = Get-Tool $Pinned[2]
$bin = Split-Path -Parent $clang
$env:PATH = "$bin;$env:PATH"

# A native program's output into the log (UTF-8; Windows PowerShell's own
# redirection writes UTF-16), its exit code back. Windows PowerShell turns a
# native program's stderr lines into error records: written as plain text here,
# not stopped on.
New-Item -ItemType Directory -Force -Path $Build | Out-Null
$Log = Join-Path $Build 'install.log'
[IO.File]::WriteAllText($Log, '')
function Invoke-Logged([string]$exe, [string[]]$a) {
    $old = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $w = New-Object IO.StreamWriter($Log, $true, (New-Object Text.UTF8Encoding($false)))
    try {
        & $exe @a 2>&1 | ForEach-Object { $w.WriteLine("$_") }
        $code = $LASTEXITCODE
    } finally {
        $w.Close()
        $ErrorActionPreference = $old
    }
    return $code
}
# Paths for CMake with forward slashes: it copies some (the resource compiler's)
# into its generated files as they are, where a backslash starts an escape.
function To-CMake([string]$p) { return $p -replace '\\', '/' }

# ---- build ----
Write-Host "Building in $Build (the first time takes several minutes: SDL3 too)"
$cbin = To-CMake $bin
$code = Invoke-Logged $cmake @('-S', (To-CMake $Root), '-B', (To-CMake $Build), '-G', 'Ninja',
    "-DCMAKE_MAKE_PROGRAM=$(To-CMake $ninja)", '-DCMAKE_BUILD_TYPE=RelWithDebInfo', '-DPUX_BUNDLED_SDL=ON',
    "-DCMAKE_C_COMPILER=$cbin/x86_64-w64-mingw32-clang.exe", "-DCMAKE_CXX_COMPILER=$cbin/x86_64-w64-mingw32-clang++.exe",
    "-DCMAKE_RC_COMPILER=$cbin/x86_64-w64-mingw32-windres.exe")
if ($code) { Get-Content -LiteralPath $Log -Tail 20; Die "CMake failed (all of it in $Log)" }
$code = Invoke-Logged $cmake @('--build', $Build, '--target', 'pux-game', 'pux-install', 'pux-relay')
if ($code) { Select-String -LiteralPath $Log -Pattern 'error' | Select-Object -First 20 | ForEach-Object { $_.Line }; Die "the build failed (all of it in $Log)" }

# ---- the game folder, then the layout ----
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path
if ($NoMusic) { $Music = 'none' }
& (Join-Path $Build 'pux-install.exe') "--music=$Music" $Copy (Join-Path $Out 'game')
if ($LASTEXITCODE) { Die 'your copy could not be read (above)' }
# The game's own icon for pux-game.exe (Explorer, the taskbar, the shortcut):
# pux-install's copy of the original exe's, linked in here; kept in the build folder.
$ico = Join-Path $Out 'game\pux-icon.ico'
if (Test-Path -LiteralPath $ico) {
    Copy-Item -LiteralPath $ico -Destination (Join-Path $Build 'pux-icon.ico') -Force
    $code = Invoke-Logged $cmake @('-S', (To-CMake $Root), '-B', (To-CMake $Build), "-DPUX_GAME_ICON=$(To-CMake (Join-Path $Build 'pux-icon.ico'))")
    if (-not $code) { $code = Invoke-Logged $cmake @('--build', $Build, '--target', 'pux-game') }
    if ($code) { Die "the game's icon could not be linked into pux-game.exe (all of it in $Log)" }
}
# The game as PickUpExpress.exe: a name of its own, apart from the original's
# Pickup.exe (Task Manager, the firewall's prompt and the taskbar show it; game\
# keeps only its data since 10.6, pux-exe.dat).
foreach ($p in @(@('pux-game.exe', 'PickUpExpress.exe'), @('pux-relay.exe', 'pux-relay.exe'))) {
    Copy-Item -LiteralPath (Join-Path $Build $p[0]) -Destination (Join-Path $Out $p[1])
    & "$bin\x86_64-w64-mingw32-strip.exe" --strip-debug (Join-Path $Out $p[1])  # the symbol table stays, for the crash log (10.10)
}
# The licenses beside the game (10.8.3): ours and the libraries linked in.
foreach ($f in @('LICENSE', 'THIRD-PARTY-LICENSES.md')) { Copy-Item -LiteralPath (Join-Path $Root $f) -Destination (Join-Path $Out $f) }
if ($NoShortcut) { Write-Host "Done: $Out\PickUpExpress.exe"; exit 0 }
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut((Join-Path $Out 'PickUp Express.lnk'))
$lnk.TargetPath = Join-Path $Out 'PickUpExpress.exe'
$lnk.WorkingDirectory = $Out
$lnk.Save()
Write-Host "Done: run $Out\PickUpExpress.exe (or the shortcut ""PickUp Express"" there)"
