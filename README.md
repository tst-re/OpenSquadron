# OpenSquadron

A reimplementation of the engine ("Scoundrel") of *Star Wars: Rogue Squadron 3D*
(PC, 1998), written in C for 32-bit Windows. It needs the data of a legally
owned copy of the game.

## Requirements

- Game: `Rogue Squadron.EXE` v1.01.00 (2492928 bytes, GOG release) with its
  data (`BUNDLE.*`, `DATA\`). Not included in this repository.
- Windows 10/11, Visual Studio 2022 with "Desktop development with C++"
  (toolset v143, Windows SDK), PowerShell 5.1+. Win32 (x86) only.
- No DirectX 7 or Glide SDK is needed.

## Dependencies

`scripts/fetch-deps.ps1` downloads zlib 1.0.9, libjpeg-turbo 3.2.2 and
cmocka 2.0.5 (unit tests only), checks their SHA-256 and unpacks them into
`third_party\` (with the build files from `third_party\overlay\`).

## Build and run

```powershell
.\scripts\fetch-deps.ps1
.\build.ps1
```

If Windows blocks the scripts ("running scripts is disabled on this system"),
allow them for the current window first:
`Set-ExecutionPolicy -Scope Process Bypass`.

Options: `-Configuration Debug`, `-Clean`. Output:
`src\bin\<Configuration>\OpenSquadron.exe`; run it from the game directory.
Windowed mode: `$env:OPENSQUADRON_WINDOWED = '1'`. All runtime options:
[docs/RUNTIME-OPTIONS.md](docs/RUNTIME-OPTIONS.md). How to change the game with
your own files: [docs/MODDING.md](docs/MODDING.md).

The build needs no game files; Visual Studio builds `src\OpenSquadron.sln` as
it is. At start the game reads some data from `Rogue Squadron.EXE` v1.01.00,
which must be in the working directory or next to `OpenSquadron.exe`. Without
it a Release build stops with a message and a Debug build runs with placeholder
data.

## Tests

Unit tests of the C code use [cmocka](https://cmocka.org/). A module has one
test program, `src\tests\<module>\test_<module>.vcxproj` (solution folder
`Tests`), built to `src\bin\<Configuration>\tests\test_<module>.exe`; the
sound library `snd` and the platform library `gsys` have several. The tests
use synthetic data: no game files and no game executable are needed. Tests that
read the player's game files run only when the `OsqGameExe` environment
variable holds the path of the game executable, and are skipped otherwise.

```powershell
.\scripts\fetch-deps.ps1
.\scripts\run-tests.ps1 -Build                      # Debug
.\scripts\run-tests.ps1 -Build -Configuration Release
```

`-Build` builds only the test programs and the libraries they link.
`run-tests.ps1` runs every test program and exits with 0 when all tests pass,
1 otherwise; `-Xml <folder>` also writes a JUnit XML report per program.
A full build (`build.ps1` or Visual Studio) builds the tests too.

A change of the sound library is also compared with the code before it, over
every song, sound effect and speech entry of the player's game:
`scripts\check-audio.ps1`, described in
[snd: tests and sound comparison](docs/testing/snd.md). A change of `gsys` is
compared over every file of `DATA.DAT` with `test_gsys_data`, described in
[gsys: tests of the resource manager](docs/testing/gsys.md). A change of the
FILIO chain is compared over every file of the `BUNDLE` files with
`test_filio_data`, described in
[FILIO: tests of the file I/O chain](docs/testing/filio.md).

To add tests for a module, create its test project from the template in
`src\tests\template\`:

```powershell
.\scripts\new-test.ps1 -Module str -Library src\libs\engine\core\str\str.vcxproj
```

The script writes `src\tests\<module>\` (a test file with one skipped
placeholder test and a project that links the given libraries) and adds the
project to the `Tests` folder of `src\OpenSquadron.sln`. Pass every library the
module needs to link with `-Library`. Shared settings (cmocka, warnings as
errors, output folder) come from `src\tests\Directory.Build.props`. Name tests
`test_<module>_<what>_<expected>`.

## Continuous integration

GitHub Actions (`.github/workflows/build.yml`) runs on every pull request to
`main` and on every push to `main`, in Debug and Release on a Windows runner
with Visual Studio 2022: `fetch-deps.ps1`, `build.ps1` (the whole solution) and
`run-tests.ps1`. The JUnit XML reports are kept as a run artifact. No game files
are used, so tests that need the game executable are skipped. A change to
documentation only (`docs/`, Markdown files, `LICENSE`) starts no build.

Not covered by CI: compiler warnings compared with `main`, the AddressSanitizer
and `/analyze` runs, tests on the player's game files and running the game.
Check these locally before a pull request that needs them. CI publishes no
builds; only releases do.

## Releases

Releases are numbered `X.Y.Z` ([Semantic Versioning](https://semver.org/)) and
made only from `main`. Each one is on the
[Releases](https://github.com/tst-re/OpenSquadron/releases) page as
`OpenSquadron-vX.Y.Z-win32.zip` (`OpenSquadron.exe`, `README.txt`, `LICENSE`,
`CHANGELOG.md`), with the debug symbols in a separate zip and the SHA-256 sums.
Copy `OpenSquadron.exe` into the game folder and start it from there. The
version is in the file's properties and in the first lines of
`OPENSQUADRON.LOG`; local builds are `0.0.0-dev`.

Making a release (`.github/workflows/release.yml`):

1. In a pull request, rename `[Unreleased]` in `CHANGELOG.md` to
   `[X.Y.Z] - YYYY-MM-DD`, add an empty `[Unreleased]` above it, and merge.
2. Tag the merge commit on `main` with `vX.Y.Z` and push the tag.
3. The workflow checks the tag, that the commit is on `main` and that
   `CHANGELOG.md` has the section, builds Release with the version
   (`build.ps1 -Version X.Y.Z`), runs the unit tests and publishes the release
   with that section as notes.

A pull request that changes the release files runs the same steps as a dry run
and publishes nothing.

## Status

Working: the application and boot chain, the engine (Direct3D renderer, input,
DirectSound sound and music), game logic and front end, resource
and image libraries, and mods. Missing parts and plans:
[docs/ROADMAP.md](docs/ROADMAP.md); details: [docs/DEFERRED.md](docs/DEFERRED.md).

## Layout

| Path | Contents |
| --- | --- |
| `src/app/OpenSquadron` | Executable |
| `src/libs/engine` | Engine: core, platform, hal, input, audio, state |
| `src/libs/roguepc` | Game logic and front end |
| `src/libs/insane` | File, resource, image and animation libraries |
| `src/libs/fett` | View/GUI framework libraries |
| `src/api` | C interfaces for external tools: `scoundrel_api` (skeleton) and the sound library `osqaudio` (songs, effects and speech, [contract](docs/api/osqaudio.md)) |
| `src/tests` | Unit tests (cmocka), one program per module |
| `scripts`, `third_party/overlay` | Dependency fetch, build and test scripts and files |
| `docs` | Documentation and screenshots |

Documentation index: [docs/README.md](docs/README.md).

## Copyright

- The repository contains no original game assets, executables or source code.
- *Star Wars*, *Rogue Squadron* and related names belong to their owners.
  This project is not affiliated with LucasArts, Lucasfilm, Disney or Factor 5.
- Do not publish files that contain original game data (extracted or
  generated files, bundles, saves, logs).
- zlib, libjpeg-turbo and cmocka keep their own licenses. This software is
  based in part on the work of the Independent JPEG Group.

## License

Copyright (c) 2026 the OpenSquadron contributors. Licensed under the GNU
General Public License v3.0; see [LICENSE](LICENSE). OpenSquadron is provided
"as is", without warranty of any kind, to the extent permitted by law (sections
15 and 16 of the license).
