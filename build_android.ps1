# Build the BattleTech Recomp Android APK on Windows with Android Studio's SDK.
#
#   .\build_android.ps1 -Rom C:\dev\battletech.md
#   .\build_android.ps1 -Rom C:\dev\battletech.md -Install     # also adb install to a phone
#   .\build_android.ps1 -Rom C:\dev\battletech.md -SigningFile C:\Users\you\android-keys\btech.properties
#                                                     # signed release APK (see README)
#
# Needs MSYS2 MinGW64 (the same packages as build.ps1) and Android Studio with, in
# SDK Manager: Android SDK Platform 35, SDK Build-Tools 35.0.0, NDK 27.1.12297006
# and Android SDK Platform-Tools. Gradle 8.11.1 is downloaded on first run.
param(
    [Parameter(Mandatory = $true)][string]$Rom,
    [string]$BuildDir = (Join-Path $PSScriptRoot 'build\android'),
    [ValidateSet('quick', 'review', 'release')][string]$Profile = 'quick',
    [ValidateSet('arm64-v8a', 'armeabi-v7a', 'x86_64')][string]$Abi = 'arm64-v8a',
    [string]$Sdk = $(if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { Join-Path $env:LOCALAPPDATA 'Android\Sdk' }),
    [string]$Jdk,
    [string]$MinGW = 'C:\msys64\mingw64\bin',
    [int]$Jobs = [Environment]::ProcessorCount,
    [string]$SigningFile,
    [switch]$Install
)
$ErrorActionPreference = 'Stop'

if (-not (Test-Path (Join-Path $MinGW 'gcc.exe'))) {
    Write-Error "MinGW64 GCC not found in $MinGW. Install MSYS2 and the packages listed in build.ps1, or pass -MinGW <folder>."
}
# The Android Gradle plugin needs Java 17+ and Gradle 8.11.1 runs on Java 23 at most.
# Without -Jdk, use the first Java 17-23 from Android Studio, JAVA_HOME, ~\.jdks or
# the usual JDK install folders.
function Get-JavaMajor([string]$home_) {
    if (-not $home_ -or -not (Test-Path (Join-Path $home_ 'bin\java.exe'))) { return 0 }
    $release = Join-Path $home_ 'release'
    if (-not (Test-Path $release)) { return 0 }
    $line = Select-String -Path $release -Pattern '^JAVA_VERSION="([0-9]+)(\.([0-9]+))?' | Select-Object -First 1
    if (-not $line) { return 0 }
    $major = [int]$line.Matches[0].Groups[1].Value
    if ($major -eq 1) { $major = [int]$line.Matches[0].Groups[3].Value }   # 1.8 -> 8
    return $major
}
if ($Jdk) {
    $candidates = @($Jdk)
} else {
    $roots = @((Join-Path $HOME '.jdks'), 'C:\Program Files\Eclipse Adoptium', 'C:\Program Files\Java',
        'C:\Program Files\Microsoft', 'C:\Program Files\Zulu', 'C:\Program Files\Amazon Corretto')
    $candidates = @('C:\Program Files\Android\Android Studio\jbr', $env:JAVA_HOME) +
        @($roots | ForEach-Object { Get-ChildItem $_ -Directory -ErrorAction SilentlyContinue } | ForEach-Object FullName)
}
$found = $null
foreach ($c in $candidates) {
    $v = Get-JavaMajor $c
    if ($v -ge 17 -and $v -le 23) { $found = $c; break }
    if ($c -and $v -gt 0) { Write-Host "Skipping Java $v at $c (Java 17 to 23 is needed)" }
}
if (-not $found) {
    Write-Error ("No Java 17 to 23 found. Install JDK 21, e.g.:`n" +
        "  winget install EclipseAdoptium.Temurin.21.JDK`n" +
        "or pass -Jdk <folder>.")
}
$Jdk = $found
Write-Host "Using Java $(Get-JavaMajor $Jdk) at $Jdk"
$missing = @()
foreach ($item in @(
        @('platforms\android-35', 'Android SDK Platform 35 (SDK Platforms tab)'),
        @('build-tools\35.0.0', 'Android SDK Build-Tools 35.0.0 (SDK Tools tab, Show Package Details)'),
        @('ndk\27.1.12297006', 'NDK (Side by side) 27.1.12297006 (SDK Tools tab, Show Package Details)'))) {
    if (-not (Test-Path (Join-Path $Sdk $item[0]))) { $missing += "  - " + $item[1] }
}
if ($missing) {
    $ndks = Get-ChildItem (Join-Path $Sdk 'ndk') -Directory -ErrorAction SilentlyContinue | ForEach-Object Name
    if ($ndks) { $missing += "  (NDK versions found in ${Sdk}\ndk: " + ($ndks -join ', ') + ')' }
    else { $missing += "  (no NDK found in ${Sdk}\ndk)" }
    Write-Error ("Missing from the Android SDK at ${Sdk}:`n" + ($missing -join "`n") +
        "`nIn Android Studio open Tools > SDK Manager, tick these and press Apply, or pass -Sdk <folder>.")
}
if (-not (Test-Path (Join-Path $PSScriptRoot 'segagenesisrecomp\platform\android\app.gradle'))) {
    Write-Error 'Submodules missing. Run: git submodule update --init --recursive'
}

$env:JAVA_HOME = $Jdk
$env:ANDROID_HOME = $Sdk
$env:PATH = "$Jdk\bin;$MinGW;$env:PATH"
foreach ($tool in 'cmake', 'ninja', 'gcc', 'g++', 'python') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { Write-Error "$tool not found on PATH." }
}

$extra = @()
if ($SigningFile) { $extra = @('--signing', $SigningFile) }
& python (Join-Path $PSScriptRoot 'tools\android_build.py') --rom $Rom --build-dir $BuildDir `
    --android-sdk $Sdk --android-abi $Abi --profile $Profile --jobs $Jobs @extra
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$apk = Get-ChildItem -Filter 'BattleTechRecomp-android-*.apk' $BuildDir | Sort-Object LastWriteTime | Select-Object -Last 1
if (-not $apk) { Write-Error 'The build finished but no APK was found.' }
Write-Host "Built $($apk.FullName)"
if ($Install) {
    & (Join-Path $Sdk 'platform-tools\adb.exe') install -r $apk.FullName
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
