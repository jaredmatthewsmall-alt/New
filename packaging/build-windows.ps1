# Builds Pillar on Windows and makes the installer.
#
#   Run from a "x64 Native Tools Command Prompt for VS 2022" PowerShell, with Qt 6.7+ installed
#   (Qt Multimedia and Qt Shader Tools modules; without Shader Tools the GPU drawing is left out):
#     powershell -ExecutionPolicy Bypass -File packaging\build-windows.ps1 -QtDir C:\Qt\6.8.1\msvc2022_64
#
# Result:  dist\Pillar\ (the program), dist\Pillar-Portable-<version>.zip and dist\Pillar-Setup-<version>.exe
# The installer step is skipped when NSIS (makensis) is not installed.

param(
    [string]$QtDir = $env:QTDIR,
    [string]$Version = "1.0.0",
    [string]$Config = "Release",
    [switch]$RequireGpu,
    [switch]$RequireDeckLink
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not $QtDir) { throw "Give the Qt folder with -QtDir (for example C:\Qt\6.8.1\msvc2022_64)" }
$env:PATH = "$QtDir\bin;$env:PATH"

$build = Join-Path $root "build"
$dist  = Join-Path $root "dist\Pillar"

$gpuFlag = if ($RequireGpu) { "-DPILLAR_REQUIRE_GPU=ON" } else { "-DPILLAR_REQUIRE_GPU=OFF" }
# Blackmagic DeckLink support needs MIDL (part of the Windows SDK, on the PATH in a VS developer prompt)
$dlFlag = if ($RequireDeckLink) { "-DPILLAR_REQUIRE_DECKLINK=ON" } else { "-DPILLAR_REQUIRE_DECKLINK=OFF" }
cmake -S . -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DCMAKE_PREFIX_PATH=$QtDir" -DPILLAR_BUILD_TESTS=ON $gpuFlag $dlFlag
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

# Record the FFmpeg libraries that ship (licences\ffmpeg-build.txt) and make sure they are the LGPL
# build: a GPL or "nonfree" FFmpeg must not go into a Pillar release.
$ff = Get-ChildItem $dist -Recurse -Include "avutil-*.dll","avcodec-*.dll","avformat-*.dll","swresample-*.dll","swscale-*.dll"
$avutil = $ff | Where-Object { $_.Name -like "avutil-*" } | Select-Object -First 1
if (-not $avutil) { throw "FFmpeg (avutil-*.dll) was not deployed: video playback would not work" }
$text = [System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($avutil.FullName))
$m = [regex]::Match($text, "(nonfree and unredistributable|L?GPL version [0-9.]+ or later)")
if (-not $m.Success) { throw "Could not read the licence of $($avutil.Name)" }
if (-not $m.Value.StartsWith("LGPL")) { throw "The deployed FFmpeg is not an LGPL build ($($m.Value)); it can't be shipped" }
$lines = @("FFmpeg libraries shipped with this copy of Pillar (deployed with Qt Multimedia):", "")
foreach ($f in $ff) {
    $v = $f.VersionInfo.ProductVersion
    $lines += "  " + $f.FullName.Substring($dist.Length + 1) + $(if ($v) { "   (version $v)" } else { "" })
}
$lines += "", "Licence reported by $($avutil.Name): $($m.Value)"
$lines += "Source code: https://ffmpeg.org/download.html"
Set-Content -Path "$dist\licenses\ffmpeg-build.txt" -Value $lines -Encoding UTF8
Write-Host "FFmpeg: $($ff.Count) libraries, $($m.Value)"

# Portable copy: the same folder as a zip (unzip anywhere and run Pillar.exe)
$zip = Join-Path $root "dist\Pillar-Portable-$Version.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $dist -DestinationPath $zip
Write-Host "Portable: dist\Pillar-Portable-$Version.zip"

$nsis = Get-Command makensis -ErrorAction SilentlyContinue
if (-not $nsis -and (Test-Path "${env:ProgramFiles(x86)}\NSIS\makensis.exe")) { $nsis = "${env:ProgramFiles(x86)}\NSIS\makensis.exe" }
if ($nsis) {
    & $nsis "-DVERSION=$Version" "packaging\installer.nsi"
    if ($LASTEXITCODE) { throw "makensis failed" }
    Write-Host "Installer: dist\Pillar-Setup-$Version.exe"
} else {
    Write-Host "NSIS not found: skipped the installer. The program is in $dist"
}
