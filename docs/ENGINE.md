# Architecture: running Snake on GameEngine

This repo consumes [GameEngine](https://github.com/NovrusShehaj/2D-3D-GameEngine)
(`NovrusShehaj/2D-3D-GameEngine`) as an installed CMake package. The snake
game is a plain `Engine::Application` subclass; the engine owns the window,
GL context, input, renderer, and save system.

## Dependency wiring

The game never references the engine source tree directly. `CMakeLists.txt`
does:

```cmake
list(APPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.engine-stage")
find_package(GameEngine 0.1 REQUIRED)
target_link_libraries(snake PRIVATE GameEngine::Engine)
```

Three ways to resolve the dependency, in order of preference:

1. **Staged install (default).** `scripts/build_engine.ps1` configures the
   sibling `../2D-3D-GameEngine` checkout with the engine's own CMake (Ninja +
   vcpkg toolchain), builds it, and installs headers, `Engine.lib`, and the
   `GameEngine` CMake package into `.engine-stage/` inside this repo. The
   game's `find_package` picks it up from there. `.engine-stage/` is
   git-ignored; it is a local build artifact, not source.
2. **Any engine install.** Pass `-DCMAKE_PREFIX_PATH=<install>` or
   `-DGameEngine_DIR=<install>/lib/cmake/GameEngine` at configure time.
3. **Sibling checkout, no install.** If you prefer `add_subdirectory()` on
   `../2D-3D-GameEngine`, that also works (the engine exports an `Engine`
   target); the staged-install path is preferred because it exercises the
   same `find_package` route downstream users will take.

The engine's exported package pulls in its own public dependencies
(`Threads`, `OpenGL`, `glfw3 3.3`) through `GameEngineConfig.cmake`, so this
repo does not find them itself. On Windows, glfw3 comes from vcpkg
(`vcpkg install glfw3:x64-windows`); the game configure must use the same
vcpkg toolchain as the engine build so the debug/release CRT and GLFW flavors
match (build both as Release).

## Code layout

```
include/snake/Grid.h       board constants (40x30 cells of 20 units) + Cell type
include/snake/Snake.h      grid-based snake model: body deque, queued turns
include/snake/Food.h       food placement on free cells (seeded RNG)
include/snake/Rng.h        SplitMix64 + Lemire bounded sampling (deterministic)
include/snake/EngineGame.h Engine::Application subclass: renderer, actions, phases
src/SnakeSim.cpp           snake model implementation (pure simulation)
src/EngineGame.cpp         engine integration: Initialize/ProcessInput/FixedUpdate/Render
src/main.cpp               entry point (--frames, --seed)
tests/snake_tests.cpp      headless unit tests for the pure simulation model
```

Design rules this port follows:

- **Simulation is pure and deterministic.** `Snake`, `Food`, and `Rng` know
  nothing about the engine. All state changes happen in `FixedUpdate`, which
  the engine runs from a 60 Hz accumulator, so gameplay is identical at any
  display rate. The snake steps one cell every `kTicksPerCellMove` (6)
  fixed ticks: 10 cells/second, matching the SFML version's feel.
- **Input is actions, not keys.** WASD/arrows are bound to `up`/`down`/`left`/`right`
  button actions through the engine's `ActionMap` (gamepad bindings come free
  later). `ProcessInput` evaluates the action map once per frame and pushes
  the frame into an `ActionLatch`; `FixedUpdate` consumes exactly one frame,
  so a press is never double-counted or dropped across frames.
- **Turns are queued, reversals are impossible.** `Snake::QueueDirection`
  rejects 180-degree turns and duplicates against the last buffered turn, and
  buffers at most 3 turns. This removes the classic snake death-by-key-mash
  and the SFML version's last-`if`-wins flicker.
- **GPU objects die before the window.** `Shutdown()` destroys the text
  renderer, debug draw, sprite batch, and render device in that order while
  the GL context is still live (the engine's documented contract).
- **High scores use the engine's save system.** `Gameplay::SaveFile` writes
  an atomic, checksummed, versioned JSON save to
  `%APPDATA%\CPPSnakeGame\snake-highscore` (XDG paths on Linux). A corrupt or
  missing file is ignored, never fatal.

## What the engine gives this project for free

- Window creation, GL 3.3 context, event loop, vsync, frame pacing.
- Batched 2D rendering (`SpriteBatch`, `DebugDraw`, `TextRenderer`, `Camera2D`
  with integer scaling and letterboxing).
- Rebindable input actions with press/release edges per fixed tick.
- `GameStateStack` (this port uses a simpler phase enum instead; the stack is
  the upgrade path when menus grow).
- Atomic, checksummed saves (`SaveFile`) and the per-user data directory
  helper (`DefaultSaveDirectory`).
- Determinism conventions (fixed-step accumulator, `-ffp-contract=off` on
  GCC/Clang) that make recorded input replays reproducible.

## Verified state (2026-12-22)

- Engine builds clean on Windows/MSVC 19.44 (Release, Ninja, vcpkg glfw3):
  49/49 objects, `Engine.lib` links. This is the first verified Windows
  build of the engine; its README previously listed Windows as unverified.
- The game builds against the staged engine package and runs:
  `build\snake.exe --frames 60` exits 0.
- Headless simulation tests (`tests/snake_tests.cpp`, `ctest` target
  `simulation-model`) build clean under MSVC /W4. Running them on this
  machine is blocked by its Device Guard / WDAC enterprise signing policy
  (CodeIntegrity event 3077: unsigned exes outside an allowlist cannot
  start; the engine repo hit the same wall with `Physics2DTests.exe`). They
  run anywhere unsigned exes are allowed, e.g. Linux CI or a developer
  machine without WDAC enforcement.
- Interactive window behavior (rendering, input feel) has not been manually
  play-tested yet; run `.\build\snake.exe` to try it.