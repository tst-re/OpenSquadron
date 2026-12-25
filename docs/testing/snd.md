# snd: tests and sound comparison

The tests of the [sound library](../architecture/engine/snd.md) (`src/libs/engine/audio/snd/`) run it without a sound
device and pin down how it sounds. A script renders every song, sound effect and speech entry of the game before and
after a change and reports the differences.

| Program | Covers | Data |
|---------|--------|------|
| `test_snd` | Start, stop and changed settings, songs, effects, speech, pause, checksums of whole renders | synthetic files |
| `test_snd_dsound` | DirectSound output (`src/libs/engine/audio/snd_dsound/`): device, buffer, timer, pause, changed settings | synthetic files |
| `test_snd_modules` | Macro operations, voice allocation, registries, controllers, 3D sources, tempo, mixer, streams | synthetic values |
| `test_snd_codec` | Speech codec: decoder steps, frame parsers, stream slot | synthetic values |
| `test_snd_check` | Checks of the sound files (`snd_check.h`): every kind of damage, random damage, limit of loaded groups | synthetic files |
| `test_osqaudio` | `osqaudio.dll` (`src/api/osqaudio/`): every function and error, imports, end and loop of a sound, fixed state; the same sound as from the library | synthetic files |
| `test_osqaudio_calls` | `osqaudio.dll` without memory, with random calls, and opened and closed many times | synthetic files |
| `test_snd_data` | Every song, effect and speech entry, from the library and from `osqaudio.dll`, and the checks on every sound file | the player's game |

Source: `src/tests/<name without test_>/`.

## How a test runs the library

The library mixes into a buffer it gets from an output, a table of functions (`snd_output` in
`src/libs/engine/audio/snd/include/snd/snd_output.h`). The game sets the DirectSound output `snd_DSoundOutput`. The tests
set an output to memory through `src/tests/snd/snd_test_render.h`; the rest of the library runs as in the game
(`test_snd_codec` calls the decoder alone):

```mermaid
flowchart LR
    test[Test] --> start[snd_test_Start] --> init[snd_Initialize_593C34]
    test --> block[snd_test_RenderBlock]
    block -- twice --> pump[snd_StreamFrameHook_59D622]
    block --> fill[snd_MixBufferFill_59756E]
    fill --> output[Output to memory] --> block
```

- **Output.** It has room for one mix buffer at a time, which the tests call a block, and keeps the mixed bytes. It has no
  timer: the test asks for each block, so nothing runs on another thread.
- **Speech pump.** The game calls it every 10 ms. A block lasts about 20 ms, so the test calls it twice before each block.
- **Fixed state.** The start of the library resets only some fields of the voices (`snd_Voices_7D1F80`) and leaves the
  random state (`snd_LcgState_63EC04`) as it is, so a render would depend on what played before. `snd_test_Start` clears
  the voices and sets the random state to its first value.
- **Stopping speech.** `snd_StreamShutdown_59DB7C` waits for the pump without a limit. `snd_test_StopSpeech` therefore
  closes the streams and runs the pump until they have ended before it calls that function.

The first block sets the 24-bit precision of the x87, as on the mix thread of the game.

`src/tests/snd/snd_test_files.h` builds the synthetic audio groups, song and speech bank. They follow the examples in
[SND](../formats/snd.md#example), [SNG](../formats/sng.md#example) and [Speech](../formats/speech.md).

## The library without a sound device

`snd` does not use DirectSound, winmm, HAL or gsys. `test_snd` checks this when it links: it takes in every object of
`snd.lib` (`/WHOLEARCHIVE`) and names none of those libraries, so a new call to one of them breaks the build.

## The DirectSound output

`test_snd_dsound` runs `snd_DSoundOutput` on stand-ins for DirectSound, the multimedia timer and the 10 ms hook of the HAL
library (`src/tests/snd_dsound/snd_test_device.h`). The device reports a play position that leaves room for one block and
keeps the bytes written to it. A song must come out byte for byte as from the output to memory.

The output mixes on a thread of its own when the device sends notifications, and from the timer when it does not. The
stand-in sends none, and the test calls the timer callback itself. The path with notifications and a real sound device have
no automatic test: play the game after a change of the output.

## The library for tools

`osqaudio.dll` holds the same `snd.lib` with an output to memory of its own. `test_osqaudio` loads the DLL as a tool does
and reads its import table: DirectSound and winmm must not be in it. Songs, effects and speech must come out
byte for byte as from the output of the other tests, in any order. The files are passed in memory that is overwritten
after the call.

The program also links `osqaudio.c` itself, for the tests that look into the library: they fill the state that a start
leaves as it is with other values, and expect the same sound.

### Calls in any order, and without memory

`test_osqaudio_calls` replaces entries in the import table of the loaded DLL
(`src/tests/osqaudio/osqaudio_test_imports.h`). So it counts the memory blocks and semaphores of the DLL exactly, and can
refuse any single allocation.

- **Without memory.** Each call that allocates is repeated with its first, second and every further allocation refused.
  The test holds the expected result of each. The files and the sound must then be as the header says.
- **Random calls.** A model of the contract tells the result of every call, also with wrong arguments and damaged files.
  After a refused allocation it allows the errors that can follow from it. After each call the test compares the result,
  the state, the values written, the x87 control word and, until a stop, the sound. After each run a known sound must
  come out and no memory may be left.
- **Open and close.** Repeated many times, also while a sound plays and with the DLL unloaded in between.

The numbers are fixed, so every run is the same. The variable `OsqApiRuns` gives other ones, the first run and their
number, and prints each run before it starts:

```powershell
$env:OsqApiRuns = '1000 20000'
.\src\bin\Release\tests\test_osqaudio_calls.exe
```

### What the tests of the DLL cover

Every function returns every error the header names for it in at least one test, except `OSQAUDIO_ERROR_RENDER`. With
its own numbers of runs and without AddressSanitizer, `test_osqaudio_calls` fails when one of them does not come up.

Not covered:

| What | Reason |
|------|--------|
| `OSQAUDIO_ERROR_RENDER` from the DLL | Its output always has room for a block. `test_osqaudio` disturbs the output of the linked `osqaudio.c` instead. |
| `loopCount` after 65536 loops | The render would take too long. |
| A semaphore that Windows does not create | The library does not report it. It then runs without the lock, which the DLL does not need, as only one thread calls at a time. |

A failed start keeps one semaphore. The next open uses it, so repeated failures do not add up.

## Damaged files

`test_snd_check` changes valid files (`src/tests/snd_check/snd_check_files.h`) in one place and expects the text of the
check. Its last test changes random bytes: the checks refuse the files, or the library plays them for about 2 seconds.
The numbers are fixed, so every run is the same. The variable `OsqCheckRuns` gives other ones, the first run and their
number, and prints each run before it starts:

```powershell
$env:OsqCheckRuns = '1000 4000'
.\src\bin\Release\tests\test_snd_check.exe
```

Run it in a build with [AddressSanitizer](#addresssanitizer) after a change of the checks, the loader, the sequencer or
the macros. Every file has a memory block of exactly its size there, so a read outside it is reported.

## AddressSanitizer

Build in a copy of the repository, because the sanitizer changes the programs in `src/bin`. In the Developer PowerShell
for Visual Studio 2022:

```powershell
msbuild src\OpenSquadron.sln '/t:Tests\test_osqaudio;Tests\test_osqaudio_calls;Tests\test_snd_check' /p:Configuration=Release /p:Platform=Win32 /p:EnableASAN=true
$env:PATH = "$env:VCToolsInstallDir\bin\Hostx64\x86;$env:PATH"
.\src\bin\Release\tests\test_osqaudio.exe
```

The programs need `clang_rt.asan_dynamic-i386.dll` from that folder. Without it they end at once with an error code and
no message.

The sanitizer has its own `malloc`, so `test_osqaudio_calls` can neither count nor refuse memory there. It skips the
tests that need this and runs the others without it.

## Comparing the sound before and after a change

A change that must not alter the sound is checked in three steps:

1. On the code before the change, save a reference:

   ```powershell
   $env:OsqGameExe = '<game folder>\Rogue Squadron.EXE'
   $env:OsqAudioReference = '<folder outside the repository>\audio-reference.txt'
   .\scripts\check-audio.ps1 -Save
   ```

2. Make the change.
3. Compare: `.\scripts\check-audio.ps1`. The exit code is 0 when every entry is equal.

The script builds and runs all unit tests first, then the data test in Release. The data test takes about a minute.
A difference is reported with the time where it starts, to about a second:

```text
song 6 (c1l1_theme): different from 12.7 s on
```

A reference stays valid as long as the sound is meant to stay the same. After an intended change of the sound, save a
new one and say in the pull request which entries changed.

The reference is the port as it was, not the original game: the comparison finds changes, not old mistakes.

### What is rendered

Every entry is rendered twice, by the library and through `osqaudio.dll`. Songs and speech are compared with the same
reference both times. For effects the library is compared with the reference, and the DLL with the library.
Every render starts from a new start of the library with the settings of the game: 22050 Hz and 20 voices, at most 16 of
them for songs and 7 for effects.

- **Songs.** One pass, about 2 seconds after the loop, then a stop and the decay. A song that ends on its own is rendered
  to its end. The DLL also plays each song without its loop, which must end. The song records of `proj_SND` give the
  group and the id, the song table of the game the file.
- **Speech.** The whole stream at full volume.
- **Effects.** Every record of the [effect table](../formats/snd.md#effect-table), with its volume and pan, until it ends.
  Many effects do not end on their own: they are stopped after about 15 seconds and rendered until they are silent.

`c2l5_spc01_SNG` is not in the song table. It is rendered as song 29, a record without a file that follows the theme of
the same level. Record 23 also has no file and is left out.

### Reference file

A text file: a header line, then one line for each entry.

```text
<song, speech or effect> <id> <name> <length in blocks> <checksum> <checksum> ...
```

Each checksum (FNV-1a, 32 bits) covers 50 blocks, about a second. The checksums are made from the game files, so the
reference does not belong in the repository.

A reference without effects is valid too. The test then compares the songs and speech with it, the effects only between
the library and the DLL, and says so.

A Debug build gives the same sound as a Release build but renders about ten times slower. It compares the first 10
checksums of each entry and cannot save a reference.

## See also

- [README: Tests](../../README.md#tests): how to build and run the unit tests.
- [SND](../formats/snd.md), [SND macros](../formats/snd-macro.md), [SNG](../formats/sng.md),
  [Speech](../formats/speech.md): the formats of the files.
