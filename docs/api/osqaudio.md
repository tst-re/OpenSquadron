# osqaudio: sound library for tools

`osqaudio.dll` plays the songs, sound effects and speech recordings of the game's files to memory, the way the game
plays them.

Source: `src/api/osqaudio/` (header: `src/api/osqaudio/include/osqaudio.h`, the reference of every function). The
solution builds the DLL into `src/bin/<Configuration>/`; it is not part of the release zip.

The DLL holds the same [sound library](../architecture/engine/snd.md) as the game, with an output to memory. It needs no
sound device and no other part of the game, and it opens no files: the caller loads them, for example from `DATA.DAT`
([DAT/HDR](../formats/dat-hdr.md)).

## Overview

```mermaid
flowchart LR
    open[osqaudio_Open] --> load["osqaudio_LoadGroups<br/>osqaudio_LoadSpeech"]
    load --> start["osqaudio_StartSong<br/>osqaudio_StartEffect<br/>osqaudio_StartSpeech"]
    start --> render[osqaudio_Render] --> status[osqaudio_GetStatus]
    status -- still sounds --> render
    status -- stopped --> start
    status --> close[osqaudio_Close]
```

| Function | Purpose |
|----------|---------|
| `osqaudio_GetAbiVersion` | Version of the interface. |
| `osqaudio_Open`, `osqaudio_Close` | Starts the library with an output rate; stops it and frees everything. |
| `osqaudio_LoadGroups` | Loads `proj_SND`, `pool_SND`, `sdir_SND` and `samp_SND`, for songs and effects. |
| `osqaudio_LoadSpeech` | Loads the speech bank and gives the number of recordings. |
| `osqaudio_StartSong`, `osqaudio_StartEffect`, `osqaudio_StartSpeech` | Starts a sound. |
| `osqaudio_Stop` | Ends the sound. |
| `osqaudio_GetStatus` | Tells whether it still sounds and how often it has looped. |
| `osqaudio_Render` | Mixes the next blocks: 16-bit stereo, left value first. |

## Versioning and ABI

- A program calls `osqaudio_GetAbiVersion` first and uses the DLL only when the result is the `OSQAUDIO_ABI_VERSION` it
  was written for.
- The version changes when a function, a value or a described behavior changes in a way an existing program would
  notice. New functions and new error codes alone do not change it, so treat an unknown code as an error.
- The DLL is 32-bit (x86). All functions are `__cdecl`, all types have a fixed size, and no structures are passed.

## Memory

- The DLL copies every file it is given. Your memory is free again when the call returns.
- Pass the files as they are. The library reads some bytes behind `samp_SND` and behind the speech bank; the DLL adds
  them.
- Loaded files stay until `osqaudio_Close` or until other files replace them. The files of the game take about 13 MB.
- Blocks go into memory of the caller.

## Threading

There is one instance for each process, without a handle. Any thread may call, but only one at a time: the DLL has no
lock. It starts no threads. To render several sounds in parallel, use several processes.

The mixer runs with the x87 at 24-bit precision. The functions set it and restore the control word of the caller.

## Errors

Every function except `osqaudio_GetAbiVersion` returns a value of `enum osqaudio_result`, `OSQAUDIO_OK` (0) for success.

| Code | Name | Meaning |
|-----:|------|---------|
| 1 | `OSQAUDIO_ERROR_ARGUMENT` | An argument is not allowed. |
| 2 | `OSQAUDIO_ERROR_NOT_OPEN` | The library is not open. |
| 3 | `OSQAUDIO_ERROR_ALREADY_OPEN` | A second open; the first one stays as it is. |
| 4 | `OSQAUDIO_ERROR_START` | Out of memory while the library started. It is closed, and the loaded files are gone. |
| 5 | `OSQAUDIO_ERROR_RENDER` | A block was not mixed. Not expected in normal use. |
| 6 | `OSQAUDIO_ERROR_MEMORY` | No memory for a file or a speech stream. |
| 7 | `OSQAUDIO_ERROR_NOT_LOADED` | The files the sound needs are not loaded. |
| 8 | `OSQAUDIO_ERROR_NOT_FOUND` | The files hold no such group, song, effect or recording, or lack what the effect plays. |
| 9 | `OSQAUDIO_ERROR_PROJ` | `proj_SND` is refused. |
| 10 | `OSQAUDIO_ERROR_POOL` | `pool_SND` is refused. |
| 11 | `OSQAUDIO_ERROR_SAMPLES` | `sdir_SND` is refused, or its samples do not fit `samp_SND`. |
| 12 | `OSQAUDIO_ERROR_SONG` | The song is refused. |
| 13 | `OSQAUDIO_ERROR_SPEECH` | The speech bank is refused. |

When several errors apply, a function returns the first one in this order:

| Function | Order |
|----------|-------|
| `osqaudio_Open` | `ALREADY_OPEN`, `ARGUMENT`, `START` |
| `osqaudio_LoadGroups` | `NOT_OPEN`, `ARGUMENT`, `MEMORY`, `PROJ`, `POOL`, `SAMPLES`, `START` |
| `osqaudio_LoadSpeech` | `NOT_OPEN`, `ARGUMENT`, `MEMORY`, `SPEECH`, `START` |
| `osqaudio_StartSong` | `NOT_OPEN`, `START`, `ARGUMENT`, `NOT_LOADED`, `MEMORY`, `SONG`, `NOT_FOUND` |
| `osqaudio_StartEffect` | `NOT_OPEN`, `START`, `ARGUMENT`, `NOT_LOADED`, `NOT_FOUND` |
| `osqaudio_StartSpeech` | `NOT_OPEN`, `START`, `NOT_LOADED`, `NOT_FOUND`, `MEMORY` |
| `osqaudio_GetStatus` | `NOT_OPEN`, `ARGUMENT` |
| `osqaudio_Render` | `NOT_OPEN`, `ARGUMENT`, `RENDER` |

What stays after an error:

| Function | After an error other than `OSQAUDIO_ERROR_START` |
|----------|--------------------------------------------------|
| `osqaudio_LoadGroups`, `osqaudio_LoadSpeech` | Nothing has changed; the sound plays on. |
| `osqaudio_StartSong`, `osqaudio_StartEffect`, `osqaudio_StartSpeech` | Nothing plays. The files stay loaded. |

### Refused files

The DLL checks files before it uses them and refuses those that would crash or block it. The rules are in the section
"Checks" of [SND](../formats/snd.md#checks), [SND macros](../formats/snd-macro.md#checks),
[SNG](../formats/sng.md#checks) and [Speech](../formats/speech.md#checks). The parameter `problem` receives a text with
the first problem. It is for a message to the user: the wording may change.

- A file that only sounds wrong is not refused. Because of the added bytes, neither is one that lacks a few bytes at its
  end: up to 22 of `samp_SND` and up to 1024 of the speech bank.
- When the check itself has no memory, it also refuses the file, and the text says so.

## Playing a sound

One sound plays at a time. A start ends the one before and brings the library to a fixed state, so a sound is the same
every time, whatever played before. The way the frames are divided into calls of `osqaudio_Render` does not matter
either.

### Blocks and states

The library mixes in blocks of about 20 ms, the [steps](../architecture/engine/snd.md#one-step-of-the-mixer) of the
mixer; `osqaudio_Open` gives their length in frames. `osqaudio_Render` takes whole blocks only.

| State | Meaning |
|-------|---------|
| `OSQAUDIO_STATE_PLAYING` | The song, effect or recording plays. |
| `OSQAUDIO_STATE_DECAYING` | It has ended or was stopped, and the rest fades out. |
| `OSQAUDIO_STATE_STOPPED` | Nothing sounds. |

The state is that of the last mixed block. To find the end of a sound to the block, mix one block at a time and ask
after each. The length of a sound is not known before it was rendered.

Blocks after the end are not always 0. When a recording is stopped, or a note takes the voice of another one, the mixer
keeps the last value of that voice and lets it fade by 3 % for each block, to avoid a click. A negative value stops at
-33, so a small offset can stay until the next start. A program that cuts the sound at its end can fade out the last
block.

`osqaudio_Stop` ends a sound that plays as the game does. Called again, or called while the sound decays, it fades out
the voices of a song or effect within 17 ms. So these can always be ended. A recording needs no second call: it ends
within about 60 ms.

### Songs

`groupId` and `songId` are the ids of a song group and of one of its [song records](../formats/snd.md#song-records). The
song file does not name them. In the files of the game every song id belongs to one group.

- With `loop` 0 the song ends where it would loop, and its last notes fade out. Use this for one pass.
- With `loop` 1 it plays on as in the game, and `loopCount` goes up in the block where a pass begins. Such a song ends
  only with `osqaudio_Stop`.

### Effects

`groupId` is the id of an effect group; the game has one, 36. `OSQAUDIO_DEFAULT` for `volume` and `pan` takes the values
of the [effect table](../formats/snd.md#effect-table).

Many effects do not end on their own: 59 of the 147 in the game. They stay in
`OSQAUDIO_STATE_PLAYING`, and a few in `OSQAUDIO_STATE_DECAYING`. The DLL cannot tell them from long effects, so set a
time limit and then call `osqaudio_Stop`, which sends the key-off the game would send.

### Speech

The index is that of the [entry table](../formats/speech.md#bank-header). The sound begins after a silence while the
library fills its buffer: about 0.06 s for recordings with 8000 Hz and 0.12 s for those with 16000 Hz.

## Example

One pass of a song, with its decay. The other sounds differ only in the start.

```c
uint32_t blockFrames;
uint32_t state;
const char *problem;
int16_t block[2 * 880]; /* the largest block, at 44100 Hz */

if (osqaudio_GetAbiVersion() != OSQAUDIO_ABI_VERSION || osqaudio_Open(22050, &blockFrames) != OSQAUDIO_OK)
{
    return false;
}

if (osqaudio_LoadGroups(proj, projSize, pool, poolSize, sdir, sdirSize, samp, sampSize, &problem) == OSQAUDIO_OK &&
    osqaudio_StartSong(groupId, songId, song, songSize, 0, &problem) == OSQAUDIO_OK)
{
    while (osqaudio_GetStatus(&state, NULL) == OSQAUDIO_OK && state != OSQAUDIO_STATE_STOPPED &&
           osqaudio_Render(block, blockFrames) == OSQAUDIO_OK)
    {
        WriteFrames(block, blockFrames);
    }
}

osqaudio_Close();
```

## See also

- [snd](../architecture/engine/snd.md): how the sound library works.
- [snd tests](../testing/snd.md): the tests of the DLL and the comparison with the game's sound.
- [SND](../formats/snd.md), [SNG](../formats/sng.md), [Speech](../formats/speech.md): the files.
