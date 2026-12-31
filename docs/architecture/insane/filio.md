# FILIO: file I/O chain of the INSANE library

The FILIO chain is the INSANE library's file service: a stack of layers in which each layer handles a file
operation or passes it to the next one. It lets the game read files from bundles and compressed files through the
same calls as plain files on disk.

Source: `src/libs/insane/file/insane/` (headers: `include/insane/filio.h`, `stdio.h`, `bundle.h`, `zfilio.h`,
`cache.h`, `stdfile.h`, `streamer.h`, `directory.h`) and `src/libs/insane/file/modfilio/` (header:
`include/modfilio/modfilio.h`).

This document describes the chain, what a layer has to do, and in detail the stdio, bundle, modfilio, ZFilio and cache
layers, stdfile and the streamer on top of them, and the module directory beside them. How a file is found in a bundle
is part of the format document [BUNDLE](../../formats/bundle.md#lookup).

## Boundaries

- Uses: the service table of `lecshare` (`struct lec_share`: register and look up services by name), the INSANE memory
  service (`MEMORY.buffers`), the debug service (`VIRTHERC.debug`; optional) for messages of bundle, ZFilio and cache,
  [mods](../engine/mods.md) for the files of mods (modfilio), the C runtime for files on disk (stdio layer), zlib 1.0.9
  (`inflate`) for ZFilio, and Windows for directory.
- Used by: the game and the INSANE libraries, through the `FILE=insane_stdfile` service (`insane_File_708644`) and
  the streamer (`STREAMER=insane_streamer`). Directory has a service of its own (`DIRECTORY=insane_directory`,
  `insane_Directory_708604`).
- Not responsible for: the resource packages in `DATA.HDR` / `DATA.DAT`, which the GSYS resource manager reads on
  its own ([DAT/HDR](../../formats/dat-hdr.md)); the data formats of the files it opens.

## Data flow

Every layer is a module that registers a `FILIO=<name>` service: a table of seven functions
(`struct insane_filio_vtable`: Open, Close, Read, Write, Tell, Seek, Flush). At startup a layer looks up the next
layer as `FILIO.chainto`; which layer that is comes from the parameter of its entry in the module table
(`lec_ModuleInitTable_60D450` in `src/libs/roguepc/game/game/src/game_module_table.c`). The game wires two chains:

```mermaid
flowchart LR
    file["FILE service<br/>stdfile"] --> cache["cache"] --> modfilio["modfilio"]
    modfilio --> bundle["bundle"] --> stdio["stdio<br/>(C runtime)"]
    stream["streamer"] --> zfilio["ZFilio"] --> modfilio
    modfilio --> mods["files of mods"]
    dir["directory"] --> disk["disk<br/>(Windows, C runtime)"]
```

- **stdfile** publishes the `FILE=insane_stdfile` service the game calls ([below](#stdfile-the-file-service)).
- **cache** keeps read data in memory ([below](#cache)).
- **streamer** reads the films of the menu into a ring buffer, some bytes at a time ([below](#streamer)).
- **ZFilio** decompresses gzip files (`.gz`, `.znm`) and passes other files through ([below](#zfilio)).
- **modfilio** gives the files of mods in place of those in the archives ([below](#modfilio)).
- **bundle** serves files from the `BUNDLE.nnn` archives and passes the others through ([below](#bundle)).
- **stdio** opens files on disk with the C runtime ([below](#stdio)).
- **directory** lists folders and drives and works on paths ([below](#directory)). It is no part of a chain.

An open goes down the chain until a layer handles it. The handle a layer returns is its own; it keeps the handle of
the layer below inside it.

## Contract of a layer

A new layer keeps this contract. The doc comments of `struct insane_filio_vtable` in `filio.h` hold it too, and
`test_filio_contract` checks it ([FILIO tests](../../testing/filio.md#contract-of-a-layer)).

| Function | What the layer above may expect |
|----------|---------------------------------|
| Open | A handle, or NULL and nothing stays open. A path, a mode or a command that the layer does not serve goes to the next layer unchanged. Modes are in lower case. |
| Close | Called once for each handle. The result means nothing: bundle, ZFilio and cache return none. |
| Read | 0 to the requested size. Less only at the end of the file or on an error, never negative. A size of 0 or less reads nothing. |
| Write | The number of bytes written; 0 for a file that is read only and for a size above `INT_MAX`. |
| Tell | The position in bytes. |
| Seek | 0, or a negative number on an error. Only positions from 0 to the size are promised: bundle, modfilio and cache clamp the position, stdio does not, and ZFilio does not clamp the position in a packed file to its size. |
| Flush | 0, also when there is nothing to write. |

- A file can be open several times, and each handle has its own position. ZFilio opens a packed file twice.
- The layers take no locks. All calls come from one thread.
- The commands are paths that open nothing: `$PRE_DISK_SWAP$` makes bundle close its archive file,
  `$CACHE_PRE_DISK_SWAP$` makes the cache drop its files. Open files stay usable.

### A layer that replaces files

A layer between ZFilio or the cache and bundle can serve files in place of those in the bundles and add new ones. The
game has one, [modfilio](#modfilio). `src/tests/filio_contract/filio_replacing_layer.c` is the smallest one:

- `bundle_GetFullPath` gives the name under which the bundles hold a file, in the case of the caller. The game asks for
  many files in lower case, while the names in the bundles are upper case.
- Only opens for reading are looked up. Writes and commands go to bundle. A command has to be recognized before the full
  path is built, as it would get one like a file.
- ZFilio looks at the extension of the path, not at the layer that serves it. A file that replaces a `.znm` file may be
  packed or not: ZFilio opens it, looks for the gzip header, and opens it again.
- The cache above it keeps the pages it has loaded. A replacement that is added later is seen in full only when the file
  has left the cache: `$CACHE_PRE_DISK_SWAP$` drops an unused file at once, and one in use at its last close. Until then
  a file that is only partly loaded may take its missing pages from the replacement.

## stdio

stdio is the lowest layer. Its handle is a `FILE` of the C runtime, and each function is one call of it. Two things are
its own: a mode that starts with `w` removes the file before it is opened, and wrong sizes of Read and Write are refused.

## Bundle

Bundle looks for a file in this order and takes the first one it finds:

1. below the extra path, if one is set; the game sets none;
2. in the bundles, for an open that only reads;
3. in the next layer, with the path and the mode of the caller.

For the first two it makes a full path of the path of the caller. A path that is empty or too long goes to the next
layer at once.

- **Handles.** A file from a bundle has its own position. A write to it gives 0. For any other file all calls go to the
  next layer.
- **Archives.** The directories of all bundles are in memory from the start on, the content is not. The first read
  opens the archive in the next layer and closes the one that was open. Each path prefix is tried in turn.
- **Missing archive.** When no prefix leads to the archive, bundle calls the disk-swap callback and tries again until the
  callback ends it. The read gives 0 then.

## modfilio

modfilio gives the files of [mods](../engine/mods.md). It is the only layer that is not part of the original. The mods
module opens and reads the files; the layer finds out which one is meant and keeps the position.

1. A command (`$PRE_DISK_SWAP$`, `$CACHE_PRE_DISK_SWAP$`) goes to bundle. No file of a mod can take its place.
2. For an open that only reads, by the same rule as in bundle, the layer makes the full path with `bundle_GetFullPath`,
   turns `a` to `z` into upper case, and asks the mods for exactly this path. The first mod that has the file gives it.
3. For `.\language.tab`, the [string table](../engine/mods.md#languagetab) of the menu, it asks for the file of that name
   next to the folders of the archives in a mod, also only for reading. The path must be exactly this one, as the game
   writes it.
4. Every other open, and one that no mod answers, goes to bundle with the path and the mode of the caller.

- **Handles.** A file of a mod behaves like one from a bundle: it has its own position, which stays between 0 and the
  size, and a write gives 0. The bytes are the same in text mode. For any other file all calls go to bundle.
- **Errors.** A file of a mod that is locked, or has changed since the start, is left out: the next mod is asked, then
  bundle. After an open there is no way back: a read that fails gives 0 bytes and leaves the position, and the handle
  never changes to the original file.
- **Files in the cache.** The cache opens a file again when it was closed and pages are missing. If the file of the mod
  is locked or has changed by then, these pages come from the next mod or from the bundle, and the size stays that of
  the first open. This needs another program that changes the mod while the game runs.
- **Written files.** The game writes to the disk also when a mod has a file with that path. It then reads the file of
  the mod, not what it wrote.
- **Loose files.** The game also reads files through the chain that are in no bundle. A mod can answer for one when its
  full path lies below `\SCOUNDREL\DATA`. For any other path that starts with `.\` it cannot answer: the full path keeps
  the `.`, and no folder has that name. The exception is `.\language.tab` (3. above). The `BUNDLE.nnn` files themselves
  are opened by bundle in stdio, below this layer, and `insane_Filio_70863C` goes to stdio directly.
- **Cost.** Without mods every call goes through one more function, and an open needs a small block of memory and, for
  reading, the full path. A read from a file of a mod is a read of Windows each time, without the buffer that the C
  runtime has below bundle. This matters only for files that the cache does not keep: text mode, files of 2000000 bytes
  or more, and those of the streamer, which reads whole sectors.

## ZFilio

ZFilio unpacks a file while it is read. It does so when the file is opened only for reading, the text after the last `.`
of its path is a registered extension, and its first two bytes are those of a gzip file ([ZNM](../../formats/znm.md)).
Every other file goes to the next layer, and its handle passes all calls on. An empty file with such an extension counts
as a packed file without data, and so does one whose first read fails. No file of the game is packed.

- **Opening.** A packed file is opened in the next layer in the mode `rb`, also for a caller that asks for text mode.
  It is opened twice: the second handle reads the size and is closed again.
- **Size.** The size is the number in the last 4 bytes of the file. Nothing checks it, and only a seek from the end
  uses it: a wrong size moves the caller to a wrong position, but every read gives the right data for its position. It
  is 0 when the bytes cannot be read or the number is above `INT_MAX`. For a file of several members it is the size of
  the last one.
- **Seeking.** A seek only stores the position; the next read moves the gzip stream. Forward it unpacks the bytes in
  between, and backward it unpacks the file from its start again. The position is at least 0. It may be behind the
  end, where a read gives 0 bytes: ZFilio does not clamp it to the size, which can be wrong.
- **Damaged files.** A read gives the bytes up to the place where the damage is noticed, then 0. Some changes are
  noticed only by the checksum at the end, after the wrong bytes were read. After a seek back the part before that
  place can be read again.
- **Errors of the next layer.** A read that fails ends the data like the end of the file, up to the next
  seek back. After a seek that fails nothing is read, and the next read tries it again.
- **Missing memory.** When there is no memory for the gzip reader, a packed file is opened like one that is not
  packed, and the caller gets the packed bytes.

`insane_zlib.c` is `gzio.c` of zlib 1.0.9 on top of the next layer. Its functions for writing are not reached: ZFilio
opens files for writing in the next layer.

## Cache

The cache serves every file the game reads through the FILE service. A file opened for reading in binary mode is kept in
memory:

- **Pages.** The content is divided into pages of 2048 bytes. A read loads the pages it needs that are missing; an open
  loads nothing. Of the pages a read needs, the loaded ones are left out at both ends; those between missing ones are
  loaded again.
- **Handles.** All handles of a file share its pages and one handle of the next layer. That handle is closed with the
  last handle of the file, and opened again only when pages are missing.
- **Paths** are compared as they are given, without case. Two spellings of one path, such as with and without the
  folder of the data, are two files.
- **Limits.** A file of 2000000 bytes or more is not kept. All files together have up to 5000000 bytes, and each counts
  with its full size from the first open on. `cache_Configure_51FC36` changes the limits; the game does not call it.
- **Eviction.** A file stays after its last close. When a new file needs the space, the unused files go, the one closed
  longest ago first. If the space is still not enough, the new file is not kept.
- **Disk swap.** `$CACHE_PRE_DISK_SWAP$` drops the unused files at once and the others at their last close.

Every other open goes to the next layer, and so do the reads of its handle: writing, text mode (`rt`), and files that
are not kept. While a file is in use through the cache, such an open of the same file fails, also for reading in text
mode. An unused file is dropped from memory before it.

While a file is open for writing, no new file is kept. The cache does not know which file it is, as the next layers may
give one file several paths, and would keep the content of that moment.

When the next layer gives less than a whole read, the caller gets the bytes that arrived. Only complete pages count as
loaded, so the next read tries again.

## stdfile, the FILE service

The game and the INSANE libraries read and write files through one table of 13 functions, `struct stdfile_file_vtable`.
The first seven are those of a FILIO layer, in the same order. stdfile passes them on to the cache unchanged, so they
keep the [contract](#contract-of-a-layer). Polyglot and the resource library use the table as that of a layer; the build
stops when the order of the two tables differs.

The other six are made of these seven:

| Function | What it does | On an error |
|----------|--------------|-------------|
| `GetSizeViaTell` | Gives the size: moves to the end, asks for the position and moves back. | 0, as for an empty file |
| `ReadLine` | Reads a line with its line feed, byte by byte, and ends it with 0. A line that is too long is cut ([SWE](../fett/swe.md#differences-from-the-original)). The result is the buffer, cast to `int`. | the bytes read so far; 0 when there are none, as at the end of the file |
| `Eof` | Gives 1 when the position is at the end or past it. No read has to fail first. | 1 |
| `Printf` | Writes formatted text of any length, up to its first 0. The result is that of Write. | 0 when the text cannot be formatted or there is no memory for it, and nothing is written; otherwise the result of Write |
| `GetChar` | Reads a byte, 0 to 255. | -1, as at the end of the file |
| `PutChar` | Writes a byte and returns it. | -1 |

- stdfile keeps no state for a file. `Printf` allocates memory for a text of 500 characters or more and frees it before
  it returns.
- The size and the end cost several calls of the layer below, and `ReadLine` one read for each byte. For a file the
  cache keeps, they are served from memory. For any other file, such as one opened in text mode (`rt`), each byte is a
  read of the next layer.
- The game does not use `Flush` and `Eof` of this table.

## Streamer

The streamer reads a file while the caller uses it. The animation player (`src/libs/insane/anim/animplay/`) is its only
caller: it shows the films of the menu, `.SNM` files that play once when a screen opens. The other films, such as the
intro, are drawn by the engine and do not use it. The module is no layer: its table, `struct streamer_vtable`, has eight
functions of its own.

A caller opens a stream, sets a source, and then repeats two calls: `FillBuffer` reads once from the file, and
`GetChunk` gives the next part. The player does both for each frame, so a film is never read as a whole. All reads
happen in the thread of the caller.

```mermaid
flowchart LR
    zfilio["ZFilio"] -->|"FillBuffer"| ring["ring<br/>readCursor to writeCursor"] -->|"GetChunk"| part["part"]
    ring -.->|"a part that goes over the end"| behind["room behind the ring"] --> part
```

- **Ring.** The data goes over the end of the ring to its start. The ring is never filled completely, so a full one is
  not taken for an empty one. Behind the ring there is room for the largest part: when a part goes over the end, the
  rest of it is copied there, and the caller gets one piece of memory.
- **Parts.** A part stays valid until the next call of `GetChunk`, `Reset` or `Close`. The bytes come once and in the
  order of the file. The sizes are up to the caller.
- **Size of a part.** `Open` sets the largest one. The ring limits it as well: a part of up to the size of the ring less
  4095 bytes always fits. A larger one fits only at some places of the ring.
- **Source.** `SetSource` tests that the file opens, and notes the path and the start. The next `FillBuffer` opens it
  and reads from the multiple of 2048 before the start. Until then the last source goes on. `GetChunk` gives 0 when the
  new source begins and drops what is left of the last one. Without a path the source is the file that is open.
- **End.** The data ends with the file, or where a read gives less than asked. Every byte before that place still comes.
  A source has no data when the layer below cannot give its size or move to its start.

| `GetChunk` gives | Meaning | The player then |
|------------------|---------|-----------------|
| an address, cast to `int` | the part | uses it |
| 0 | a new source begins with the next call | asks again |
| -1 | the part is not there yet, or the size is negative | tries again later |
| -2 | the part never comes: the data has ended, no file could be opened, the size is above the largest part, or the ring is full without the whole part | stops the film |

After the end `IsReady` gives 0 and `GetFillPercent` 100. `IsReady` gives 1 from the first data of a new source until
`GetChunk` begins it, also when the source is empty.

The size comes from Seek and Tell. One that is too large does no harm. One that is too small, such as a wrong size of a
packed file, cuts the film.

## Directory

Directory works on the disk through Windows and the C runtime, not through the layers. It sees neither the files of the
bundles nor those a layer adds. Its table, `struct directory_vtable`, has eight functions:

| Function | What it does | On an error |
|----------|--------------|-------------|
| `FindFiles` | Lists the names in a folder that match a pattern, folders first. | 0, as when nothing matches |
| `GetCwd` | Gives the current folder. | 1 and an empty path |
| `GetParentDir` | Drops the last folder of a path. | -1 for the root of a drive, for a path without a backslash at its end, and for one shorter than 3 characters |
| `ResolvePath` | Applies a path to a folder. | -1 and an empty path |
| `ListDrives` | Lists the drives: disks, network, CD and removable drives. | 0 |
| `FileExists` | Tells whether something matches a path. | 0, as when nothing matches |
| `Rename` | Renames or moves a file or a folder. A target that exists stays. | not 0 |
| `Delete` | Deletes a file. Folders and files that are read only stay. | -1 |

- **Folders** are given and returned with a backslash at the end. A name after a folder without one is joined to its last
  part: `C:\one` and `two` give `C:\onetwo\`.
- **FindFiles** has 64 bytes for a name; longer names are left out. The pattern holds for folders too, and folders whose
  name starts with a dot are left out.
- **ResolvePath** goes up with `..`, on a drive at most to its root. A drive at the start of a path means the current
  folder of that drive. Parts that start with a dot are left out, and those that start with two dots count as `..`. A
  backslash at the start needs a base with a drive: with a network path the result is not valid.
- **FileExists** takes `*` and `?` as a pattern, and a folder as an existing file.
- **Buffers.** `GetCwd` and `ResolvePath` leave the buffer as it is for a size below 1. `ResolvePath` needs room for the
  folder it starts from, also when the result is shorter.

At its start the module looks up a service `FILE` and fails without one, but no function uses it. The game gives it the
parameter `FILIO=insane_bundle` in the module table. That names a `FILIO` service, so it has no effect on this lookup:
the module gets the first `FILE` service, which is stdfile.

The game uses only `Delete`, when it writes the index of a database (`database_IndexCreate_504FA7`). The file dialog of
the INSANE GUI, which lists folders in the original, is a stub.

## Key types

| Type | Purpose |
|------|---------|
| `struct insane_filio_vtable` | The seven functions of a FILIO layer; one static instance per layer (`bundle_FilioVtable_634850`, `zfilio_FilioVtable_634580`, ...). |
| `struct bundle_header` | One loaded bundle: file name, index, its `BNHD` payload (allocated with it), hash mask, data base offset, the archive file handle while it is open. Kept in the list `bundle_List_6B8DB8`. |
| `struct bundle_raw_header`, `struct bundle_entry` | The directory header and the 252-byte entry of a bundle, as stored in the file. |
| `struct bundle_file_handle` | An open file of the bundle layer: either the handle of the next layer (loose file) or a bundle, an entry and a read position. |
| `struct modfilio_handle` | An open file of modfilio: a file of a mod and a position, or the handle of bundle. |
| `struct zfilio_handle` | An open file of ZFilio: the gzip stream or the next layer's handle, the uncompressed size, and the stream and caller positions. |
| `struct cache_handle` | An open file of the cache: a file in memory and a position, or the handle of the next layer. |
| `struct cache_file_entry` | A file in memory: path, size, the shared handle of the next layer, the number of open handles, the page flags and the content, in one block. The list `cache_FileList_6B90A0` has the files in use first, then the unused ones, newest first. |
| `struct stdfile_file_vtable` | The 13 functions of the FILE service: the seven of a layer and six of stdfile. One instance, `stdfile_FileVtable_634178`. |
| `struct streamer_handle` | A stream: the ring with its cursors, the file, and the source that waits. |
| `struct streamer_vtable` | The eight functions of the streamer. One instance, `streamer_StreamVtable_634260`. |
| `struct directory_vtable` | The eight functions of directory. One instance, `directory_DirectoryVtable_635050`. |
| `struct directory_drive_entry` | A drive in the list of `ListDrives`. |
| `gz_stream` | The gzip reader state of zlib 1.0.9 `gzio.c` (`insane_zlib.c`). |

## Entry points

| Function | Purpose |
|----------|---------|
| `bundle_SetConfig_51E765` | Sets the bundle name pattern, data path, log path, disk-swap callback, extra path and path prefixes. |
| `bundle_Startup_51E8EB` | Opens `BUNDLE.000`, `BUNDLE.001`, ... until one is missing and loads the directory of each valid one. |
| `bundle_GetFullPath` | Builds the full path of a file: the name in the bundles, before it is made upper case. |
| `bundle_Open_51ED88` | Opens a file below the extra path, finds it in the bundles (read-only opens), or passes the open to the next layer. |
| `bundle_Read_51F725`, `bundle_Seek_51F8CF`, `bundle_Tell_51F89F` | Read and position inside a bundled file; the archive file is opened on demand by `bundle_ReopenFile_51FA04`. |
| `modfilio_Init`, `modfilio_Startup` | Register the layer for mods and look up the next one; its functions are in `modfilio_FilioVtable`. |
| `stdio_Open_520A93`, `stdio_Read_520AD0`, ... | The functions of the C runtime behind the table of the lowest layer. |
| `zfilio_Configure_51E061` | Adds a compressed extension (the game adds `.znm`). |
| `zfilio_Open_51E1FA` | Opens a file with a compressed extension as a gzip stream (read-only opens), others through the next layer. |
| `zfilio_Read_51E460`, `zfilio_Seek_51E5E1`, `zfilio_Tell_51E596` | Read and position in the uncompressed data. |
| `cache_Open_51FE07` | Finds a file in memory, or opens it in the next layer and keeps it if it fits; serves `$CACHE_PRE_DISK_SWAP$`. |
| `cache_Read_52043F`, `cache_Seek_5206EB`, `cache_Tell_5206AD` | Read and position in a file in memory. |
| `stdfile_GetSizeViaTell_51D40B`, `stdfile_ReadLine_51D467`, `stdfile_Printf_51D50C`, ... | The functions stdfile adds to those of a layer. |
| `streamer_Open_51D6FD`, `streamer_SetSource_51DB06` | Allocate a stream with its ring, and set what it reads. |
| `streamer_FillBuffer_51D92B`, `streamer_GetChunk_51DD4F` | Read some more of the file, and give the next part. |
| `directory_FindFiles_520C87`, `directory_ResolvePath_520F09`, ... | List a folder of the disk, and work on paths. |

## Lifecycle

- Init: `lec_Initialize_50B720` calls each module's Init from the module table, which registers its services. The
  game then configures the layers (`zfilio_Configure_51E061` with `.znm`; `bundle_SetConfig_51E765` with the data
  path `\scoundrel\data\fett\`, the disk-swap prompt and, from the registry value `Source Dir`, a path prefix).
- Startup: `lec_Startup_50B840` runs each module's Startup, which looks up the next layer and the memory service.
  The bundle layer loads every bundle directory here, and directory looks up the `FILE` service.
- Per frame: nothing; the layers work only when called.
- Cleanup: the bundle layer closes its archive file and its log and frees the directories; the cache drops its files and
  closes the handles that are still open; the layers release their services. The modules stop in the opposite order of
  the table. The row of modfilio comes before that of the cache, so the cache can still close files of mods.
- Shutdown: the services are unregistered.

## Threading

Single-threaded. The layers keep their state in globals and take no locks; the game calls them from its main
thread. Directory has no lock either: `GetCwd`, and `ResolvePath` for a path with a drive, depend on the current folder
of the process, which any thread can change.

## Invariants and pitfalls

- The bundle layer keeps at most one archive file open: reading from another bundle closes the open one.
- Only read-only opens look in the bundles (`r` or `R`, no `+`) and decompress (also no `w` or `a`); every other open
  goes to the next layer, so the game never writes into a bundle or a ZNM file.
- The hash mode of the first loaded bundle is used for all bundles.
- No function of a layer returns the size of a file. Callers seek to the end and ask for the position;
  `stdfile_GetSizeViaTell_51D40B` does this.
- An extra path (`bundle_SetConfig_51E765`, not set by the game) comes after the mods and before the bundles, and takes
  files opened for writing too. It is skipped when it does not fit 200 bytes together with the full path.
- stdio removes the file before it opens it with a mode that starts with `w`.
- A backward seek in a packed file decompresses it again from the start, and its size comes from the file unchecked
  ([ZFilio](#zfilio)).

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| Files of mods come before those of the bundles: the layer modfilio stands between bundle and the layers above it. A `language.tab` of a mod comes before that in the working directory. | Port change | `game_module_table.c`, `src/libs/insane/file/modfilio/` |
| A bundle file shorter than the 16-byte prologue, with a directory length out of range, a truncated directory, a slot count that is not a power of two up to 0x10000, or an entry count that does not fit the directory is skipped as invalid. | Guard | `insane_bundle.c` (`bundle_Startup_51E8EB`, `bundle_IsDirectoryValid`) |
| A path that is empty or does not fit the 204-byte path buffer (with the data path in front) skips the extra path and the bundles and goes to the next layer. | Guard | `insane_bundle.c` (`bundle_GetFullPath`, `bundle_Open_51ED88`) |
| The name comparison stops at the end of the 200-byte name field. | Guard | `insane_bundle.c` (`bundle_NamesMatch`) |
| An extra path that does not fit its 200-byte buffer together with the full path is skipped. | Guard | `insane_bundle.c` (`bundle_OpenBelowExtraPath`) |
| Seek and Flush return 0 for a bundled file, not a pointer value. | Port change | `insane_bundle.c` (`bundle_Seek_51F8CF`, `bundle_Flush_51F989`) |
| The cleanup closes the archive file. | Guard | `insane_bundle.c` (`bundle_Cleanup_51EBD3`) |
| The debug message about a lookup shows the hash 0, not an uninitialized value. | Port change | `insane_bundle.c` (`bundle_FindFile`) |
| A read with a negative size and a write with a size above `INT_MAX` do nothing. | Guard | `insane_stdio.c` (`stdio_Read_520AD0`, `stdio_Write_520AEB`) |
| An entry with a negative offset or length, or one ending past `INT_MAX`, reads nothing. | Guard | `insane_bundle.c` (`bundle_Read_51F725`) |
| The uncompressed size is 0 when the second handle cannot be opened or read, the file is shorter than 4 bytes, or the size is above `INT_MAX`. | Guard | `insane_zfilio.c` (`zfilio_ReadUncompressedSize`) |
| Seek and Flush of a packed file return 0, not a pointer value or an error. | Port change | `insane_zfilio.c` (`zfilio_Seek_51E5E1`, `zfilio_Flush_51E665`) |
| A write to a packed file returns 0 and does not move the position. | Port change | `insane_zfilio.c` (`zfilio_Write_51E515`) |
| A mode with `+`, `w` or `a` at any place means writing. The original opened `rw` for packing, which failed on a handle of the next layer. | Port change | `insane_zfilio.c` (`zfilio_IsReadMode`) |
| A packed file is opened in the mode `rb`, also for `rt` and `R`. | Port change | `insane_zfilio.c` (`zfilio_Open_51E1FA`) |
| A read of a packed file gives 0 to the requested size, the position moves by the bytes read, and a size of 0 or less reads nothing. | Guard | `insane_zfilio.c` (`zfilio_Read_51E460`) |
| After a seek in a packed file that fails nothing is read. | Guard | `insane_zfilio.c` (`zfilio_Read_51E460`), `insane_zlib.c` (`zlib_Rewind_52234D`) |
| The position in a packed file stays between 0 and `INT_MAX`. | Guard | `insane_zfilio.c` (`zfilio_Seek_51E5E1`) |
| A full list of extensions leaves further ones out. The original then took the text for the next command. | Guard | `insane_zfilio.c` (`zfilio_Configure_51E061`) |
| Closing NULL does nothing, and the debug service is not used after the cleanup. | Guard | `insane_zfilio.c` (`zfilio_Close_51E3F9`, `zfilio_Cleanup_51E1B5`) |
| All members of a gzip file are read, and their lengths are not compared. The original stopped after the second one. | Port change | `insane_zlib.c` (`zlib_FinishMember`) |
| Bytes behind the last member are left out. The original gave them as data. | Port change | `insane_zlib.c` (`zlib_FinishMember`) |
| A file of the single byte `1F` is not packed. | Port change | `insane_zlib.c` (`zlib_CheckHeader_521696`) |
| A file can be read to its end again after a seek back, also a damaged one up to the damage. | Guard | `insane_zlib.c` (`zlib_Rewind_52234D`, `zlib_Seek_522148`) |
| A negative result of a read of the next layer is the end of the file, not a length. | Guard | `insane_zlib.c` (`zlib_FillInput`) |
| A seek in a gzip file without memory for its buffer fails. | Guard | `insane_zlib.c` (`zlib_Seek_522148`, `zlib_SeekForWriting`) |
| A gzip stream that cannot be opened is freed without a look at fields that are not set. | Guard | `insane_zlib.c` (`zlib_OpenStream_5211FB`) |
| Going back to the start always seeks in the next layer. The original called `rewind` of the C runtime for data at offset 0. | Port change | `insane_zlib.c` (`zlib_Rewind_52234D`) |
| Seek and Flush return 0 for a file in memory, not the position and a pointer value. | Port change | `insane_cache.c` (`cache_Seek_5206EB`, `cache_Flush_52079C`) |
| A mode with `+` at any place means writing. The original took `r+` and `r+b` as read only and wrote nothing. | Port change | `insane_cache.c` (`cache_IsReadOnlyMode`) |
| After a short read the caller gets what arrived, and only complete pages count as loaded. A failed seek reads nothing. | Guard | `insane_cache.c` (`cache_LoadPages`) |
| A file is not kept when its path has 264 characters or more, its length is unknown, or a file is open for writing. | Guard | `insane_cache.c` (`cache_KeepFile`) |
| A size or an offset near `INT_MAX` ends at the end of the file. | Guard | `insane_cache.c` (`cache_Read_52043F`, `cache_Seek_5206EB`) |
| A file that cannot be opened again stays among the unused ones. | Guard | `insane_cache.c` (`cache_OpenFile`) |
| The cleanup closes the files that are not in memory and releases the debug service. | Guard | `insane_cache.c` (`cache_Cleanup_51FDA4`) |
| A formatted text can have any length. The original wrote past its buffer from 500 characters on. | Guard | `insane_stdfile.c` (`stdfile_Printf_51D50C`) |
| A negative result of Read or Write is an error, not a byte. | Guard | `insane_stdfile.c` (`stdfile_GetChar_51D56D`, `stdfile_PutChar_51D5AD`) |
| The size is 0 and the end is reached when the position cannot be read or moved. | Guard | `insane_stdfile.c` (`stdfile_GetSizeViaTell_51D40B`, `stdfile_Eof_51D4E2`) |
| The streamer moves on by the bytes read. The original moved on by the room for them, so old bytes of the ring followed the end of the file. | Port change | `insane_streamer.c` (`streamer_ReadFile`) |
| The data of a stream ends where a read gives less than asked. The original repeated the read with every call. | Guard | `insane_streamer.c` (`streamer_ReadFile`) |
| A source whose size or start cannot be reached has no data. | Guard | `insane_streamer.c` (`streamer_MeasureFile`, `streamer_CheckPending_51DB85`) |
| `GetChunk` gives -2 for a part that never comes. The original gave -1, and the caller waited without end. | Guard | `insane_streamer.c` (`streamer_GetChunk_51DD4F`) |
| The size is read again for a source without a path, as an error may have cut it. | Port change | `insane_streamer.c` (`streamer_CheckPending_51DB85`) |
| A source without data is ready as well. | Guard | `insane_streamer.c` (`streamer_FillBuffer_51D92B`) |
| The bytes before the start of a source are not copied behind the ring, where they had no room. | Guard | `insane_streamer.c` (`streamer_SkipToStart`) |
| Streams do not share a variable. In the original one that waited made another give the same part again. | Port change | `insane_streamer.c` (`streamer_GetChunk_51DD4F`) |
| A stream is not opened for a ring below 4096 bytes, a largest part below 1, or a sum above `INT_MAX`, and all its fields are set. | Guard | `insane_streamer.c` (`streamer_Open_51D6FD`) |
| A source is refused for a path that is empty or has 200 characters or more, for no path without an open file, and for a negative start. | Guard | `insane_streamer.c` (`streamer_SetSource_51DB06`) |
| Reset drops a source that waits. | Guard | `insane_streamer.c` (`streamer_Reset_51D8AF`) |
| Closing no stream does nothing, and a fill with a limit of 0 or less reads nothing. | Guard | `insane_streamer.c` (`streamer_Close_51D815`, `streamer_ReadFile`) |
| The fill level is computed in 64 bits. | Guard | `insane_streamer.c` (`streamer_GetFillPercent_51DF9F`) |
| A list of files leaves out names of 64 characters or more. It is empty for a path of 268 characters or more and for a limit below 1. | Guard | `insane_directory.c` (`directory_FindFiles_520C87`, `directory_AppendMatches`) |
| The searches for files are closed. The original left one open for each call or pass. | Guard | `insane_directory.c` (`directory_FileExists_520C39`, `directory_AppendMatches`) |
| The current folder fails without room for the backslash at its end, and for a size below 1. | Guard | `insane_directory.c` (`directory_GetCwd_520DF7`) |
| A path that does not fit its buffer, or a size below 1, is refused. The original always gave 0 and wrote past the buffer. | Guard | `insane_directory.c` (`directory_ResolvePath_520F09`) |
| A path with a drive that does not exist or is no letter is refused. The original took the folder of the current drive. | Guard | `insane_directory.c` (`directory_GetDriveFolder`) |
| The current folder of a drive is read without making that drive the current one, which could lose the current folder. For a drive without a disk the original took the folder of the current drive; now it is the root of that drive. | Port change | `insane_directory.c` (`directory_GetDriveFolder`) |

The unit tests in `src/tests/filio/test_filio.c` cover the bundle layer on synthetic files, valid and damaged, those in
`src/tests/modfilio/` the layer for mods, those in `src/tests/zfilio/` ZFilio, those in `src/tests/filio_cache/` the
cache, those in `src/tests/stdfile/` the FILE service, those in `src/tests/streamer/` the streamer, and those in
`src/tests/directory/` directory. `test_filio_contract` checks stdio, bundle, modfilio, ZFilio, cache and stdfile
against the contract. `test_filio_data` reads every file of the player's bundles through the chain, from the bundles and
from a mod; [FILIO tests](../../testing/filio.md) describes the comparison before and after a change.

## See also

- [BUNDLE](../../formats/bundle.md): the format of the bundle layer.
- [ZNM](../../formats/znm.md): the format of the ZFilio layer.
- [mods](../engine/mods.md): folders, rules and messages of the mods.
- [FILIO tests](../../testing/filio.md): how the chain is tested and how its files are compared.
- [Glossary](../../glossary.md): FILIO chain, ZFilio, bundle.
