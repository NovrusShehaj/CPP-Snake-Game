# Security Policy

CPP-Snake-Game is a small desktop game, but it does build and ship binaries, so
please report problems privately rather than in a public issue.

## Supported versions

| Version | Supported |
| --- | --- |
| 1.2.x (latest release) | Yes |
| `main` | Yes (fixes land here first) |
| Older releases and `legacy/sfml/` | No — please retest against the latest release |

## Reporting a vulnerability

**Preferred:** use GitHub's private vulnerability reporting form —
[Report a vulnerability](https://github.com/NovrusShehaj/CPP-Snake-Game/security/advisories/new)
(also reachable from the repository's **Security** tab). The report stays
private until an advisory is published.

**Fallback:** if that form is not available to you, email
<Novrus.ShehajCS@gmail.com> with `CPP-Snake-Game security` in the subject line.

Please do not open a public issue, pull request, or discussion for a suspected
vulnerability.

### What to include

- Affected version, tag, or commit (the release name, or `git rev-parse HEAD`)
- Platform and build mode (Windows MSVC / Linux CMake, Release or Debug)
- Steps to reproduce, or a proof of concept
- Impact: what an attacker gains, and what they need to start with
- Any suggested fix or patch, if you have one

Never send real credentials, tokens, or personal data. Redact logs.

## What to expect

- Acknowledgement within **7 days**
- An initial assessment and a plan (fix, advisory, or decline with reasoning)
  within **14 days**
- Credit in the advisory and release notes when a fix ships, unless you ask to
  stay anonymous
- Coordinated disclosure: please give us a reasonable window to release a fix
  before publishing details

## Scope

**In scope**

- Game code in `include/snake/` and `src/`
- Build scripts in `scripts/`, `CMakeLists.txt`, and `CMakePresets.json`
- CI and release workflows in `.github/workflows/`, including how release
  artifacts are built and what they contain
- Save-file handling for the high score (`GameSession`, engine `SaveFile`)

**Out of scope**

- The [GameEngine](https://github.com/NovrusShehaj/2D-3D-GameEngine)
  dependency — report engine issues to that repository
- Upstream third-party code and drivers (glfw3, Mesa/OpenGL, MSVC runtime);
  report those to their own projects
- Problems that require an already-compromised machine, a modified local
  build, or a malicious asset file the player was tricked into loading
- Denial of service against shared infrastructure (GitHub, CI runners)

## Safe harbor

Good-faith research on your own build or on a release artifact is welcome, and
we will not pursue action against you for it. Please do not access other
people's machines or data, do not run disruptive load against shared services,
and stop and report as soon as you confirm an issue.
