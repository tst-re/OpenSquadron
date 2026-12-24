# engine

Module documents of the `engine` library (`src/libs/engine/`).

| Document | Source | Covers | Status |
|----------|--------|--------|--------|
| [rect](rect.md) | `core/rect/` | Rectangle helpers: bounding box, intersection, point test | complete |
| [exedata](exedata.md) | `core/exedata/` | Data from the original game executable, placeholders for Debug builds | complete |
| [config](config.md) | `platform/config/` | Language override table `lngm.dat` and the `\KEY\default` lookup | complete |
| [snd tests](snd-tests.md) | `audio/snd/`, `audio/snd_dsound/`, `src/api/osqaudio/`, `src/tests/snd*/`, `src/tests/osqaudio/` | Tests of the sound library, its DirectSound output and `osqaudio.dll`, comparison of the sound before and after a change | complete |
| gsys | `platform/gsys/` | Platform services and the resource manager | planned |

## See also

- [Architecture index](../README.md)
