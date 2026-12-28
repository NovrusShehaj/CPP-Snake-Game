# One-shot Windows build: stage GameEngine, then configure/build the game.
#
# Usage (from the CPP-Snake-Game folder, plain PowerShell is fine):
#   powershell -ExecutionPolicy Bypass -File scripts/build.ps1
#
# This wraps scripts/build_engine.ps1 so the MSVC environment it imports stays
# in the same process for the game's CMake configure and build. Engine-only
# staging is still available via scripts/build_engine.ps1.
#
# Parameters:
#   -EngineRepo <path>   Engine checkout (default: ../2D-3D-GameEngine)
#   -VcpkgRoot <path>    vcpkg root (default: $env:VCPKG_ROOT or ~/vcpkg)
#   -SkipPinCheck        Build whatever revision the engine checkout is on
#   -AllowNewerEngine    Accept a checkout strictly ahead of the pin (the pin
#                        must be an ancestor of the checkout's HEAD)

param(
    [string]$EngineRepo = '',
    [string]$VcpkgRoot = '',
    [switch]$SkipPinCheck,
    [switch]$AllowNewerEngine
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$engineScript = Join-Path $PSScriptRoot 'build_engine.ps1'

# Stages the engine and imports the MSVC environment into this process.
& $engineScript -EngineRepo $EngineRepo -VcpkgRoot $VcpkgRoot -SkipPinCheck:$SkipPinCheck -AllowNewerEngine:$AllowNewerEngine

$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if (-not $cmake) {
    throw 'cmake was not found after importing the MSVC environment.'
}
if (-not $VcpkgRoot) {
    $VcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { Join-Path $env:USERPROFILE 'vcpkg' }
}
$toolchain = Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
if (-not (Test-Path -LiteralPath $toolchain)) {
    throw "vcpkg toolchain not found at $toolchain. Pass -VcpkgRoot <path> or set VCPKG_ROOT."
}

$buildDir = Join-Path $RepoRoot 'build'
$toolchainArg = "-DCMAKE_TOOLCHAIN_FILE=$($toolchain -replace '\\', '/')"

& $cmake.Source -S $RepoRoot -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=Release $toolchainArg
if ($LASTEXITCODE -ne 0) { throw 'Game configure failed.' }

& $cmake.Source --build $buildDir --parallel
if ($LASTEXITCODE -ne 0) { throw 'Game build failed.' }

Write-Host "Built $buildDir\snake.exe and $buildDir\snake-tests.exe"
Write-Host "Run game:  $buildDir\snake.exe"
Write-Host "Run tests: ctest --test-dir `"$buildDir`" --output-on-failure"
