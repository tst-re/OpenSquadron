# gsys: platform services and resource manager

`gsys` gives the engine memory, a log, threads with message queues and files, and with them it loads the files of
`DATA.DAT`.

Source: `src/libs/engine/platform/gsys/` (main header: `src/libs/engine/platform/gsys/include/gsys/gsys.h`).

The format of the archive is described in [DAT/HDR](../../formats/dat-hdr.md). This document describes how its files get
into memory. The game reads its `BUNDLE` files another way, see [filio](../insane/filio.md).

## Boundaries

- Uses: Windows (memory, files, threads, semaphores). Nothing else of the engine.
- Used by: the program start (`src/app/OpenSquadron/main.c`), `boot`, whose game thread is a gsys thread, and all code
  that allocates memory with `gsys_Malloc_5846F0` or loads a file of `DATA.DAT`.
- Not responsible for: what is in the files, and whether the game can go on without one. Where the files of a source come
  from is up to the source ([Sources](#sources)).

## Layers

Each layer uses only those above it in the table.

| Layer | Source in `src/` | Does |
|-------|------------------|------|
| Log | `gsys_log.c` | Formats a message and gives it to the debugger or the console, and to the sink the program sets. |
| Memory | `gsys_memory.c` | A heap with a budget and guard words around every block. Blocks are persistent or are freed together. |
| Threads | `gsys_thread.c` | Threads of Windows with a number and a queue of messages each. |
| Files | `gsys_file.c` | Up to 8 open files below a base folder. |
| Cache | `gsys_cache.c` | First-fit allocator over one block of memory, for whole files. |
| Archive | `gsys_archive.c` | The only code that knows DAT/HDR: packages, lookup of a path, reads. |
| Sources | `gsys_source.c` | The list of the sources that are asked for a file before the archive. |
| Resource manager | `gsys_resource.c`, `gsys_resource_state.c` | Handles, requests and the data retrieval thread, here called the worker; the id of the package `data`. |

`gsys_platform.c` gives the number of the platform. `gsys_input.c` is a stub that nothing calls.

## Data flow

```mermaid
sequenceDiagram
    participant C as Caller
    participant Q as Queue of the worker
    participant W as Worker
    C->>C: takes the lock, finds the file in a source or the archive, takes a message
    C->>Q: request
    Q->>W: takes it as a job
    W->>W: reads the source, the archive or the cache
    W->>W: gives back job and message
    alt synchronous
        W-->>C: raises an event
        C->>C: releases the lock
    else asynchronous
        W-->>C: puts the message of the caller into its queue
    end
```

`gsys_LoadFile` loads a whole file into new memory ([Whole files](#whole-files)). It takes three steps, which a caller can
also take itself:

1. `gsys_LoadResource_586E60` finds the file and gives a handle. It reads the file into the cache when the caller or the
   file asks for it.
2. `gsys_GetData_587500` copies a part of the file to the caller, from the cache, from `DATA.DAT` or from a source.
3. `gsys_UnloadResource_5872D0` frees the handle and the cache block.

The worker does the requests one after the other, in the order they were sent. A read from the cache goes in steps of
4 KB. Between two steps the worker takes new messages, but it does not start them.

### Whole files

`gsys_LoadFile` looks the file up once, takes the size from that lookup, allocates the memory, reads and frees the handle.
It holds the lock of the manager all the time, so size and content belong to the same file, and no package or source is
removed meanwhile. Other calls wait until the file is read.

| Result | Meaning |
|--------|---------|
| `GSYS_LOAD_FILE_OK` | The caller owns the memory. |
| `GSYS_LOAD_FILE_NOT_FOUND` | No source and no package has the file. |
| `GSYS_LOAD_FILE_EMPTY` | The file has a length of 0. |
| `GSYS_LOAD_FILE_NO_MEMORY` | There is no memory for the content. |
| `GSYS_LOAD_FILE_READ_FAILED` | Every other failure: a damaged or compressed file, a read error, no free handle, a full cache or queue. |

A failure is logged and keeps neither a handle nor memory. The function never ends the program: the caller decides what a
missing file means.

| Caller | On a failure |
|--------|--------------|
| `data_LoadRawData_469060` | Ends the program and names the file and the reason. |
| `data_LoadRawDataOfSize`, for the palettes of particles, smoke and shields | The same, also for a file that is too short. |
| `data_LoadPicture`, for the pictures with a header of their own | The same, also for a [picture](../../formats/texture.md#picture) that is too short or that the game cannot cut into tiles. |
| `hal_InitDebugFont_56F650` | The debug font is not ready, and its text is dropped. |
| `jpeg_LoadFromResource_436520` | Gives an error code and the reason in words; `backdrop_LoadResource_4271E9` then ends the program and names both. |
| `audio_LoadSong_45D4B4` | Gives 0, and the song is not played. |
| `halHelper_LoadTexChunks`, for single textures, lists, animations, shadows and the digits of the overlay | Ends the program and names the file and the reason, also for a texture that [the renderer cannot read](../../formats/texture.md#constraints) and for too few textures. |
| `fonts_LoadDefinition_432E5A` | The same, also for a file that is too short for the font. A smaller size of the font may be missing. |
| `weapons_InitModule_4C632F` | The same, also for a light palette under 1024 bytes. |
| `object_LoadModel_46FA6C` | The model is not loaded, and the game goes on ([object](../roguepc/object.md#when-a-file-cannot-be-used)). Too little memory ends the program. |
| `world_LoadHeightMap_4D7DD9`, `world_LoadMaterialIdTable_4D8C87` | Ends the program and names the file and the reason, also for a file of the level that is damaged. |
| `addCraft_ValidateKoelschResource_4D9D92` | The texture table counts as not valid. |

Use the three steps for a part of a file, memory of your own, the cache, or an asynchronous request.

### Synchronous and asynchronous

Without a message (`asyncStatus` NULL) a call waits for its result. All calls of the game are of this kind.

With a message the call does not wait for its own request. It can still wait for the lock of the manager, which another
thread holds during a synchronous call. The worker sends the message back with the result in `result`. The caller
finds it in the queue of the thread it named. Its `id` does not tell that the request is done, only its arrival does.
Until then the message and the buffer must stay valid.

| | Load | Read | Unload |
|---|---|---|---|
| Synchronous, success | handle 0-15 | 0 | 1 |
| Synchronous, failure | -1 | 1 | 0 |
| Asynchronous, sent | -1 | 0 | - |
| Asynchronous, not sent: no reply comes | 0 | 1 | - |
| Reply, success | handle | 0 | - |
| Reply, failure | -1 | 1 | - |

### Sources

A source gives files by the name of a package and a path. The program installs it with `gsys_AddSource`, up to 16 at a
time. The game installs one when mods are active: `src/app/OpenSquadron/app_mods.c` gives the files of [mods](mods.md).
Without mods all files come from the archive.

A source has three functions, and `gsys/source.h` has their contract:

| Function | Does | Thread | Lock of the manager |
|----------|------|--------|---------------------|
| `find` | Tells whether the source has the file, and gives its size, whether it wants the cache, a value that names it and, optionally, its origin for the log | Caller | held |
| `read` | Reads a part of the file | Worker | not held |
| `release` | Ends the use of the file | Caller or worker | held by a caller only |

Type, both lengths and load look for a file in this order:

1. The sources, the highest priority first, and of two with the same priority the one installed first. With index -1
   each source is asked for all registered packages, in the order of their slots, before the next source. So the priority
   counts more than the package, and a source replaces the copies of a file in all packages.
2. The archive.

A source is asked only for packages that are registered. It is not asked for a path that is empty or begins with a slash,
which the archive refuses, too. The file belongs to the package it was found in: removing that package frees its handles.

Every file that `find` gives is released once:

| Case | Released by |
|------|-------------|
| Type, length, or a negative size | The lookup |
| Load that was not sent | The caller of the load |
| Load that failed | The worker |
| Unload | The worker |
| Package or source removed, manager stopped | The caller that removes or stops, when no request is under way |

There is one exception. A worker that hangs is terminated by the stop of the manager, maybe inside a source that then
never gives up its lock. The files of the sources are not released after that.

A load of a file from a source logs one line. It names the source and, when `find` gave one, the origin of the file. The
source for mods puts the name of the mod there. `<slot>` is the number of the package:

```text
gsys_LoadResource(): "<path>" (<slot>) comes from source "<source>", "<origin>".
```

A load from the archive logs nothing, and neither do type and length. The line comes before the file is read, so it also
tells where a file came from that the game then refuses.

A read that fails gives the same result as one of the archive. No other source is asked then: the caller has the memory
for the size it was told.

`gsys_FindResource_586FF0` and `gsys_FindResource_587060` give an entry of the archive, so they do not ask the sources.

## Key types

| Type | Purpose |
|------|---------|
| `gsys_thread` | A thread with its number, its queue and its two semaphores. |
| `gsys_job_message` | A message between threads: request, reply, or one of the caller's own. The sender owns it. |
| `gsys_job_slot` | A request the worker has taken. |
| `gsys_resource` | A registered package with its directory. |
| `gsys_resource_entry` | A file or folder in the directory of a package, as stored in the archive. |
| `gsys_resource_handle` | A loaded file: package, entry and cache block. The file of a source is in a table of its own. |
| `gsys_source` | A source: its name and functions. The program owns it. |

## Entry points

| Function | Purpose |
|----------|---------|
| `gsys_InitializeMemoryManager_5845B0`, `gsys_InitializeThreadManager_588760`, `gsys_InitializeFileSystem_5891A0` | Start the services. |
| `gsys_SetupPCResourceManager_586A00`, `gsys_ShutdownResourceManager_586B50` | Start and stop the resource manager. |
| `gsys_RegisterResource_586B90`, `gsys_UnregisterResource_586D40` | Make the files of a package available; remove it. |
| `gsys_GetResourceType_587390`, `gsys_GetResourceLength_587480` | Tell whether a file exists and how long it is. |
| `gsys_LoadFile` | Loads a whole file into new memory. |
| `gsys_LoadResource_586E60`, `gsys_GetData_587500`, `gsys_UnloadResource_5872D0` | Load, read and unload a file in steps. |
| `gsys_AddSource`, `gsys_RemoveSource` | Install and remove a source of files. |
| `gsys_CreateThread_5887D0`, `gsys_StartThread_5889E0`, `gsys_DeleteThread_588A70` | Create, start and remove a thread. |
| `gsys_SendMsg_588B90`, `gsys_WaitMsg_588DF0`, `gsys_GetMsg_588D30`, `gsys_PutbackMsg_588E50` | Send and take messages. |
| `gsys_Malloc_5846F0`, `gsys_free_584960` | Allocate and free memory. |
| `gsys_log_588F60` | Writes to the log. |

## Lifecycle

- **Init.** `main.c` starts memory, threads and files, then the resource manager, then the game thread. The manager
  opens the archive, sets its counters and starts the worker. A start that fails keeps nothing, and a second start fails
  and leaves the running manager as it is.
- **Level or screen.** The game registers `data` and `data2`, and unregisters all packages at the end. That also frees
  all handles and the cache.
- **Shutdown.** `gsys_ShutdownResourceManager_586B50` sends the worker a stop message. The worker finishes the requests
  before it, sends their replies and ends. Then packages, cache and archive are freed and the sources removed; a start
  begins without sources. A worker that has not ended after 5 seconds is terminated. The game does not call this
  function: the process ends with the worker waiting.

## Threading

Every function may be called from any thread, except the start and the stop of a service. Only the owner of a queue takes
messages from it.

### Locks

| Lock | Protects | Taken by | Waits for another thread while held |
|------|----------|----------|--------------------------------------|
| Manager (`gsys_CriticalSection_6DF140`) | Lookup, the order of the requests, changes of packages and sources | Callers, never the worker | Yes: for the result of a synchronous request, for all requests before a package or a source is removed, for the end of the worker |
| Thread list (`gsys_ThreadCriticalSection_6DFBB0`) | Threads and their queues | Every call that uses a thread | No |
| Queue (semaphore `SA%08x`) | One queue | Under the lock of the thread list only | No |
| File System (`gsys_FileSystemCriticalSection_6E03F0`) | Open files and their positions | Callers and worker | No |
| Memory (`gsys_CriticalSection_6DE578`) | The heap | Callers, also under the first two; the worker inside a source | No |

The order is manager, thread list, queue. No other lock is taken under those of the File System and the memory. A lock of
a source comes after that of the manager; under it, a source may take those of the File System and the memory.

The semaphore `SM%08x` counts the messages of a queue. It is raised after a message is in the queue and lowered before
one is taken, so a thread that lowered it finds a message.

### Why no two threads wait for each other

Only two waits have no limit:

- the worker waits for a message, and holds no lock then;
- a caller waits for the worker, and holds the lock of the manager.

The worker needs the locks of the thread list, of a queue, of the File System and, inside a source, of the memory. Whoever
holds one of them waits for no other thread, so the worker gets them. A source has to keep to the same rule, since the
worker calls its `read` and `release`. The worker also never waits for room in a queue:

- **Queue of the worker.** It has 9 places, for the 8 messages of the requests and one message of the manager.
- **Queue of the caller.** An asynchronous request keeps a place for its reply before it is sent. Without a free place
  it is refused. A synchronous result does not use the queue.

So every request ends once the disk has answered.

### What caller and worker share

| Data | Changed by |
|------|------------|
| Handles and cache | The worker. A caller frees them only when it has the lock of the manager and all requests are done. |
| Packages | A caller, in the same way. A new package takes a slot that no request uses. |
| List of the sources | A caller. The worker does not use the list: request and handle hold the source of their file. A source is removed in the same way as a package. |
| Data inside a source | The source protects it: its `find` and `release` for a caller can overlap `read` and `release` in the worker. |
| Number of free messages | Both, with one instruction. |
| Job slots | The worker. |
| Position in `DATA.DAT` | Both. Position and read are one step under the lock of the File System. |

## Invariants and pitfalls

- An asynchronous request keeps its place in the queue until its reply is taken. A thread with 8 places that never takes
  them can send 8. Its synchronous calls still work.
- Unregistering a package or removing a source waits for all requests under way, also those for other files. Handles from
  replies that were not taken yet are gone afterwards, and their numbers are given out again.
- A caller that asks for the length and then loads makes two lookups. Installing or removing a source in between can give
  the length of one file and the content of another. The same happens when the two calls name different packages, one of
  them with index -1, and a source has the file in one of them only. `gsys_LoadFile` makes one lookup.
- `text_LoadResource_48CA90` makes two lookups. When the file of a mod is locked at the first and free at the second, the
  text comes from one file and the length for the check of its header from another. A good file can then be refused, which
  leaves the table empty. A damaged one can pass the check. GSYS refuses the read outside the file, and the texts can be
  wrong.
- A lookup over all packages (index -1) in the archive takes the first slot that has the path.
- `gsys_DeleteThread_588A70` terminates a thread that still runs. The thread then keeps every lock it holds, also those of
  Windows, except the ones of the thread list and the queues. A program can hang afterwards.
- Two threads that send to each other with `GSYS_SEND_MSG_FLAG_RETRY_ON_FULL` can wait for each other. The engine does
  not use the flag.
- The sink of the log is called from the thread that logs, also from the worker and under the lock of the thread list. It
  must not call gsys or wait for another thread.
- The semaphores have names, so two processes that use gsys share them. Run one at a time.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| One function loads a whole file. In the original every caller asks for the length, allocates, loads, reads and unloads itself. | Port change | `gsys_resource.c`, `data_resource.c`, `hal_debug_font.c`, `jpeg_decoder.c`, `audio.c` |
| A song that cannot be loaded takes no slot of the song table. In the original it counts as loaded. | Guard | `audio.c` |
| The debug font is not ready without a valid file and a material. The original uses memory it never filled. | Guard | `hal_debug_font.c` |
| libjpeg-turbo reads the JPEG pictures and gives their coefficients. The transform, the smoothing of the colors and the conversion to 15-bit color are those of the original, so the pixels are the same. The original has a reader of its own, which trusts the file. | Port change | `jpeg_decoder.c` |
| A JPEG picture is refused, and gives back its memory, when it is damaged or cut off, larger than 1024 pixels on a side or not made of whole tiles, in CMYK, with sampling factors above 2, or with samples of 12 or quantization values of 16 bits. | Guard | `jpeg_decoder.c` |
| The loader gives no tiles with 24-bit color or 4-bit grey any more; nothing asked for them. | Port change | `jpeg_decoder.c` |
| Pictures with EXIF data, progressive ones, those in RGB and grey ones as a background are read too. | Port change | `jpeg_decoder.c` |
| A tile below the picture is black. The original decodes what lies behind the data. | Guard | `jpeg_decoder.c` |
| The last pixel of the last row of a tile row takes its color from the picture. The original reads one byte past its buffer there. | Guard | `jpeg_decoder.c` |
| Two backdrops with pictures of different sizes: a tile that one of them does not have is not exchanged, and a copy repeats the last tile. The original reads and writes past the lists. | Guard | `backdrop_core.c`, `title_widgets.c` |
| The change of the menu background shows at most 16 rows of tiles. The original writes past its mesh. | Guard | `title_widgets.c` |
| A picture that cannot be loaded ends the program, and the log names it. | Guard | `backdrop_jpeg.c` |
| Every texture of a texture file is checked before its offsets become pointers. The original trusts the file. | Guard | `halHelper.c`, `halHelper_texture_check.c`, `shadows_material.c`, `selectCraft_shadows.c`, `selectLevel_screen.c`, `sfxJens.c` |
| The caller of a list of textures tells how many it uses and has room for. The original writes a handle for each texture of the file. | Port change | `halHelper.c` |
| The digits of the overlay need 10 slices and no alpha map. | Guard | `halHelper.c` |
| A frame of an animation has the size and format of its material. The original reads it as if it had. | Guard | `texAnim.c` |
| An animation that is not loaded shows frame 0. The original reads outside the table. | Guard | `texAnim.c` |
| A material without a name has an empty one. The original leaves the memory as it is. | Guard | `craftFx.c`, `selectCraft_shadows.c` |
| Pictures with a header of their own and palettes are checked. | Guard | `data_picture.c`, `data_resource.c` |
| Sources are asked for a file before the archive. A package slot keeps the name of its package for them. | Port change | `gsys_resource.c`, `gsys_source.c`, `gsys_archive.c` |
| A synchronous result comes with an event. In the original it is a message in the queue of the caller, who puts back all others without a pause. | Port change | `gsys_resource.c` |
| The queue of the worker has 9 places instead of 8. | Port change | `gsys_resource.c` |
| The counters are set before the worker starts. The original waits for 100 ms. | Port change | `gsys_resource.c` |
| The worker ends itself after its last request, and the handle of a thread is closed. The original terminates it. | Port change | `gsys_resource.c`, `gsys_thread.c` |
| A sender that waits for room pauses between two tries, and never waits for its own queue. | Port change, Guard | `gsys_thread.c` |
| Every log message has its own buffer, and the sink gets every message. | Port change | `gsys_log.c` |
| A message longer than 2 KB is cut. | Guard | `gsys_log.c` |
| A full queue is reported, and a place is kept for every reply. The original overwrites the oldest message. | Guard | `gsys_thread.c`, `gsys_resource.c` |
| Every message lowers the semaphore and is taken under the lock. One whose semaphore cannot be raised is not left in the queue. | Guard | `gsys_thread.c` |
| A thread that could not be created, and a start of the manager that failed, keep nothing. | Guard | `gsys_thread.c`, `gsys_resource.c`, `gsys_archive.c` |
| A message that is no request is dropped. In the original the worker then runs without a pause. A request without a free job waits in the queue. | Guard | `gsys_resource.c` |
| The number of free messages is changed with one instruction. | Guard | `gsys_resource.c` |
| A package is removed after the requests under way. | Guard | `gsys_resource.c` |
| Position and read are one step. | Guard | `gsys_archive.c`, `gsys_file.c` |
| A second start, and a stop without a start, fail and change nothing. | Guard | `gsys_resource.c` |
| Errors of load, read and unload are reported, and a failed load keeps no handle and no cache. | Guard | `gsys_resource.c` |
| A read outside the file is refused. | Guard | `gsys_resource.c` |
| The stop closes the archive. | Guard | `gsys_resource.c`, `gsys_archive.c` |
| Damaged archives are refused, see [DAT/HDR](../../formats/dat-hdr.md#constraints). A damaged or compressed file has length 0. | Guard | `gsys_archive.c`, `gsys_resource.c` |
| A path that is too long for the lookup is cut. | Guard | `gsys_archive.c` |
| Paths, modes and lengths that are not valid are refused. Errors of a read or of the size are reported. | Guard | `gsys_file.c` |
| Small remainders and joined blocks of the cache keep the list whole. A cache or a size that is too small is refused. | Guard | `gsys_cache.c`, `gsys_resource.c` |
| An allocation that fails is not filled. | Guard | `gsys_memory.c` |

## See also

- [gsys tests](../../testing/gsys.md): how the library is tested and how its files are compared before and after a change.
- [DAT/HDR](../../formats/dat-hdr.md): the format of the archive.
- [filio](../insane/filio.md): the other way the game reads files.
- [engine index](README.md)
