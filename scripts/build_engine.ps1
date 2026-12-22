# Build the GameEngine dependency and stage it for this repo.
#
# Usage (from the CPP-Snake-Game folder):
#   powershell -ExecutionPolicy Bypass -File scripts/build_engine.ps1
#
# What it does:
#   1. Locates Visual Studio Build Tools (vswhere) and imports its environment.
#   2. Configures the sibling 2D-3D-GameEngine checkout with Ninja + vcpkg
#      (GLFW comes from vcpkg; see -DCMAKE_TOOLCHAIN_FILE below).
#   3. Builds and installs the engine (headers + Engine.lib + CMake package)
#      into .engine-stage/ inside this repo, which CMakeLists.txt finds by
#      default. .engine-stage/ is git-ignored.
#
# Requirements: Visual Studio 2022 Build Tools (or full VS) with the C++
# workload, and a bootstrapped vcpkg (default: C:\Users\<you>\vcpkg) with the
# glfw3 package installed for x64-windows.
#   vcpkg install glfw3:x64-windows

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$EngineRepo = Join-Path (Split-Path -Parent $RepoRoot) '2D-3D-GameEngine'
$StageDir = Join-Path $RepoRoot '.engine-stage'
$VcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { Join-Path $env:USERPROFILE 'vcpkg' }
$VcpkgToolchain = Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake'

if (-not (Test-Path $EngineRepo)) {
    throw "Engine repo not found at $EngineRepo. Clone NovrusShehaj/2D-3D-GameEngine next to this repo, or set -EngineRepo."
}
if (-not (Test-Path $VcpkgToolchain)) {
    throw "vcpkg toolchain not found at $VcpkgToolchain. Install vcpkg and run: vcpkg install glfw3:x64-windows"
}

# Locate Visual Studio Build Tools / VS and its bundled CMake + Ninja.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found; install Visual Studio 2022 Build Tools.' }
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) { throw 'Visual Studio 2022 with the C++ workload not found.' }

$cmakeExe = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ninjaExe = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $cmakeExe)) { throw "cmake.exe not found under $vsPath" }
if (-not (Test-Path $vcvars)) { throw "vcvars64.bat not found under $vsPath" }

# Import the MSVC environment into this PowerShell session, then build.
$vsenv = & cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path ("Env:" + $matches[1]) -Value $matches[2] }
}

$buildDir = Join-Path $EngineRepo 'build\snake-stage'

& $cmakeExe -S $EngineRepo -B $buildDir -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_TOOLCHAIN_FILE=$($VcpkgToolchain -replace '\','/') `
    -DENGINE_BUILD_TESTS=OFF `
    -DENGINE_BUILD_SANDBOX=OFF `
    -DENGINE_ENABLE_INSTALL=ON `
    "-DCMAKE_INSTALL_PREFIX=$($StageDir -replace '\','/')"
if ($LASTEXITCODE -ne 0) { throw 'Engine configure failed.' }

& $cmakeExe --build $buildDir --target install --parallel
if ($LASTEXITCODE -ne 0) { throw 'Engine build/install failed.' }

Write-Host "Engine staged at $StageDir"
Write-Host 'Now build the game:'
Write-Host "  `"$cmakeExe`" -S `"$RepoRoot`" -B `"$RepoRoot\build`" -G Ninja"
Write-Host "  `"$cmakeExe`" --build `"$RepoRoot\build`""