# gsys: tests of the resource manager

The tests of the resource manager (`src/libs/engine/platform/gsys/`) register, look up, load and read files in small
archives they build themselves. They pin down how the engine behaves, its known faults included, so that a change of the
code shows what it changes. One more test reads every file of the player's game.

| Program | Covers | Data |
|---------|--------|------|
| `test_gsys` | Record layouts, start and stop, registering packages, path lookup, lengths | synthetic archive |
| `test_gsys_load` | Load, read and unload, from the archive and through the cache, synchronously and asynchronously | synthetic archive |
| `test_gsys_cache` | The cache alone: sizes, first fit, joining of free blocks | a block of memory |
| `test_gsys_file` | The file layer alone: base path, modes, seek, read, status after each call | files in a temporary folder |
| `test_gsys_data` | Every file of `DATA.DAT` through the engine, compared with an independent read and with saved checksums | the player's game |

Source: `src/tests/<name without test_>/`. The archive format is described in [DAT/HDR](../formats/dat-hdr.md).

## How a test reads a file

`src/tests/gsys/gsys_test_session.h` builds the archive, starts the engine on it and reads files as the game does:

```mermaid
flowchart LR
    test[Test] --> read[test_gsys_ReadFile] --> load[gsys_LoadResource_586E60] --> get[gsys_GetData_587500] --> unload[gsys_UnloadResource_5872D0]
    load & get & unload -- request --> worker[Data retrieval thread]
    worker -- reply --> queue[Queue of the calling thread]
```

1. `test_gsys_AddFile` and `test_gsys_AddPackage` build an archive; `test_gsys_StartSession` starts the services and
   makes a temporary folder; `test_gsys_WriteArchive` writes `data.hdr` and `data.dat` there.
2. `test_gsys_StartManager` starts the resource manager, and `gsys_RegisterResource_586B90` registers a package.
3. `test_gsys_ReadFile` loads, reads and unloads a file.

- **Calling thread.** Every request names a gsys thread, whose queue gets the reply. The session creates one and never
  starts it: the test takes the messages from its queue, so the checks run on the thread of the test.
- **Asynchronous requests.** The caller passes a message, and the worker sends it back with the result.
  `test_gsys_TakeReply` waits for it for at most 5 seconds. Only the reply tells that the request is done: the `id` stays
  `0xFFFF`, although the comment in `resource.h` says that it becomes `0x80FF`.
- **Limit of time.** The engine waits for replies without a limit. The session ends a program that runs for more than
  60 seconds, with a message. The folder `test_gsys_<process id>` then stays in the temporary folder, with
  `test_gsys_data` also `test_gsys_<process id>_copy`.
- **State between tests.** Unregistering all packages also frees the handles and the cache, so the manager starts once for
  each program. The tests of the start itself in `test_gsys` start it again, and `test_gsys_data`
  starts one session after the other. The manager waits 100 ms at every start.
- **An archive that exists.** `test_gsys_StartGameSession` starts the engine on a folder with `data.hdr` and `data.dat`,
  with the heap and the cache of the game. The functions that write and delete work only in the temporary folder. This
  session has none, so they fail and the files of the player stay as they are.

## Reading the player's files

`test_gsys_data` compares the engine with a reader of its own, `src/tests/gsys_data/dat_reader.h`. The reader uses neither
the code nor the types of gsys: it walks the directories of all packages and lists the files, where the engine looks up
one path. For every file the test then checks:

- the length the engine gives;
- the bytes read from the archive, with the index of the package;
- the bytes read through the cache, with a lookup in all packages (index -1). A file larger than the cache of the game is
  not read this way. The test prints how many there are;
- that a read writes nothing behind its buffer.

It reads one file at a time (load, read, unload), as the game does. Set `OsqGameExe` to run it; the test uses only the
folder `DATA\OUT` next to that path. One run takes about a second:

```powershell
$env:OsqGameExe = '<game folder>\Rogue Squadron.EXE'
.\src\bin\Release\tests\test_gsys_data.exe
```

The log of the engine names a file as not found for every package that is searched before the one that has it. That is
no error. The test stops at the first file the engine does not read: a failed load keeps its handle, so later files would
fail because of it.

Without `OsqGameExe` only the tests on synthetic archives run: the reader lists every file and refuses a damaged archive,
and a game session leaves the files in their place.

### Comparing the files before and after a change

The comparison with the reader finds an error in the engine. Saved checksums also show a change that both have in common,
such as a different archive or a change of the reader.

1. On the code before the change, save a reference:

   ```powershell
   $env:OsqGsysReference = '<folder outside the repository>\gsys-reference.txt'
   $env:OsqGsysSave = '1'
   .\src\bin\Release\tests\test_gsys_data.exe
   Remove-Item Env:OsqGsysSave
   ```

2. Make the change and build the tests.
3. Run `test_gsys_data.exe` again, with `OsqGsysReference` still set. `scripts/run-tests.ps1` compares as well when the
   variables are set. A file that differs is reported by its path, and the test fails.

The reference is written only when every file equals the independent read. It replaces an older reference, but no other
file.

It is a text file: a header, then one line for each file, in the order of the archive.

```text
gsys checksums 1 <size of DATA.DAT> <checksum of DATA.HDR and DATA.DAT>
<package> <size> <checksum> <path>
```

The checksums are FNV-1a (32 bits), those of the files made from the bytes the engine gave. The header tells whether the
reference belongs to the archive. Language versions with different archives need a reference each. The file is made from
the game files, so it does not belong in the repository.

### What the comparison does not cover

- Asynchronous requests, reads of a part of a file and two files open at a time: `test_gsys_load` has them on a synthetic
  archive.
- The `BUNDLE` files, which the game reads in another way.
- What the game does with the data.

## One process at a time

The engine names the semaphores of its threads `SA` and `SM` with the number of the thread, so two processes share them.
Do not run these tests next to each other, next to `test_snd_data` or while the game runs. The session refuses to start
while the names are in use. `scripts/run-tests.ps1` runs the programs one after the other. `test_gsys_cache` and
`test_gsys_file` start no threads, so they can run at any time.

## Known faults

A test whose name ends in `_known_fault` expects the faulty behaviour and says why it is wrong in a comment that starts
with `Known fault:`. A fix of the fault changes the test.

| Function | Fault | Test |
|----------|-------|------|
| `gsys_LoadResource_586E60` | A missing file gives 0, which is also the first handle | `test_gsys_LoadResource_missing_file_returns_0_known_fault` |
| `gsys_LoadResourceInternal_5864C0` | A failed load keeps its handle and its cache block; there are 16 handles | `test_gsys_LoadResource_failed_load_keeps_the_handle_known_fault` |
| `gsys_GetData_587500` | An illegal or unused handle gives 0, the result of a successful read | `test_gsys_GetData_bad_handle_returns_success_known_fault` |
| `gsys_GetDataInternal_586750` | Offset and size are not compared with the length of the file | `test_gsys_GetData_past_the_file_reads_the_next_known_fault`, `test_gsys_GetData_past_the_cached_file_succeeds_known_fault` |
| `gsys_UnloadResource_5872D0` | An illegal or unused handle gives 1, the result of a successful unload | `test_gsys_UnloadResource_bad_handle_returns_success_known_fault` |
| `gsys_RegisterResource_586B90` | A package whose directory cannot be read keeps its slot; there are 4 | `test_gsys_RegisterResource_unreadable_directory_keeps_the_slot_known_fault` |
| `gsys_ShutdownResourceManager_586B50` | `data.dat` stays open, so the manager cannot start again; the package dictionary is not freed either (not tested) | `test_gsys_SetupPCResourceManager_after_shutdown_fails_known_fault` |
| `gsys_CacheFindFree_589090` | A block that fills a gap exactly overwrites the header behind it | `test_gsys_cache_exact_fit_overwrites_the_next_block_known_fault`, `test_gsys_cache_exact_fit_overwrites_the_epilogue_known_fault` |
| `gsys_CacheFindFree_589090` | After a split, free blocks next to each other are not joined | `test_gsys_cache_split_leaves_free_blocks_apart_known_fault` |
| `gsys_CacheRelease_589130` | After a join, the next block points back to a header that is gone, so it is not joined later | `test_gsys_cache_join_leaves_an_old_link_known_fault` |

### Not covered

These faults read or write outside a buffer, do not end, or depend on the timing of the threads, so no test runs them:

| Function | Fault |
|----------|-------|
| `gsys_GetMsg_588D30` | Takes a message without lowering the message semaphore. With two requests under way the worker then takes a message from an empty queue. The same happens when a synchronous call follows an asynchronous request that is not done. |
| `gsys_LoadResource_586E60` | An asynchronous load takes a pointer to 2 bytes, and the engine fills in a whole message there: number and queue of the sender, and the result 12 bytes behind the start. The tests pass a whole message. |
| `gsys_WaitMsg_588DF0` | Changes the queue without its lock, while another thread may add a message. |
| `gsys_AllocJobMsg_586FA0` | The caller and the worker change the number of free messages without a common lock. |
| `gsys_SetupResourceManager_586230` | The worker sets the counters of the free messages when it starts, and the caller only waits 100 ms for it. A later start gives "Job queue is full" or resets counters in use. |
| `gsys_DataRetrievalProc_586320` | The worker seeks and reads `data.dat` in two steps without the lock of the manager. `gsys_RegisterResource_586B90` moves the position of the same file, so it can spoil an asynchronous request that is under way. |
| `gsys_EnqueueMsg_588CE0` | A full queue is not detected: the oldest message is overwritten. |
| `gsys_FindResource_587060` | A path of 255 characters or more without a slash; a directory with `subtree_bytes` 0 (does not end) or past the end of the directory; a package whose directory could not be read. |
| `gsys_GetDataInternal_586750` | A read from the cache behind the block of the file, or with a negative offset or size. |
| `gsys_LoadResourceInternal_5864C0` | A packed file whose `uncompressed_size` is larger than its cache block. |
| `gsys_CacheFindFree_589090` | A search that reaches a header damaged by an exact fit does not end. |
| `gsys_OpenFile_589280` | The path is put together without a check of its length. |

## AddressSanitizer

Run the programs with AddressSanitizer after a change of the reader, the manager or the cache. Build them as described in
[snd tests](snd.md#addresssanitizer), with the targets `Tests\test_gsys`, `Tests\test_gsys_load`,
`Tests\test_gsys_cache`, `Tests\test_gsys_file` and `Tests\test_gsys_data`. The memory of
gsys comes from Windows directly, in blocks for a whole cache or directory, so a read inside such a block is not
reported.

## See also

- [DAT/HDR](../formats/dat-hdr.md)
- [snd tests](snd.md)
