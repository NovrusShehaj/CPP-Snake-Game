# Changelog

All notable changes to CPP-Snake-Game are documented in this file. The format
follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions
follow [Semantic Versioning](https://semver.org/).

## [1.1.1] - 2026-12-23

### Added

- `.github/workflows/release.yml`: tag-triggered (`v*`) and manual-dispatch
  release workflow building Linux and Windows artifacts, running the tests and
  smoke render, generating `SHA256SUMS.txt`, and creating/updating the GitHub
  release with `CPP-Snake-Game-<tag>-linux-x86_64.tar.gz` and
  `CPP-Snake-Game-<tag>-windows-x64.zip`.
- `.github/dependabot.yml` for weekly grouped `github-actions` updates, plus
  `ci`, `dependencies`, `gameplay`, and `release` labels and template labels.
- README fine-grained PAT rotation guide for `ENGINE_REPO_TOKEN`.

### Changed

- Sound assets are copied next to the executable as a post-build step and
  resolved at runtime via the engine's `AssetManager::ResolveRoot()`
  (`ENGINE_ASSET_ROOT`, `./assets`, `<exe dir>/assets`) instead of a
  build-machine absolute path, so release archives are relocatable.
- CI skips engine-dependent steps for Dependabot PRs (which receive no Actions
  secrets) and prints a notice; post-merge `main` CI validates the update.

## [1.1.0] - 2026-12-23

### Added

- Win state (`YOU WIN!` overlay) when the snake fills the board, with restart
  from either end state.
- Focus-loss auto-pause: the game pauses when the window loses focus, freezing
  the snake until the player resumes with Esc/P.
- Engine-free `GameSession` rules model with a `HighScoreStore` interface and
  injectable food spawner; covers phases, scoring, wall/self death, win
  transition, pause/resume, auto-pause, restart, high-score clamping/saving,
  wrap mode, and the speed ramp in headless unit tests.
- Strict CLI parser (`snake/Cli`) with `--help`, `--wrap`, and `--test-win`, plus
  clear errors and exit code 1 for malformed arguments.
- `--wrap` mode: wrap around board edges instead of ending at walls.
- `--test-win` UI test hook to start on the win overlay.
- Difficulty speed ramp: the move interval shortens from 6 ticks per cell
  (10 cells/s) at score 0 to 3 ticks per cell (20 cells/s) from score 15.
- Sound effects (start, eat, game over, win) generated as WAV assets and played
  through the engine `AudioSystem`, with a silent null-device fallback on
  headless hosts.
- Gamepad bindings through `ActionMap`: D-pad and left stick steer, A confirms,
  Start pauses.
- Windows Server 2022 / MSVC Release CI job (vcpkg `glfw3`, pinned engine build,
  game build, `ctest`) and an ASan+UBSan headless test step on Linux CI.
- `CMakePresets.json` (`release` / `debug` Ninja presets), `CHANGELOG.md`, PR and
  issue templates, and README screenshots for title, gameplay, paused, game over,
  and win screens.
- README note on fully resetting the saved high score (delete both
  `snake-highscore` and its `.bak`).

### Changed

- High scores are saved immediately when a new best is reached (and again on
  shutdown); loaded values are clamped to a non-negative `int`.
- `EngineGame` is now thin engine wiring (window, input, audio, rendering) over
  `GameSession` and `HighScoreStore`.
- Bumped pinned GameEngine commit to `3499634fa93bd0e02143a6e31623f410de81c4cd`.
- Overlay hints mention all bound keys; `BEST` HUD is right-aligned from its
  text width.
- CI `actions/checkout` updated to v7.0.1 (Node 24).

### Fixed

- Filling the board no longer reports `GAME OVER`.
- A crash or forced exit can no longer lose a newly set high score.

## [1.0.0] - 2026-12-22

### Added

- Port of the SFML Snake game to NovrusShehaj/2D-3D-GameEngine as an installed
  CMake package (`find_package(GameEngine)` + `GameEngine::Engine`).
- Deterministic fixed-step simulation (60 Hz fixed ticks, 10 cells/s),
  action-map input with queued turns and 180-degree reversal rejection, seeded
  SplitMix64 food RNG, title/playing/paused/game-over phases, score and persisted
  high score.
- CMake build, Linux CI (build + `ctest` + Xvfb smoke), headless unit tests for
  the simulation model, `.gitignore`, MIT license, README and `docs/ENGINE.md`.
- Original SFML 2 implementation preserved under `legacy/sfml/`.

[1.1.1]: https://github.com/NovrusShehaj/CPP-Snake-Game/releases/tag/v1.1.1
[1.1.0]: https://github.com/NovrusShehaj/CPP-Snake-Game/releases/tag/v1.1.0
[1.0.0]: https://github.com/NovrusShehaj/CPP-Snake-Game/releases/tag/v1.0.0
