# Build the Windows release zip of BattleTechRecomp.
#
#   .\tools\make_release.ps1 -Rom C:\dev\battletech.md
#
# Builds the release profile (with build.ps1) into ..\build\btech-release, stages
# the program, its DLLs (found by walking the exe's imports), assets, docs and
# every licence, then writes ..\build\BattleTechRecomp-windows-x64.zip and a
# .sha256 next to it. The ROM is only read for the build; the framework's archive
# step refuses ROMs, saves, settings and logs. Use -SkipBuild to package an
# existing release build. A DLL whose licence can't be found (no MSYS2 pacman)
# stops the script; -AllowMissingLicences turns that into a warning.
param(
    [string]$Rom,
    [string]$BuildDir = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'build\btech-release'),
    [string]$Out,
    [string]$MinGW = 'C:\msys64\mingw64\bin',
    [switch]$SkipBuild,
    [switch]$AllowMissingLicences
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$eng = Join-Path $root 'segagenesisrecomp'
. (Join-Path $eng 'tools\release\GenesisRelease.ps1')

if (-not $SkipBuild) {
    if (-not $Rom) { throw 'Pass -Rom <your BattleTech ROM> (or -SkipBuild for an existing release build).' }
    & (Join-Path $root 'build.ps1') -Rom $Rom -BuildDir $BuildDir -Profile release -MinGW $MinGW
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
}
$BuildDir = (Resolve-Path $BuildDir).Path
Assert-GenesisReleaseBuild -BuildDir $BuildDir
if (-not $Out) { $Out = Split-Path $BuildDir -Parent }
$archive = Join-Path $Out 'BattleTechRecomp-windows-x64.zip'

$bin = Join-Path $BuildDir 'bin'
$exe = Join-Path $bin 'BattleTechRecomp.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "Not built: $exe" }

# Stage: the program and what it reads at run time. Nothing a player made
# (settings, cheats.ini, saves, logs) is copied.
$stage = Join-Path $BuildDir 'release-stage'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item -LiteralPath $exe -Destination $stage
Get-ChildItem -LiteralPath $bin -Filter '*.dll' -File | Copy-Item -Destination $stage
foreach ($dir in 'assets', 'docs', 'tools') {
    $src = Join-Path $bin $dir
    if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination $stage -Recurse }
}
Copy-Item -LiteralPath (Join-Path $root 'README.md') -Destination $stage
$docs = Join-Path $stage 'docs\btech'
New-Item -ItemType Directory -Force $docs | Out-Null
Copy-Item -Path (Join-Path $root 'docs\*.md') -Destination $docs

# Every DLL the exe and SDL need, from the build folder and MinGW.
$searchDirs = @(Get-GenesisRuntimeSearchDirs -SearchDirs @($bin, $MinGW))
$added = @(Copy-RuntimeDllClosure -StageDir $stage -SearchDirs $searchDirs)
Assert-RuntimeDllClosure -StageDir $stage | Out-Null
Write-Host "DLLs added: $($added -join ', ')"

# Licences of the program's own parts (the same set as tools/package_linux.sh).
$lic = Join-Path $stage 'licenses'
New-Item -ItemType Directory -Force (Join-Path $lic 'libraries') | Out-Null
function Copy-Licence([string]$From, [string]$Name) {
    if (-not (Test-Path -LiteralPath $From)) { throw "Licence file missing: $From" }
    Copy-Item -LiteralPath $From -Destination (Join-Path $lic $Name)
}
Copy-Licence (Join-Path $root 'LICENSE.md') 'btechrecomp.txt'
Copy-Licence (Join-Path $eng 'LICENSE.md') 'segagenesisrecomp.txt'
Copy-Licence (Join-Path $root 'recomp-ui\LICENSE') 'recomp-ui.txt'
Copy-Licence (Join-Path $root 'recomp-ui\src\third_party\imgui\LICENSE.txt') 'Dear-ImGui.txt'
foreach ($d in 'm68k-recomp-core', 'z80-recomp-core', 'rbengine') {
    Copy-Licence (Join-Path $eng "external\$d\LICENSE") "$d.txt"
}
foreach ($f in 'clowncommon\LICENCE.txt', 'minicoro\LICENSE', 'superzazu\LICENSE', 'xxhash\LICENSE.txt', 'ymfm\LICENSE') {
    Copy-Licence (Join-Path $eng "runner\external\$f") "$(Split-Path $f -Parent).txt"
}
Copy-Licence (Join-Path $eng 'tools\release\licenses\GCC-Runtime-Exception-3.1.txt') 'GCC-Runtime-Exception-3.1.txt'
Copy-Licence (Join-Path $eng 'tools\release\licenses\GCC-GPL-3.0.txt') 'GCC-GPL-3.0.txt'

# Licences of the bundled DLLs: the files the owning MSYS2 package installs
# under share\licenses (the Windows counterpart of Debian's copyright files).
$msysRoot = Split-Path (Split-Path $MinGW -Parent) -Parent
$pacman = Join-Path $msysRoot 'usr\bin\pacman.exe'
$missing = @()
foreach ($dll in Get-ChildItem -LiteralPath $stage -Filter '*.dll' -File) {
    $source = Join-Path $MinGW $dll.Name
    $pkg = $null
    if ((Test-Path -LiteralPath $source) -and (Test-Path -LiteralPath $pacman)) {
        $pkg = (& $pacman -Qqo $source 2>$null | Select-Object -First 1)
    }
    if (-not $pkg) { $missing += $dll.Name; continue }
    $files = @(& $pacman -Qql $pkg 2>$null | Where-Object { $_ -match '/share/licenses/.+[^/]$' })
    if (-not $files.Count) { $missing += "$($dll.Name) ($pkg)"; continue }
    $dest = Join-Path $lic "libraries\$pkg"
    New-Item -ItemType Directory -Force $dest | Out-Null
    foreach ($f in $files) {
        $path = Join-Path $msysRoot ($f.TrimStart('/') -replace '/', '\')
        if (Test-Path -LiteralPath $path) { Copy-Item -LiteralPath $path -Destination $dest -Force }
    }
}
if ($missing.Count) {
    $msg = "No licence found for: $($missing -join ', ') (MSYS2's pacman finds them)."
    if (-not $AllowMissingLicences) { throw "$msg Pass -AllowMissingLicences to package anyway." }
    Write-Warning "$msg Add their licence texts to the zip before sharing it."
}

Write-GenesisReleaseArchive -BuildDir $BuildDir -StageDir $stage -Archive $archive
