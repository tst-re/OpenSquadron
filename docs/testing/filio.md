# FILIO: tests of the file I/O chain

The tests of the FILIO chain (`src/libs/insane/file/insane/` and `src/libs/insane/file/modfilio/`) read files through
the layers of the engine. One program reads every file of the player's `BUNDLE` files and compares it with an
independent read and with checksums saved before a change.

| Program | Covers | Data |
|---------|--------|------|
| `test_filio` | The bundle layer: lookup, full path, extra path, one path in two bundles, loose files, damaged bundles | synthetic files in memory |
| `test_modfilio` | The layer for files of mods: which file is given, several mods, files that cannot be used, the string table `language.tab` through Polyglot, modes, commands, position, the layers above it, the log, missing memory | synthetic bundles in memory, mods in a temporary folder |
| `test_zfilio` | The ZFilio layer and its gzip reader: which files are unpacked, seeking, several members, damaged and cut files, and a next layer that fails | synthetic files in memory |
| `test_filio_cache` | The cache layer: pages, handles, limits, eviction, disk swap, writing, and a next layer that fails | synthetic files in memory |
| `test_stdfile` | The functions of the FILE service that stdfile adds: size, end, lines, characters, formatted text; its start; a next layer that fails | synthetic files in memory |
| `test_streamer` | The streamer: every byte in parts of any size, new sources, its results, the end of the data, wrong arguments, two streams, and a next layer that fails | synthetic files in memory |
| `test_directory` | The module directory: lists, paths, drives, buffers that are too small, its start | files in a temporary folder |
| `test_filio_contract` | The contract of a layer on stdio, bundle, modfilio, ZFilio, cache and stdfile; a layer that replaces files of the bundles | synthetic files in memory; stdio and mods in the temporary folder |
| `test_filio_data` | Every file of the `BUNDLE` files through the cache and through ZFilio, from the bundles and from a mod, compared with an independent read and with saved checksums; the films through the streamer | the player's game; synthetic bundles in a temporary folder |

Source: `src/tests/<name without test_>/`. The chain is described in [FILIO](../architecture/insane/filio.md), the
archive format in [BUNDLE](../formats/bundle.md).

## Contract of a layer

`src/tests/filio_contract/filio_contract.h` runs one set of tests on stdio, bundle, modfilio, ZFilio, cache, stdfile and
two layers of the tests: reading in pieces, seeking, a file open twice, a missing file, wrong sizes, writing, modes with
`+`, and the disk swap. The cache is tested with a file it keeps and with one that is too large. The
[contract](../architecture/insane/filio.md#contract-of-a-layer) is described with the chain.

To test another layer, add a row to `g_layers` in `test_filio_contract.c`: its table, a function that starts it with a
given file, and the paths of that file and of a new one. Every layer has to pass all tests.

`src/tests/filio/filio_test_layers.h` has the layer in memory and starts bundle, ZFilio, cache, stdfile and the streamer
without `lecshare`; `filio_test_files.h` builds bundles and gzip files. The programs on synthetic files use them.

`filio_replacing_layer.h` is a layer between ZFilio and bundle that replaces files. Its tests also cover a replaced
`.znm` file, packed and not packed.
One test puts the cache above this layer: a file in memory is served until the disk swap, also when a replacement was
added meanwhile.

## modfilio

`test_modfilio` starts the layer above bundle as the game does. The bundles are in memory; the mods are files in a
folder below the temporary folder of Windows (`src/tests/app_mods/mods_test_folder.h`). The teardown deletes that
folder, which fails while a file of a mod is open. So every test also checks that all files were closed.

A lock on the whole file makes an open fail, and one on a single byte makes a read fail. One test puts a layer of its
own below modfilio and compares each call and each result: without mods they go through unchanged.

## ZFilio

No file of the game is packed, so `test_zfilio` and the contract tests are the only check of the unpacking. The test
packs its files with zlib and writes the headers itself; two tests store the data without packing. One of the two
texts packs well, the other not at all, so the packed file is smaller or larger than the input buffer of 4096 bytes.
One file is cut at every byte.

A layer of the test below ZFilio can refuse an open, a seek, or all reads from a chosen one on. Two tests refuse memory,
which only the debug version of the C runtime allows. They are skipped in Release and with AddressSanitizer.

## Cache

`test_filio_cache` puts a layer of its own between the cache and the layer in memory. It counts the opens and the bytes
read, which shows what comes from memory, and it can fail: an open, a seek or a length that fails, and a read that gives
less or an error. The tests of the limits and of eviction set small limits, so a few files of 1000 bytes fill the cache.
After every test no file may be open below the cache, no memory block in use, and no service held.

## stdfile

`test_stdfile` puts a layer of its own between stdfile and the layer in memory. It can refuse a read, a write, or a
chosen call of Seek or Tell. A test of a function that could run without end lets only a limited number of reads fail.

The test of `Printf` without memory formats a text of 2000000000 characters, which takes a few seconds. AddressSanitizer
ends a program that asks for such a block, so the test is skipped there.

## Streamer

`test_streamer` puts a layer of its own between the streamer and the layer in memory. It can refuse an open, a seek or
the position, tell a wrong size, and give less or an error from a chosen place of the file on. The rings are small, so a
file of 100000 bytes goes round them several times. The bytes of a file repeat only after more than 60000, so old bytes
of the ring are noticed.

A test of a stream that could wait without end gives up after 1000 fills. One test starts a source where the
original wrote past the room behind the ring; only AddressSanitizer reports such a write.

## Directory

`test_directory` works on the disk. Each test that needs files makes a folder of its own below the temporary folder of
Windows and removes it at the end; nothing outside of it is written, renamed or deleted. The current folder is put back.

Windows deletes a folder also while a search in it is open, so the tests count the handles of the program to show that a
search is closed. The C runtime ends a program that calls it with a wrong size or drive. The test counts such calls
instead. A test that needs a second drive, or a letter without a drive, is skipped where there is none.

## Starting the chain in a test

`test_filio_data` runs the layers as the game does: `src/tests/filio_data/filio_session.h` starts the modules stdio,
bundle, modfilio, ZFilio, cache and streamer through `lecshare`, with the wiring and the settings of the game. One layer
of the test is added below bundle:

```mermaid
flowchart LR
    test["Test"] --> cache["cache"] --> modfilio["modfilio"]
    modfilio --> bundle["bundle"] --> folders["folders<br/>(test)"] --> stdio["stdio"]
    test --> zfilio["ZFilio"] --> modfilio
    test --> streamer["streamer"] --> zfilio
```

- **Folders.** The layer of the test looks for each `BUNDLE` file in a list of folders and takes the first one that has
  it. The working directory and the registry value `Source Dir` are therefore not used. The prefix for the data of a
  directory-only bundle is `DATA\`, below the same folders.
- **The player's files are safe.** The layer opens nothing but `BUNDLE` files, and only for reading.
- **A missing archive.** The engine asks for the disk until its callback ends the loop. The callback of the session ends it
  at once and counts the request, and the test fails.
- **Resources.** The session counts the open files and the memory blocks of the chain. Both are 0 after the stop.

## Reading the player's files

`test_filio_data` compares the engine with a reader of its own, `src/tests/filio_data/bundle_reader.h`. The reader uses
neither the code nor the types of the engine: it lists the entries of all bundles, where the engine looks up one path.
The test then reads every file five times:

| Layer | Path | Reads |
|-------|------|-------|
| cache | as the game writes most of them: in lower case, without the folder of the data | in pieces, which fills the cache |
| cache | the same | whole, from the cache when the file fits |
| cache | the same, opened in text mode (`rt`) | whole; the cache passes such a file on |
| ZFilio | as stored in the bundle | in pieces |
| ZFilio | the same | whole |

Each time it checks the length from Seek and Tell, the content, the position after each piece, that nothing follows the
end of the file, and that nothing is written behind the buffer. A file of 2000000 bytes or more does not fit the cache,
which then passes the reads on. The test prints how many there are. For the others, the second read must not reach the
bundle.

A second test writes the files to `bundle` of a mod in the temporary folder, starts the mods and reads everything again,
with the same checks and the same reference. No read may reach a `BUNDLE` file, so a file that came from its bundle
after all is noticed, although its content is the same. The log has to name each file once. The mod needs about 34 MB
and is deleted afterwards.

The films, that is the files with the extension `.SNM`, are read through the streamer as well. The test asks for parts
as the animation player does: the header of a chunk, then its data, with a few sectors read before each. The ring has
the sizes the menu screens ask for, 512000 and 705600 bytes; the first one is left out for a film with a larger part.
The test prints the number of films.

The reader refuses bundles that this comparison does not cover: a packed file (`.gz`, `.znm`), and one path in two bundles
with different content. A file that is no bundle is counted, and the engine has to skip the same number.

Set `OsqGameExe` to run it. One run takes a few seconds:

```powershell
$env:OsqGameExe = '<game folder>\Rogue Squadron.EXE'
.\src\bin\Release\tests\test_filio_data.exe
```

`OsqFilioLanguage` names a folder with the `BUNDLE` files of another language version, in the layout of the game folder.
They are used instead of those of the game, and the files the folder does not have come from the game. A folder without
any `BUNDLE` file is an error.

Without `OsqGameExe` only the tests on synthetic bundles run.

## Comparing the files before and after a change

The comparison with the reader finds an error in the engine. Saved checksums also show a change that both have in common,
such as different bundles or a change of the reader.

1. On the code before the change, save a reference. The file must not exist; the test replaces none:

   ```powershell
   $env:OsqFilioReference = '<folder outside the repository>\filio-reference.txt'
   $env:OsqFilioSave = '1'
   .\src\bin\Release\tests\test_filio_data.exe
   Remove-Item Env:OsqFilioSave
   ```

2. Make the change and build the tests.
3. Run `test_filio_data.exe` again, with `OsqFilioReference` still set. A file that differs is reported by its path, and
   the test fails.

The reference is written only when every file equals the independent read. It is a text file: a header, then one line for
each file, in the order of the bundles.

```text
filio checksums 1 <number of files> <checksum of the BUNDLE files>
BUNDLE.<number> <size> <checksum> <path>
```

The checksums are FNV-1a (32 bits), those of the files made from the bytes ZFilio gave. The header tells whether the
reference belongs to the bundles, so each language version needs its own. The file is made from the game files, so it does
not belong in the repository.

### What the comparison does not cover

- Packed files, two files open at a time, writing, and loose files: `test_filio`, `test_zfilio`, `test_filio_contract`
  and `test_filio_cache` cover them on synthetic data.
- stdfile: `test_stdfile` and `test_filio_contract` cover it on synthetic data.
- The module directory: `test_directory` covers it.
- The files of `DATA.DAT`, which the game reads in another way: [gsys tests](gsys.md).

## AddressSanitizer

Run the nine programs with AddressSanitizer after a change of a layer. Build them as described in
[snd tests](snd.md#addresssanitizer), with the targets `Tests\test_directory`, `Tests\test_filio`,
`Tests\test_filio_cache`, `Tests\test_filio_contract`, `Tests\test_filio_data`, `Tests\test_modfilio`,
`Tests\test_stdfile`, `Tests\test_streamer` and `Tests\test_zfilio`.

## See also

- [FILIO](../architecture/insane/filio.md)
- [BUNDLE](../formats/bundle.md)
- [gsys tests](gsys.md)
