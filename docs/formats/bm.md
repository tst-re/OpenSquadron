# BM: pictures and fonts of the menu

A BM file holds a picture with one or more frames. The menu reads its fonts from such files: each is one picture with
all letters. It is the "Std BM" format of LucasArts and has nothing in common with the BMP files of Windows.

| Property | Value |
|----------|-------|
| File names | `*.BM` inside the `BUNDLE.*` files, for example `GENERAL\FONTS\ARIAL14.BM` |
| Byte order | little-endian |
| Read by | `src/libs/insane/image/readbm/src/readbm.c` (`readbm_Open_5384DF`, `readbm_GetFrame_538902`); letters: `src/libs/insane/anim/pageres/src/pageres.c` (`pageres_ParseFrame_50B3F3`) |
| Written by | nothing |

## Overview

```mermaid
flowchart LR
    header[Header, 128 bytes] --> size[Width and height] --> pixels[Pixels of frame 1]
    pixels --> more[Width, height, pixels of the next frames] --> palette[Palette, at the end of the file]
```

Nothing in the file says where a frame or the palette begins. The reader finds a later frame behind the pixels of the
one before, and the palette by its size from the end of the file.

## Header

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[4]` | `magic` | `BM` and two spaces. |
| 0x04 | `u32` | `unk_04` | Not read. 10 in the observed data. |
| 0x08 | `u32` | `compression` | 0: plain pixels. 1 and 2: [run-length packets](#run-length-packets). |
| 0x0C | `u32` | `paletteType` | 2: palette of 256 x 3 bytes R, G, B. 3: palette of 256 x 4 bytes R, G, B, A. Other values: no palette. |
| 0x10 | `u32` | `frameCount` | Number of frames, 1 to 1000. |
| 0x14 | `u32[3]` | `reserved_14`, `reserved_18`, `reserved_1C` | Not read. 0 in the observed data. |
| 0x20 | `u32` | `colorModel` | 0: index into the palette. 1: RGB. 2: RGBA. |
| 0x24 | `u32` | `bitsPerPixel` | At most 8 for color model 0, 9 to 32 for the others. |
| 0x28 | `s32[12]` | `format` | Channels of RGB and RGBA pixels, see below. |
| 0x58 | `u8[40]` | `reserved_58` | Not read. 0 in the observed data. |

The channels in `format`:

| Offset | Names | Meaning |
|-------:|-------|---------|
| 0x28 | `rBits`, `gBits`, `bBits` | Bits of the channel, 0 to 8. |
| 0x34 | `rShift`, `gShift`, `bShift` | Place of its lowest bit in the pixel, 0 to 31. |
| 0x40 | `rLoss`, `gLoss`, `bLoss` | Bits that are missing to 8: 8 - bits. |
| 0x4C | `aBits`, `aShift`, `aLoss` | The same for alpha. Read for color model 2 only. |

## Frame

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u32` | `width` | Width in pixels, 1 to 16384. |
| 0x04 | `u32` | `height` | Height in pixels, 1 to 16384. |
| 0x08 | | | Pixels: row by row from the top, each row from the left, without padding. |

A pixel has `bitsPerPixel` / 8 bytes, rounded up. An index has one byte, also with less than 8 bits.

### Colors

| Pixels | R, G, B | A |
|--------|---------|---|
| Index | Entry of the palette | Entry of the palette, 255 for a palette of 3 bytes |
| RGB, 2 bytes, 5-5-5 (shifts 10, 5, 0) or 5-6-5 (11, 5, 0) | `channel << loss`, and the missing low bits are set: 0 gives 7 for 5 bits and 3 for 6 bits, the highest value gives 255 | 255 |
| RGB, 2 bytes, 5-6-5 with red at the low end (0, 5, 11) | `channel << loss` | 0 |
| RGB, others | `channel << loss` | 255 |
| RGBA | `channel << loss` | `channel << loss` of alpha |

`channel` is the pixel shifted right by the shift of the channel, cut to its bits. Color is not multiplied with alpha.

The table is for a pixel that is converted once to 32 bits. The menu first copies a picture with 2 bytes to a bitmap in
one of its own formats, which has no room for the low bits.

### Run-length packets

The packets follow 4 bytes with their size in bytes, which the reader skips. A packet begins with a byte `p`. Its count
is
`(p >> 1) + 1`, 1 to 128 pixels.

- Bit 0 of `p` set: one pixel follows, used `count` times.
- Bit 0 clear: `count` pixels follow.

Packets go over the end of a row. They end when the frame has all its pixels.

## Fonts

A font is a BM file with one frame, a sheet of letters. The same scan finds the pictures of the mouse pointer in a sheet
that is a [TGA file](menu-pictures.md).

### Sheet

The pixel in the upper left corner is the **line color**. Lines of this color, one pixel wide, separate the letters.

```text
LLLLLLLLLLLLL...      L  line color
LaaaLbbbLcccL...      a, b, c  letters
LaaaLbbbLcccL...      .  any other color
LaaaLbbbLcccL...
LLLLLLLLLLLLL...
LLLLLLLLLLLLL...
LdddLeeeLfffL...
LdddLeeeLfffL...
LLLLLLLLLLLLL...
```

- The first letter is at column 1 of row 1. One or more columns of line color separate two letters of a row.
- **Two** rows of line color separate two rows of letters. With one row between them every second row of letters is left
  out.
- To the right of the last line the sheet has another color than the line color, in the row above the letters too. This
  tells the scan to go on with the next row. A row that goes up to the right side ends the font.
- The width of a letter is counted along its upper side, the height along its left side, both up to the next line color.
  So these two sides must not have the line color. Inside a letter it is allowed.

### Letters

The number of a letter in the sheet is the code of its character, from 0. The text of the menu is Windows-1252 with one
byte for each character, so only the letters 0 to 255 are used. Some fonts of the game have 512: the second half is the
same alphabet in italics, and nothing shows it. The letters 0 to 31 are usually empty boxes of a few pixels.

- The width of the box is also the distance to the next letter. There is no table of widths and no kerning.
- The space is letter 32. Its box has the width of a space.
- All letters hang from the same upper side; the box of a letter can be higher than others.
- The height of a line of text is the height of letter 121 (`y`), plus one pixel. With 121 letters or fewer it is taken
  from letter 72 (`H`), with 72 or fewer from letter 32, and with 32 or fewer it is 4.
- A character without a letter is left out, without a gap.
- Codes with another meaning in a text: 9 goes to the next multiple of 20 pixels, 10 begins a new line, 13 and 254 are
  left out, and `^` begins a command (`^^` draws one).

### Color of a letter

Text does not use the colors of the sheet, only a coverage for each pixel. In a sheet with a palette the index itself is
the coverage of the pixel: 0 is transparent, 255 is the full color of the text, and the values between are the smooth
edges. A coverage of 16 or less, after the alpha of the text color, draws nothing, 240 or more the full color. So a
letter for a preview has the RGBA value (text color, index). In an RGBA sheet the coverage is the alpha of the pixel.

### Order of the fonts

The script `STARTUP.S` loads the fonts with `wor_FontLoad`. The order of these calls gives the number of a font, from 0,
which `^fNN` in a text and `fontId` of a [TEXT object](slb.md#text-text) select. There is room for nine.

## Constraints

- The header has the values of the tables above, and the file holds the header and the size of the first frame.
- The file holds all pixels of its frames and, behind them, the whole palette.
- An index needs a palette.
- All frames have the same kind of pixels. Each has a size of its own.

The reader checks the header and the first size when it opens the file, later sizes, pixels and the palette when it
reads a frame. It does not check that `loss` is 8 - bits. It refuses a file that fails a check, except for a missing
palette, which is black. The log names the file and the reason
([readbm](../architecture/insane/readbm.md#damaged-files)).

## Observed data

The game has nine BM files. All have one frame, packets of kind 1 and a palette of 4 bytes with alpha 255 or 0. Eight
are fonts or font sheets with 8-bit indexes, 640 x 40 to 800 x 800 pixels. One has RGBA pixels of 32 bits, in the order
B, G, R, A in the file. Nothing in the game uses it, and one of the fonts is not loaded either.

## Open questions

- The meaning of `unk_04`, and the difference between the compressions 1 and 2.
- The color models 3 and 4, which the original reader knows but cannot show. They are refused.

## See also

- [Pictures of the menu](menu-pictures.md): TGA and GIF files.
- [readbm](../architecture/insane/readbm.md): the reader, damaged files.
- [SLB](slb.md): the views that show texts in these fonts.
- [BUNDLE](bundle.md): the archives that hold the files.
