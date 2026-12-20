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
    [string]$Version = "2.0.0",
    [string]$Config = "Release",
    [switch]$RequireGpu,
    [switch]$RequireDeckLink,
    # AI upscaling: OpenVINO's CMake folder (<site-packages>\openvino\cmake after "pip install openvino")
    # and FFmpeg development files (include\ and lib\, the same major versions as Qt's FFmpeg) for video
    [string]$OpenVINODir = "",
    [string]$FFmpegDir = "",
    # ONNX Runtime for DirectML (NVIDIA, AMD and Intel graphics): a folder with onnxruntime.dll,
    # onnxruntime_providers_shared.dll and DirectML.dll (from the NuGet packages
    # Microsoft.ML.OnnxRuntime.DirectML and Microsoft.AI.DirectML), and their licence files (*.txt)
    [string]$OnnxRuntimeDir = "",
    [switch]$RequireAI,
    # The Pillar module for Bitfocus Companion needs Node.js (npm); stop if it can't be built
    [switch]$RequireCompanion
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
$aiFlags = @()
if ($OpenVINODir) { $aiFlags += "-DOpenVINO_DIR=$OpenVINODir" }
if ($FFmpegDir) { $aiFlags += "-DPILLAR_FFMPEG_DIR=$FFmpegDir" }
$aiFlags += $(if ($RequireAI) { "-DPILLAR_REQUIRE_AI=ON" } else { "-DPILLAR_REQUIRE_AI=OFF" })
cmake -S . -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DCMAKE_PREFIX_PATH=$QtDir" -DPILLAR_BUILD_TESTS=ON $gpuFlag $dlFlag @aiFlags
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
# HTTPS for the online Bibles (ESV, API.Bible) needs Qt's Windows TLS plugin
if (-not (Test-Path "$dist\tls\qschannelbackend.dll")) {
    $tlsSrc = Join-Path (Split-Path (Split-Path (Get-Command windeployqt).Source)) "plugins\tls\qschannelbackend.dll"
    if (-not (Test-Path $tlsSrc)) { throw "Qt's TLS plugin (qschannelbackend.dll) was not found" }
    New-Item -ItemType Directory -Force "$dist\tls" | Out-Null
    Copy-Item $tlsSrc "$dist\tls\"
}

# OpenVINO runtime for AI upscaling: the core, the IR reader, the NPU / graphics / processor plugins,
# automatic device choice and oneTBB. The other model readers (ONNX, TensorFlow, ...) aren't needed.
if ($OpenVINODir) {
    $ovLibs = Join-Path (Split-Path -Parent $OpenVINODir) "libs"
    $ovFiles = @("openvino.dll", "openvino_ir_frontend.dll", "openvino_intel_cpu_plugin.dll",
                 "openvino_intel_gpu_plugin.dll", "openvino_intel_npu_plugin.dll", "openvino_auto_plugin.dll",
                 "openvino_auto_batch_plugin.dll", "cache.json")
    foreach ($f in $ovFiles) {
        $src = Join-Path $ovLibs $f
        if (Test-Path $src) { Copy-Item $src $dist } elseif ($f -eq "openvino.dll") { throw "OpenVINO runtime not found in $ovLibs" }
    }
    Get-ChildItem $ovLibs -Filter "tbb*.dll" | Where-Object { $_.Name -notmatch "_debug" } | Copy-Item -Destination $dist
    Get-ChildItem $ovLibs -Filter "hwloc*.dll" -ErrorAction SilentlyContinue | Copy-Item -Destination $dist
    $ovInfo = Get-ChildItem (Split-Path -Parent (Split-Path -Parent $OpenVINODir)) -Directory -Filter "openvino-*.dist-info" | Select-Object -First 1
    $ovLic = Join-Path $dist "licenses\OpenVINO"
    New-Item -ItemType Directory -Force $ovLic | Out-Null
    if ($ovInfo) { Copy-Item -Recurse -Force (Join-Path $ovInfo.FullName "licenses\*") $ovLic }
    Write-Host "OpenVINO: $((Get-ChildItem $dist -Filter 'openvino*.dll').Count) libraries copied"
}

if ($OnnxRuntimeDir) {
    foreach ($f in @("onnxruntime.dll", "onnxruntime_providers_shared.dll", "DirectML.dll")) {
        $src = Join-Path $OnnxRuntimeDir $f
        if (-not (Test-Path $src)) { throw "$f not found in $OnnxRuntimeDir" }
        Copy-Item $src $dist
    }
    Get-ChildItem $OnnxRuntimeDir -Filter "*.txt" | Copy-Item -Destination "$dist\licenses"
    Write-Host "ONNX Runtime + DirectML copied"
}

# The Pillar module for Bitfocus Companion (Stream Deck buttons for Pillar): tested, packaged and put in
# companion\ next to Pillar.exe, where File ▸ Companion and Stream Deck shows it
$npm = Get-Command npm -ErrorAction SilentlyContinue
if ($npm) {
    $modVersion = (Get-Content "$root\companion-module\package.json" -Raw | ConvertFrom-Json).version
    if ($modVersion -ne $Version) { throw "companion-module\package.json has version $modVersion, Pillar $($Version): update it too" }
    Push-Location "$root\companion-module"
    try {
        npm ci --no-audit --no-fund
        if ($LASTEXITCODE) { throw "npm ci failed (companion-module)" }
        npm test
        if ($LASTEXITCODE) { throw "Companion module tests failed" }
        npx companion-module-build
        if ($LASTEXITCODE) { throw "Companion module build failed" }
    } finally { Pop-Location }
    New-Item -ItemType Directory -Force "$dist\companion" | Out-Null
    $tgz = "$dist\companion\companion-module-pillar-$Version.tgz"
    Move-Item -Force "$root\companion-module\pillar-$Version.tgz" $tgz
    Copy-Item $tgz (Join-Path $root "dist\companion-module-pillar-$Version.tgz")
    Write-Host "Companion module: dist\companion-module-pillar-$Version.tgz"
} elseif ($RequireCompanion) {
    throw "npm (Node.js 22) not found: the Companion module can't be built"
} else {
    Write-Host "npm not found: skipped the Companion module"
}

# Every DLL that Pillar.exe and the libraries next to it need must be there (or part of Windows), and
# every function Pillar.exe takes from them must be exported: otherwise Windows stops at start-up with
# "not found". Pillar links FFmpeg's import libraries but runs on Qt's FFmpeg DLLs, so check those too.
$dumpbin = Get-Command dumpbin -ErrorAction SilentlyContinue
if ($dumpbin) {
    $sys = "$env:SystemRoot\System32"
    $problems = @()
    foreach ($pe in Get-ChildItem $dist -File | Where-Object { $_.Extension -in ".exe", ".dll" }) {
        $deps = & dumpbin /nologo /dependents $pe.FullName | Where-Object { $_ -match '^\s+(\S+\.dll)\s*$' } | ForEach-Object { $Matches[1] }
        foreach ($dep in $deps) {
            if ($dep -like "api-ms-win-*" -or $dep -like "ext-ms-*") { continue }
            if (-not (Test-Path (Join-Path $dist $dep)) -and -not (Test-Path (Join-Path $sys $dep))) { $problems += "$($pe.Name) needs $dep, which is missing" }
        }
    }
    $imports = @{}
    $cur = $null
    foreach ($line in & dumpbin /nologo /imports "$dist\Pillar.exe") {
        if ($line -match '^\s{4}(\S+\.dll)\s*$') { $cur = $Matches[1]; $imports[$cur] = @(); continue }
        if ($cur -and $line -match '^\s+[0-9A-Fa-f]+\s+([A-Za-z_][A-Za-z0-9_@?$]*)\s*$') { $imports[$cur] += $Matches[1] }
    }
    foreach ($dll in $imports.Keys | Where-Object { $_ -match '^(av|sw|openvino)' }) {
        $path = Join-Path $dist $dll
        if (-not (Test-Path $path)) { continue }
        $exports = @{}
        foreach ($line in & dumpbin /nologo /exports $path) {
            if ($line -match '^\s+\d+\s+[0-9A-Fa-f]+\s+(?:[0-9A-Fa-f]{8}\s+)?(\S+)') { $exports[$Matches[1]] = $true }
        }
        foreach ($fn in $imports[$dll]) { if (-not $exports[$fn]) { $problems += "Pillar.exe uses $fn from $dll, which doesn't export it" } }
    }
    if ($problems) { $problems | ForEach-Object { Write-Host "  $_" }; throw "Pillar.exe would not start: missing libraries or functions (above)" }
    Write-Host "Libraries: every DLL and function Pillar.exe needs is there"
}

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
# it has every optional Bible ready to use (the installer offers them as tick boxes instead)
$stage = Join-Path $env:TEMP "pillar-portable-$Version"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item -Recurse $dist (Join-Path $stage "Pillar")
$opt = Join-Path $stage "Pillar\bibles\optional"
if (Test-Path $opt) {
    Get-ChildItem $opt -Filter *.json | Where-Object { $_.Name -ne "catalog.json" } | Move-Item -Destination (Join-Path $stage "Pillar\bibles")
    Remove-Item -Recurse -Force $opt
}
Compress-Archive -Path (Join-Path $stage "Pillar") -DestinationPath $zip
Remove-Item -Recurse -Force $stage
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
