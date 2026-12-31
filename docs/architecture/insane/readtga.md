# readtga: TGA files

readtga reads `.TGA` files, the format of the menu pictures. It is one of the readers behind the READANIM service, which
picks one by the name of the file.

Source: `src/libs/insane/image/readtga/` (main header: `include/readtga/readtga.h`). Tests: `src/tests/readtga/`.

## What it reads

- Pictures with 8 bits (with a color map), 15 or 16, 24 and 32 bits for each pixel, plain or with run-length packets
  (image types 9 and above).
- All four corners as the start of the picture.
- A file whose name ends in a number of at least three digits is the first frame of an animation, the next numbers are
  its other frames.

A file that ends early gives the picture up to there, and the rest is black. There is no message for it. A file that is
shorter than its header of 18 bytes is refused with a message of the INSANE library. These messages do not go to
`OPENSQUADRON.LOG`; the menu shows them only in its debug box.

## Entry points

| Function | Purpose |
|----------|---------|
| `readtga_Open_53770D`, `readtga_GetFrame_537992`, `readtga_Close_537855` | Open, decode, close |
| `readtga_OpenAndGetFrame_538195` | All three for one file |
| `readtga_DecodeRLE_537FAF` | Run-length packets |

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The last run-length packet ends with the picture. The original writes past its bitmap. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |
| What a file that ends early leaves out is black. The original shows what lies in memory. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |
| A file without a whole header is refused with a message. The original takes the values from memory it never filled. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |
| A picture with more than 16384 pixels on a side is refused with a message. The size of its bitmap does not fit an `int`. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |

## See also

- [readjpeg](readjpeg.md)
- [FILIO](filio.md): the file service
