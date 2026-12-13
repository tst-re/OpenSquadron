# Architecture

This section describes how the engine is built: its libraries and their modules. The documents follow the layout of
`src/libs/`: one folder per library, each with an index of its module documents.

| Document | Covers | Status |
|----------|--------|--------|
| Overview | Layers, libraries, startup, frame loop, threads | planned |
| [engine](engine/README.md) | `src/libs/engine/`: core, platform, hal, input, audio, state | started |
| insane | `src/libs/insane/`: file, resource, image and animation libraries | planned |
| fett | `src/libs/fett/`: view and GUI framework libraries | planned |
| roguepc | `src/libs/roguepc/`: game logic and front end | planned |

A library folder and its index are created with the library's first document. A module document is named after
the module, or after the group it covers, in lower case: `engine/rect.md`.

## See also

- [Documentation index](../README.md)
- [Glossary](../glossary.md)
