# engine

Module documents of the `engine` library (`src/libs/engine/`).

| Document | Source | Covers | Status |
|----------|--------|--------|--------|
| [rect](rect.md) | `core/rect/` | Rectangle helpers: bounding box, intersection, point test | complete |
| [exedata](exedata.md) | `core/exedata/` | Data from the original game executable, placeholders for Debug builds | complete |
| [config](config.md) | `platform/config/` | Language override table `lngm.dat` and the `\KEY\default` lookup | complete |
| [snd](snd.md) | `audio/snd/`, `audio/snd_dsound/` | Sound library: mixer, voices, songs, speech, threads, DirectSound output | complete |
| [gsys](gsys.md) | `platform/gsys/` | Memory, log, threads, files and cache; the resource manager that loads `DATA.DAT` | complete |
| [mods](mods.md) | `platform/mods/` | Files of mods in place of files in the archives: `mods.txt`, list, lookup, messages, use for `DATA.DAT`, the BUNDLE files and `language.tab` | complete |

## See also

- [Architecture index](../README.md)
