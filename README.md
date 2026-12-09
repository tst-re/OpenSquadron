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

`scripts/fetch-deps.ps1` downloads zlib 1.0.9 and IJG libjpeg 6b, checks their
SHA-256 and unpacks them into `third_party\` (with the build files from
`third_party\overlay\`).

## Build and run

```powershell
.\scripts\fetch-deps.ps1
.\build.ps1 -GameExe 'X:\Rogue Squadron 3D\ROGUE\Rogue Squadron.EXE'
```

If Windows blocks the scripts ("running scripts is disabled on this system"),
allow them for the current window first:
`Set-ExecutionPolicy -Scope Process Bypass`.

Options: `-Configuration Debug`, `-Clean`. Output:
`src\bin\<Configuration>\OpenSquadron.exe`; run it from the game directory.
Windowed mode: `$env:OPENSQUADRON_WINDOWED = '1'`. All runtime options:
[docs/RUNTIME-OPTIONS.md](docs/RUNTIME-OPTIONS.md).

The build generates files from data in the given game executable.

To build from Visual Studio, copy `src\Directory.Build.user.props.example` to
`src\Directory.Build.user.props` and set `OsqGameExe` there (the file is not
tracked), or set the `OsqGameExe` environment variable before starting Visual Studio.

## Status

Working: the application and boot chain, the engine (Direct3D renderer, input,
DirectSound sound and music), game logic and front end, resource
and image libraries. Missing parts and plans (including modding):
[docs/ROADMAP.md](docs/ROADMAP.md); details: [docs/DEFERRED.md](docs/DEFERRED.md).

## Layout

| Path | Contents |
| --- | --- |
| `src/app/OpenSquadron` | Executable |
| `src/libs/engine` | Engine: core, platform, hal, input, audio, state |
| `src/libs/roguepc` | Game logic and front end |
| `src/libs/insane` | File, resource, image and animation libraries |
| `src/libs/fett` | View/GUI framework and editor libraries |
| `src/api` | C interface for external tools (skeleton) |
| `scripts`, `third_party/overlay` | Dependency fetch and build files |
| `docs` | Documentation and screenshots |

## Copyright

- The repository contains no original game assets, executables or source code.
- *Star Wars*, *Rogue Squadron* and related names belong to their owners.
  This project is not affiliated with LucasArts, Lucasfilm, Disney or Factor 5.
- Do not publish files that contain original game data (extracted or
  generated files, bundles, saves, logs).
- zlib and libjpeg keep their own licenses.

## License

Copyright (c) 2026 the OpenSquadron contributors. Licensed under the GNU
General Public License v3.0; see [LICENSE](LICENSE).
