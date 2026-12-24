# Build the GameEngine dependency and stage it for this repo.
#
# Usage (from the CPP-Snake-Game folder):
#   powershell -ExecutionPolicy Bypass -File scripts/build_engine.ps1
#
# What it does:
#   1. Checks the sibling 2D-3D-GameEngine checkout contains the commit
#      pinned in scripts/engine-commit.txt (exact match, or an ancestor of
#      it when -AllowNewerEngine is passed, so a checkout ahead of the pin
#      still builds the pinned revision's API surface).
#   2. Locates Visual Studio Build Tools (vswhere) and imports its MSVC
#      environment into this PowerShell process.
#   3. Configures the engine with Ninja + vcpkg (glfw3 comes from vcpkg), then
#      builds and installs headers + Engine.lib + the GameEngine CMake package
#      into .engine-stage/ inside this repo, which CMakeLists.txt finds by
#      default. .engine-stage/ is git-ignored.
#
# Requirements: Visual Studio 2022 Build Tools (or full VS) with the C++
# workload, Git, the engine checkout next to this repo, and a bootstrapped
# vcpkg with glfw3 installed for x64-windows:
#   vcpkg install glfw3:x64-windows
#
# Parameters:
#   -EngineRepo <path>      Engine checkout (default: ../2D-3D-GameEngine)
#   -VcpkgRoot <path>       vcpkg root (default: $env:VCPKG_ROOT or ~/vcpkg)
#   -SkipPinCheck           Build whatever revision the engine checkout is on
#   -AllowNewerEngine       Accept a checkout that is strictly ahead of the
#                           pin (the pin must still be an ancestor of HEAD)

param(
    [string]$EngineRepo = '',
    [string]$VcpkgRoot = '',
    [switch]$SkipPinCheck,
    [switch]$AllowNewerEngine
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
if (-not $EngineRepo) {
    $EngineRepo = Join-Path (Split-Path -Parent $RepoRoot) '2D-3D-GameEngine'
}
if (-not $VcpkgRoot) {
    $VcpkgRoot = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT } else { Join-Path $env:USERPROFILE 'vcpkg' }
}

$StageDir = Join-Path $RepoRoot '.engine-stage'
$VcpkgToolchain = Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
$PinFile = Join-Path $PSScriptRoot 'engine-commit.txt'

if (-not (Test-Path -LiteralPath $EngineRepo)) {
    throw "Engine repo not found at $EngineRepo. Clone NovrusShehaj/2D-3D-GameEngine next to this repo, or pass -EngineRepo <path>."
}
$EngineRepo = (Resolve-Path -LiteralPath $EngineRepo).Path

if (-not (Test-Path -LiteralPath $VcpkgToolchain)) {
    throw "vcpkg toolchain not found at $VcpkgToolchain. Install vcpkg, pass -VcpkgRoot <path>, or set VCPKG_ROOT, then run: vcpkg install glfw3:x64-windows"
}

if (-not (Test-Path -LiteralPath $PinFile)) {
    throw "Engine pin file missing at $PinFile"
}
$PinnedCommit = Get-Content -LiteralPath $PinFile |
    ForEach-Object { $_.Trim() } |
    Where-Object { $_ -and -not $_.StartsWith('#') } |
    Select-Object -First 1
if (-not $PinnedCommit -or $PinnedCommit -notmatch '^[0-9a-f]{40}$') {
    throw "No valid commit hash found in $PinFile"
}

if ($SkipPinCheck) {
    Write-Warning "Skipping engine pin check (expected $PinnedCommit)."
} else {
    $git = Get-Command git -ErrorAction SilentlyContinue
    if (-not $git) { throw 'git not found on PATH; required to verify the engine pin.' }
    $EngineHeadOutput = & git -C $EngineRepo rev-parse HEAD 2>$null
    $gitExit = $LASTEXITCODE
    $EngineHead = ($EngineHeadOutput | Select-Object -First 1)
    if ($gitExit -ne 0 -or -not $EngineHead) {
        throw "$EngineRepo is not a git checkout; cannot verify the pinned engine commit."
    }
    $EngineHead = $EngineHead.Trim()
    if ($EngineHead -ne $PinnedCommit) {
        # A checkout strictly ahead of the pin is acceptable only when the
        # pinned commit is an ancestor of HEAD (-AllowNewerEngine): the extra
        # commits are unverified for this game, so it stays opt-in.
        $ancestorOk = $false
        if ($AllowNewerEngine) {
            & git -C $EngineRepo merge-base --is-ancestor $PinnedCommit $EngineHead 2>$null
            $ancestorOk = ($LASTEXITCODE -eq 0)
        }
        if ($ancestorOk) {
            Write-Warning "Engine checkout is at $EngineHead, ahead of the pin $PinnedCommit (-AllowNewerEngine); building the checkout as-is."
        } else {
            throw @"
Engine checkout is at $EngineHead, but this repo pins $PinnedCommit (scripts/engine-commit.txt).
Check out the pinned revision first:
  git -C "$EngineRepo" checkout $PinnedCommit
(or pass -SkipPinCheck to build a different engine revision, or
-AllowNewerEngine if the checkout is strictly ahead of the pin).
"@
        }
    }
}

# Locate Visual Studio Build Tools / VS and its bundled CMake + Ninja.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'vswhere.exe not found; install Visual Studio 2022 Build Tools.' }
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath |
    Select-Object -First 1
if (-not $vsPath) { throw 'Visual Studio 2022 with the C++ workload not found.' }

$cmakeExe = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ninjaExe = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $cmakeExe)) { throw "cmake.exe not found under $vsPath" }
if (-not (Test-Path -LiteralPath $ninjaExe)) { throw "ninja.exe not found under $vsPath" }
if (-not (Test-Path -LiteralPath $vcvars)) { throw "vcvars64.bat not found under $vsPath" }

# Import the MSVC environment into this PowerShell process. Environment
# variables are process-wide, so callers that dot-source or invoke this script
# from another script (scripts/build.ps1) keep the toolchain on PATH.
& cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path ("Env:" + $matches[1]) -Value $matches[2] }
}
$env:PATH = "$(Split-Path -Parent $cmakeExe);$(Split-Path -Parent $ninjaExe);$env:PATH"

$buildDir = Join-Path $EngineRepo 'build\snake-stage'
$toolchainArg = "-DCMAKE_TOOLCHAIN_FILE=$($VcpkgToolchain -replace '\\', '/')"
$installArg = "-DCMAKE_INSTALL_PREFIX=$($StageDir -replace '\\', '/')"

& $cmakeExe -S $EngineRepo -B $buildDir -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    $toolchainArg `
    -DENGINE_BUILD_TESTS=OFF `
    -DENGINE_BUILD_SANDBOX=OFF `
    -DENGINE_ENABLE_INSTALL=ON `
    $installArg
if ($LASTEXITCODE -ne 0) { throw 'Engine configure failed.' }

& $cmakeExe --build $buildDir --target install --parallel
if ($LASTEXITCODE -ne 0) { throw 'Engine build/install failed.' }

Write-Host "Engine staged at $StageDir (pinned commit $PinnedCommit)"
