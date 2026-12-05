<#
PickUp Express packages that carry the game (milestone 8.10), made on Windows
from your own copy (Windows 10 or 11, 64-bit):

    build.cmd --target=windows --source=<your copy> [--output=<folder>]

--target   windows: the folder "PickUp Express" (PickUpExpress.exe, game\,
           pux-relay.exe) and the same as PickUp_Express-windows-x64.zip.
           (appimage and dmg, and the others to come, are made by build.sh
           on macOS or Linux.)
--source   your copy, as for install.cmd: the CD's drive or folder, an
           installed copy, a .cue with its .bin, a CloneCD .ccd, or an .iso
--output   where the folder and the zip go (default: the current folder)

The package holds our programs and the game's files from your copy, without
the CD music for now (docs/improvements.md 11.4), and plays on another
computer as it is: unzip it and run PickUpExpress.exe. The build is
install.ps1's (its tools, downloaded once into build-tools\). docs/install.md
has the details.
#>
$ErrorActionPreference = 'Stop'
function Die([string]$m) { Write-Host "build: $m" -ForegroundColor Red; exit 1 }
$Usage = 'usage: build.cmd --target=windows --source=<your copy> [--output=<folder>]'

# The options as build.sh takes them (no param block: "--target=..." stays a
# plain argument).
$Target = ''; $Source = ''; $Output = '.'
foreach ($a in $args) {
    if ($a -match '^--target=(.*)$') { $Target = $Matches[1].ToLower() }
    elseif ($a -match '^--source=(.*)$') { $Source = $Matches[1] }
    elseif ($a -match '^--output=(.*)$') { $Output = $Matches[1] }
    elseif ($a -in @('-h', '--help', '/?')) { Write-Host $Usage; exit 0 }
    else { Write-Host $Usage; Die "unknown option $a" }
}
if (-not $Target -or -not $Source) { Write-Host $Usage; exit 2 }
switch ($Target) {
    'windows' { }
    'appimage' { Die '--target=appimage is made by build.sh, on macOS or Linux (Docker)' }
    'dmg' { Die '--target=dmg is made by build.sh, on macOS' }
    { $_ -in @('deb', 'rpm') } { Die "--target=$Target is not made yet (milestone 8.10)" }
    default { Die "unknown target ""$Target"" (windows)" }
}
if (-not (Test-Path -LiteralPath $Source)) { Die "${Source}: not found" }

New-Item -ItemType Directory -Force -Path $Output | Out-Null
$Output = (Resolve-Path -LiteralPath $Output).Path
$Folder = Join-Path $Output 'PickUp Express'
$Zip = Join-Path $Output 'PickUp_Express-windows-x64.zip'
if (Test-Path -LiteralPath $Folder) { Die "$Folder exists already: remove it first" }

# The folder: install.ps1's layout, without the CD music and the shortcut.
& (Join-Path $PSScriptRoot 'install.ps1') $Source $Folder -NoMusic -NoShortcut
if ($LASTEXITCODE) { exit $LASTEXITCODE }

# The zip, with the folder in it, made entry by entry: ZipFile's
# CreateFromDirectory under Windows PowerShell 5.1 (.NET Framework) writes '\'
# in the names, and given an encoding other than Encoding.UTF8 itself it does
# not flag UTF-8 names, which unzippers then read in the DOS code page (13 of
# the game's names have Swedish letters: Towns\Downtown\textures\ and others).
# ZipArchive's own choice, no encoding given: ASCII, or UTF-8 with the flag.
Write-Host "Zipping into $Zip"
if (Test-Path -LiteralPath $Zip) { Remove-Item -LiteralPath $Zip }
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$fs = [IO.File]::Open($Zip, [IO.FileMode]::CreateNew)
$za = New-Object IO.Compression.ZipArchive($fs, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($f in Get-ChildItem -LiteralPath $Folder -Recurse -File) {
        $name = $f.FullName.Substring($Output.Length).TrimStart('\') -replace '\\', '/'
        $null = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($za, $f.FullName, $name, [IO.Compression.CompressionLevel]::Optimal)
    }
} finally {
    $za.Dispose()
    $fs.Dispose()
}
$mb = [math]::Round((Get-Item -LiteralPath $Zip).Length / 1MB, 1)
Write-Host "Done: $Folder, and $Zip ($mb MB): unzip it on the other computer and run PickUpExpress.exe"
