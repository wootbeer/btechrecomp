# Build BattleTechRecomp on Windows with MSYS2 MinGW64, on any drive.
#
#   .\build.ps1 -Rom C:\dev\battletech.md
#   .\build.ps1 -Rom C:\dev\battletech.md -Profile release
#
# The engine's build_title.py refuses build folders on C:. This runs the same
# configure and build steps directly. The ROM is read, never copied.
param(
    [Parameter(Mandatory = $true)][string]$Rom,
    [string]$BuildDir = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\btech'),
    [ValidateSet('quick', 'review', 'release')][string]$Profile = 'quick',
    [ValidateSet('hle', 'lle', 'qa-stop')][string]$Execution = 'hle',
    [string]$MinGW = 'C:\msys64\mingw64\bin',
    [int]$Jobs = [Environment]::ProcessorCount
)
$ErrorActionPreference = 'Stop'

if (-not (Test-Path (Join-Path $MinGW 'gcc.exe'))) {
    Write-Error ("MinGW64 GCC not found in $MinGW. Install MSYS2, then run:`n" +
        '  C:\msys64\usr\bin\bash.exe -lc "pacman -S --needed --noconfirm mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-SDL2 mingw-w64-x86_64-pkgconf"' +
        "`nor pass -MinGW <folder>.")
}
$env:PATH = "$MinGW;$env:PATH"
foreach ($tool in 'cmake', 'ninja', 'gcc', 'g++') {
    $found = Get-Command $tool -ErrorAction SilentlyContinue
    if (-not $found) { Write-Error "$tool not found in $MinGW; install it with pacman (see above)." }
}
if (-not (Test-Path (Join-Path $PSScriptRoot 'segagenesisrecomp\cmake\GenesisTitle.cmake'))) {
    Write-Error 'Submodules missing. Run: git submodule update --init --recursive'
}

$romPath = (Resolve-Path $Rom).Path -replace '\\', '/'
New-Item -ItemType Directory -Force $BuildDir | Out-Null
$build = (Resolve-Path $BuildDir).Path

# A configure that failed before Ninja was found leaves a cache that keeps failing.
$cache = Join-Path $build 'CMakeCache.txt'
if ((Test-Path $cache) -and -not (Select-String -Path $cache -Pattern '^CMAKE_MAKE_PROGRAM:.*ninja' -Quiet)) {
    Write-Host "Removing stale CMake cache in $build"
    Remove-Item -Recurse -Force $build
    New-Item -ItemType Directory -Force $build | Out-Null
}

& cmake -S $PSScriptRoot -B $build -G Ninja -Wno-dev `
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF `
    "-DGENESIS_BUILD_PROFILE=$Profile" "-DGENESIS_EXECUTION_PROFILE=$Execution" `
    -DGENESIS_BUILD_TARGETS=BattleTechRecomp `
    "-DGENESIS_BUILD_ROM_btech=$romPath" "-DGENESIS_BUILD_ROM=$romPath" -DGENESIS_BUILD_ROM_PREFIX=btech `
    -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& cmake --build $build --target BattleTechRecomp --parallel $Jobs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Built $build\bin\BattleTechRecomp.exe"
