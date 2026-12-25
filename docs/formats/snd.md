# SND: audio groups

Four files hold the instruments and sound effects of the game: the audio groups (`proj_SND`), the pool of sound
objects they use (`pool_SND`), the sample directory (`sdir_SND`) and the sample data (`samp_SND`). The sound
library loads all four at startup and registers the objects of a group when the game selects it.

| Property | Value |
|----------|-------|
| File names | `proj_SND`, `pool_SND`, `sdir_SND`, `samp_SND` in directory `sound` of `DATA.DAT` ([DAT/HDR](dat-hdr.md)) |
| Byte order | little-endian |
| Read by | `src/libs/engine/audio/snd/src/snd_audiogroup.c` (`snd_InitInstrument_596DB2`, `snd_StartSongPage_59710B`), loaded by `audio_Init_45D2B0` (`src/libs/roguepc/main/audio/src/audio.c`) |
| Written by | nothing |

## Overview

An **audio group** is a set of sound objects that belong together: a **song group** holds the instruments of one
or more [songs](sng.md), an **effect group** holds sound effects. The group itself stores only ids. The objects are
in the pool and the sample directory, which all groups share.

```mermaid
flowchart LR
    subgraph proj["proj_SND"]
        group["Audio group<br/>id lists"]
        desc["Descriptor tables<br/>(song group)"]
        songs["Song records<br/>(song group)"]
        fx["Effect table<br/>(effect group)"]
    end
    subgraph pool["pool_SND"]
        macro["Macros"]
        env["Envelopes"]
        keymap["Keymaps"]
        layer["Layers"]
    end
    songs -- program key --> desc
    desc & fx -- object id --> keymap & layer & macro
    keymap --> layer & macro
    layer --> macro
    macro --> env
    macro -- sample id --> sdir["sdir_SND<br/>sample records"] -- data offset --> samp["samp_SND<br/>PCM data"]
```

- A **macro** is a small program that plays one voice: it starts a sample, sets its envelope and waits. Its
  operations are described in [SND macros](snd-macro.md).
- A **keymap** selects a macro or a layer for each key.
- A **layer** plays several macros at the same time, each for a range of keys.
- An **envelope** is a volume curve over time (attack, decay, sustain, release).
- A **sample** is a piece of PCM audio with its rate and loop. Lengths and positions inside a sample count its sample
  values.

The C types are in `src/libs/engine/audio/snd/include/snd/snd_types.h` and `snd_songpage.h`.

### Object ids

The top two bits of an object id give its type. Descriptors, effects and keymaps refer to objects by this id.

| Id | Object |
|----|--------|
| `0x0000`-`0x3FFF` | Macro |
| `0x4000`-`0x7FFF` | Keymap |
| `0x8000`-`0xBFFF` | Layer |
| `0xC000`-`0xFFFE` | Envelope |
| `0xFFFF` | None; also ends every id list |

Sample, effect, song and group ids are separate number ranges without a type.

## Audio groups (`proj_SND`)

The file is a chain of group records from offset 0. `nextOffset` leads from one record to the next, and a `u32`
`0xFFFFFFFF` in its place ends the chain.

### Group record

`snd_AudioGroup`. The offsets from `programsOffset` on are relative to byte 8 of the record, not to its start: file
offset = offset of the record + 8 + value.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `s32` | `nextOffset` | Offset of the next record, relative to this record. -1 ends the chain; the rest of the record is then missing. |
| 0x04 | `u16` | `groupId` | Group id. The game selects a group by it; effect group 36 is loaded at startup. |
| 0x06 | `u16` | `groupType` | 0 = song group, 1 = effect group. |
| 0x08 | `u32` | `programsOffset` | Id list of the macros. |
| 0x0C | `u32` | `samplesOffset` | Id list of the samples. |
| 0x10 | `u32` | `envelopesOffset` | Id list of the envelopes. |
| 0x14 | `u32` | `keymapsOffset` | Id list of the keymaps. |
| 0x18 | `u32` | `layersOffset` | Id list of the layers. |
| 0x1C | `u32` | `melodicOrEffectTableOffset` | Song group: melodic [descriptor table](#descriptor-tables). Effect group: [effect table](#effect-table). |
| 0x20 | `u32` | `drumDescTableOffset` | Song group only: drum [descriptor table](#descriptor-tables). |
| 0x24 | `u32` | `songRecordsOffset` | Song group only: [song records](#song-records). |

The record of a song group is 40 bytes long. The record of an effect group ends after 32 bytes: its last two fields
do not exist, and the first id list starts there.

### Id lists

An id list is an array of `u16` ids ended by `0xFFFF`. An empty list is the terminator alone, and several offsets may
point to the same one. The list must name every object the group reaches, also the macros a layer plays and the
samples a macro starts: the engine finds an object only after a list has registered it. Ids that the pool or the
sample directory does not hold are skipped.

The game files align each list and table to 4 bytes with one more `0xFFFF`.

### Descriptor tables

A song group has two tables that turn a program key into a sound object: the drum table serves MIDI channel 9 and
the melodic table all other channels. A table is an array of 8-byte records, `snd_AudioGroupChannelDesc`, ended by a
record with `programByte` `0xFF`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `objectId` | Macro, keymap or layer. |
| 0x02 | `u8` | `priority` | Voice priority. When all voices are in use, a new note takes the voice with the lowest priority, if that is not above its own. 0 to 40 in the game files. |
| 0x03 | `u8` | `maxVoices` | Number of voices the object may use at the same time, 1 to 255. |
| 0x04 | `u8` | `midiChan` | MIDI channel that starts with this descriptor, 0 to 15; `0xFF` = none, as in every record of the game files. |
| 0x05 | `u8` | `programByte` | Program key, 0 to 127; `0xFF` ends the table. |
| 0x06 | `u8[2]` | `reserved_06` | 0; not read. |

The terminator is a full record of `0xFF` bytes in the game files. The engine tests only its byte 5. A table may be
empty; its channels then have no sound.

### Song records

A song record holds the start settings of the 16 MIDI channels for one song. The table is an array of 132-byte
records, `snd_SongPageBlockRecord`, ended by a `u16` `0xFFFF` in place of `pageId`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `pageId` | Song id. The caller passes it with the group id and the [song file](sng.md) to `snd_StartSongPage_59710B`. |
| 0x02 | `u16` | `flags` | 0; not read. |
| 0x04 | channel [16] | `channels` | 8 bytes for each MIDI channel, next table. |

Channel entry, `snd_SongPageBlockChannelEntry`:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u8` | `channelDescIdx` | Program key, looked up in the drum table for channel 9, else in the melodic table. A key the table does not hold leaves the channel without a sound. |
| 0x01 | `u8` | `vol` | Volume (controller 7), 0 to 127. |
| 0x02 | `u8` | `pan` | Pan (controller 10), 0 = left, 64 = center, 127 = right. |
| 0x03 | `u8` | `reverb` | Reverb send (controller 91), 0 to 127. |
| 0x04 | `u8` | `chorus` | Chorus send (controller 93), 0 to 127. The engine has no chorus: it stores the value, and only a macro that selects controller 93 as a [source](snd-macro.md#controller-sources) reads it. 0 in the game files. |
| 0x05 | `u8[3]` | `reserved_05` | 0; not read. |

### Effect table

The effect table of an effect group starts with a 4-byte header, followed by `count` records of 12 bytes.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `count` | Number of effects. |
| 0x02 | `u16` | `reserved_02` | 0; not read. |
| 0x04 | effect [`count`] | | Next table. |

Effect record, `snd_SongPageRecord`:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `fxId` | Effect id the game plays the sound by. 1 to 147 in the game files. |
| 0x02 | `u16` | `macroId` | Object id: a macro or a layer. |
| 0x04 | `u8` | `maxVoices` | As in a descriptor. |
| 0x05 | `u8` | `priority` | As in a descriptor. 21 to 65 in the game files. |
| 0x06 | `u8` | `defVolume` | Volume used when the caller passes none, 0 to 127. |
| 0x07 | `u8` | `defPan` | Pan used when the caller passes none, 0 to 127. |
| 0x08 | `u8` | `key` | Key the object is played with, 0 to 127. 60 to 62 in the game files. |
| 0x09 | `u8` | `volGroup` | 0; not read from the file. The engine sets the volume group in its copy of the record. |
| 0x0A | `u16` | `reserved` | 0; not read. |

## Sound objects (`pool_SND`)

The file starts with four offsets, `snd_AudioGroupPoolHeader`, each from the start of the file.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `programSectionOffset` | Macros. |
| 0x04 | `u32` | `envelopeSectionOffset` | Envelopes and curves. |
| 0x08 | `u32` | `keymapSectionOffset` | Keymaps. |
| 0x0C | `u32` | `layerSectionOffset` | Layers. |

A section is a chain of records, each with an 8-byte prefix, `snd_AudioGroupRecord`. A `u32` `0xFFFFFFFF` in place
of `stride` ends the section; an empty section is the terminator alone.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `stride` | Size of the record in bytes, this prefix included. |
| 0x04 | `u16` | `id` | [Object id](#object-ids). |
| 0x06 | `u16` | `flag` | 0; not read. |
| 0x08 | | | The object, `stride` - 8 bytes. |

The records of a section need no order.

### Macro

A macro is an array of 8-byte operations, `snd_SoundMacroOp_t`. [SND macros](snd-macro.md) describes them. A macro
has no length field of its own: it runs until an operation ends it.

### Envelope

An envelope is 8 bytes, `snd_EnvelopePacket`. The macro operation `0x0C` applies it to the voice.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `attackTime` | Time in ms from silence to full volume. |
| 0x02 | `u16` | `decayTime` | Time in ms from full volume to the sustain level. |
| 0x04 | `u16` | `target` | Sustain level, `0x1000` = full volume. |
| 0x06 | `u16` | `releaseTime` | Time in ms from the current level to silence, once the macro releases the sample. |

A voice without an envelope starts at full volume and fades out in 40 ms when it is released.

### Curve

The envelope section can also hold curves for the macro operations `0x0D` and `0x0F`: 128 bytes, the output volume
(0 to 127) for each input volume 0 to 127. The engine reads the curve id as a single byte, so it finds a curve only
if its record has an id from 1 to 255, without the envelope type bits. The game files hold no curves. Their macros
name curves by the low byte of ids from `0xC000` up, which matches no record, so the volume stays unchanged.

### Keymap

A keymap is an array of 128 entries, one for each key, `snd_KeymapEntry`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `objectId` | Macro or layer; `0xFFFF` = the key is silent. |
| 0x02 | `s8` | `keyTranspose` | Added to the key; the result is limited to 0..127. |
| 0x03 | `u8` | `pan` | Pan position, 64 = center. The offset from 64 is added to the pan of the note. With bit 7 set the voice has no pan position: it plays with equal level and opposite phase on both sides. |
| 0x04 | `s16` | `priorityOffset` | Added to the priority; the result is limited to 0..255. |
| 0x06 | `u16` | `reserved_06` | 0; not read. |

### Layer

A layer is a `u32` entry count followed by the entries, `snd_LayerEntry`, 12 bytes each. A note starts every entry
whose key range holds its key.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `childMacroId` | Macro; `0xFFFF` = unused entry. |
| 0x02 | `u8` | `keyLow` | First key of the range. |
| 0x03 | `u8` | `keyHigh` | Last key of the range. |
| 0x04 | `s8` | `keyTranspose` | Added to the key; the result is limited to 0..127. |
| 0x05 | `u8` | `volume` | Volume scale: the note volume times `volume` / 127. |
| 0x06 | `s16` | `priorityOffset` | Added to the priority; the result is limited to 0..255. |
| 0x08 | `u8` | `pan` | As in a [keymap](#keymap). |
| 0x09 | `u8[3]` | `reserved_09` | 0; not read. |

The game files hold layers of 2 to 7 entries; the first entry of each is unused.

## Sample directory (`sdir_SND`)

The file is an array of 24-byte records without a header, ended by a `u16` `0xFFFF` in place of the id. The game
file pads the terminator to 4 bytes. The records need no order. The part from offset 0x08 on is
`snd_SampleSdirEntry` in the code.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `id` | Sample id. 1 to 179 in the game file. |
| 0x02 | `u16` | `reserved_02` | 0; not read. |
| 0x04 | `u32` | `dataOffset` | Byte offset of the sample in `samp_SND`. |
| 0x08 | `u32` | `rateAndRootKey` | Bits 0-23: sample rate in Hz. Bits 24-31: root key, the key that plays the sample at this rate. A semitone changes the rate by a factor of 2^(1/12). |
| 0x0C | `u32` | `endSampleAndFmt` | Bits 0-23: number of sample values. Bits 24-31: format, 0 = 16-bit PCM. The engine does not test the format. |
| 0x10 | `u32` | `loopStartSample` | First value of the loop. Ignored without a loop; the game file then holds `0x11`. |
| 0x14 | `u32` | `loopLength` | Length of the loop in sample values; 0 = no loop. |

## Sample data (`samp_SND`)

The file is raw data without a header. Every sample is signed 16-bit mono PCM, little-endian.

- **Loop.** The voice returns to `loopStartSample` when it reaches the loop end, `loopStartSample` + `loopLength`.
  A loop that ends before the end of the sample is left when the macro releases the sample, and the rest of the
  sample plays. A loop that ends at the end of the sample also runs through the release.
- **Values after the end.** The mixer interpolates between four values, so it reads past the end. A loop that ends at
  the end of the sample is followed by copies of the first 3 values of the loop. A sample without a loop is followed
  by at least 11 values (22 bytes) that can be read; silence avoids a click.

In the game file a sample starts on an 8-byte boundary, and 16 to 22 bytes, partly non-zero, lie between two samples.

## Example

The smallest set of files that plays a sound: song group 1 with one macro (id 1), one sample (id 1) and one song
(id 0). Program key 0 plays the macro on every melodic channel. `..` means that the bytes before it repeat.

`proj_SND`, 212 bytes:

| Offset | Bytes | Meaning |
|-------:|-------|---------|
| 0x00 | `D0 00 00 00  01 00  00 00` | Next record at 0xD0; group 1; song group. |
| 0x08 | `20 00 00 00  24 00 00 00` | Macro list at 0x28, sample list at 0x2C. |
| 0x10 | `28 00 00 00  28 00 00 00  28 00 00 00` | Envelope, keymap and layer lists at 0x30: all empty. |
| 0x1C | `2C 00 00 00  3C 00 00 00  44 00 00 00` | Melodic table at 0x34, drum table at 0x44, song records at 0x4C. |
| 0x28 | `01 00 FF FF` | Macro list: 1. |
| 0x2C | `01 00 FF FF` | Sample list: 1. |
| 0x30 | `FF FF FF FF` | The shared empty list and its padding. |
| 0x34 | `01 00  0A  10  FF  00  00 00` | Object 1, priority 10, 16 voices, no channel, program key 0. |
| 0x3C | `FF FF FF FF FF FF FF FF` | End of the melodic table. |
| 0x44 | `FF FF FF FF FF FF FF FF` | Empty drum table. |
| 0x4C | `00 00 00 00` | Song 0. |
| 0x50 | `00 7F 40 00 00 00 00 00` .. | 16 channels: program key 0, volume 127, pan 64. |
| 0xD0 | `FF FF FF FF` | End of the chain. The terminator of the song records shares these bytes. |

`pool_SND`, 64 bytes:

| Offset | Bytes | Meaning |
|-------:|-------|---------|
| 0x00 | `10 00 00 00  3C 00 00 00  3C 00 00 00  3C 00 00 00` | Macros at 0x10; the other sections at 0x3C. |
| 0x10 | `28 00 00 00  01 00  00 00` | 40-byte record, macro 1. |
| 0x18 | `10 01 00 00 00 00 00 00` | Start sample 1. |
| 0x20 | `07 01 00 00 00 00 FF FF` | Wait for the key-off. |
| 0x28 | `12 00 00 00 00 00 00 00` | Release the sample. |
| 0x30 | `00 00 00 00 00 00 00 00` | End. |
| 0x38 | `FF FF FF FF` | End of the macros. |
| 0x3C | `FF FF FF FF` | The three empty sections. |

`sdir_SND`, 28 bytes: one sample of 100 values at 22050 Hz, root key 60, loop over the values 0 to 99.

| Offset | Bytes | Meaning |
|-------:|-------|---------|
| 0x00 | `01 00 00 00  00 00 00 00` | Sample 1, data at offset 0. |
| 0x08 | `22 56 00 3C  64 00 00 00` | 22050 Hz, root key 60; 100 values, format 0. |
| 0x10 | `00 00 00 00  64 00 00 00` | Loop start 0, loop length 100. |
| 0x18 | `FF FF FF FF` | End. |

`samp_SND`: 100 values, followed by copies of the values 0 to 2 (206 bytes).

## Constraints

Valid files meet these rules.

`proj_SND`:

- Every record, list and table lies inside the file, and every list and table has its terminator. `nextOffset` leads
  forward; the chain ends with `0xFFFFFFFF`.
- Records, lists and tables start on a 4-byte boundary.
- Group ids are unique. `groupType` is 0 or 1.
- An id list holds only ids of its type. The list of envelopes also holds the ids of the curves.
- `objectId` of a descriptor is a macro, a keymap or a layer; `macroId` of an effect is a macro or a layer.
- Every object that a group reaches through descriptors, effects, keymaps, layers and macros is in the id lists of
  the group. A reference that breaks this rule is silent; the game files hold a few descriptors with missing
  layers.
- A descriptor table holds at most 128 records, with unique program keys from 0 to 127. `midiChan` is 0 to 15 or
  `0xFF`. `maxVoices` is at least 1.
- Song ids are unique in a group, and not `0xFFFF`. Program keys in song records are 0 to 127.
- Effect ids are unique. Keys, volumes and pans are 0 to 127.

`pool_SND`:

- The four sections lie inside the file and end with `0xFFFFFFFF`. The records start on a 4-byte boundary and their
  size covers the object: 8 + 8 per operation for a macro, 16 for an envelope, 136 for a curve, 1032 for a keymap,
  12 + 12 per entry for a layer.
- Ids are unique in a section and match its type; a curve has an id from 1 to 255.
- `target` of an envelope is at most `0x1000`.
- A keymap entry names a macro, a layer or nothing. A layer entry names a macro or nothing. A layer has at most
  65535 entries.
- The macros meet the [rules for macros](snd-macro.md#constraints).

`sdir_SND` and `samp_SND`:

- Sample ids are unique, and not `0xFFFF`. The format is 0. The sample rate is at least 1 and the root key 0 to 127.
- A sample has at least 1 value. Its data starts at an even offset.
- A sample without a loop has at least 11 values after its end in `samp_SND`. The last sample of the game file has
  only 8, so the engine can read 6 bytes past the end of the loaded file.
- With a loop, `loopLength` is at least 4 and `loopStartSample` + `loopLength` is at most the number of values. The
  mixer moves by up to 4 values at once; with a shorter loop its position runs away behind the sample. A loop that ends
  at the end of the sample has 3 values after it, copies of the first 3 of the loop. A loop that ends before needs the
  11 values after the end of the sample, too.

Limits of the engine, for all groups loaded at the same time: 16 groups, 1024 macros, and 256 each of samples,
envelopes, keymaps, layers and effects.

The loader checks almost none of these rules. It loads no 17th group, stops registering objects when a table is full,
and skips ids it cannot find. When two loaded groups list the same id, the first registration stays, except for effects,
where the last one wins.

## Checks

`snd_CheckProj`, `snd_CheckPool` and `snd_CheckSamples` (`src/libs/engine/audio/snd/include/snd/snd_check.h`) check the
files before the library reads them. They refuse a file that would make the library read or write outside its memory,
divide by zero or never return, and name the first problem. A file that only sounds wrong passes. The game does not call
them.

| File | Refused | Not checked |
|------|---------|-------------|
| `proj_SND` | A record, list or table outside the file or without its terminator; `nextOffset` below 32; an id from `0x4000` in a list of macros; a program key above 127; `midiChan` from 16 to 254; an effect that plays a keymap | Alignment; repeated ids; references to objects that do not exist; `groupType` above 1; `maxVoices`, volumes, pans and keys of effects |
| `pool_SND` | A section or record outside the file; `stride` below 8 or too small for the object; an envelope record with an id from 1 to 255 and less than 128 bytes; a macro that breaks the [rules for macros](snd-macro.md#checks) | Alignment; repeated ids; the type of an id; `target`; ids in keymaps and layers |
| `sdir_SND`, `samp_SND` | A missing terminator; a sample without values; a sample or the values after its end outside the data; a loop shorter than 4 values or behind the end | Alignment; repeated ids; format, rate and root key |

The size passed for `samp_SND` is the number of bytes that can be read. A program loads the file into a buffer that is
`SND_SAMPLE_PADDING` (22) bytes larger, sets these bytes to 0 and passes the size of the buffer. Without them the check
refuses the last sample of the game file.

## Open questions

- `flags` of a song record and `flag` of a pool record: always 0, never read.
- The format byte of a sample: always 0. Whether other values stood for other encodings is unknown.
- The meaning of the non-zero bytes between two samples.

## See also

- [SND macros](snd-macro.md): the operations of a macro.
- [SNG](sng.md): the songs that play the instruments of a song group.
- [Speech](speech.md): the voice recordings, which are independent of the audio groups.
- [DAT/HDR](dat-hdr.md): the resource packages that hold the files.
- [Glossary](../glossary.md): audio group, macro, keymap, sound layer, envelope, effect, song record.
