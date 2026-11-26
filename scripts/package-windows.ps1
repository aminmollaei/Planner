# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds a release of Planner for Windows and packs it into
#   dist\Planner-<version>-windows-x64.zip
# The zip holds Planner.exe with every Qt / MinGW DLL it needs, so it runs
# on a PC without Qt installed. Unzip anywhere and run Planner.exe.
#
# Usage (adjust the paths to your Qt installation):
#   powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1 -QtDir C:\Qt\6.8.3\mingw_64 -MinGW C:\Qt\Tools\mingw1310_64

param(
    [string]$QtDir = "C:\Qt6\6.8.3\mingw_64",
    [string]$MinGW = "C:\Qt6\Tools\mingw1310_64"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$env:PATH = "$MinGW\bin;$QtDir\bin;$env:PATH"

$version = (Select-String -Path "$root\CMakeLists.txt" -Pattern 'project\(Planner VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$build = "$root\build-release"
$out = "$root\dist\Planner"
$zip = "$root\dist\Planner-$version-windows-x64.zip"

Write-Host "Building Planner $version (Release)..."
# CMake wants forward slashes: backslashes become escape characters in its generated files.
$qtCMake = $QtDir -replace '\\', '/'
$gxx = "$MinGW\bin\g++.exe" -replace '\\', '/'
cmake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qtCMake" "-DCMAKE_CXX_COMPILER=$gxx"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
cmake --build $build
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Write-Host "Collecting files in $out..."
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Path $out | Out-Null
Copy-Item "$build\Planner.exe" $out
& "$QtDir\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw --compiler-runtime "$out\Planner.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

Copy-Item "$root\LICENSE" "$out\LICENSE.txt"
Copy-Item "$root\THIRD-PARTY-NOTICES.txt" $out

Write-Host "Zipping..."
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path $out -DestinationPath $zip
Write-Host "Done: $zip"
