# CPP-Snake-Game

The classic snake game, rebuilt on [GameEngine](https://github.com/NovrusShehaj/2D-3D-GameEngine):
a C++17 engine with its own window abstraction, OpenGL 3.3 renderer, input
actions, gameplay framework, and save system. SFML is gone; the engine is the
dependency (see [docs/ENGINE.md](docs/ENGINE.md) for the full architecture).

## What changed from the SFML version

| Area | SFML version (`legacy/sfml/`) | Engine version (this build) |
| --- | --- | --- |
| Window/graphics | SFML 2 window, per-segment `RectangleShape` | Engine `Application` + `RenderDevice`, batched `SpriteBatch`/`DebugDraw` |
| Timing | Fake: `mTimeSinceLastMove += mMoveDelay` at a 10 FPS cap | Real fixed-step: engine `FixedUpdate` at 60 Hz, snake moves every 6 ticks |
| Input | Four booleans, last-`if`-wins flicker, no reversal guard | Engine action map (WASD/arrows + gamepad-ready), queued turns, 180-degree reversal rejected |
| Food | `std::rand()`, unseeded, could spawn inside the snake | Seeded SplitMix64 RNG (`--seed=`), never spawns on the body |
| Game over | `mWindow.close()`: the game just vanished | Title / playing / paused / game-over states with score and restart |
| Score | None | Score + persisted high score (engine `SaveFile`, atomic writes) |
| Build | POSIX-only Makefile (`mkdir -p`, `rm -rf`) | CMake (Linux + Windows CI jobs, Windows one-shot PowerShell build) |

The original SFML 2 sources and Makefile are preserved under
[`legacy/sfml/`](legacy/sfml/) for reference only. The engine build lives in
`include/snake/` and `src/` (`main.cpp`, `EngineGame.cpp`, `SnakeSim.cpp`).

## Build (Windows)

Requirements:

- Visual Studio 2022 Build Tools (or full VS) with the C++ workload
- [vcpkg](https://github.com/microsoft/vcpkg), bootstrapped, with `glfw3`:
  `vcpkg install glfw3:x64-windows`
- Git
- A `2D-3D-GameEngine` checkout at the commit pinned in
  [`scripts/engine-commit.txt`](scripts/engine-commit.txt), sitting next to
  this repo as `../2D-3D-GameEngine`. `scripts/build_engine.ps1` checks the
  checkout against the pin and fails with the exact `git checkout` command if
  it differs.

```powershell
git clone https://github.com/NovrusShehaj/2D-3D-GameEngine ..\2D-3D-GameEngine
git -C ..\2D-3D-GameEngine checkout <commit hash from scripts/engine-commit.txt>
vcpkg install glfw3:x64-windows
```

From the `CPP-Snake-Game` folder, in a plain PowerShell (one command stages the
engine and builds the game in the same MSVC environment):

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build.ps1
.\build\snake.exe
```

`scripts/build.ps1` calls `scripts/build_engine.ps1`, which locates Visual
Studio via `vswhere`, imports `vcvars64`, builds and installs the engine
(headers + engine library + CMake package) into `.engine-stage/`, and then
configures/builds this game with Ninja + the vcpkg toolchain. Both
`.engine-stage/` and `build/` are git-ignored. Pass `-EngineRepo <path>`,
`-VcpkgRoot <path>`, or `-SkipPinCheck` if your layout differs.

To stage only the engine (for your own CMake commands in a Developer
PowerShell), run `scripts/build_engine.ps1`, then:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build
```

A plain (non-developer) PowerShell has no `cl.exe` on `PATH`; use
`scripts/build.ps1` or a Developer PowerShell for manual CMake commands.

## Build (Linux)

```sh
sudo apt-get install -y cmake g++ git libglfw3-dev libgl1-mesa-dev

# Stage the pinned engine next to this repo.
git clone https://github.com/NovrusShehaj/2D-3D-GameEngine ../2D-3D-GameEngine
git -C ../2D-3D-GameEngine checkout "$(grep -v '^#' scripts/engine-commit.txt | head -n1 | tr -d '[:space:]')"
cmake -S ../2D-3D-GameEngine -B ../2D-3D-GameEngine/build/snake-stage \
  -DCMAKE_BUILD_TYPE=Release \
  -DENGINE_BUILD_TESTS=OFF -DENGINE_BUILD_SANDBOX=OFF -DENGINE_ENABLE_INSTALL=ON \
  -DCMAKE_INSTALL_PREFIX="$PWD/.engine-stage"
cmake --build ../2D-3D-GameEngine/build/snake-stage --target install

# Build the game.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/snake
```

Any existing engine install also works via
`-DCMAKE_PREFIX_PATH=/path/to/install` or
`-DGameEngine_DIR=/path/to/install/lib/cmake/GameEngine`.

## Run and test

```sh
./build/snake                    # interactive (snake.exe on Windows)
./build/snake --help             # show options
./build/snake --frames 60        # render 60 frames and exit (smoke test)
./build/snake --seed=42          # deterministic food sequence
ctest --test-dir build --output-on-failure   # headless simulation + CLI tests
```

On a headless Linux box, run the smoke test under Xvfb:
`xvfb-run -a ./build/snake --frames 60`.

`--frames` requires a non-negative integer and `--seed` an unsigned 64-bit
integer (`--seed=N`). Invalid options print usage and exit with code 1.

The simulation model (`Snake`, `Food`, `Rng`) and CLI parser (`Cli`) are
engine-free by design, so `tests/snake_tests.cpp` covers them with no window or
GPU: RNG determinism and range, reset/move/grow, reversal/duplicate rejection,
turn queueing and cap, self-collision, occupancy, food never spawning on the
snake over 500 seeded respawns, food placement with a 203-segment snake,
full-board failure, board bounds, and CLI parsing (defaults, help, malformed
values). Configure with `-DSNAKE_BUILD_TESTS=OFF` to skip building them.

Controls: WASD or arrows to steer, Enter/Space to start, restart, or replay,
Escape/P to pause, Q to quit. The game auto-pauses when the window loses focus;
filling the board triggers `YOU WIN!`; a new best score is saved to the engine
save file immediately. The snake moves 10 cells per second regardless of
display refresh rate.

## Continuous integration

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) runs on pushes to `main`
and pull requests:

- **Linux (Ubuntu 24.04):** checks out the pinned engine commit, builds and
  installs it into `.engine-stage/`, builds the game, runs `ctest`, and
  smoke-runs `snake --frames 60` under Xvfb with software GL.
- **Windows (Server 2022, MSVC Release):** installs glfw3 via vcpkg, builds and
  stages the pinned engine, builds the game, and runs `ctest`.

The engine repo is currently private, so CI needs a repository secret named
`ENGINE_REPO_TOKEN` (a read-only token with access to
`NovrusShehaj/2D-3D-GameEngine`). If the engine repo becomes public, the
workflow falls back to the default `GITHUB_TOKEN` automatically.

## Legacy SFML version

`legacy/sfml/` holds the original SFML 2 implementation (`include/`, `src/`,
and its `Makefile`) for reference. It is not built by CI and is not actively
maintained. It needs SFML **2.x** (the SFML 3 API is incompatible) discoverable
by the compiler, plus POSIX `make`:

```sh
cd legacy/sfml
make
./bin/CPP-Snake-Game
```

## Project layout

```
include/snake/              engine-port headers (Grid, Snake, Food, Rng, Cli, EngineGame)
src/                        engine-port sources (main, Cli, EngineGame, SnakeSim)
tests/snake_tests.cpp       headless unit tests for simulation model and CLI
scripts/build.ps1           Windows one-shot build (stage engine + build game)
scripts/build_engine.ps1    stage the pinned engine into .engine-stage/
scripts/engine-commit.txt   pinned GameEngine commit
docs/ENGINE.md              architecture: how the game consumes the engine
legacy/sfml/                original SFML 2 implementation (reference only)
.github/workflows/ci.yml    CI: Linux build/tests/smoke + Windows MSVC build/tests
```

## License

MIT. See [LICENSE](LICENSE). The engine dependency is also MIT
(Novrus Shehaj).
