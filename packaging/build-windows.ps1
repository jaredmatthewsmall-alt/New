# Builds Pillar on Windows and makes the installer.
#
#   Run from a "x64 Native Tools Command Prompt for VS 2022" PowerShell, with Qt 6.7+ installed
#   (Qt Multimedia and Qt Shader Tools modules; without Shader Tools the GPU drawing is left out):
#     powershell -ExecutionPolicy Bypass -File packaging\build-windows.ps1 -QtDir C:\Qt\6.8.1\msvc2022_64
#
# Result:  dist\Pillar\ (the program, ready to run or zip)  and  dist\Pillar-Setup-<version>.exe
# The installer step is skipped when NSIS (makensis) is not installed.

param(
    [string]$QtDir = $env:QTDIR,
    [string]$Version = "1.0.0",
    [string]$Config = "Release",
    [switch]$RequireGpu
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not $QtDir) { throw "Give the Qt folder with -QtDir (for example C:\Qt\6.8.1\msvc2022_64)" }
$env:PATH = "$QtDir\bin;$env:PATH"

$build = Join-Path $root "build"
$dist  = Join-Path $root "dist\Pillar"

$gpuFlag = if ($RequireGpu) { "-DPILLAR_REQUIRE_GPU=ON" } else { "-DPILLAR_REQUIRE_GPU=OFF" }
cmake -S . -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DCMAKE_PREFIX_PATH=$QtDir" -DPILLAR_BUILD_TESTS=ON $gpuFlag
if ($LASTEXITCODE) { throw "cmake configure failed" }
cmake --build $build --config $Config
if ($LASTEXITCODE) { throw "build failed" }
ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE) { throw "tests failed" }

if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
cmake --install $build --prefix $dist --config $Config
if ($LASTEXITCODE) { throw "install failed" }

# Qt DLLs, plugins (platforms, styles, image formats, multimedia/FFmpeg), the QML modules the GPU
# scene imports (Qt Quick, Qt Multimedia) and the VC++ runtime
windeployqt --release --no-translations --compiler-runtime --qmldir "$root\src\render\gpu" "$dist\Pillar.exe"
if ($LASTEXITCODE) { throw "windeployqt failed" }

$nsis = Get-Command makensis -ErrorAction SilentlyContinue
if (-not $nsis -and (Test-Path "${env:ProgramFiles(x86)}\NSIS\makensis.exe")) { $nsis = "${env:ProgramFiles(x86)}\NSIS\makensis.exe" }
if ($nsis) {
    & $nsis "-DVERSION=$Version" "packaging\installer.nsi"
    if ($LASTEXITCODE) { throw "makensis failed" }
    Write-Host "Installer: dist\Pillar-Setup-$Version.exe"
} else {
    Write-Host "NSIS not found: skipped the installer. The program is in $dist"
}
