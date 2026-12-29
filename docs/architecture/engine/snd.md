# snd: sound library

The sound library plays the music, the sound effects and the speech of the game: it runs songs and voice programs,
decodes speech and mixes everything into one stereo stream.

Source: `src/libs/engine/audio/snd/` (main header: `src/libs/engine/audio/snd/include/snd/snd.h`), and its DirectSound
output in `src/libs/engine/audio/snd_dsound/`.

The formats of its files are described in [SND](../../formats/snd.md), [SND macros](../../formats/snd-macro.md),
[SNG](../../formats/sng.md) and [Speech](../../formats/speech.md). This document describes what happens to them in
memory.

## Boundaries

- Uses: an output, a table of functions that takes the mixed sound (`snd_output` in `snd/snd_output.h`); semaphores and
  the performance counter of Windows. Nothing else of the engine.
- `snd_dsound` uses: `snd`, DirectSound, the multimedia timer, and the 10 ms hook of the HAL library
  (`hal_RegisterHook_57C700`).
- Used by: the program start and the sound settings (`src/app/OpenSquadron/main.c`), the audio module of the game, which
  loads groups and songs (`src/libs/roguepc/main/audio/`), the speech module (`src/libs/roguepc/main/speech/`), all code
  that starts an effect, and the DLL for tools ([osqaudio](../../api/osqaudio.md)).
- Not responsible for: loading files. The caller loads them and keeps them in memory while the library uses them.

## Data flow

```mermaid
flowchart LR
    song[Song] --> seq[Sequencer] -- note, key-off --> voices[Voices and macros]
    effect[Effect id] --> voices
    source[3D source] --> voices
    voices -- sample, pitch, volume --> channels[Mixer channels]
    bank[Speech bank] --> pump[Speech pump] -- PCM ring --> channels
    channels --> mix[Mix] --> output[Output]
```

A **voice** and a **mixer channel** share a number: voice 5 plays on channel 5. The voice is the program side, a macro
with its key, volume, pan and pitch. The channel is the sound side, a sample with its position, envelope and level. A
macro can end while its channel still sounds, and a channel can end while the macro goes on.

### One step of the mixer

The library works in steps of `snd_TicksPerBuffer_7CCBCC` frames, the output rate / 50 rounded down to a multiple of
16: 208 frames at 11025 Hz, 432 at 22050 Hz and 880 at 44100 Hz, each about 20 ms. Nothing changes within a step.
`snd_MixBufferFill_59756E` updates the 3D sources, asks the output for a buffer and fills it step by step:

1. `snd_StreamRingsPreMix_599FBB` prepares the PCM rings of the speech streams.
2. `snd_MixChannels_5953E5` runs the sequencer: it starts and ends the notes of all songs that are due.
3. `snd_SynthTick_591484` goes through the voices: it runs the macro of each, moves its volume, pan and pitch, and sets
   its channel. The fades of the volume groups move last, so a new fade is heard from the next step on.
4. `snd_WriteMixOutput_59A230` mixes the channels into the buffer.
5. `snd_StreamRingsPostMix_599DF6` tells the speech streams how much of their rings was played.

## Key types

| Type | Purpose |
|------|---------|
| `snd_output` | The functions of an output: open, reopen, release and close, get and hand over a buffer, start and stop the speech pump. |
| `snd_AudioGroup` | A group of `proj_SND`. The registries keep pointers into the files, not copies. |
| `snd_SongPage` | A song that plays; 8 slots, named by a page handle. |
| `snd_Voice` | A voice; 64 slots, of which the game uses 20. |
| `snd_VidRecord` | Handle of a note or effect. The voices of a layer form a chain behind one handle. |
| `snd_CcRamps` | A volume group with its fade; 32 slots. |
| `snd_StreamSlot` | A speech stream with the state of its decoder; 8 slots. |
| `snd_3dSource`, `snd_Listener` | A sound source and a listener in space; they belong to the caller. |

## Entry points

| Function | Purpose |
|----------|---------|
| `snd_SetOutput` | Sets the output, before the start. |
| `snd_Initialize_593C34`, `snd_ShutdownFull_593D46` | Start and stop, with the device. |
| `snd_ShutdownKeepDevice_593D7B`, `snd_Startup_593CC1` | Stop and start with other settings while the device stays open. |
| `snd_InitInstrument_596DB2`, `snd_UninitInstrument_596F38` | Registers a group; removes the last one. |
| `snd_StartSongPageLocked_597258`, `snd_SongPageStopLocked_594A6A` | Starts and stops a song. |
| `snd_PageSetVolumeLocked_594EE1`, `snd_PageCrossFadeLocked_59538D` | Fades a song; changes to another one. |
| `snd_KeyOnPageLocked_58EE59`, `snd_BroadcastKeyOffLocked_58F878` | Starts an effect; sends its key-off. |
| `snd_SetupSource_58A73B`, `snd_StopSource_58ADA8` | Starts and stops an effect at a place in space. |
| `snd_StreamInit_59DAAF`, `snd_StreamCacheFormat_59DA6A`, `snd_StreamShutdown_59DB7C` | Starts the speech streams, sets the speech bank, stops the streams. |
| `snd_StreamCodecOpen_59D0B0`, `snd_StreamCodecClose_59D3FA`, `snd_IsSoundActive_59D527` | Starts and ends a stream; tells whether it still plays. |
| `snd_StopAll_592E45`, `snd_PollMixer_593788` | Fades out all channels; tells whether all of them are silent. |
| `snd_MixBufferFill_59756E` | Mixes; called by the output. |
| `snd_CheckProj` and the others of `snd/snd_check.h` | Check the files of a tool before the library reads them. The game does not call them. |

## Lifecycle

- **Init.** The game sets the output, also when the sound is disabled, because the speech streams start their pump
  through it. Then `snd_Initialize_593C34` opens the output, allocates the mix buffers and resets the state. The audio
  module loads the four group files and registers effect group 36.
- **Level or screen.** The caller registers the song group, loads the song and starts it. It also starts the speech
  streams with the speech bank, and stops them at the end.
- **Settings.** `snd_ShutdownKeepDevice_593D7B` and `snd_Startup_593CC1` start the library again on the open device. All
  registered groups are lost, and the caller registers them again.
- **Shutdown.** `snd_ShutdownFull_593D46` closes the output, then the mixer lock and the mix buffers. The files stay
  with the caller. The speech streams have a shutdown of their own, which comes first.

The start does not reset everything. A program that wants the same sound from every start resets these itself, as the
tests and `osqaudio.dll` do:

| State | After a start |
|-------|---------------|
| `snd_Voices_7D1F80` | Some fields only; the others are as the last sound left them. |
| `snd_SongPagePool_7C3BE0` | `tempoDeltaHalf` of the song that had the slot before. The first step of a song uses it to look for tempo changes. |
| `snd_LcgState_63EC04` | The random numbers of the macros go on. |
| `snd_CcRamps_7D7E80` | The second fade of a volume group (`auxTarget`, `auxSlope`, `auxStep`) goes on. |
| `snd_PageIdTableCount_7CCBC4` | The effects of the groups that were registered before stay in the table, without their macros. |

## Groups and registries

`snd_InitInstrument_596DB2` finds a group by its id and enters its macros, samples, envelopes, keymaps, layers and
effects into sorted tables, where the library finds them by id. An object that is in the table already stays as it is;
only an effect is replaced. Up to 16 groups can be registered.

`snd_UninitInstrument_596F38` always removes the last group, with every id it lists. An id that an earlier group lists
too is then gone for both. A song group and the effect group of the game can share ids this way, so the order matters.

## Voices

`snd_KeyOnRouter_58EA44` turns an object id into voices: a macro gives one, a layer one for each entry with the key,
and a keymap selects one of the two. `snd_PickVictimVoice_58DB01` chooses the voice. A new note takes the place of
another one when its object has reached its own number of voices, when all voices for songs (16) or for effects (7) are
in use, or when no voice is free. The one with the lowest priority goes, then the oldest. A note with a lower priority
than that is not played.

A voice begins the next time the voices run: a note of a song in the same step, an effect in the next one.
`snd_VmStep_59257C` runs its macro until an operation waits.

An effect loops when its macro waits for the key-off, or when the macro ends without a release of a looped sample.
The effect then plays until the caller ends it. In the game 59 of the 147 effects do.

### Volume

The level of a voice is the product of its own volume, the volume of its controllers, the volume of a master group (21
or 22), the volume of its own **volume group**, and a second fade of that group, which `snd_AuxRampSetLocked_593722`
moves. The game uses the second fade to lower music and effects while a recording plays. The groups:

| Volume group | Applies to | After the start |
|-------------:|------------|-----------------|
| 21 | All songs | Full |
| 22 | All effects | Full |
| 23-30 | The song in page slot 0-7 | 0 |
| 31 | Effects, unless `snd_SetSongPageProgram_58EEBC` gave the effect another group | 0 |

A song or effect is therefore silent until the caller sets its group. `snd_SendCommand_5933DA` fades one group, or a
class of groups: `0xFD` all songs, `0xFE` the effects in group 31. Speech has its own volume and no group.

## Songs

A song plays in a page slot. The page keeps the clocks and the position of each track, so the song file does not change
and one file can play in several slots.

- **Loop.** A loop record sets the track back and `snd_PageGetLoopCount_594668` counts one more. After
  `snd_PageSetLoop_594AC8` with 0 the tracks end at that place instead.
- **End.** A page ends in the step in which no track, no region and no note is left. Its handle is invalid from then on
  (`snd_IsPageHandleValid_59471A`). Notes that were released still fade out.
- **Stop.** `snd_SongPageStopLocked_594A6A` fades the notes of the song that still belong to a macro in 17 ms. Notes
  whose macro has ended fade out with their own release.

## Speech

The speech pump `snd_StreamFrameHook_59D622` moves all streams on. The output calls it every 10 ms. It decodes up to two
frames for each stream into a ring of about 0.27 s, and the mixer plays the ring as a looped sample on a voice that is
reserved for the stream.

```mermaid
stateDiagram-v2
    [*] --> Filling: snd_StreamCodecOpen_59D0B0
    Filling --> Playing: ring almost full
    Playing --> Ending: last frame played, or snd_StreamCodecClose_59D3FA
    Filling --> [*]: snd_StreamCodecClose_59D3FA
    Ending --> [*]: 5 calls of the pump
```

A stream therefore starts with a short silence, and it ends only while the pump runs. `snd_StreamShutdown_59DB7C` waits
for that without a limit.

## Threading

| Thread | Calls |
|--------|-------|
| Game thread | Start and stop, groups, songs, effects, speech streams. |
| Mix thread of the output | `snd_MixBufferFill_59756E`, and with it sequencer, macros and mixer. |
| Timer of the HAL library | The speech pump. |

- **Mixer lock.** `snd_LockMixer_598530` takes `snd_MixSemaphore_6E195C` and counts nested calls. The output takes the
  semaphore itself. Where a function has two forms, the one with `Locked` in the name takes the lock and the other
  expects that the caller holds it. Functions with a single form differ; their headers say what they do.
- **Speech lock.** `snd_StreamSemaphore_702AE8` protects the streams between the game thread and the pump. The order is
  first the speech lock, then the mixer lock.
- **x87 precision.** The mixer runs with 24-bit precision. `snd_ResetFPU_5977CC` sets it, once on each thread that
  mixes.

A program without threads can do everything on one: it calls the pump twice before each step and then
`snd_MixBufferFill_59756E`. The tests and `osqaudio.dll` work this way.

## The DirectSound output

`snd_DSoundOutput` (`src/libs/engine/audio/snd_dsound/`) opens the first device that works and plays a looping secondary
buffer of 2 seconds. It mixes 340 ms ahead of the play position, into a staging buffer that it copies to the device; a
sound is heard that much later than it starts. The trigger is a thread that waits for notifications of the buffer or,
when the device has none, a multimedia timer with a period of 40 ms.

While the game is not the active application, `snd_OutputPaused_6E1964` is set: the output stops the buffer and mixes
nothing, so all sounds go on later from where they were.

## Invariants and pitfalls

- `snd_StopAll_592E45` also ends the channel of a speech stream. Unless the stream is closed too, it then never ends,
  because nothing plays its ring any more.
- The files must stay in memory, unchanged, as long as their groups are registered or their songs and streams play.
- The library checks almost nothing in its files. Damaged ones make it read and write outside its memory;
  `snd/snd_check.h` has the checks for programs that load files from elsewhere.
- `snd_SetOutput` works only while the library and the speech streams are stopped.
- The count of the mixer lock is one variable for all threads. The speech pump uses it too, when it starts and ends the
  channel of a stream, so while the game thread holds the lock the pump enters without waiting.
- When a sounding voice is replaced or a stream ends, its last value stays in the output and fades by 3 % for each step.
  A negative one stops at -33.
- Taking the speech lock while holding the mixer lock can block both threads.
- The mixer reads values behind the end of a sample, see [sample data](../../formats/snd.md#sample-data-samp_snd).

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The device is behind the table `snd_output`. The original calls DirectSound directly. | Port change | `src/libs/engine/audio/snd/src/snd_output.c`, `snd_api.c`, `snd_stream.c` |
| Sound is always mixed with 16-bit buffers. The original has a second mixer with float buffers for a CPU without MMX and for the lower sound levels ([DEFERRED](../../DEFERRED.md)). | Port change | `src/libs/engine/audio/snd/src/snd_mmx.c` (`snd_AllocMmxRingBuffers_59AB6C`) |
| One mixer lock as long as the output is open. The original makes a new one for every changed setting and loses the old one. | Port change | `src/libs/engine/audio/snd/src/snd_output.c` (`snd_PrepareOutput`) |
| The library clears the pause before it opens the output. The original does it when it sets up the timer. | Port change | `src/libs/engine/audio/snd/src/snd_output.c` (`snd_PrepareOutput`) |
| The output mixes 340 ms ahead on every Windows. The original mixes 680 ms ahead on Windows NT, in a buffer of 8 seconds. | Port change | `src/libs/engine/audio/snd_dsound/src/snd_dsound.c` (`snd_NegotiateFormat_597BD2`) |
| The staging buffer is freed when the settings change. | Port change | `src/libs/engine/audio/snd_dsound/src/snd_dsound.c` (`snd_ReleaseSecondaryBuffer_5981ED`) |
| Without an output the start returns an error and speech streams do not play. | Guard | `src/libs/engine/audio/snd/src/snd_output.c`, `snd_stream.c` |
| The mixer does not run any more while the settings change. | Guard | `src/libs/engine/audio/snd/src/snd_output.c` (`snd_LightShutdown_598521`) |
| A song without data does not start. The original reads through the NULL pointer. | Guard | `src/libs/engine/audio/snd/src/snd_audiogroup.c` (`snd_StartSongPage_59710B`) |
| A 17th group is not registered. | Guard | `src/libs/engine/audio/snd/src/snd_audiogroup.c` (`snd_InitInstrument_596DB2`) |
| A key more than 127 semitones away from the root key of the sample is limited before the pitch tables are read. | Guard | `src/libs/engine/audio/snd/src/snd_pitch.c` |
| A note that continues a voice does not link voices without a handle or into a circle. | Guard | `src/libs/engine/audio/snd/src/snd_voice.c` (`snd_RestartChannelToNote_58E15E`) |
| Checks of the files, for tools only. | Guard | `src/libs/engine/audio/snd/src/snd_check.c`, `snd_check_macro.c` |

## See also

- [snd tests](../../testing/snd.md): how the library is tested and how the sound is compared before and after a change.
- [osqaudio](../../api/osqaudio.md): the library as a DLL for tools.
- [SND](../../formats/snd.md), [SND macros](../../formats/snd-macro.md), [SNG](../../formats/sng.md),
  [Speech](../../formats/speech.md): the formats of the files.
- [engine index](README.md)
