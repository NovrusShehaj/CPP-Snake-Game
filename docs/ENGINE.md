# Architecture: running Snake on GameEngine

This repo consumes [GameEngine](https://github.com/NovrusShehaj/2D-3D-GameEngine)
(`NovrusShehaj/2D-3D-GameEngine`) as an installed CMake package. The snake
game is a plain `Engine::Application` subclass; the engine owns the window,
GL context, input, audio device, renderer, and save system.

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

The engine pin lives in `scripts/engine-commit.txt`. It is currently a tested
commit SHA because GameEngine v0.1.0 is gated on engine-side release checks in
its own changelog and has no tag yet. Bumping the engine is an explicit change
to that file followed by re-running the game build and tests.

The engine's exported package pulls in its own public dependencies
(`Threads`, `OpenGL`, `glfw3 3.3`) through `GameEngineConfig.cmake`, so this
repo does not find them itself. On Windows, glfw3 comes from vcpkg
(`vcpkg install glfw3:x64-windows`); the game configure must use the same
vcpkg toolchain as the engine build so the debug/release CRT and GLFW flavors
match (build both as Release).

## Code layout

```
include/snake/Grid.h        board constants (40x30 cells of 20 units) + Cell type
include/snake/Snake.h       grid-based snake model: body deque, queued turns, wrap move
include/snake/Food.h        food placement on free cells (seeded RNG)
include/snake/Rng.h         SplitMix64 + Lemire bounded sampling (deterministic)
include/snake/GameSession.h engine-free rules: phases, scoring, speed ramp, high-score hooks
include/snake/Cli.h         strict command-line options + parser (engine-free)
include/snake/EngineGame.h  Engine::Application subclass: renderer, input, audio wiring
src/SnakeSim.cpp            snake model implementation (pure simulation)
src/GameSession.cpp         game rules implementation (pure, headless-testable)
src/Cli.cpp                 command-line parser implementation
src/EngineGame.cpp          engine integration: Initialize/ProcessInput/FixedUpdate/Render
src/main.cpp                entry point (--frames, --seed, --wrap, --test-win, --help)
tests/snake_tests.cpp       headless unit tests for model, game rules, and CLI
assets/audio/*.wav          sound effects copied next to the executable by CMake
scripts/build.ps1           Windows: stage engine, then configure/build the game
scripts/build_engine.ps1    Windows: verify engine pin, build + install engine
scripts/engine-commit.txt   pinned GameEngine commit + pin notes
CMakePresets.json           Ninja release/debug + Windows VS 2022 presets
docs/ENGINE.md              this architecture guide
docs/screenshots/           README screenshots
legacy/sfml/                original SFML 2 version, kept for reference only
.github/workflows/ci.yml    CI: Linux (tests, ASan+UBSan, Xvfb smoke) + Windows MSVC
.github/workflows/release.yml  Tag-triggered Linux/Windows release artifacts
.github/dependabot.yml      Weekly github-actions updates
.github/                    PR and issue templates
CHANGELOG.md                release history
```

Design rules this port follows:

- **Simulation is pure and deterministic.** `Snake`, `Food`, `Rng`, and
  `GameSession` know nothing about the engine. `Snake`, `Food`, and `Rng` are
  the grid model; `GameSession` is the headless rules layer: phase state
  machine, tick counter, scoring, speed ramp, wrap mode, win/death detection,
  and high-score persistence through a `HighScoreStore` interface. All state
  changes happen in `FixedUpdate`, which the engine runs from a 60 Hz
  accumulator, so gameplay is identical at any display rate.
- **Difficulty ramp.** One cell move takes `kBaseTicksPerCellMove` (6) fixed
  ticks at score 0 (10 cells/s) and shortens by one tick every
  `kScorePerSpeedStep` (5) points down to `kMinTicksPerCellMove` (3) ticks
  (20 cells/s). `MoveIntervalTicksForScore` is a pure function covered by tests.
- **EngineGame is thin wiring.** `EngineGame` owns the engine window/renderer,
  action map, input latch, audio state, and rendering, and delegates every rule
  decision to `GameSession`. High scores go through `HighScoreStore`; the
  engine-backed implementation wraps `Gameplay::SaveFile`, while tests use an
  in-memory fake. A `FoodSpawnFn` constructor seam lets tests exercise the
  full-board win without filling 1200 cells.
- **Input is actions, not keys.** WASD/arrows and gamepad D-pad/left stick are
  bound to `up`/`down`/`left`/`right` button actions through the engine's
  `ActionMap`; Enter/Space/A confirm; Esc/P/Start pause. `ProcessInput`
  evaluates the action map once per frame and pushes the frame into an
  `ActionLatch`; `FixedUpdate` consumes exactly one frame, so a press is never
  double-counted or dropped across frames.
- **Turns are queued, reversals are impossible.** `Snake::QueueDirection`
  rejects 180-degree turns and duplicates against the last buffered turn, and
  buffers at most 3 turns. `GameSession::QueueDirection` ignores turns outside
  `Playing` (e.g. while paused). This removes the classic snake death-by-key-
  mash and the SFML version's last-`if`-wins flicker.
- **Focus loss auto-pauses.** `OnWindowEvent` calls `GameSession::OnFocusLost`
  (Playing → Paused) and pauses audio via `AudioSystem::SetFocused(false)`;
  resume with Esc or P. The engine loop itself keeps running, which keeps
  test frame-limiting deterministic.
- **Run end states and events.** Wall/self collision sets `GameOver`; filling
  the board sets `Won`; confirming from either restarts the run.
  `GameSession::Tick` returns `TickEvents` (`ate`, `gameOver`, `won`) so the
  engine layer can trigger sounds without duplicating rule logic.
- `--wrap` makes `Snake::Move(true)` wrap the head across board edges;
  `GameSession` then skips the wall check (self-collision still ends
  the run). The mode can also be toggled in-game with Tab (gamepad X) on
  the title and end screens; `GameSession::ToggleWrapWalls` refuses to
  change it mid-run, so a live snake never changes wall behaviour.
- **Audio is best-effort.** `AudioState` creates an `AssetManager` with the
  default root resolved by `AssetManager::ResolveRoot()` (`ENGINE_ASSET_ROOT`
  override, `./assets`, `<executable dir>/assets`, or packaged
  `share/GameEngine/assets`). CMake copies `assets/` next to the executable as
  a post-build step, so release archives are relocatable. It loads
  `audio/start.wav`, `eat.wav`, `game_over.wav`, and `win.wav`, and plays them
  on a SFX bus through `AudioSystem`. If a real audio device cannot be opened
  (headless CI hosts), it falls back to the engine's null-device mixer; any
  audio/asset failure is swallowed so the game still runs silently.
- **GPU and audio objects die before the window.** `Shutdown()` saves the high
  score, shuts down audio, then destroys the text renderer, debug draw, sprite
  batch, and render device in that order while the GL context is still live
  (the engine's documented contract).
- **High scores use the engine's save system.** `Gameplay::SaveFile` writes an
  atomic, checksummed, versioned JSON save to
  `%APPDATA%\CPPSnakeGame\snake-highscore` on Windows (XDG data directory on
  Linux). A new best is saved immediately when reached and again on
  `Shutdown()`. A corrupt or missing main file is ignored/recovered by the
  engine's `.bak` backup, and loaded values are clamped to non-negative `int`.
  To fully reset the score, delete both `snake-highscore` and
  `snake-highscore.bak`.

## Testing and CI

The simulation model, game-session rules, and CLI parser are engine-free by
design, so `tests/snake_tests.cpp` links only `SnakeSim.cpp`,
`GameSession.cpp`, and `Cli.cpp` and runs headlessly via `ctest`
(`snake-tests` executable; configure with `-DSNAKE_BUILD_TESTS=OFF` to skip).
It covers:

- RNG determinism and range, reset/move/grow, wrap movement, reversal and
  duplicate rejection, turn queueing and cap, self-collision, occupancy, food
  placement (never on the snake over 500 seeded respawns, a 203-segment snake,
  full-board failure), and board bounds.
- `GameSession`: initial state, high-score load clamping, scoring/growth,
  immediate high-score save only on new best, explicit save, wall death event
  and `GameOver`, `Won` transition via the injected spawner, restart from
  `GameOver`/`Won`, pause/resume preserving tick progress, focus auto-pause,
  direction input ignored outside `Playing`, wrap mode, the wrap toggle
  (between runs only, refused mid-run), `ShowWinForTesting` (test builds
  only), and the speed-ramp table.
- CLI parsing: defaults, all options, help, unknown/missing/non-numeric/
  negative/overflow values.

`.github/workflows/ci.yml` runs on pushes to `main` and pull requests:

- **Linux (Ubuntu 24.04):** resolves the engine commit from
  `scripts/engine-commit.txt`, checks out that exact commit of
  `NovrusShehaj/2D-3D-GameEngine` (private today, so it uses the
  `ENGINE_REPO_TOKEN` Actions secret), builds and installs it into
  `.engine-stage/`, builds the game, runs `ctest --output-on-failure`, builds
  and runs the headless tests under ASan+UBSan, and smoke-runs
  `snake --frames 60` under Xvfb with software GL.
- **Windows (Server 2022, MSVC Release):** installs `glfw3` via vcpkg, builds
  and stages the pinned engine, builds the game, and runs `ctest`.

`.github/workflows/release.yml` runs on `v*` tag pushes (or manually via
`workflow_dispatch` with an existing tag): both platform jobs build/test the
tagged commit, package the executable + `assets/` (+ `glfw3.dll` on Windows)
with docs, and a publish job writes `SHA256SUMS.txt` and creates or updates the
GitHub release with those files. `main` is protected and requires PRs plus the
Linux and Windows CI checks.

GitHub does not expose Actions secrets to Dependabot-triggered workflows, so
the CI jobs skip engine-dependent steps for Dependabot PRs and print a notice;
the post-merge `main` push CI validates the update. Dependabot
(`.github/dependabot.yml`) checks `github-actions` weekly. See the README for
the step-by-step fine-grained PAT rotation guide for `ENGINE_REPO_TOKEN`.

## What the engine gives this project for free

- Window creation, GL 3.3 context, event loop, vsync, frame pacing.
- Batched 2D rendering (`SpriteBatch`, `DebugDraw`, `TextRenderer`, `Camera2D`
  with fractional or integer scaling and letterboxing).
- Rebindable input actions with press/release edges per fixed tick, including
  gamepad buttons and axes.
- Audio playback via `AudioSystem` (miniaudio) with bus volumes, focus pause,
  and a null-device mode for headless tests.
- `GameStateStack` (this port uses a simpler phase enum instead; the stack is
  the upgrade path when menus grow).
- Atomic, checksummed saves (`SaveFile`) and the per-user data directory
  helper (`DefaultSaveDirectory`).
- Determinism conventions (fixed-step accumulator, `-ffp-contract=off` on
  GCC/Clang) that make recorded input replays reproducible.
