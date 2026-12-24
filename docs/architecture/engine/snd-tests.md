# snd: tests and sound comparison

The tests of the sound library (`src/libs/engine/audio/snd/`) run it without a sound device and pin down how it sounds.
A script renders every song and speech entry of the game before and after a change and reports the differences.

| Program | Covers | Data |
|---------|--------|------|
| `test_snd` | Start, stop and changed settings, songs, effects, speech, pause, checksums of whole renders | synthetic files |
| `test_snd_modules` | Macro operations, voice allocation, registries, controllers, 3D sources, tempo, mixer, streams | synthetic values |
| `test_snd_codec` | Speech codec: decoder steps, frame parsers, stream slot | synthetic values |
| `test_snd_data` | Every song and speech entry | the player's game |

Source: `src/tests/<name without test_>/`.

## How a test runs the library

All programs except `test_snd_codec` start and stop the library through `src/tests/snd/snd_test_render.h`. The library runs as in the game, and only what lies
outside it is replaced:

```mermaid
flowchart LR
    test[Test] --> start[snd_test_Start] --> init[snd_Initialize_593C34]
    test --> block[snd_test_RenderBlock]
    block -- twice --> pump[snd_StreamFrameHook_59D622]
    block --> timer[Timer callback] --> fill[snd_MixBufferFill_59756E]
    fill --> device[Stand-in for the DirectSound device] --> block
```

- **Device.** A stand-in for DirectSound reports a play position that leaves room for one mix buffer, which the tests call
  a block, and keeps the bytes the library writes.
- **Timer.** The library mixes on a thread of its own when the device sends notifications, and from a multimedia timer
  when it does not. The stand-in sends none. The test keeps the timer callback and calls it, so nothing runs on another
  thread.
- **Speech pump.** The game calls it every 10 ms. A block lasts about 20 ms, so the test calls it twice before each block.
- **Fixed state.** The start of the library resets only some fields of the voices (`snd_Voices_7D1F80`) and leaves the
  random state (`snd_LcgState_63EC04`) as it is, so a render would depend on what played before. `snd_test_Start` clears
  the voices and sets the random state to its first value.
- **Stopping speech.** `snd_StreamShutdown_59DB7C` waits for the pump without a limit. `snd_test_StopSpeech` therefore
  closes the streams and runs the pump until they have ended before it calls that function.

The first timer callback sets the 24-bit precision of the x87, as on the mix thread of the game.

`src/tests/snd/snd_test_files.h` builds the synthetic audio groups, song and speech bank. They follow the examples in
[SND](../../formats/snd.md#example), [SNG](../../formats/sng.md#example) and [Speech](../../formats/speech.md).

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

The script builds and runs all unit tests first, then the data test in Release. The data test takes less than a minute.
A difference is reported with the time where it starts, to about a second:

```text
song 6 (c1l1_theme): different from 12.7 s on
```

A reference stays valid as long as the sound is meant to stay the same. After an intended change of the sound, save a
new one and say in the pull request which entries changed.

The reference is the port as it was, not the original game: the comparison finds changes, not old mistakes.

### What is rendered

Every entry starts from a new start of the library with the settings of the game: 22050 Hz and 20 voices, at most 16 of
them for songs and 7 for effects.

- **Songs.** One pass, about 2 seconds after the loop, then a stop and the decay. A song that ends on its own is rendered
  to its end. The song records of `proj_SND` give the group and the id, the song table of the game the file.
- **Speech.** The whole stream at full volume.

`c2l5_spc01_SNG` is not in the song table. It is rendered as song 29, a record without a file that follows the theme of
the same level. Record 23 also has no file and is left out. Sound effects are not part of the comparison.

### Reference file

A text file: a header line, then one line for each entry.

```text
<song or speech> <id> <name> <length in blocks> <checksum> <checksum> ...
```

Each checksum (FNV-1a, 32 bits) covers 50 blocks, about a second. The checksums are made from the game files, so the
reference does not belong in the repository.

A Debug build gives the same sound as a Release build but renders about ten times slower. It compares the first 10
checksums of each entry and cannot save a reference.

## See also

- [README: Tests](../../../README.md#tests): how to build and run the unit tests.
- [SND](../../formats/snd.md), [SND macros](../../formats/snd-macro.md), [SNG](../../formats/sng.md),
  [Speech](../../formats/speech.md): the formats of the files.
