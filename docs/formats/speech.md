# Speech: voice recordings

The file `speech` holds the voice recordings of the game: a table of offsets and one compressed stream for each
recording. The stream manager of the sound library decodes a stream while it plays.

| Property | Value |
|----------|-------|
| File names | `speech` in the root directory of `DATA.DAT` ([DAT/HDR](dat-hdr.md)) |
| Byte order | big-endian |
| Read by | `src/libs/engine/audio/snd/src/snd_stream.c` (`snd_StreamCacheFormat_59DA6A`, `snd_StreamCodecOpen_59D0B0`) and `snd_codec.c` (`codec_StreamAdvance_5BC5C7`, `codec_DecodeFrame_5BD7D3`), loaded by `speech_Startup_48AF00` (`src/libs/roguepc/main/speech/src/speech_volume.c`) |
| Written by | nothing |

## Overview

The file is loaded as a whole and stays in memory. The game plays a recording by its index in the table: the array
`speech_CueStreamIndex_5FBD10` gives the index for each speech cue, and the same index selects the subtitle in
`voice_TXT` ([TXT](txt.md)). Index 0 stands for cues without a recording.

```mermaid
flowchart LR
    count[Entry count] --> table["Entry table<br/>rate, offset"] --> s0["Stream"]
    subgraph s0["Stream"]
        header[Stream header] --> run1["Run<br/>coded frames"] --> run2["Run<br/>silence"] --> more[...]
    end
```

The codec is a linear prediction coder for speech. It splits the sound into frames of 160 samples (20 ms at 8 kHz,
10 ms at 16 kHz). A coded frame takes 260 bits, that is 13 kbit/s at 8 kHz; a frame of silence takes no bits of
its own.

## Bank header

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `entryCount` | Number of streams. |
| 0x04 | `u32` [`entryCount`] | `entries` | Bits 0-23: offset of the stream from the start of the file. Bits 24-31: sample rate, 0 = 8000 Hz, other = 16000 Hz; 0 and 1 in the game file. |

## Stream header

12 bytes at the start of every stream.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `magic` | `0x4D4F5254` (`MORT`) in the game file; not read. |
| 0x04 | `u16` | `frameCount` | Number of frames, silence included. 1 to 1387 in the game file. |
| 0x06 | `u16` | `sampleRate` | Sample rate in Hz: 8000 or 16000. The engine takes the rate from the entry table, not from here. |
| 0x08 | `u32` | `sizeInDwords` | Bits 0-23: size of the stream in units of 4 bytes, this header included. Bits 24-31: 0; ignored. |

The bits of the frames follow at offset 12 and take up the rest of the stream.

## Bit stream

The bit stream is a sequence of big-endian `u32` words. Bits are taken from each word from the lowest to the
highest. The first bit taken for a field is its lowest bit; a field that does not fit into the rest of a word
continues with the lowest bits of the next word. In other words, with the words `w[0]`, `w[1]`, ... bit `n` of the
stream is `(w[n / 32] >> (n % 32)) & 1`, and a field of `k` bits at bit `n` is the sum of bit `n + i` times 2^i.

Frames are grouped in runs. A run starts with 1 bit that gives its kind:

| First bit | Next | Run |
|----------:|------|-----|
| 0 | 7 bits `n` | `n` + 1 coded frames, 1 to 128. The frames follow, 260 bits each. |
| 1 | 4 bits `n` | `n` + 1 frames of silence, 1 to 16. Nothing follows. |

The next run starts right after the last frame of the previous one. The stream ends after `frameCount` frames, even
inside a run; the rest of the last word is 0.

### Coded frame

A coded frame holds the parameters of the filter for the whole frame, then four subframes of 40 samples.

| Field | Bits | Count | Meaning |
|-------|-----:|------:|---------|
| `lsf[0]`, `lsf[1]` | 6 | 2 | Indices of the filter coefficients 0 and 1 |
| `lsf[2]`, `lsf[3]` | 5 | 2 | Indices of the filter coefficients 2 and 3 |
| `lsf[4]`, `lsf[5]` | 4 | 2 | Indices of the filter coefficients 4 and 5 |
| `lsf[6]`, `lsf[7]` | 3 | 2 | Indices of the filter coefficients 6 and 7 |
| subframe | 56 | 4 | Next table |

Subframe:

| Field | Bits | Count | Meaning |
|-------|-----:|------:|---------|
| `lag` | 7 | 1 | Pitch period in samples, 40 to 120. Other values repeat the last valid lag, also from an earlier frame. |
| `gain` | 2 | 1 | Index of the pitch gain |
| `phase` | 2 | 1 | Position of the first pulse, 0 to 3 |
| `pulseGain` | 6 | 1 | Amplitude of the pulses |
| `pulse[0]`..`pulse[12]` | 3 | 13 | Pulses |

The code also has a decoder for frames packed into 33 bytes, `codec_DecodePackedFrame_5BD3BB`. Nothing calls it and
the file does not contain this layout.

## Decoding a frame

The arithmetic below gives the exact output of the engine. All values are signed 32-bit integers unless marked
otherwise, `>>` is an arithmetic shift (rounds down), and `s16(x)` keeps the low 16 bits of `x` as a signed number. The
product of two fixed-point numbers is always rounded the same way: `mul(a, b) = (a * b + 0x4000) >> 15`. A result that
does not fit into 32 bits keeps its low 32 bits; the game file never gets that far. Every shift in a formula rounds
on its own, so the terms must not be combined.

The decoder keeps this state between frames. A stream starts with all of it 0, except `lastLag` = 40:

| State | Type | Meaning |
|-------|------|---------|
| `history[160]` | `s16` | Excitation of the last four subframes |
| `lattice[9]` | `s32` | State of the synthesis filter |
| `previous[8]` | `s16` | Filter coefficients of the last coded frame |
| `lastLag` | `s16` | Last pitch period |
| `post` | `s16` | State of the output filter |

A frame of silence gives 160 samples of 0 and leaves the state as it is.

### Excitation

For each of the four subframes in turn:

1. **Gain of the pulses.** `pulseGain` gives an exponent `e` and a mantissa `m`:

   | `pulseGain` | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 to 63 |
   |-------------|--:|--:|--:|--:|--:|--:|--:|--:|--------:|
   | `e` | -4 | -3 | -2 | -2 | -1 | -1 | -1 | -1 | (`pulseGain` - 8) >> 3 |
   | `m` | 7 | 7 | 3 | 7 | 1 | 3 | 5 | 7 | `pulseGain` & 7 |

2. **Pulses.** For `i` = 0 to 12, with `round` = 1 << (5 - `e`), or 0 if `e` = 6:

   `value[i] = s16((mul((m << 11) + 18431, (pulse[i] << 13) - 28672) + round) >> (6 - e))`

3. **Placement.** `fixed[0..39]` is 0 except `fixed[phase + 3 * i] = value[i]` for `i` = 0 to 12.
4. **Pitch.** If `lag` is 40 to 120, `lastLag` = `lag`; otherwise `lastLag` stays. The gain `g` is entry `gain` of
   the table 3277, 11469, 21299, 32767.
5. **History.** Move `history[40..159]` to `history[0..119]`. Then for `n` = 0 to 39:

   `history[120 + n] = s16(mul(history[120 + n - lastLag], g) + fixed[n])`

After the four subframes, `history[0..159]` is the excitation of the whole frame.

### Filter coefficients

For each coefficient `k`, with the constants of the table:

`current[k] = s16(2 * mul(scale[k], ((lsf[k] - center[k]) << 10) + offset[k]))`

| `k` | `center` | `scale` | `offset` |
|----:|---------:|--------:|---------:|
| 0 | 32 | 13107 | 0 |
| 1 | 32 | 13107 | 0 |
| 2 | 16 | 13107 | -4096 |
| 3 | 16 | 13107 | 5120 |
| 4 | 8 | 19223 | -188 |
| 5 | 8 | 17476 | 3584 |
| 6 | 4 | 31454 | 682 |
| 7 | 4 | 29708 | 2288 |

The filter moves from the coefficients of the previous frame (`p`) to those of the current one (`c`) in four steps:

| Samples | Coefficient |
|---------|-------------|
| 0 to 12 | `(p >> 1) + (c >> 2) + (p >> 2)` |
| 13 to 26 | `(c >> 1) + (p >> 1)` |
| 27 to 39 | `(c >> 1) + (c >> 2) + (p >> 2)` |
| 40 to 159 | `c` |

Each coefficient `x` of a step is then expanded to a reflection coefficient `r` with the sign of `x`, where `a` is
the absolute value of `x`:

| `a` | abs(`r`) |
|-----|----------|
| less than 11059 | 2 * `a` |
| 11059 to 20069 | `a` + 11059 |
| 20070 and more | (`a` >> 2) + 26112, at most 32767 |

After the frame, `previous` = `current`.

### Synthesis filter

The excitation runs through a lattice filter with eight stages. For each sample `n`, with the reflection
coefficients `r` of its step:

```text
s = history[n]
for k = 7 down to 0:
    s = s - mul(lattice[k], r[k])
    lattice[k + 1] = lattice[k] + mul(s, r[k])
lattice[0] = s
speech[n] = s16(s)
```

### Output filter

The last filter boosts the low frequencies and doubles the volume:

```text
f = post
for n = 0 to 159:
    f = mul(28180, f) + speech[n]
    v = 2 * f
    if v < -32768:      out[n] = -32768
    else if v > 32767:  out[n] = 32767
    else:               out[n] = v with bits 0 to 2 cleared
post = s16(f)
```

`out` is the signed 16-bit mono sound of the frame.

## Playback buffer

The engine starts a recording when its playback buffer is almost full: after 12 frames at 8000 Hz and 26 frames at
16000 Hz. It does not look at `frameCount` before that. A shorter stream therefore decodes on past its end, and the
bytes that follow it can be heard. Only stream 0 of the game file is that short: a single frame of silence.

The engine first copies 1024 bytes from the start of a stream, also when the stream is shorter. For a stream near the
end of the file it then reads past the end of the loaded file, unless the memory goes on.

## Example

A bank with one stream of 16 frames of silence at 8000 Hz, 24 bytes. To play it, a program loads it into a buffer of
at least 1032 bytes (see [Playback buffer](#playback-buffer)).

| Offset | Bytes | Meaning |
|-------:|-------|---------|
| 0x00 | `00 00 00 01` | One stream. |
| 0x04 | `00 00 00 08` | 8000 Hz, offset 8. |
| 0x08 | `4D 4F 52 54` | `MORT`. |
| 0x0C | `00 10  1F 40` | 16 frames, 8000 Hz. |
| 0x10 | `00 00 00 04` | 4 words. |
| 0x14 | `00 00 00 1F` | Silence run: first bit 1, then 15 in 4 bits: 16 frames. |

The same bank with 12 coded frames has a bit stream of 1 + 7 + 12 * 260 = 3128 bits, so `sizeInDwords` is
3 + 98 = 101. Its first word ends in the bits `0001 0110`: the run header 0 and the number 11.

## Constraints

A valid file meets these rules:

- The entry table and all streams lie inside the file. Because of the 24-bit offsets every stream starts in the first
  16 MB.
- Streams start on a 4-byte boundary and do not overlap.
- `magic` is `0x4D4F5254`. `sampleRate` is 8000 or 16000 and agrees with the top byte of the table entry.
- `sizeInDwords` covers the header and all runs. The original streams fill it exactly, except for a few with one word
  of 0 at the end.
- `frameCount` is at least 1 and equals the sum of the frames of all runs.
- `lag` is 40 to 120.
- A stream has at least 12 frames at 8000 Hz and at least 26 at 16000 Hz (see [Playback buffer](#playback-buffer)).
  Stream 0 of the game file breaks this rule.
- The file has at least 1024 bytes from the start of the last stream to the end, the stream included, or the program
  that loads it uses a larger buffer. The game file meets the first condition.

The decoder checks only that the index of the stream is less than `entryCount`. It replaces a `lag` outside its range as
described above.

## Checks

`snd_CheckSpeech` (`src/libs/engine/audio/snd/include/snd/snd_check.h`) checks a bank before the stream manager reads
it, with the same aim as the [checks of the audio groups](snd.md#checks). It refuses an entry table outside the file, a
stream of which less than 1024 bytes or less than `sizeInDwords` can be read, and a `frameCount` of 0, which plays 65536
frames.

It does not check the other rules: whatever the bits of a stream say, the decoder stays inside its buffers. A stream
that is too short plays on past its end, as stream 0 of the game file does.

## Open questions

- `phase` 3 places the last pulse at the last sample of the subframe. The game file uses all four values.
- Whether bits 24-31 of `sizeInDwords` had a meaning: always 0, ignored.

## See also

- [TXT](txt.md): `voice_TXT`, the subtitles of the recordings.
- [SND](snd.md): instruments and sound effects, which are stored uncompressed.
- [DAT/HDR](dat-hdr.md): the resource packages that hold the file.
- [Glossary](../glossary.md): speech bank.
