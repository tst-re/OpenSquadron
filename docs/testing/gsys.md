# gsys: tests of the resource manager

The tests of the resource manager (`src/libs/engine/platform/gsys/`) register, look up, load and read files in small
archives they build themselves. They pin down how the engine behaves, so that a change of the code shows what it
changes. One more test reads every file of the player's game.

| Program | Covers | Data |
|---------|--------|------|
| `test_gsys` | Record layouts, start and stop, registering packages, path lookup, lengths, damaged packages and files | synthetic archive |
| `test_gsys_load` | Whole files with `gsys_LoadFile`; load, read and unload, from the archive and through the cache, synchronously and asynchronously, one request and several at a time | synthetic archive |
| `test_gsys_source` | Sources of files: replaced and added files, priorities, installing and removing, errors, removal with requests under way | synthetic archive, sources in memory |
| `test_app_mods` | The source that gives the files of mods (`src/app/OpenSquadron/app_mods.c`): replaced and added files, several mods, files that cannot be used, the text loader, start and stop | synthetic archive, mods in a temporary folder |
| `test_gsys_thread` | The thread layer alone: queues that are full, several senders, threads that fail or hang; the log from two threads | none |
| `test_gsys_cache` | The cache alone: sizes, first fit, joining of free blocks, requests it refuses | a block of memory |
| `test_gsys_file` | The file layer alone: base path, modes, seek, read, status after each call | files in a temporary folder |
| `test_game_files` | Two callers of `gsys_LoadFile` in the game: `data_LoadRawData_469060` and the song table of `audio.c` | synthetic archive |
| `test_texture_files` | The callers that load textures, animations, fonts and the light palette: `halHelper`, `texAnim`, `craftFx`, `fonts`, `weapons`, `shadows`, `backdrop`, and the check of `koelsch_HMT` | synthetic archive |
| `test_texture_check` | The check of a texture alone: every rule, textures cut at their last byte | textures made by the test |
| `test_object_files` | The model loader `object_LoadModel_46FA6C`: both files of a model, every way the load can fail, the package of `koelsch` | synthetic archive |
| `test_level_files` | The level loader `world_LoadHeightMap_4D7DD9`: the map, the texture table and the textures of a level, every way the load can fail | synthetic archive |
| `test_level_check` | The checks of the level files alone: every rule, files cut at any place, values that overflow | a level made by the test |
| `test_debug_font` | The debug font of `hal`: its file and every way the load can fail | synthetic archive |
| `test_jpeg_resource` | The JPEG pictures of `DATA.DAT`: tiles for every sampling and tile size equal the picture of the library, freeing, every error, files cut at every length and with every byte changed | pictures made by the test |
| `test_backdrop` | The backgrounds made of these pictures: tiles, alpha in the pixels, pictures of another size, the portrait frame, damaged pictures | pictures made by the test |
| `test_gsys_data` | Every file of `DATA.DAT` through the engine, from the archive and from a mod, compared with an independent read and with saved checksums | the player's game |

Source: `src/tests/<name without test_>/`. The library is described in
[gsys](../architecture/engine/gsys.md), the archive format in [DAT/HDR](../formats/dat-hdr.md).

## How a test reads a file

`src/tests/gsys/gsys_test_session.h` builds the archive, starts the engine on it and reads files as the game does:

```mermaid
flowchart LR
    test[Test] --> read[test_gsys_ReadFile] --> load[gsys_LoadResource_586E60] --> get[gsys_GetData_587500] --> unload[gsys_UnloadResource_5872D0]
    load & get & unload -- request --> worker[Data retrieval thread]
    worker -- synchronous result --> test
    worker -- asynchronous reply --> queue[Queue of the calling thread]
```

1. `test_gsys_AddFile` and `test_gsys_AddPackage` build an archive; `test_gsys_StartSession` starts the services and
   makes a temporary folder; `test_gsys_WriteArchive` writes `data.hdr` and `data.dat` there.
2. `test_gsys_StartManager` starts the resource manager, and `gsys_RegisterResource_586B90` registers a package.
3. `test_gsys_ReadFile` loads, reads and unloads a file.

- **Calling thread.** Every request names a gsys thread, whose queue gets an asynchronous reply. The session creates one
  and never starts it: the test takes the messages from its queue, so the checks run on the thread of the test.
- **Asynchronous requests.** The caller passes a message, and the worker sends it back with the result.
  `test_gsys_TakeReply` waits for it for at most 5 seconds. Only the reply tells that the request is done: the `id` stays
  `0xFFFF`.
- **Read errors.** The reader refuses a file outside the archive before it reads. `test_gsys_LockData` locks a part of
  `data.dat`, so that a read of the engine fails there.
- **Limit of time.** The engine waits for replies without a limit. The session ends a program that runs for more than
  60 seconds, with a message. The folder `test_gsys_<process id>` then stays in the temporary folder, with
  `test_gsys_data` also `test_gsys_<process id>_copy`. A folder with mods is `test_mods_folder_<process id>`; that of
  `test_gsys_data` holds the whole `DATA.DAT`, about 31 MB.
- **State between tests.** Unregistering all packages also frees the handles and the cache, so the manager starts once for
  a program and only a few tests start it again: those of the start and the stop in `test_gsys` and `test_gsys_source`,
  and those in `test_gsys_load` that hold the worker thread. `test_gsys_data` starts one session after the other.
- **Several requests under way.** `test_gsys_load` holds the worker inside a log message, sends requests and lets it go
  on. So their number and order are the same in every run. `test_gsys_source` does the same inside the read of a source.
  In each program one test lets the worker hang, and the stop of the manager then takes 5 seconds.
- **Sources.** A source of `test_gsys_source` counts the files its `find` gave and those released. The teardown of every
  test removes what is left and compares the two numbers.
- **An archive that exists.** `test_gsys_StartGameSession` starts the engine on a folder with `data.hdr` and `data.dat`,
  with the heap and the cache of the game. The functions that write and delete work only in the temporary folder. This
  session has none, so they fail and the files of the player stay as they are.
- **Mods.** `src/tests/app_mods/mods_test_folder.h` makes a folder with mods. The teardown deletes it, which fails while
  a file of a mod is open. So each test also checks that every file was closed.

## Callers of the library

`test_game_files`, `test_texture_files`, `test_object_files`, `test_level_files`, `test_debug_font`,
`test_jpeg_resource` and `test_backdrop` use the same session. They check what a missing, unreadable or damaged file does
in the code that loads it, and that a failure keeps no memory, no handle and no package.

- **Engine sources built with the test.** `audio.c`, `data_resource.c` and `hal_debug_font.c` belong to large libraries. The
  test builds them on their own and replaces what they call: the sound library, or `hal_CreateMaterial_5698B0`.
- **A load that ends the program.** The test catches the signal of `abort()` and goes on
  (`src/tests/gsys/gsys_test_abort.h`). A second process is not possible
  ([One process at a time](#one-process-at-a-time)). The report goes to `ASSERT_FAIL.LOG` in the temporary folder, only for
  the first failure of a program.
- **Too little memory.** `test_jpeg_resource` takes most of the heap before it loads the picture, and leaves a little more
  each time, until the load succeeds. So every allocation of the decoder fails once.
- **Textures.** `test_texture_files` builds the files itself and replaces the renderer by functions that keep the arguments of
  each call. It cuts the files at several places, gives chunks a wrong size and damages the texture record. The rules on a
  texture one by one are in `test_texture_check`, which needs no session.
- **Models and levels.** `test_object_files` and `test_level_files` build their files with
  `src/tests/object_model/model_data.h` and `src/tests/level_check/level_data.h`, which the tests of the checks use as
  well. They build the sources of the two loaders and replace the renderer and the other modules of the game.
- **A picture that is damaged.** `test_jpeg_resource` cuts its files at every length and changes every byte. A margin
  around the buffer for a tile shows a write outside it, because AddressSanitizer does not see an access inside the heap
  of gsys.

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
folder `DATA\OUT` next to that path. One run takes a few seconds:

```powershell
$env:OsqGameExe = '<game folder>\Rogue Squadron.EXE'
.\src\bin\Release\tests\test_gsys_data.exe
```

The log of the engine names a file as not found for every package that is searched before the one that has it. That is
no error.

A second test writes the files to `mods\dat` of a mod in the temporary folder, starts the mods as the game does and reads
everything again, with the same checks and the same reference. The log has to name the mod at each load, so a file that
came from the archive fails the test even when it is equal. The library must have no message about a file. The folder is
deleted at the end.

Without `OsqGameExe` only the tests on synthetic archives run: the reader lists every file and refuses a damaged archive,
a small archive is read from a mod, and a game session leaves the files in their place.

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
- The `BUNDLE` files, which the game reads in another way: [FILIO tests](filio.md).
- What the game does with the data.

## One process at a time

The engine names the semaphores of its threads `SA` and `SM` with the number of the thread, so two processes share them.
Do not run these tests next to each other, next to `test_snd_data` or while the game runs. The session refuses to start
while the names are in use. `scripts/run-tests.ps1` runs the programs one after the other. `test_gsys_cache`,
`test_gsys_file`, `test_texture_check` and `test_level_check` start no threads of gsys, so they can run at any time.

## Faults that depend on timing

Some tests repeat a call many times, because no fixed order of the threads shows the fault:

- `test_gsys_messages_of_several_senders_all_come`
- `test_gsys_log_lines_of_two_threads_do_not_mix`
- `test_gsys_file_reads_at_a_time_do_not_mix`
- `test_gsys_requests_in_every_mixture`
- `test_gsys_source_requests_in_every_mixture`
- `test_gsys_RegisterResource_does_not_disturb_a_read`

After a change of the queues, the worker or the locks, run `test_gsys_thread`, `test_gsys_load` and `test_gsys_source`
100 times.

No test shows that the number of free messages is right when caller and worker change it at the same moment, and that the
counters are set before the worker runs. Both follow from the code.

## AddressSanitizer

Run the programs with AddressSanitizer after a change of the reader, the manager or the cache. Build them as described
in [snd tests](snd.md#addresssanitizer), with the targets `Tests\test_gsys`, `Tests\test_gsys_load`,
`Tests\test_gsys_source`, `Tests\test_app_mods`, `Tests\test_gsys_cache`, `Tests\test_gsys_file`,
`Tests\test_gsys_thread`, `Tests\test_gsys_data`, `Tests\test_game_files`, `Tests\test_texture_files`,
`Tests\test_texture_check`, `Tests\test_object_files`, `Tests\test_level_files`, `Tests\test_level_check`,
`Tests\test_debug_font`, `Tests\test_jpeg_resource` and `Tests\test_backdrop`. The memory of gsys comes from Windows
directly, in blocks for a whole cache or directory, so a read inside such a block is not reported.

## See also

- [gsys](../architecture/engine/gsys.md)
- [DAT/HDR](../formats/dat-hdr.md)
- [snd tests](snd.md)
