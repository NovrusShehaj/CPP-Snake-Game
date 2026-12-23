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

Two ways to resolve the dependency, in order of preference:

1. **Staged install (default).** `scripts/build_engine.ps1` verifies the
   sibling `../2D-3D-GameEngine` checkout is at the commit pinned in
   `scripts/engine-commit.txt`, configures it with the engine's own CMake
   (Ninja + vcpkg toolchain), builds it, and installs headers, the engine
   library, and the `GameEngine` CMake package into `.engine-stage/` inside
   this repo. The game's `find_package` picks it up from there.
   `.engine-stage/` is git-ignored; it is a local build artifact, not source.
   On Windows, `scripts/build.ps1` wraps this and then builds the game in the
   same MSVC environment. On Linux, CI (`.github/workflows/ci.yml`) checks out
   the pinned engine commit and performs the same configure/install steps; the
   README lists the manual commands.
2. **Any engine install.** Pass `-DCMAKE_PREFIX_PATH=<install>` or
   `-DGameEngine_DIR=<install>/lib/cmake/GameEngine` at configure time.

The engine pin lives in `scripts/engine-commit.txt`. Bumping the engine is an
explicit change to that file followed by re-running the game build and tests.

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
include/snake/Cli.h        command-line options + strict parser (engine-free)
include/snake/EngineGame.h Engine::Application subclass: renderer, actions, phases
src/SnakeSim.cpp           snake model implementation (pure simulation)
src/Cli.cpp                command-line parser implementation
src/EngineGame.cpp         engine integration: Initialize/ProcessInput/FixedUpdate/Render
src/main.cpp               entry point (--frames, --seed, --help)
tests/snake_tests.cpp      headless unit tests for the simulation model and CLI
scripts/build.ps1          Windows: stage engine, then configure/build the game
scripts/build_engine.ps1   Windows: verify engine pin, build + install engine
scripts/engine-commit.txt  pinned GameEngine commit
docs/ENGINE.md             this architecture guide
legacy/sfml/               original SFML 2 version, kept for reference only
.github/workflows/ci.yml   CI: Linux build/tests/smoke + Windows MSVC build/tests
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
- **Focus loss auto-pauses.** `OnWindowEvent` switches `Playing` to `Paused`
  on `FocusLost`, so alt-tabbing freezes the snake; resume with Esc or P.
  (The engine loop itself keeps running, which keeps test frame-limiting
  deterministic.)
- **Run end states.** Wall/self collision ends in `GameOver`; filling the board
  ends in `Won`. Confirming from either restarts the run.
- **GPU objects die before the window.** `Shutdown()` destroys the text
  renderer, debug draw, sprite batch, and render device in that order while
  the GL context is still live (the engine's documented contract).
- **High scores use the engine's save system.** `Gameplay::SaveFile` writes
  an atomic, checksummed, versioned JSON save to
  `%APPDATA%\CPPSnakeGame\snake-highscore` (XDG paths on Linux). A new best
  score is saved immediately when reached and again on `Shutdown()`. A corrupt
  or missing file is ignored, and loaded values are clamped to non-negative
  `int`, never fatal.

## Testing and CI

The simulation model and CLI parser are engine-free by design, so
`tests/snake_tests.cpp` links only `SnakeSim.cpp` and `Cli.cpp` and runs
headlessly via `ctest` (`snake-tests` executable; configure with
`-DSNAKE_BUILD_TESTS=OFF` to skip). It covers RNG determinism and range,
reset/move/grow, reversal/duplicate rejection, turn queueing and cap,
self-collision, occupancy, food placement (never on the snake over 500 seeded
respawns, a 203-segment snake, and full-board failure), board bounds, and CLI
parsing (defaults, options, help, malformed values).

`.github/workflows/ci.yml` runs on pushes to `main` and pull requests:

- **Linux (Ubuntu 24.04):** resolves the engine commit from
  `scripts/engine-commit.txt`, checks out that exact commit of
  `NovrusShehaj/2D-3D-GameEngine` (private today, so it uses the
  `ENGINE_REPO_TOKEN` Actions secret), builds and installs it into
  `.engine-stage/`, builds the game, runs `ctest --output-on-failure`, and
  smoke-runs `snake --frames 60` under Xvfb with software GL.
- **Windows (Server 2022, MSVC Release):** installs `glfw3` via vcpkg, builds
  and stages the pinned engine, builds the game, and runs `ctest`.

## What the engine gives this project for free

- Window creation, GL 3.3 context, event loop, vsync, frame pacing.
- Batched 2D rendering (`SpriteBatch`, `DebugDraw`, `TextRenderer`, `Camera2D`
  with fractional or integer scaling and letterboxing).
- Rebindable input actions with press/release edges per fixed tick.
- `GameStateStack` (this port uses a simpler phase enum instead; the stack is
  the upgrade path when menus grow).
- Atomic, checksummed saves (`SaveFile`) and the per-user data directory
  helper (`DefaultSaveDirectory`).
- Determinism conventions (fixed-step accumulator, `-ffp-contract=off` on
  GCC/Clang) that make recorded input replays reproducible.
