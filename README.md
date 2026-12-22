# CPP-Snake-Game

The classic snake game, rebuilt on [GameEngine](https://github.com/NovrusShehaj/2D-3D-GameEngine):
a C++17 engine with its own window abstraction, OpenGL 3.3 renderer, input
actions, gameplay framework, and save system. SFML is gone; the engine is the
dependency (see [docs/ENGINE.md](docs/ENGINE.md) for the full architecture).

## What changed from the SFML version

| Area | SFML version (legacy `src/`, `include/` at repo root) | Engine version (this build) |
| --- | --- | --- |
| Window/graphics | SFML 2 window, per-segment `RectangleShape` | Engine `Application` + `RenderDevice`, batched `SpriteBatch`/`DebugDraw` |
| Timing | Fake: `mTimeSinceLastMove += mMoveDelay` at a 10 FPS cap | Real fixed-step: engine `FixedUpdate` at 60 Hz, snake moves every 6 ticks |
| Input | Four booleans, last-`if`-wins flicker, no reversal guard | Engine action map (WASD/arrows + gamepad-ready), queued turns, 180-degree reversal rejected |
| Food | `std::rand()`, unseeded, could spawn inside the snake | Seeded SplitMix64 RNG (`--seed=`), never spawns on the body |
| Game over | `mWindow.close()`: the game just vanished | Title / playing / paused / game-over states with score and restart |
| Score | None | Score + persisted high score (engine `SaveFile`, atomic writes) |
| Build | POSIX-only Makefile (`mkdir -p`, `rm -rf`) | CMake, works on Windows (MSVC/Ninja) and Linux |

The legacy SFML sources are kept at the repo root (`include/*.h`, `src/*.cpp`,
`Makefile`) for reference. The engine build uses `include/snake/` and
`src/main.cpp`, `src/EngineGame.cpp`, `src/SnakeSim.cpp`.

## Build (Windows)

Requirements: Visual Studio 2022 Build Tools (C++ workload), CMake 3.21+
(Visual Studio ships one), Ninja (ships with VS), and a vcpkg checkout with
`glfw3` installed:

```powershell
vcpkg install glfw3:x64-windows
```

Then stage the engine dependency and build the game:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build_engine.ps1
$cmake = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$env:USERPROFILE/vcpkg/scripts/buildsystems/vcpkg.cmake
& $cmake --build build
.\build\snake.exe
```

`scripts/build_engine.ps1` builds the sibling `../2D-3D-GameEngine` checkout
and installs it (headers + `Engine.lib` + CMake package) into `.engine-stage/`,
which the game's `CMakeLists.txt` finds automatically. The staged engine and
`build/` are git-ignored.

## Build (Linux)

```sh
sudo apt-get install -y cmake g++ libglfw3-dev libgl1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/engine/install
cmake --build build
./build/snake
```

Stage the engine first with its own presets (`cmake --preset release &&
cmake --build --preset release --target install --prefix /path/to/engine/install`),
or point `CMAKE_PREFIX_PATH`/`GameEngine_DIR` at any existing engine install.

## Run and test

```sh
./build/snake.exe               # interactive
./build/snake.exe --frames 60   # render 60 frames and exit (smoke test)
./build/snake.exe --seed=42     # deterministic food sequence
ctest --test-dir build          # headless simulation-model tests
```

The simulation model (`Snake`, `Food`, `Rng`) is engine-free by design, so
`tests/snake_tests.cpp` covers it with no window or GPU: RNG determinism and
range, reset/move/grow, reversal rejection and turn queueing, self-collision,
and food-never-on-body over 500 seeded respawns. Build with
`-DSNAKE_BUILD_TESTS=OFF` to skip.

Controls: WASD or arrows to steer, Enter/Space to start or restart,
Escape/P to pause, Q to quit. The snake moves 10 cells per second regardless
of display refresh rate.

## Project layout

```
include/snake/     engine-port headers (Grid, Snake, Food, Rng, EngineGame)
src/               engine-port sources (main, EngineGame, SnakeSim)
include/, src/*.cpp, Makefile   legacy SFML version (reference only)
scripts/           build_engine.ps1: stages the engine dependency
docs/ENGINE.md     architecture: how the game consumes the engine
```

## License

MIT. See [LICENSE](LICENSE). The engine dependency is also MIT
(Novrus Shehaj).