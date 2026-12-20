# Glossary

This page defines the terms used in the OpenSquadron documentation and the prefixes of the engine's modules.
Terms and prefixes are added with the documents that introduce them.

## Terms

| Term | Meaning | See |
|------|---------|-----|
| Anchor | A named frame on a part of a model, such as a weapon hard point: a position and two axes. | [HOB](formats/hob.md#anchors) |
| Bundle | A `BUNDLE.nnn` file: an archive of game files under their paths, read by the bundle layer of the FILIO chain. | [BUNDLE](formats/bundle.md) |
| CLAMI | The script language of the menu views: C-like source in the script blocks of SLB files and in included `*.s` files, compiled and run by the INSANE script module. | [SLB](formats/slb.md#script-language) |
| Data bundle | A bundle with a `BNDT` chunk, which holds the file data. | [BUNDLE](formats/bundle.md#variants) |
| Directory entry | One 32-byte record of a package directory: a file or a directory, with its name, offset, size and flags. | [DAT/HDR](formats/dat-hdr.md#directory-entry) |
| Directory-only bundle | A bundle with only the directory (`BNHD`); the file data is in a data bundle of the same name in the installation source. | [BUNDLE](formats/bundle.md#variants) |
| Face chain | The list of face blocks of a mesh, walked by the renderer to draw it. | [HOB](formats/hob.md#face-chain) |
| FILIO chain | The layers of the INSANE file I/O service: each layer handles an open or passes it to the next one (for example cache, bundle, stdio). | [FILIO](architecture/insane/filio.md) |
| Layer | A view loaded behind (underlay) or in front of (overlay) the current view, named by the first or last line of an SLB file; its objects and scripts run with the view. | [SLB](formats/slb.md#underlay-and-overlay) |
| LOD table | The list of meshes of each part of a model at one level of detail (0 to 3). | [HOB](formats/hob.md#lod-tables) |
| Mesh | A vertex array, a normal array and a chain of faces of a model; a scene node holds a chain of meshes. | [HOB](formats/hob.md#mesh) |
| Model | An object of a HOB file: a tree of parts with meshes, loaded with the materials of its HMT file and placed in the game as instances. | [HOB](formats/hob.md), [object](architecture/roguepc/object.md) |
| Model directory | The table of loaded models by name (25 hash buckets, 96 slots) that instances are created from. | [object](architecture/roguepc/object.md#model-directory) |
| Object type | One kind of view object (graphic, text, animation, ...), registered as a `SCROBJECT` service with a four-character tag and a `scrobject_vtable`. | [SLB](formats/slb.md#type-tag-and-index) |
| Override file | `lngm.dat`: `KEY<TAB>value` lines that replace the default text of `\KEY\default` strings. | [TAB and LNGM](formats/tab.md) |
| Package | A named directory tree of files stored in `DATA.DAT` and registered with the resource manager by name. | [DAT/HDR](formats/dat-hdr.md) |
| Package dictionary | The table in `DATA.HDR` that maps package names to their offsets in `DATA.DAT`. | [DAT/HDR](formats/dat-hdr.md#package-dictionary-datahdr) |
| Package directory | The flat array of directory entries inside a package; it stores the package's tree in pre-order. | [DAT/HDR](formats/dat-hdr.md#directory-tree) |
| Part | A scene node of a model together with its mesh chain; instances give each part its own matrix. | [HOB](formats/hob.md#part-table) |
| Resource | A file inside a package, found by its slash-separated path. | [DAT/HDR](formats/dat-hdr.md#path-lookup) |
| Resource manager | The part of GSYS that registers packages, looks up resources and loads them into its cache on a worker thread. | [DAT/HDR](formats/dat-hdr.md) |
| SAY table | A text table whose strings are encrypted one at a time and decrypted when used: `voice_TXT`, the subtitles of the voice lines. | [TXT](formats/txt.md) |
| Scene node | A node of a model's tree, with its transform and mesh chain; each node is one part. | [HOB](formats/hob.md#scene-node) |
| Script block | The source of one script in an SLB file: a `CODE`, `FCODE` or `XCODE` block. | [SLB](formats/slb.md#script-blocks) |
| SLB | A view file of SWE: a text file with the objects, properties and scripts of one menu screen. | [SLB](formats/slb.md) |
| String table | A text table whose text is decrypted as a whole when it is loaded: `front_TXT`, `game_TXT`. | [TXT](formats/txt.md) |
| Subtree span | The number of directory entries in a directory's subtree, the directory entry included (`subtree_bytes / 32`). | [DAT/HDR](formats/dat-hdr.md#directory-tree) |
| SWE | The menu system of the game (SweetView engine, library `fett`): it loads views from SLB files and runs their objects and scripts. | [SWE](architecture/fett/swe.md) |
| View | One menu screen: the objects and scripts read from an SLB file and its layers. | [SWE](architecture/fett/swe.md) |
| ZFilio | The FILIO layer that decompresses gzip files (`.znm`, `.gz`) while they are read. | [ZNM](formats/znm.md), [FILIO](architecture/insane/filio.md) |

## Module prefixes

Each function, type and global of the engine starts with the prefix of its module.

| Prefix | Module | Source |
|--------|--------|--------|
| `bundle_` | Bundle layer of the FILIO chain | `src/libs/insane/file/insane/` |
| `config_` | Language override table `lngm.dat` ([config](architecture/engine/config.md)) | `src/libs/engine/platform/config/` |
| `gsys_` | Platform services: memory, threads, files, cache, resource manager | `src/libs/engine/platform/gsys/` |
| `object_` | Models and their instances ([object](architecture/roguepc/object.md)) | `src/libs/roguepc/main/object/` |
| `polyglot_` | Localized string table `language.tab` ([Polyglot](architecture/insane/polyglot.md)) | `src/libs/insane/resource/polyglot/` |
| `rect_` | Rectangle helpers ([rect](architecture/engine/rect.md)) | `src/libs/engine/core/rect/` |
| `sanim_`, `sgfx_`, `stxt_` | Object types animation, graphic and text of the menu views | `src/libs/fett/sanim/`, `sgfx/`, `stxt/` |
| `script_` | CLAMI script module: script blocks, preprocessor, compiler, interpreter | `src/libs/insane/clami/script/` |
| `sobj_` | Objects of the menu views: type registry, object list, object records of SLB files | `src/libs/fett/swe/` |
| `stdfile_` | INSANE file service on top of FILIO: lines, characters, formatted output | `src/libs/insane/file/insane/` |
| `str_` | String helpers: trimming, tokens, case-insensitive search | `src/libs/engine/core/str/` |
| `swe_` | Menu system: views, frame loop, layers ([SWE](architecture/fett/swe.md)) | `src/libs/fett/swe/` |
| `text_` | Text tables, fonts and text drawing of the game; the TXT loader ([TXT](formats/txt.md)) | `src/libs/roguepc/main/text/` |
| `zfilio_` | ZFilio layer of the FILIO chain | `src/libs/insane/file/insane/` |
| `zlib_` | gzip file reader of the ZFilio layer (zlib 1.0.9 `gzio.c`) | `src/libs/insane/file/insane/` |
