# Data formats

This section describes the formats of the game's data files that the engine reads.

| Format | Files | Covers | Status |
|--------|-------|--------|--------|
| [DAT/HDR](dat-hdr.md) | `DATA.HDR`, `DATA.DAT` | Resource packages read by the GSYS resource manager | complete |
| [BM](bm.md) | `*.BM` in `BUNDLE.*` | Pictures with a palette or true color; sheets of letters, the fonts of the menu | complete |
| [BUNDLE](bundle.md) | `BUNDLE.000`-`BUNDLE.049` | File archives read by the bundle layer of the INSANE file I/O chain | complete |
| [HMT](hmt.md) | `<model>_HMT` in `DATA.DAT` | Materials and textures of a model | complete |
| [HOB](hob.md) | `<model>_HOB` in `DATA.DAT` | Meshes of a model: scene tree, levels of detail, faces, parts, anchors, collision shapes | complete |
| [SLB](slb.md) | `*.slb`, `*.s` in `BUNDLE.*` | Menu view files of SWE: objects, their properties, CLAMI script blocks, `/KEY/fallback` texts | complete |
| [SND](snd.md) | `proj_SND`, `pool_SND`, `sdir_SND`, `samp_SND` in `DATA.DAT` | Audio groups: instruments and sound effects, their macros, keymaps, layers, envelopes and samples | complete |
| [SND macros](snd-macro.md) | Records of `pool_SND` | Operations of the macros that control the voices | complete |
| [SNG](sng.md) | `<song>_SNG` in `DATA.DAT` | Songs: tracks, regions, events, tempo | complete |
| [Speech](speech.md) | `speech` in `DATA.DAT` | Voice recordings and their codec | complete |
| [TAB and LNGM](tab.md) | `language.tab`, `lngm.dat` | Key-value text tables of Polyglot and of the language overrides | complete |
| [TGA and GIF](menu-pictures.md) | `*.TGA`, `*.GIF` in `BUNDLE.*` | Pictures of the menu: which kinds are read, colors, transparency, rows of files | complete |
| [Textures, pictures and palettes](texture.md) | `*_TM`, `*_IMGS`, `*_ANM`, `ov/*`, `blueprints/*`, `backdrop/*`, `*_PAL` and others in `DATA.DAT` | Texture files with one or more textures, animations, pictures with a header of their own, palettes | complete |
| [TXT](txt.md) | `front_TXT`, `game_TXT`, `voice_TXT` in `DATA.DAT` | Encrypted text tables in five languages | complete |
| [ZNM](znm.md) | `*.znm`, `*.gz` | gzip-compressed files, decompressed by the ZFilio layer | complete |

## See also

- [Documentation index](../README.md)
- [Glossary](../glossary.md)
