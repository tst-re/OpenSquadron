# Architecture

This section describes how the engine is built: its libraries and their modules. The documents follow the layout of
`src/libs/`: one folder per library, each with an index of its module documents.

| Document | Covers | Status |
|----------|--------|--------|
| Overview | Layers, libraries, startup, frame loop, threads | planned |
| [engine](engine/README.md) | `src/libs/engine/`: core, platform, hal, input, audio, state | started |
| [insane](insane/README.md) | `src/libs/insane/`: file, resource, image and animation libraries | started |
| [fett](fett/README.md) | `src/libs/fett/`: view and GUI framework libraries | started |
| [roguepc](roguepc/README.md) | `src/libs/roguepc/`: game logic and front end | started |

A library folder and its index are created with the library's first document. A module document is named after
the module, or after the group it covers, in lower case: `engine/rect.md`.

## See also

- [Documentation index](../README.md)
- [Glossary](../glossary.md)
