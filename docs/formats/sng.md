# SNG: songs

A SNG file holds the notes of one song: up to 64 tracks, the regions they play, a tempo table and the assignment of
tracks to MIDI channels. The sequencer of the sound library plays it with the instruments of a song group
([SND](snd.md)).

| Property | Value |
|----------|-------|
| File names | `<song>_SNG` in directory `sound` of `DATA.DAT` ([DAT/HDR](dat-hdr.md)), e.g. `title_SNG` |
| Byte order | little-endian; the [controller streams](#pitch-bend-and-mod-wheel-streams) hold big-endian values |
| Read by | `src/libs/engine/audio/snd/src/snd_songpage.c` (`snd_PageActivate_593DE0`), `src/libs/engine/audio/snd/src/snd_sequencer.c` (`snd_MixChannels_5953E5`), loaded by `audio_LoadSong_45D4B4` (`src/libs/roguepc/main/audio/src/audio.c`) |
| Written by | nothing |

## Overview

A **track** is a list of records in time order. Each record starts a **region**, a piece of music with notes and
controller changes that several tracks and records can share. A track plays one region at a time: a new region
replaces the one that plays. A track ends or jumps back to an earlier record to loop.

```mermaid
flowchart LR
    header[Header] --> tt["Track table<br/>64 offsets"] --> tr["Track records"]
    header --> rt["Region table"] --> reg["Regions"]
    header --> map["Channel map<br/>64 bytes"]
    header --> tempo["Tempo table"]
    tr -- region index --> rt
    reg --> ev["Events"]
    reg --> pb["Pitch-bend stream"]
    reg --> mw["Mod-wheel stream"]
```

All offsets are from the start of the file. The file has no magic number and does not name its instruments: the
caller passes the ids of the song group and of the [song record](snd.md#song-records) together with the file.

## Timing

Times are in ticks, 384 per quarter note. At a tempo of T beats per minute a second has T * 384 / 60 ticks.

The song has three kinds of clocks, all in ticks and all at the same speed:

- the master clock, which drives the tempo table;
- one clock for each track, which drives its records;
- one clock for each region that plays. It starts at 0 with the region, so the times of events are relative to the
  start of the region.

The sequencer runs once for each mix buffer, about every 20 ms, and handles everything that is due up to half a
buffer ahead. In each step it handles tempo changes first, then track records, notes and controllers, the two
streams, and at last the key-offs.

## Header

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `trackTableOffset` | [Track table](#track-table). |
| 0x04 | `u32` | `regionTableOffset` | [Region table](#region-table). |
| 0x08 | `u32` | `channelMapOffset` | [Channel map](#channel-map). |
| 0x0C | `u32` | `tempoTableOffset` | [Tempo table](#tempo-table). |
| 0x10 | `u32` | `initialTempo` | Tempo at the start in beats per minute. All 32 bits are the number. |
| 0x14 | `u32` | `loopStartTick` | Time the clocks are set to when a track loops, see [Loops](#loops). 0 in songs that loop to the start or not at all. |

The header has no C type; the reader accesses it by offset. The names here are the names of this document.

## Track table

64 offsets (`u32`), one for each track, to the first [track record](#track-records) of the track. 0 = the track is
not used.

## Channel map

64 bytes, the MIDI channel (0 to 15) of each track. Tracks on the same channel share its instrument and
controllers. Channel 9 takes its instruments from the drum table of the song group. The game files hold `0xFF` for
tracks that are not used.

## Track records

A track is an array of 12-byte records, ended by an end record or a loop record.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `tick` | Time of the record on the track clock. |
| 0x04 | `u8` | `program` | Program key for the MIDI channel, 0 to 127, as in a [song record](snd.md#song-records); `0xFF` = no change. |
| 0x05 | `u8` | `volume` | Volume of the MIDI channel (controller 7), 0 to 127; `0xFF` = no change. |
| 0x06 | `u16` | `reserved_06` | 0; not read. |
| 0x08 | `u16` | `regionIndex` | Region to play, `0xFFFF` = end of the track, `0xFFFE` = loop. |
| 0x0A | `s8` | `noteTranspose` | Added to the key of every note of the region; the result is limited to 0..127. |
| 0x0B | `s8` | `velocityTranspose` | Added to the velocity of every note; the result is limited to 0..127. |

A region that still plays when the track ends or loops goes on until its own end or until the next region of the
track starts. A new region cuts off the events of the old one, also those with the time of its start. Notes that
already sound are not cut off: they end after their own duration.

In a loop record the last two bytes are one field:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x0A | `u16` | `loopTarget` | Index of the record the track continues with, counted from the first record of the track. |

The engine ignores the other fields of an end or loop record except `tick`; the game files hold `0xFF` in
`program` and 0 in `volume`.

### Loops

When the clock of a track reaches a loop record, the track continues at record `loopTarget` and its clock is set to
`loopStartTick` of the header. The target record starts when the clock reaches its `tick`, so a target with a later
time than `loopStartTick` first waits for the difference.

Every track loops on its own. The first track that loops in a sequencer step also sets the master clock to
`loopStartTick` and runs the tempo table again from its start; the initial tempo is not set again. The song stays in
step if all its loop records have the same `tick`. A track that ends with an end record plays once.

## Region table

An array of `u32` offsets, one for each region. The file holds no count: the highest `regionIndex` of the track
records tells how many the reader needs. In the game files the tempo table follows the region table directly, so the
distance between the two gives the number of regions. Some regions of the game files are not used by any track.

## Region

A region starts with a 12-byte header. The events follow it.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `unk_00` | 8 in the game files; not read. |
| 0x04 | `u32` | `pitchBendOffset` | Pitch-bend stream; 0 = none. |
| 0x08 | `u32` | `modWheelOffset` | Mod-wheel stream; 0 = none. |
| 0x0C | event [] | | Events, 8 bytes each. |

### Events

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `tick` | Time from the start of the region. |
| 0x04 | `u16` | `duration` | Notes: time in ticks until the key-off. Otherwise 0. |
| 0x06 | `u8` | `data0` | Depends on the kind of the event, next table. |
| 0x07 | `u8` | `data1` | Depends on the kind of the event. |

| `data0` | `data1` | Event |
|---------|---------|-------|
| `0xFF` | `0xFF` | End of the region; the engine tests this first. `tick` still counts: the region stays active until then. |
| key, 0 to 127 | velocity, 0 to 127 | Note. Velocity 0 is a silent note, not a key-off; with duration 0 the key-off follows in the same step. |
| `0x80` + program key | 0 | Sets the sound of the MIDI channel, like `program` of a track record. |
| `0x80` + value | 1 | Stores a value from 0 to 127 as controller 130 of the channel. Only macros read it, through [source `0x81`](snd-macro.md#controller-sources). |
| `0x80` + value | `0x80` + number | Sets MIDI controller `number` (0 to 127) of the channel to the value. |

Controller 104 (`data1` = `0xE8`) is not stored: it marks a point where a prepared cross-fade to another song may
start. Its value is ignored. The game files use the controllers 7 (volume), 9, 10 (pan) and 104.

A program key that the song group does not hold leaves the sound unchanged. Notes on a channel that has no sound yet
are silent.

### Pitch-bend and mod-wheel streams

A stream is a sequence of steps, each a time difference followed by a value difference. The two bytes `80 00` at
the place of a time difference end it. A number has one or two bytes; bit 7 of the first byte tells which:

| First byte | Size | Number |
|------------|-----:|--------|
| `0x00`-`0x7F` | 1 | The byte. |
| `0x80`-`0xFF` | 2 | The low 7 bits of the first byte times 256, plus the second byte: 15 bits. |

Time differences are unsigned, in ticks from the previous step; the first counts from the start of the region. A
two-byte difference of 0 is not possible, because it is the end mark; 0 has one byte.

Value differences are added to the current value:

| Stream | Start value | One byte | Two bytes |
|--------|------------:|----------|-----------|
| Pitch bend | `0x2000` (center) | signed 7 bits, -64 to 63 | signed 15 bits |
| Mod wheel | 0 | unsigned, 0 to 127 | signed 15 bits |

The start value applies to the calculation only: a region start does not send it. The MIDI channel keeps its last
pitch bend and mod wheel until the first step of a stream sets them, so a region
with a stream should return to the center before it ends.

The value is the 14-bit MIDI value, 0 to `0x3FFF`. The pitch-bend range in semitones is set by the macro
([SND macros](snd-macro.md#pitch)).

For example, `10 05 81 00 FF 80 80 00` is a pitch-bend stream with two steps: after 16 ticks +5, after another 256
ticks -128, then the end.

## Tempo table

An array of 8-byte records, ended by a record with the tick `0xFFFFFFFF`, of which only the first 4 bytes exist.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `tick` | Time on the master clock; `0xFFFFFFFF` ends the table. |
| 0x04 | `u32` | `tempo` | New tempo in beats per minute. |

The engine reads the records in stored order and stops at the first one that is not due yet; of several records with
the same tick the last one counts. A table without records is only the terminator. The game files hold at least one
record, at tick 0, which replaces the initial tempo at once. Their tempos are 58 to 200.

## File layout

The engine follows the offsets, so the order of the parts is free. The game files store them in this order: header,
track records, track table, channel map, regions, region table, tempo table. Each region is followed by its
pitch-bend and mod-wheel streams, and zero bytes align the next part to 4 bytes.

## Example

A song with one track that plays a note on each beat, changes the tempo and loops. The song starts at 120 beats per
minute; from tick 384 the tempo is 60. The loop returns to the start at tick 768. 428 bytes; `..` stands for a last
byte that repeats:

| Offset | Bytes | Meaning |
|-------:|-------|---------|
| 0x000 | `30 00 00 00  94 01 00 00  30 01 00 00  98 01 00 00` | Track table at 0x30, region table at 0x194, channel map at 0x130, tempo table at 0x198. |
| 0x010 | `78 00 00 00  00 00 00 00` | Tempo 120, loop start 0. |
| 0x018 | `00 00 00 00  00 7F  00 00  00 00  00  00` | Record 0: tick 0, program key 0, volume 127, region 0. |
| 0x024 | `00 03 00 00  FF 00  00 00  FE FF  00 00` | Record 1: tick 768, loop to record 0. |
| 0x030 | `18 00 00 00` | Track 0 at 0x18. |
| 0x034 | `00` .. | Tracks 1 to 63: not used. |
| 0x130 | `00  FF` .. | Track 0 on MIDI channel 0, the others not used. |
| 0x170 | `08 00 00 00  00 00 00 00  00 00 00 00` | Region 0, no streams. |
| 0x17C | `00 00 00 00  C0 00  3C 64` | Tick 0: note 60, velocity 100, for 192 ticks. |
| 0x184 | `80 01 00 00  C0 00  40 64` | Tick 384: note 64. |
| 0x18C | `00 03 00 00  00 00  FF FF` | Tick 768: end of the region. |
| 0x194 | `70 01 00 00` | Region 0 at 0x170. |
| 0x198 | `00 00 00 00  78 00 00 00` | Tick 0: tempo 120. |
| 0x1A0 | `80 01 00 00  3C 00 00 00` | Tick 384: tempo 60. |
| 0x1A8 | `FF FF FF FF` | End of the tempo table. |

It plays with the song group of the example in [SND](snd.md#example).

## Constraints

A valid file meets these rules:

- The tables, the records, the regions and the streams lie inside the file. Header, tables, records and regions
  start on a 4-byte boundary; streams may start anywhere.
- Every track that is used ends with an end record or a loop record. The records of a track are sorted by `tick`.
- `regionIndex` names an entry of the region table, or is `0xFFFF` or `0xFFFE`.
- `loopTarget` is less than the index of the loop record itself.
- The `tick` of a loop record is greater than `loopStartTick` by more than the ticks of half a mix buffer. With a
  shorter loop the sequencer jumps back within the same step and never leaves it.
- The channel map holds 0 to 15 for each track that is used.
- `program` is 0 to 127 or `0xFF`, and a program key of the song group; `volume` is 0 to 127 or `0xFF`.
- Every region ends with an end event. The events are sorted by `tick`.
- `data1` is not 2 to 127 when bit 7 of `data0` is set: the engine would play it as a note.
- The velocity of a note is 0 to 127.
- The streams end with `80 00`, and their values stay within 0 to `0x3FFF`.
- Tempos are 1 to 1000. Macros divide by the tempo, and far higher values overflow to 0. The tempo table is sorted by
  `tick` and ends with `0xFFFFFFFF`.

A loop record whose `tick` differs from those of the other tracks is allowed but takes the tracks out of step. In the
game files all loop records of a song have the same `tick`.

The sequencer checks none of these rules.

## Checks

`snd_CheckSong` (`src/libs/engine/audio/snd/include/snd/snd_check.h`) checks a song before the sequencer reads it, with
the same aim as the [checks of the audio groups](snd.md#checks). It refuses:

- a table, record, region or stream outside the file or without its end;
- a `regionIndex` without an entry in the file, and a `loopTarget` that is not less than the index of the loop record;
- a loop record whose `tick` is not greater than `loopStartTick` by more than the ticks of half a mix buffer. The check
  counts with the highest tempo of the song and a buffer of 1/50 s, the longest one at any output rate: 12 ticks at
  tempo 200;
- a used track with a channel above 15, and a `program` from 128 to 254;
- a tempo of 0 or above 1000.

It does not check alignment, the order of the ticks, volumes, velocities, kinds of events, the values of the streams, or
whether the song group holds the program keys. The result covers songs up to their normal speed: a program that plays a
song faster than its tempo makes the loops shorter.

## Open questions

- `unk_00` of a region: always 8, never read. It may have been the size of an event or an offset.
- Controller 9 in the game files: MIDI does not define it, and the engine only passes it to macros.

## See also

- [SND](snd.md): song groups with the instruments and the song records.
- [SND macros](snd-macro.md): the programs that the notes start.
- [DAT/HDR](dat-hdr.md): the resource packages that hold the files.
- [Glossary](../glossary.md): song, track, region, song record, song page.
