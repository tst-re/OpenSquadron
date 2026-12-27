# FILIO: file I/O chain of the INSANE library

The FILIO chain is the INSANE library's file service: a stack of layers in which each layer handles a file
operation or passes it to the next one. It lets the game read files from bundles and compressed files through the
same calls as plain files on disk.

Source: `src/libs/insane/file/insane/` (headers: `include/insane/filio.h`, `bundle.h`, `zfilio.h`).

This document describes the chain and, in detail, the bundle and ZFilio layers. The other layers (streamer, cache,
directory, stdfile, stdio) are listed with their role only.

## Boundaries

- Uses: the service table of `lecshare` (`struct lec_share`: register and look up services by name), the INSANE
  memory service (`MEMORY.buffers`), the C runtime for files on disk (stdio layer), zlib 1.0.9 (`inflate`) for
  ZFilio.
- Used by: the game and the INSANE libraries, through the `FILE=insane_stdfile` service (`insane_File_708644`) and
  the CD streamer (`STREAMER=insane_streamer`).
- Not responsible for: the resource packages in `DATA.HDR` / `DATA.DAT`, which the GSYS resource manager reads on
  its own ([DAT/HDR](../../formats/dat-hdr.md)); the data formats of the files it opens.

## Data flow

Every layer is a module that registers a `FILIO=<name>` service: a table of seven functions
(`struct insane_filio_vtable`: Open, Close, Read, Write, Tell, Seek, GetSize). At startup a layer looks up the next
layer as `FILIO.chainto`; which layer that is comes from the parameter of its entry in the module table
(`lec_ModuleInitTable_60D450` in `src/libs/roguepc/game/game/src/game_module_table.c`). The game wires two chains:

```mermaid
flowchart LR
    file["FILE service<br/>stdfile"] --> cache["cache"] --> bundle["bundle"] --> stdio["stdio<br/>(C runtime)"]
    stream["streamer"] --> zfilio["ZFilio"] --> bundle
    dir["directory"] --> bundle
```

- **stdfile** publishes the `FILE=insane_stdfile` service the game calls.
- **cache** keeps read data in memory.
- **streamer** reads files in chunks into a ring buffer (CD streaming).
- **ZFilio** decompresses gzip files (`.gz`, `.znm`) and passes other files through
  ([ZNM](../../formats/znm.md)).
- **bundle** serves files from the `BUNDLE.nnn` archives and passes the others through
  ([BUNDLE](../../formats/bundle.md)).
- **stdio** opens files on disk with the C runtime.
- **directory** lists directories.

An open goes down the chain until a layer handles it. The handle a layer returns is its own; it keeps the handle of
the layer below inside it.

## Key types

| Type | Purpose |
|------|---------|
| `struct insane_filio_vtable` | The seven functions of a FILIO layer; one static instance per layer (`bundle_FilioVtable_634850`, `zfilio_FilioVtable_634580`, ...). |
| `struct bundle_header` | One loaded bundle: file name, index, its `BNHD` payload (allocated with it), hash mask, data base offset, the archive file handle while it is open. Kept in the list `bundle_List_6B8DB8`. |
| `struct bundle_raw_header`, `struct bundle_entry` | The directory header and the 252-byte entry of a bundle, as stored in the file. |
| `struct bundle_file_handle` | An open file of the bundle layer: either the handle of the next layer (loose file) or a bundle, an entry and a read position. |
| `struct zfilio_handle` | An open file of ZFilio: the gzip stream or the next layer's handle, the uncompressed size, and the stream and caller positions. |
| `gz_stream` | The gzip reader state of zlib 1.0.9 `gzio.c` (`insane_zlib.c`). |

## Entry points

| Function | Purpose |
|----------|---------|
| `bundle_SetConfig_51E765` | Sets the bundle name pattern, data path, log path, disk-swap callback, extra path and path prefixes. |
| `bundle_Startup_51E8EB` | Opens `BUNDLE.000`, `BUNDLE.001`, ... until one is missing and loads the directory of each valid one. |
| `bundle_Open_51ED88` | Finds a path in the bundles (read-only opens) or passes the open to the next layer. |
| `bundle_Read_51F725`, `bundle_Seek_51F8CF`, `bundle_Tell_51F89F` | Read and position inside a bundled file; the archive file is opened on demand by `bundle_ReopenFile_51FA04`. |
| `zfilio_Configure_51E061` | Adds a compressed extension (the game adds `.znm`). |
| `zfilio_Open_51E1FA` | Opens a file with a compressed extension as a gzip stream (read-only opens), others through the next layer. |
| `zfilio_Read_51E460`, `zfilio_Seek_51E5E1`, `zfilio_Tell_51E596` | Read and position in the uncompressed data. |

## Lifecycle

- Init: `lec_Initialize_50B720` calls each module's Init from the module table, which registers its services. The
  game then configures the layers (`zfilio_Configure_51E061` with `.znm`; `bundle_SetConfig_51E765` with the data
  path `\scoundrel\data\fett\`, the disk-swap prompt and, from the registry value `Source Dir`, a path prefix).
- Startup: `lec_Startup_50B840` runs each module's Startup, which looks up the next layer and the memory service.
  The bundle layer loads every bundle directory here.
- Per frame: nothing; the layers work only when called.
- Cleanup: the bundle layer frees the directories and closes its log; the layers release their services.
- Shutdown: the services are unregistered.

## Threading

Single-threaded. The layers keep their state in globals and take no locks; the game calls them from its main
thread.

## Invariants and pitfalls

- The bundle layer keeps at most one archive file open: reading from another bundle closes the open one.
- Only read-only opens (`r` or `R`, no `+`) look in the bundles and decompress; every other open goes to the next
  layer, so the game never writes into a bundle or a ZNM file.
- The hash mode of the first loaded bundle is used for all bundles.
- `bundle_Seek_51F8CF` and `bundle_GetSize_51F989` return a pointer value for a bundled file, not a position or a
  size, as in the original. `zfilio` slot 6 is Flush, not GetSize.
- ZFilio's seeks are lazy: the gzip stream is moved on the next read, and a backward seek decompresses again from
  the start. A short read still advances the position by the requested size, as in the original.
- ZFilio takes the uncompressed size from the last 4 bytes of the file, read through a second handle of the next
  layer.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| A bundle file shorter than the 16-byte prologue, with a directory length out of range, a truncated directory, a slot count that is not a power of two up to 0x10000, or an entry count that does not fit the directory is skipped as invalid. | Guard | `insane_bundle.c` (`bundle_Startup_51E8EB`, `bundle_IsDirectoryValid`) |
| A path that does not fit the 204-byte path buffers (with the data path in front) skips the bundles and goes to the next layer. | Guard | `insane_bundle.c` (`bundle_Open_51ED88`, `bundle_FullPathFits`) |
| The name comparison stops at the end of the 200-byte name field. | Guard | `insane_bundle.c` (`bundle_Open_51ED88`) |
| An entry with a negative offset or length, or one ending past `INT_MAX`, reads nothing. | Guard | `insane_bundle.c` (`bundle_Read_51F725`) |
| The uncompressed size is 0 when the second handle cannot be opened or the file is shorter than 4 bytes. | Guard | `insane_zfilio.c` (`zfilio_Open_51E1FA`) |

The unit tests in `src/tests/filio/test_filio.c` cover the bundle and ZFilio layers on synthetic files, valid and
damaged. `test_filio_data` reads every file of the player's bundles through the chain;
[FILIO tests](../../testing/filio.md) describes the comparison before and after a change.

## See also

- [BUNDLE](../../formats/bundle.md): the format of the bundle layer.
- [ZNM](../../formats/znm.md): the format of the ZFilio layer.
- [FILIO tests](../../testing/filio.md): how the chain is tested and how its files are compared.
- [Glossary](../../glossary.md): FILIO chain, ZFilio, bundle.
