# SND macros: voice programs

A macro is a program of 8-byte operations that controls one voice of the synthesizer: it starts a sample, sets its
envelope, volume, pan and pitch, and waits for time to pass or for the key-off. Macros are stored in the macro
section of `pool_SND` ([SND](snd.md#macro)).

| Property | Value |
|----------|-------|
| File names | Records of `pool_SND` |
| Byte order | little-endian |
| Read by | `src/libs/engine/audio/snd/src/snd_vm.c` (`snd_VmStep_59257C`) |
| Written by | nothing |

## Overview

A note or an effect starts a macro with a key, a volume and a pan. The voice runs the operations in order until one
of them waits; it continues when the wait ends. The macro ends with operation `0x00`.

This document describes the layout of the operations and the meaning of their operands. The engine updates all voices
once for each mix buffer, about every 20 ms. A wait ends in one update and the macro continues in the next one, so the
shortest wait takes two updates, about 40 ms.

A key-off does not stop the sound by itself. It ends a wait that listens for it, and the macro then releases the
sample (`0x12`) or stops it (`0x11`). A typical macro:

| Bytes | Operation |
|-------|-----------|
| `0C 01 C0 00 00 00 00 00` | Set envelope `0xC001`. |
| `10 05 00 00 00 00 00 00` | Start sample 5. |
| `07 01 00 00 00 00 FF FF` | Wait for the key-off. |
| `12 00 00 00 00 00 00 00` | Release the sample. |
| `00 00 00 00 00 00 00 00` | End. |

## Operation

`snd_SoundMacroOp_t`:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0 | `u8` | `opcode` | Bits 0-6: operation. Bit 7: ignored; 0 in the game files. |
| 1 | `u8` | `flags` | First operand byte. |
| 2 | `u16` | `imm0` | Operand bytes 2 and 3. |
| 4 | `u16` | `imm1` | Operand bytes 4 and 5. |
| 6 | `u16` | `imm2` | Operand bytes 6 and 7. |

The operands do not follow these fields in every operation. The tables below therefore name them by byte: `b1` is
byte 1, `b2:3` is the `u16` at byte 2, `b4:7` the `u32` at byte 4. Values are unsigned unless marked `s8` or `s16`.
Bytes that a table does not mention are not read; the game files leave a few of them non-zero.

### Common operands

- **Step.** The index of an operation in a macro, from 0.
- **Time.** Many operations take a time in `b6:7` and its unit in bit 0 of `b5`: 1 = milliseconds, 0 = song ticks at
  the current tempo, 384 ticks per quarter note ([SNG](sng.md#timing)).
- **Key.** 0 to 127; 60 is middle C. The operations that change the key are not limited to this range.
- **Volume.** 0 to 127. A macro starts with the volume of the note.
- **Flag operands.** An operand described as a condition is true when it is not 0, unless a bit is named.

## Flow

| Op | Name | Operands | Meaning |
|---:|------|----------|---------|
| `0x00` | End | | Ends the macro and frees the voice. A sample that was released before still fades out. One that was not plays on: to its end or, with a loop, until another note takes the voice. |
| `0x01` | Return | `b1` return | `b1` = 0: as `0x00`. Otherwise continues after the last `0x06`; without one, as `0x00`. |
| `0x02` | Split by key | `b1` key, `b2:3` macro, `b4:5` step | Goes to the macro and step if the current key is at least `b1`. |
| `0x03` | Split by volume | `b1` volume, `b2:3` macro, `b4:5` step | Goes to the macro and step if the current volume is at least `b1`. |
| `0x0A` | Split by mod wheel | `b1` value, `b2:3` macro, `b4:5` step | Goes to the macro and step if the mod wheel (0 to 127) is at least `b1`. |
| `0x13` | Split by chance | `b1` threshold, `b2:3` macro, `b4:5` step | Draws a random number from 0 to 255 and goes to the macro and step if it is at least `b1`. |
| `0x04` | Wait | see [below](#wait) | Waits for a time, the key-off or the end of the sample. |
| `0x07` | Wait ms | see [below](#wait) | As `0x04`, with the time always in milliseconds. |
| `0x05` | Loop | `b1` bit 0: stop at the key-off; `b2` bit 0: random count; `b4:5` step; `b6:7` count | Goes back to the step `count` times, then continues, so the operations in between run `count` + 1 times. `0xFFFF` is a count like any other. Random: a number from 0 to `count` - 1. A macro has one loop counter: loops cannot be nested. |
| `0x06` | Call | `b2:3` macro, `b4:5` step | Goes to the macro and step, and remembers the next operation for `0x01`. One level: a second call replaces the remembered position. Ends the voice if the macro is missing. |
| `0x28` | Set key-off trap | `b2:3` macro, `b4:5` step | At the key-off the voice leaves what it is doing and goes to the macro and step, once. |
| `0x29` | Clear key-off trap | | Removes the trap. |

The split operations and `0x28` do nothing if the macro is missing. A held sustain pedal delays the key-off for all
operations that listen for it.

### Wait

| Operand | Meaning |
|---------|---------|
| `b1` bit 0 | The key-off ends the wait. The operation does not wait at all if the voice has not started a sample or has already released it. |
| `b2` bit 0 | The time is random: 0 to time - 1. `0xFFFF` is then a limit like any other. |
| `b3` bit 0 | The end of the sample ends the wait. The operation does not wait at all if no sample plays. |
| `b5` bit 0 | Unit of the time; ignored by `0x07`. |
| `b6:7` | Time; `0xFFFF` = without limit, 0 = no wait. |

A wait for the key-off or for the end of the sample therefore has to come after `0x10`.

## Samples and envelopes

| Op | Name | Operands | Meaning |
|---:|------|----------|---------|
| `0x10` | Start sample | `b1:2` sample id, `b3` scale offset, `b4:7` offset | Starts the sample at `offset` (in samples). If `b3` is not 0, the offset is multiplied by (127 - volume) / 127, so that louder notes start earlier. An offset past the end starts at the last sample. Does nothing if the sample is missing. See the note below. |
| `0x11` | Stop sample | | Fades the sample out in 17 ms. |
| `0x12` | Release sample | | Starts the release of the envelope; a held sustain pedal delays it. |
| `0x0C` | Set envelope | `b1:2` envelope id | Uses the [envelope](snd.md#envelope) for the samples of this voice. Does nothing if the envelope is missing. |

The engine also reads bytes 5 to 7 of `0x10` as a wait time (unit in `b5` bit 0, time in `b6:7`), although they belong
to the offset. An offset below 65536 has 0 there and does not wait. A larger one makes the voice wait after the start
of the sample, unless `0x1F` has set the rate.

## Volume and pan

| Op | Name | Operands | Meaning |
|---:|------|----------|---------|
| `0x0D` | Scale volume | `b1` scale, `b2` offset, `b3` curve, `b5` use note volume | Volume = volume * `b1` / 128 + `b2`, at most 127, then mapped by the [curve](snd.md#curve). If `b5` is not 0 the calculation starts from the volume of the note, not from the current one. |
| `0x0F` | Fade volume | `b1` scale, `b2` offset, `b3` curve, `b5` bit 0, `b6:7` time | Moves the volume in a straight line to the value that `0x0D` would set. The macro goes on during the fade. |
| `0x0E` | Fade pan | `b1` start, `b2:3` time in ms, `b4` `s8` width | Sets the pan to `b1` and moves it by `width` in the time. Only `width` 0 works, which sets a fixed pan; the game files use no other. With another width the engine misses the end of the fade and the pan jumps to wrong positions. |
| `0x0B` | Pan by key | `b1` `s8` scale, `b2` center key, `b3` center pan | Pan = `b3` + (key - `b2`) * `b1` / 128, limited to 0..127. |

`curve` is an id from 1 to 255; 0 or a missing curve leaves the value unchanged.

## Pitch

The pitch operations `0x17` to `0x1A` set a key and a detune in cents (`s8`, hundredths of a semitone, -100 to 100).
`0x18`, `0x19`, `0x1A`, `0x1D` and `0x1E` then wait for the time in `b6:7`, unit in `b5` bit 0.

| Op | Name | Operands | Meaning |
|---:|------|----------|---------|
| `0x19` | Set key | `b1` key, `b2` `s8` detune, `b5`, `b6:7` time | Plays the sample at the key. |
| `0x18` | Add to key | `b1` `s8` offset, `b2` `s8` detune, `b3` from note key, `b5`, `b6:7` time | Key = current key + `b1`, or the key of the note + `b1` if `b3` is not 0. |
| `0x1A` | Last key | `b1` `s8` offset, `b2` `s8` detune, `b5`, `b6:7` time | Key = the previous key played on the MIDI channel + `b1`. |
| `0x17` | Random key | `b1` low, `b2` `s8` detune, `b3` high, `b4` random detune, `b5` relative | Key = a random key from `b1` to `b3`, or, if `b5` is not 0, from current key - `b1` to current key + `b3`. If `b4` is not 0 the detune is random, too. Does not wait. |
| `0x1F` | Set rate | `b1:2` rate in Hz | Plays the current sample and all following ones at this rate, whatever the key. A later `0x17` to `0x1A` replaces the rate. |
| `0x1B` | Portamento | `b1` mode, `b2` start, `b5` bit 0, `b6:7` time | `b1` 0 = off, 1 = on, other = controlled by MIDI controller 65. The pitch glides to a new key in the time. `b2` 1 = the note itself starts with a glide from the previous key of the channel; other = only later notes that continue the voice glide. Mode 1 also resets the voice, see below. |
| `0x1C` | Vibrato | `b1` `s8` semitones, `b2` cents, `b3` bits 0-1: use mod wheel, `b5` bit 0, `b6:7` period | Moves the pitch up and down by semitones + cents. A negative `b1` starts downward. With `b3` the mod wheel scales the depth: 64 gives the depth of the operation, 127 about twice that. Period 0 turns the vibrato off. |
| `0x1D` | Pitch sweep 1 | `b1` count, `b2:3` step in Hz, `b5` bit 0, `b6:7` time | Adds the step to the playback rate at every update of the voice; after `count` updates the sum starts again from 0. Count 0 turns the sweep off. |
| `0x1E` | Pitch sweep 2 | as `0x1D` | A second sweep, added to the first. |
| `0x33` | Pitch wheel range | `b1` up, `b2` down | Range of the pitch wheel in semitones; 2 and 2 at the start of a macro. |

A negative offset of `0x18` or `0x1A` sets the right pitch, but the engine keeps the key plus 256. A later `0x02`,
`0x0B` or relative `0x17` works with that wrong key.

`0x1B` with mode 1 clears the state of the voice: a sample start of the same update is lost, an envelope or rate set
before no longer counts for the next sample, and a key-off that has arrived is forgotten. It therefore belongs at the
start of a macro, before `0x0C`, `0x10` and `0x1F`.

## Controller sources

A voice follows MIDI controllers: channel volume, pan, pitch wheel and so on. The operations `0x40` to `0x46` replace
the source of one of these inputs, or combine up to four sources. The first operation on an input always removes the
source it started with. `0x44` and `0x45` count as one input for this rule.

| Op | Input | Source at the start |
|---:|-------|---------------------|
| `0x40` | Volume | Controller 7 |
| `0x41` | Pan | Controller 10 |
| `0x42` | Pitch wheel | Pitch wheel |
| `0x43` | Mod wheel | Controller 1 |
| `0x44` | Sustain pedal | Controller 64 |
| `0x45` | Portamento switch | Controller 65 |
| `0x46` | Reverb send | Controller 91 |

All seven have the same operands:

| Operand | Meaning |
|---------|---------|
| `b1` | Source, next table. |
| `b2:3` `s16` | Scale in percent; 100 = unchanged. A negative scale inverts a source with a center: controllers 1 and 10, `0x80` and `0x82` to `0x85`. Other sources need 0 to 12799. |
| `b4` | 0 = replace all sources of the input, 1 = add to the previous sources, 2 = multiply with them. A fifth source is ignored. |

| Source | Meaning |
|-------:|---------|
| `0x00`-`0x7F` | MIDI controller of this number. 0 to 31 include 32 to 63 as their low 7 bits, 32 to 63 give the same value as 0 to 31, 64 to 69 are switches (0 or full), and 96 to 101 are always 0. |
| `0x80` | Pitch wheel. |
| `0x81` | Value of the program event of a [song](sng.md#events). |
| `0x82`, `0x83` | Oscillator 1, 2; `0x50` sets them up. |
| `0x84` | Front-back position of a 3D sound. |
| `0x85` | Pitch factor of a 3D sound (Doppler effect). |

| Op | Name | Operands | Meaning |
|---:|------|----------|---------|
| `0x50` | Set up oscillator | `b1` index, `b2:3` period in ms | Sets the period of the sine oscillator 1 (`b1` = 0) or 2 (`b1` = 1). Period 0 stops it. |

## Voices and priority

When no voice is free, a new note takes the voice with the lowest priority; among equals, the one with the lowest
age value. The age value starts at 60000 and falls to 0 within 16 minutes, so the oldest voice has the lowest one. The
engine does not stop at 0: the value then usually goes on from about 65535.

| Op | Name | Operands | Meaning |
|---:|------|----------|---------|
| `0x36` | Set priority | `b1` priority | Priority = `b1`. |
| `0x37` | Add to priority | `b2:3` `s16` | Priority + `b2:3`, limited to 0..255. |
| `0x31` | Set age | `b2:3` value | Age value = `b2:3`. |
| `0x30` | Add to age | `b2:3` `s16` | Age value + `b2:3`, limited to 0..65535. |
| `0x38` | Set aging time | `b4:7` time in ms | The age value falls from its current value to 0 in this time and then goes on as described above; 0 = it stays. |
| `0x08` | Play macro | `b1` `s8` key offset, `b2:3` macro, `b4:5` step, `b5` maximum voices, `b6` priority | Starts another voice with the key of the note + `b1` (limited to 0..127) and the current volume and pan. `b5` counts twice: it is also the high byte of the step. |
| `0x09` | Key off macro | `b1` key, `b2:3` macro | Sends a key-off to voices that play the macro with the key `b1`. |
| `0x32` | Set flag | `b1` index, `b2` value | Sets one of 16 global flags, which the game can read. |
| `0x34` | | | No effect: the engine calls an empty function. |
| `0x35` | | | The voice follows the pitch wheel also before it starts a sample. |

`0x08` and `0x09` have limits that come from the engine, not from the format:

- `0x08` with step 0 passes 0 as the maximum number of voices. The new voice then has to replace a voice of the same
  sound, and the calling voice itself is one of them.
- `0x09` compares the key of the calling voice with the slot number of the target voice, so it reaches only some of
  the voices it names.

The game files use neither.

## Other opcodes

All other values of `opcode` (`0x14`-`0x16`, `0x20`-`0x27`, `0x2A`-`0x2F`, `0x39`-`0x3F`, `0x47`-`0x4F`, `0x51`-`0x7F`)
do nothing; the macro continues with the next operation.

The game files use 27 operations: `0x00`, `0x01`, `0x03`, `0x04`, `0x06`, `0x07`, `0x0C`-`0x12`, `0x17`-`0x19`, `0x1C`,
`0x28`, `0x30`, `0x31`, `0x33`, `0x36`-`0x38`, `0x40`, `0x42` and `0x50`. The descriptions of the others follow from
the engine's code alone.

## Constraints

Valid macros meet these rules:

- Every path through a macro ends with `0x00`, or with `0x01`; no path runs past the last operation.
- A macro and step named by `0x02`, `0x03`, `0x06`, `0x08`, `0x0A`, `0x13` or `0x28` exists, and so does the step of
  `0x05` in the macro it runs in.
- A chain of macros that leads back to its start contains an operation that waits. Without one the voice never yields
  and the engine hangs.
- Sample ids of `0x10` and envelope ids of `0x0C` exist in the lists of the group. The object of `0x0C` is an
  envelope, not a curve; the curve of `0x0D` and `0x0F` is 128 bytes long.
- A random count of `0x05` and a random time of `0x04` and `0x07` have a limit of at least 1. With 0 the engine
  divides by zero.
- The period of `0x1C` is 0 or at least 1 ms, and so is the time of `0x1B`. With a shorter time in ticks the engine
  divides by zero. 7 ticks are enough at every tempo up to 1000.
- `b1` of `0x1C` is at least -127.
- `0x0E` has a width of 0.
- The first operation of `0x40` to `0x46` on an input has `b4` = 0.
- The time of `0x38` is 0 or at least the age value / 256 in ms, 235 ms for the age value at the start. A shorter time
  overflows.
- `0x1B` with mode 1 comes before the first `0x0C`, `0x10` or `0x1F`.
- `b1` is 0 or 1 in `0x50`, 0 to 15 in `0x32` and at most `0x85` in `0x40` to `0x46`.
- Keys, volumes and pans are 0 to 127.

The engine checks none of these rules while a macro runs, except that it looks up macros, samples and envelopes and
skips the operation (`0x06`: ends the voice) when one is missing. It does not check steps.

## Checks

`snd_CheckPool` ([SND](snd.md#checks)) follows every path a voice can take through the macros, with both ways of every
condition, the return point and the key-off trap. It refuses:

- a path that runs past the last operation of its macro, and a step that does not exist;
- a macro id from `0x4000` in an operation that goes to a macro;
- a circle without a wait that is certain. A wait for the key-off or the end of a sample, a random time and the start of
  a sample do not count, because they may not wait. Neither does the end of a counted loop (`0x05`);
- a random count or time with the limit 0, and a time from 1 to 6 ticks in `0x1B` and `0x1C`;
- `b1` = -128 in `0x1C`, above 1 in `0x50` and above `0x85` in `0x40` to `0x46`, and a scale below 0 or above
  12799 of a source without a center;
- `0x08`. The new voice takes the place of a voice with the same sound, often of the calling one, and the links between
  the voices can then form a circle;
- macros with more than 262144 combinations of step, return point and trap. The game files have about 4000.

It does not check the other rules above: they change the sound, but do no harm. A key that a macro moves out of its
range gives at most the pitch of 127 semitones above or below the root key of the sample.

## Open questions

- `0x34`: what the empty function did.
- `0x28`: the game files hold 0 in `b1`. The engine ignores it; it may have selected the event of the trap.
- Whether `0x08` and `0x09` were meant to work differently; see [Voices and priority](#voices-and-priority).

## See also

- [SND](snd.md): the files that hold the macros, envelopes and samples.
- [SNG](sng.md): the events that start macros and change controllers.
- [Glossary](../glossary.md): macro, envelope, key-off.
