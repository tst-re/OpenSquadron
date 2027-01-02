# OpenSquadron documentation

This is the index of the OpenSquadron documentation: how the engine is built, the formats of the game data it reads,
the runtime options, and how to make mods.

Status: **complete** = covers the whole topic; **started** = useful, sections still missing; **stub** = headings
only; **planned** = not written yet.

## Getting started

| Document | Covers | Status |
|----------|--------|--------|
| [README](../README.md) | Requirements, dependencies, build and run, repository layout | complete |
| [Runtime options](RUNTIME-OPTIONS.md) | Command-line switches, environment variables, registry value, folder for mods, keyboard hooks | complete |
| [Making mods](MODDING.md) | An example step by step, what a mod can change, what to do when it does not work, limits | complete |

## Architecture

| Document | Covers | Status |
|----------|--------|--------|
| [Architecture index](architecture/README.md) | Libraries and their module documents, by folder of `src/libs/` | started |
| Overview | Layers, libraries, startup, frame loop, threads | planned |

## Data formats

| Document | Covers | Status |
|----------|--------|--------|
| [Formats index](formats/README.md) | All data formats with their status | started |
| [DAT/HDR](formats/dat-hdr.md) | Resource packages in `DATA.HDR` and `DATA.DAT` | complete |
| [BM](formats/bm.md) | Fonts of the menu | complete |
| [BUNDLE](formats/bundle.md) | File archives `BUNDLE.000`-`BUNDLE.049` | complete |
| [HMT](formats/hmt.md) | Materials and textures of a model | complete |
| [HOB](formats/hob.md) | Meshes of a model | complete |
| [TGA and GIF](formats/menu-pictures.md) | Pictures of the menu | complete |
| [Textures, pictures and palettes](formats/texture.md) | Textures outside the models, pictures with a header of their own, palettes | complete |
| [TXT](formats/txt.md) | Encrypted text tables | complete |
| [SLB](formats/slb.md) | Menu view files and their scripts | complete |
| [SND](formats/snd.md) | Audio groups: instruments and sound effects | complete |
| [SND macros](formats/snd-macro.md) | Voice programs of the audio groups | complete |
| [SNG](formats/sng.md) | Songs | complete |
| [Speech](formats/speech.md) | Voice recordings and their codec | complete |
| [TAB and LNGM](formats/tab.md) | Key-value text tables `language.tab` and `lngm.dat` | complete |
| [ZNM](formats/znm.md) | gzip-compressed files | complete |

## scoundrel_api

| Document | Covers | Status |
|----------|--------|--------|
| scoundrel_api | Contract of the C interface for tools: versioning, ABI, memory, threading, errors | planned |

## osqaudio

| Document | Covers | Status |
|----------|--------|--------|
| [osqaudio](api/osqaudio.md) | C interface of `osqaudio.dll`, the sound library for tools: versioning, memory, threading, errors, playing a sound | complete |

## Testing

| Document | Covers | Status |
|----------|--------|--------|
| [FILIO tests](testing/filio.md) | Tests of the file I/O chain, the contract of a layer, starting the chain in a test, comparing every file of the `BUNDLE` files before and after a change | complete |
| [gsys tests](testing/gsys.md) | Tests of the resource manager, its sources, threads, cache and file layer, and of code that loads whole files with it, reading a file in a test, comparing every file of the game before and after a change | complete |
| [readjpeg tests](testing/readjpeg.md) | Tests of the reader for JPEG files, its use of libjpeg-turbo, `scoundrel_media_DecodeImage`, pictures the menu cannot decode, and damaged pictures in the log | complete |
| [snd tests](testing/snd.md) | Tests of the sound library, its DirectSound output and `osqaudio.dll`, comparison of the sound before and after a change | complete |

## Project status

| Document | Covers | Status |
|----------|--------|--------|
| [Roadmap](ROADMAP.md) | Missing parts and plans | complete |
| [Deferred](DEFERRED.md) | Work deferred or skipped, as checked in the source | complete |

## Reference

| Document | Covers | Status |
|----------|--------|--------|
| [Glossary](glossary.md) | Terms and module prefixes | started |
| [Changelog](../CHANGELOG.md) | Changes per release | started |
