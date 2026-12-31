# CPP-Snake-Game

The classic snake game, rebuilt on [GameEngine](https://github.com/NovrusShehaj/2D-3D-GameEngine):
a C++17 engine with its own window abstraction, OpenGL 3.3 renderer, input
actions, audio system, gameplay framework, and save system. SFML is gone; the
engine is the dependency (see [docs/ENGINE.md](docs/ENGINE.md) for the full
architecture).

## Screenshots

| Title | Gameplay |
| --- | --- |
| ![Title screen](docs/screenshots/title.png) | ![Gameplay](docs/screenshots/gameplay.png) |
| **Paused** | **Game over** |
| ![Paused](docs/screenshots/paused.png) | ![Game over](docs/screenshots/gameover.png) |
| **Win** | |
| ![Win screen](docs/screenshots/win.png) | |

## What changed from the SFML version

| Area | SFML version (`legacy/sfml/`) | Engine version (this build) |
| --- | --- | --- |
| Window/graphics | SFML 2 window, per-segment `RectangleShape` | Engine `Application` + `RenderDevice`, batched `SpriteBatch`/`DebugDraw` |
| Timing | Fake: `mTimeSinceLastMove += mMoveDelay` at a 10 FPS cap | Real fixed-step: engine `FixedUpdate` at 60 Hz, 10 cells/s base speed ramping to 20 cells/s |
| Input | Four booleans, last-`if`-wins flicker, no reversal guard | Engine action map (WASD/arrows, D-pad/left stick, A confirm, Start pause), queued turns, 180-degree reversal rejected |
| Food | `std::rand()`, unseeded, could spawn inside the snake | Seeded SplitMix64 RNG (`--seed=`), never spawns on the body |
| Game over | `mWindow.close()`: the game just vanished | Title / playing / paused / game-over / won states with score and restart |
| Score | None | Score + persisted high score (engine `SaveFile`, atomic writes, saved immediately on a new best) |
| Extras | None | Focus-loss auto-pause, wrap-around mode (`--wrap`), speed ramp, sound effects, gamepad support |
| Build | POSIX-only Makefile (`mkdir -p`, `rm -rf`) | CMake + presets (Linux + Windows CI jobs, Windows one-shot PowerShell build) |

The original SFML 2 sources and Makefile are preserved under
[`legacy/sfml/`](legacy/sfml/) for reference only. The engine build lives in
`include/snake/` and `src/` (`main.cpp`, `Cli.cpp`, `GameSession.cpp`,
`EngineGame.cpp`, `SnakeSim.cpp`).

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
  it differs. (GameEngine v0.1.0 is not tagged yet, so the pin is a tested
  commit SHA.)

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

Once `.engine-stage/` is populated, `CMakePresets.json` provides Ninja
`release`/`debug` presets (Linux or a Developer shell) and Visual Studio 2022
`windows-release`/`windows-debug` presets (set `VCPKG_ROOT` to your vcpkg
checkout):

```sh
# Linux (or a shell with Ninja + MSVC/vcpkg toolchain available):
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

```powershell
# Windows (plain PowerShell works; the VS generator finds MSVC itself):
$env:VCPKG_ROOT = "$env:USERPROFILE\vcpkg"
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release --output-on-failure
```

## Run and test

```sh
./build/snake                    # interactive (snake.exe on Windows)
./build/snake --help             # show options
./build/snake --frames 60        # render 60 frames and exit (smoke test)
./build/snake --seed=42          # deterministic food sequence
./build/snake --wrap             # wrap around edges instead of dying at walls
./build/snake --test-win         # start on the win overlay (UI test hook)
ctest --test-dir build --output-on-failure   # headless unit tests
```

On a headless Linux box, run the smoke test under Xvfb:
`xvfb-run -a ./build/snake --frames 60`.

`--frames` requires a non-negative integer and `--seed` an unsigned 64-bit
integer (`--seed=N`). Invalid options print usage and exit with code 1.

The rules and simulation code (`Snake`, `Food`, `Rng`, `GameSession`, `Cli`)
is engine-free by design, so `tests/snake_tests.cpp` covers it with no window
or GPU: RNG determinism and range, reset/move/grow, wrap movement,
reversal/duplicate rejection, turn queueing and cap, self-collision, occupancy,
food placement (never on the snake over 500 seeded respawns, a 203-segment
snake, full-board failure), board bounds, CLI parsing, and game-session rules
(scoring, immediate high-score save and clamping, wall death, win transition,
pause/resume, focus auto-pause, restart, wrap mode, speed ramp, event flags).
Configure with `-DSNAKE_BUILD_TESTS=OFF` to skip building them.

Controls: WASD or arrows to steer, Enter/Space to start, restart, or replay,
Escape/P to pause, Tab to toggle wrap mode (title/end screens), Q to quit.
Gamepads are also bound through the engine's
action map: D-pad or left stick steers, A confirms, Start pauses, X toggles wrap.

Gameplay: the game auto-pauses when the window loses focus; the snake starts
at 10 cells/s and speeds up every 5 points down to 20 cells/s; filling the
board triggers `YOU WIN!`; a new best score is saved to the engine save file
immediately; sound effects play for start, eating, game over, and win; wrap
mode (walls pass-through) can be toggled with Tab on the title and end
screens, or set at launch with `--wrap`.

## Save data and resetting the high score

The best score is stored by the engine's `SaveFile` as
`snake-highscore` in the per-user save directory (`%APPDATA%\CPPSnakeGame` on
Windows, XDG data directory on Linux). The engine keeps a `snake-highscore.bak`
backup and recovers from it when the main file is missing, so **to fully reset
the high score delete both files**:

```powershell
Remove-Item "$env:APPDATA\CPPSnakeGame\snake-highscore",
            "$env:APPDATA\CPPSnakeGame\snake-highscore.bak"
```

```sh
rm -f ~/.local/share/CPPSnakeGame/snake-highscore \
      ~/.local/share/CPPSnakeGame/snake-highscore.bak
```

## Continuous integration

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) runs on pushes to `main`
and pull requests:

- **Linux (Ubuntu 24.04):** checks out the pinned engine commit, builds and
  installs it into `.engine-stage/`, builds the game, runs `ctest`, builds and
  runs the headless tests under ASan+UBSan, and smoke-runs `snake --frames 60`
  under Xvfb with software GL.
- **Windows (Server 2022, MSVC Release):** installs glfw3 via vcpkg, builds and
  stages the pinned engine, builds the game, and runs `ctest`.

The engine repo is currently private, so CI needs a repository secret named
`ENGINE_REPO_TOKEN` (a read-only token with access to
`NovrusShehaj/2D-3D-GameEngine`). If the engine repo becomes public, the
workflow falls back to the default `GITHUB_TOKEN` automatically.

**Dependabot:** GitHub does not expose Actions secrets to Dependabot-triggered
workflows, so the CI jobs skip the engine-dependent steps for Dependabot PRs
and print a notice; the post-merge `main` push CI validates the dependency
update with the real token. Dependabot checks `github-actions` weekly
([`.github/dependabot.yml`](.github/dependabot.yml)) with `ci` + `dependencies`
labels.

### Rotating or replacing `ENGINE_REPO_TOKEN`

To swap the current broad-scope token for a least-privilege **fine-grained
PAT**:

1. GitHub → **Settings → Developer settings → Personal access tokens →
   Fine-grained tokens → Generate new token**.
2. **Resource owner:** `NovrusShehaj`.
3. **Repository access:** Only select repositories →
   `NovrusShehaj/2D-3D-GameEngine`.
4. **Permissions:** Repository permissions → **Contents: Read-only**
   (Metadata: Read-only is implied). Leave everything else at "No access".
5. Choose a short expiration (for example 90 days) and generate the token.
6. Store it as the repository secret (never commit it):

   ```powershell
   gh secret set ENGINE_REPO_TOKEN --repo NovrusShehaj/CPP-Snake-Game
   # paste the token when prompted
   ```

   Or use **Settings → Secrets and variables → Actions → ENGINE_REPO_TOKEN →
   Update** in the GitHub UI.
7. Verify by opening a PR or re-running the CI workflow — the
   "Check out pinned GameEngine" step should pass. Rotate before the expiry
   date.

## Releases

Pushing a version tag (`v*`) triggers
[`.github/workflows/release.yml`](.github/workflows/release.yml): it builds and
tests the tagged commit against the pinned engine on Linux and Windows, then
attaches checksummed archives to the GitHub release:

- `CPP-Snake-Game-<tag>-linux-x86_64.tar.gz` — `snake` + `assets/` + docs
  (needs `libglfw3` and OpenGL drivers on the target Linux system)
- `CPP-Snake-Game-<tag>-windows-x64.zip` — `snake.exe`, `glfw3.dll`,
  `assets/`, docs
- `SHA256SUMS.txt`

```sh
git tag v1.2.0
git push origin v1.2.0
```

The workflow can also be run manually from **Actions → Release → Run workflow**
with an existing tag to rebuild/re-upload assets. Keep the `assets/` folder
next to the executable; the engine's `AssetManager::ResolveRoot` searches
`ENGINE_ASSET_ROOT`, `./assets`, and `<executable dir>/assets`.

See [CHANGELOG.md](CHANGELOG.md) for release history and
[`.github/PULL_REQUEST_TEMPLATE.md`](.github/PULL_REQUEST_TEMPLATE.md) /
[`.github/ISSUE_TEMPLATE/`](.github/ISSUE_TEMPLATE/) when contributing.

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
include/snake/              headers (Grid, Snake, Food, Rng, GameSession, Cli, EngineGame)
src/                        sources (main, Cli, GameSession, EngineGame, SnakeSim)
tests/snake_tests.cpp       headless unit tests (model, rules, CLI)
assets/audio/               sound effects copied next to the executable by CMake
scripts/build.ps1           Windows one-shot build (stage engine + build game)
scripts/build_engine.ps1    stage the pinned engine into .engine-stage/
scripts/engine-commit.txt   pinned GameEngine commit + pin notes
CMakePresets.json           Ninja release/debug + Windows VS 2022 presets
docs/ENGINE.md              architecture: how the game consumes the engine
docs/screenshots/           README screenshots (960x720)
legacy/sfml/                original SFML 2 implementation (reference only)
.github/workflows/ci.yml    CI: Linux (tests, sanitizers, smoke) + Windows MSVC
.github/workflows/release.yml  Tag-triggered Linux/Windows release artifacts
.github/dependabot.yml      Weekly github-actions updates
.github/                    PR and issue templates
SECURITY.md                 private vulnerability reporting policy
CHANGELOG.md                release history
```

## Security

Please report suspected vulnerabilities privately — see
[SECURITY.md](SECURITY.md). Use GitHub's
[private vulnerability reporting](https://github.com/NovrusShehaj/CPP-Snake-Game/security/advisories/new)
form, or email <Novrus.ShehajCS@gmail.com> if the form is unavailable. Do not
open a public issue for a security problem.

## License

MIT. See [LICENSE](LICENSE). The engine dependency is also MIT
(Novrus Shehaj).
