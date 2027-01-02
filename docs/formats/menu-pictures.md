# TGA and GIF: pictures of the menu

The pictures of the menu views are TGA files. This document says which kinds of TGA and GIF files the menu reads and how
it shows them. It does not describe the two formats themselves, which are public.

| Property | Value |
|----------|-------|
| File names | `*.TGA`, `*.GIF` inside the `BUNDLE.*` files, pictures of the views in `ROGUE\IMAGES\` |
| Byte order | little-endian |
| Read by | `src/libs/insane/image/readtga/src/readtga.c` (`readtga_GetFrame_537992`), `src/libs/insane/image/readgif/src/readgif.c` (`readgif_GetFrame_5397DE`) |
| Written by | nothing |

## Overview

A [GRAPHIC object](slb.md#graphic-grph) of a view names a file. The reader is picked by the extension of its name:
`.TGA`,
`.GIF`, `.BM` ([BM](bm.md)), `.JPG`, `.PCX`, `.FLC`, `.FLI` or `.LBM`. With another name the first bytes decide, which works for
all but TGA and JPEG. Among the original files are only TGA, BM and GIF, and
no view names a GIF.

The view names a part of the picture (`cropLeft`, `cropTop`, `cropWidth`, `cropHeight`) and the place on the screen.
When both have the same size, the part is copied as it is. Otherwise it is scaled to the place.

## Several frames

A name that ends in a number of at least three digits, such as `BIOS0004.TGA`, is the first frame of a row. The files
with the next numbers are the other frames, up to the first number that is missing. The frames of a button are its
states: normal, under the mouse, pressed ([example](../MODDING.md)). All frames have the size and format of the first
one.

## TGA

### What is read

| Property | Read | In the original files |
|----------|------|-----------------------|
| Image type | 0 to 8 as plain pixels, 9 and more as run-length packets; no other check | 2 |
| Bits for each pixel | 8 with a color map; 15 and 16; 24; 32 | 16, 24, 32 |
| First pixel (`imageDescriptor`, bits 4 and 5) | lower left (0x00), upper left (0x20) | lower left |
| Color map | entries of 15, 16, 24 or 32 bits; at most 256 are used, the first always for index 0 | none |
| Image ID | only in a file with a color map | none |
| Size | up to 16384 pixels on a side | up to 640 x 480 |

Not supported, and without a message:

- **Gray pictures** (image types 3 and 11): they have no color map, so the menu has no colors for them.
- **An image ID without a color map**: it is read as pixels, and the picture is shifted.
- A color map that does not begin with index 0.
- **The first pixel on the right side**: with lower right (0x10) the picture is upside down, with upper right (0x30) its
  upper half replaces the lower one.

What follows the pixels, such as the footer of a TGA 2.0 file, is ignored.

### Colors

| Bits | In the file | R, G, B | A |
|-----:|-------------|---------|---|
| 8 | index | Entry of the color map: 15 and 16 bits as `channel << 3`, others as in the file | 255, or from the entry with 32 bits |
| 15 | `u16`, X1 R5 G5 B5 | `channel << 3 \| 7`: 0 gives 7, 31 gives 255 | 255 |
| 16 | `u16`, X1 R5 G5 B5 | In the menu `channel << 3`: 0 gives 0, 31 gives 248. `scoundrel_media_DecodeImage` gives the value for 15 bits. | In the menu 128, otherwise 255; the highest bit of the file is ignored |
| 24 | B, G, R | as in the file | 255 |
| 32 | B, G, R, A | as in the file | as in the file, not multiplied with the color |

With all kinds but 16 bits single bytes can differ from the file by 8 when the first pixel is lower left. The copy moves
8 bytes at a time through a floating-point register, as the original does. When such a block looks like a signaling NaN,
bit 3 of its byte 6 is set.

### Transparency

An object uses the alpha of a picture with 16 or 32 bits only when its `renderFlags` have the bit 0x1000 or 0x0004, or
while it is faded. Alpha 5 or less, after the alpha of the object, draws nothing, 240 or more the full color.

`transparentColor` is the index of a transparent color. It works with the bit 0x0004, and only for pictures with 8 bits. The
loader replaces the value of the view by the first byte of the picture when it takes the size from the picture.

## GIF

- `GIF87a` and `GIF89a`, with the global color map, plain or interlaced from 5 rows on.
- Only the first picture of a file. Animations are rows of files, as for TGA.
- The size is the one of the logical screen. What the first picture does not cover keeps what was there before.
- All colors are opaque: the transparent color of a GIF89a file is ignored.
- A file with a color map of its own for the picture, or with the sort bit in the size of the global one, cannot be
  read.

The reader for GIF files does not check its data. A damaged file can crash the game
([deferred](../DEFERRED.md#d7-damaged-gif-files)).

## Constraints

- The file holds its header and all pixels.
- Width and height are at least 1, and the part that the view names lies inside the picture.
- The files of a row have the same size and format.

What the reader does with a TGA file that fails one: [readtga](../architecture/insane/readtga.md#damaged-files).

## See also

- [SLB](slb.md): the views that name the pictures.
- [BM](bm.md): the other picture format of the menu, and the sheet of letters or mouse pointers.
- [readtga](../architecture/insane/readtga.md), [readjpeg](../architecture/insane/readjpeg.md)
- [Textures, pictures and palettes](texture.md): the pictures of `DATA.DAT`.
