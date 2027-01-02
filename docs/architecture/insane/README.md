# insane

Module documents of the `insane` library (`src/libs/insane/`).

| Document | Source | Covers | Status |
|----------|--------|--------|--------|
| [FILIO](filio.md) | `file/insane/`, `file/modfilio/` | File I/O chain: layers, contract of a layer, stdio, bundle, ZFilio and cache layers, the layer for files of mods, the FILE service (stdfile), the streamer and directory | complete |
| [CLAMI](clami.md) | `clami/script/`, `clami/symtable/` | Script language of the menus: grammar of statements and expressions, scopes, compiler, interpreter | complete |
| [readbm](readbm.md) | `image/readbm/`, `anim/pageres/` (scan for letters) | Reader for BM files, the fonts of the menu, what it does with damaged ones | complete |
| [readjpeg](readjpeg.md) | `image/readjpeg/`, `src/libs/thirdparty/ijg/src/ijg.c`, `resource/img/src/img_report.c` | Reader for JPEG files, its use of libjpeg-turbo, how errors come back, damaged pictures in the log | complete |
| [readtga](readtga.md) | `image/readtga/` | Reader for TGA files, what it does with damaged ones | complete |
| [Polyglot](polyglot.md) | `resource/polyglot/` | Localized string table `language.tab` and the `/KEY/fallback` lookup | complete |

## See also

- [Architecture index](../README.md)
