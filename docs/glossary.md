# Glossary

This page defines the terms used in the OpenSquadron documentation and the prefixes of the engine's modules.
Terms and prefixes are added with the documents that introduce them.

## Terms

| Term | Meaning | See |
|------|---------|-----|
| Anchor | A named frame on a part of a model, such as a weapon hard point: a position and two axes. | [HOB](formats/hob.md#anchors) |
| Audio group | A set of instruments or sound effects that the engine registers together: a song group or an effect group of `proj_SND`. | [SND](formats/snd.md#audio-groups-proj_snd) |
| Bundle | A `BUNDLE.nnn` file: an archive of game files under their paths, read by the bundle layer of the FILIO chain. | [BUNDLE](formats/bundle.md) |
| CLAMI | The script language of the menu views: C-like source in the script blocks of SLB files and in included `*.s` files, compiled and run by the INSANE script module. | [CLAMI](architecture/insane/clami.md) |
| Data bundle | A bundle with a `BNDT` chunk, which holds the file data. | [BUNDLE](formats/bundle.md#variants) |
| Directory entry | One 32-byte record of a package directory: a file or a directory, with its name, offset, size and flags. | [DAT/HDR](formats/dat-hdr.md#directory-entry) |
| Directory-only bundle | A bundle with only the directory (`BNHD`); the file data is in a data bundle of the same name in the installation source. | [BUNDLE](formats/bundle.md#variants) |
| Effect | A sound effect: an entry of the effect table of an effect group, played by its effect id. | [SND](formats/snd.md#effect-table) |
| Envelope | The volume of a voice over time: attack, decay, sustain and release. | [SND](formats/snd.md#envelope) |
| Face chain | The list of face blocks of a mesh, walked by the renderer to draw it. | [HOB](formats/hob.md#face-chain) |
| FILIO chain | The layers of the INSANE file I/O service: each layer handles an open or passes it to the next one (for example cache, bundle, stdio). | [FILIO](architecture/insane/filio.md) |
| Key-off | The end of a note. A macro that waits for it then releases or stops the sample. | [SND macros](formats/snd-macro.md) |
| Keymap | A sound object that selects a macro or a sound layer for each of the 128 keys. | [SND](formats/snd.md#keymap) |
| Layer | A view loaded behind (underlay) or in front of (overlay) the current view, named by the first or last line of an SLB file; its objects and scripts run with the view. | [SLB](formats/slb.md#underlay-and-overlay) |
| LOD table | The list of meshes of each part of a model at one level of detail (0 to 3). | [HOB](formats/hob.md#lod-tables) |
| Macro | A program of 8-byte operations that controls one voice of the synthesizer (MusyX: SoundMacro). The code also calls it a program. | [SND macros](formats/snd-macro.md) |
| Menu screen | The screen that the menus draw on, 640x480 pixels. It is independent of the resolution of the missions. | `src/libs/roguepc/rogue/rogue/include/rogue/menu_screen.h` |
| Mesh | A vertex array, a normal array and a chain of faces of a model; a scene node holds a chain of meshes. | [HOB](formats/hob.md#mesh) |
| Mixer channel | The sound side of a voice: its sample, position, envelope and level in the mixer. Voice and channel have the same number. | [snd](architecture/engine/snd.md#data-flow) |
| Mod | A folder in `mods\` with files that replace files of `DATA.DAT` and the BUNDLE files, add new ones, or replace the string table `language.tab`. | [mods](architecture/engine/mods.md) |
| Model | An object of a HOB file: a tree of parts with meshes, loaded with the materials of its HMT file and placed in the game as instances. | [HOB](formats/hob.md), [object](architecture/roguepc/object.md) |
| Model directory | The table of loaded models by name (25 hash buckets, 96 slots) that instances are created from. | [object](architecture/roguepc/object.md#model-directory) |
| Object type | One kind of view object (graphic, text, animation, ...), registered as a `SCROBJECT` service with a four-character tag and a `scrobject_vtable`. | [SLB](formats/slb.md#type-tag-and-index) |
| Override file | `lngm.dat`: `KEY<TAB>value` lines that replace the default text of `\KEY\default` strings. | [TAB and LNGM](formats/tab.md) |
| Package | A named directory tree of files stored in `DATA.DAT` and registered with the resource manager by name. | [DAT/HDR](formats/dat-hdr.md) |
| Package dictionary | The table in `DATA.HDR` that maps package names to their offsets in `DATA.DAT`. | [DAT/HDR](formats/dat-hdr.md#package-dictionary-datahdr) |
| Package directory | The flat array of directory entries inside a package; it stores the package's tree in pre-order. | [DAT/HDR](formats/dat-hdr.md#directory-tree) |
| Part | A scene node of a model together with its mesh chain; instances give each part its own matrix. | [HOB](formats/hob.md#part-table) |
| Program key | The number, 0 to 127, by which songs select an instrument in the descriptor tables of a song group. | [SND](formats/snd.md#descriptor-tables) |
| Reference screen | The 640x480 screen that the HUD, the subtitles and the cutscenes are laid out for; the code scales their positions and sizes to the current resolution. | `src/libs/roguepc/app/app/include/app/reference_screen.h` |
| Region | A piece of a song, with notes and controller changes, that the records of its tracks start. | [SNG](formats/sng.md#region) |
| Resource | A file inside a package, found by its slash-separated path. | [DAT/HDR](formats/dat-hdr.md#path-lookup) |
| Resource manager | The part of GSYS that registers packages, looks up resources and loads them into its cache on a worker thread. | [gsys](architecture/engine/gsys.md), [DAT/HDR](formats/dat-hdr.md) |
| SAY table | A text table whose strings are encrypted one at a time and decrypted when used: `voice_TXT`, the subtitles of the voice lines. | [TXT](formats/txt.md) |
| Scene node | A node of a model's tree, with its transform and mesh chain; each node is one part. | [HOB](formats/hob.md#scene-node) |
| Script block | The source of one script in an SLB file: a `CODE`, `FCODE` or `XCODE` block. | [SLB](formats/slb.md#script-blocks) |
| Sheet | A picture that holds the letters of a font or the frames of a mouse pointer, separated by lines of one color, the line color (in the code: background). | [BM](formats/bm.md#sheet) |
| SLB | A view file of SWE: a text file with the objects, properties and scripts of one menu screen. | [SLB](formats/slb.md) |
| Song | A `_SNG` file: tracks, regions and tempo of one piece of music, played with a song group. | [SNG](formats/sng.md) |
| Song page | The state of a song while it plays: one of 8 slots in memory. Several struct names of the files use the term for song and effect records. | `src/libs/engine/audio/snd/include/snd/snd_songpage.h` |
| Song record | The start settings of the 16 MIDI channels for one song, stored in a song group. | [SND](formats/snd.md#song-records) |
| Sound layer | A sound object that plays several macros at the same time, each for a range of keys. The SND document calls it a layer. | [SND](formats/snd.md#layer) |
| Source | A set of functions that gives GSYS files before it looks in `DATA.DAT`. The game installs one for [mods](architecture/engine/mods.md). | [gsys](architecture/engine/gsys.md#sources) |
| Speech bank | The file `speech`: a table of offsets and one compressed speech stream for each voice recording. | [Speech](formats/speech.md) |
| String table | A text table whose text is decrypted as a whole when it is loaded: `front_TXT`, `game_TXT`. | [TXT](formats/txt.md) |
| Subtree span | The number of directory entries in a directory's subtree, the directory entry included (`subtree_bytes / 32`). | [DAT/HDR](formats/dat-hdr.md#directory-tree) |
| SWE | The menu system of the game (SweetView engine, library `fett`): it loads views from SLB files and runs their objects and scripts. | [SWE](architecture/fett/swe.md) |
| Track | A list of records in a song that start regions; a song has up to 64. | [SNG](formats/sng.md#track-records) |
| View | One menu screen: the objects and scripts read from an SLB file and its layers. | [SWE](architecture/fett/swe.md) |
| Voice | One of the up to 64 sounds that the sound library mixes at the same time; each runs its own macro. Not a voice recording (see Speech bank). | [SND macros](formats/snd-macro.md) |
| Volume group | One of 32 volumes with a fade that the sound library applies to voices: all songs, all effects, one song. | [snd](architecture/engine/snd.md#volume) |
| Worker | The data retrieval thread of GSYS: it loads, unloads and reads the files of `DATA.DAT` for all other threads. | [gsys](architecture/engine/gsys.md#threading) |
| ZFilio | The FILIO layer that decompresses gzip files (`.znm`, `.gz`) while they are read. | [ZNM](formats/znm.md), [FILIO](architecture/insane/filio.md) |

## Module prefixes

Each function, type and global of the engine starts with the prefix of its module.

| Prefix | Module | Source |
|--------|--------|--------|
| `audio_` | Loading of the audio groups and songs of the game | `src/libs/roguepc/main/audio/` |
| `bundle_` | Bundle layer of the FILIO chain | `src/libs/insane/file/insane/` |
| `codec_` | Speech decoder of the sound library ([Speech](formats/speech.md)) | `src/libs/engine/audio/snd/` |
| `config_` | Language override table `lngm.dat` ([config](architecture/engine/config.md)) | `src/libs/engine/platform/config/` |
| `directory_` | INSANE module directory: folders, paths and drives of the disk ([FILIO](architecture/insane/filio.md#directory)) | `src/libs/insane/file/insane/` |
| `gsys_` | Platform services: memory, threads, files, cache, resource manager | `src/libs/engine/platform/gsys/` |
| `modfilio_` | Layer of the FILIO chain for files of mods ([FILIO](architecture/insane/filio.md#modfilio)) | `src/libs/insane/file/modfilio/` |
| `mods_` | Files of mods: list, lookup, open and read ([mods](architecture/engine/mods.md)) | `src/libs/engine/platform/mods/` |
| `object_` | Models and their instances ([object](architecture/roguepc/object.md)) | `src/libs/roguepc/main/object/` |
| `osqaudio_` | C interface of `osqaudio.dll`, the sound library for tools ([osqaudio](api/osqaudio.md)) | `src/api/osqaudio/` |
| `pageres_` | Sheets of letters and mouse pointers of the menu ([BM](formats/bm.md#fonts)) | `src/libs/insane/anim/pageres/` |
| `polyglot_` | Localized string table `language.tab` ([Polyglot](architecture/insane/polyglot.md)) | `src/libs/insane/resource/polyglot/` |
| `readbm_` | Reader for BM files ([readbm](architecture/insane/readbm.md)) | `src/libs/insane/image/readbm/` |
| `rect_` | Rectangle helpers ([rect](architecture/engine/rect.md)) | `src/libs/engine/core/rect/` |
| `sanim_`, `sgfx_`, `stxt_` | Object types animation, graphic and text of the menu views | `src/libs/fett/sanim/`, `sgfx/`, `stxt/` |
| `script_` | CLAMI script module: script blocks, preprocessor, compiler, interpreter ([CLAMI](architecture/insane/clami.md)) | `src/libs/insane/clami/script/` |
| `snd_` | Sound library: mixer, voices, macros, sequencer, 3D sound, speech streams ([snd](architecture/engine/snd.md)) | `src/libs/engine/audio/snd/`, DirectSound output in `src/libs/engine/audio/snd_dsound/` |
| `sobj_` | Objects of the menu views: type registry, object list, object records of SLB files | `src/libs/fett/swe/` |
| `speech_` | Voice recordings of the game: queue, volume, subtitles ([Speech](formats/speech.md)) | `src/libs/roguepc/main/speech/` |
| `stdfile_` | INSANE file service on top of FILIO: lines, characters, formatted output | `src/libs/insane/file/insane/` |
| `streamer_` | INSANE streamer: reads the films of the menu through a ring buffer | `src/libs/insane/file/insane/` |
| `str_` | String helpers: trimming, tokens, case-insensitive search | `src/libs/engine/core/str/` |
| `swe_` | Menu system: views, frame loop, layers ([SWE](architecture/fett/swe.md)) | `src/libs/fett/swe/` |
| `symtable_` | Symbol tables of the scripts: scopes, variables, procedures ([CLAMI](architecture/insane/clami.md)) | `src/libs/insane/clami/symtable/` |
| `text_` | Text tables, fonts and text drawing of the game; the TXT loader ([TXT](formats/txt.md)) | `src/libs/roguepc/main/text/` |
| `zfilio_` | ZFilio layer of the FILIO chain | `src/libs/insane/file/insane/` |
| `zlib_` | gzip file reader of the ZFilio layer (zlib 1.0.9 `gzio.c`) | `src/libs/insane/file/insane/` |
