# readtga: TGA files

readtga reads `.TGA` files, the format of the menu pictures. It is one of the readers behind the READANIM service, which
picks one by the name of the file.

Source: `src/libs/insane/image/readtga/` (main header: `include/readtga/readtga.h`). Tests: `src/tests/readtga/`,
and `src/tests/img/` for the messages.

## What it reads

- Pictures with 8 bits (with a color map), 15 or 16, 24 and 32 bits for each pixel, plain or with run-length packets
  (image types 9 and above).
- The lower left and the upper left corner as the start of the picture. The two on the right side are not read right
  ([TGA](../../formats/menu-pictures.md#tga)).
- A file whose name ends in a number of at least three digits is the first frame of an animation, the next numbers are
  its other frames.

## Damaged files

`OPENSQUADRON.LOG` names a damaged file with the reason, `[pictures] "<file>": <reason>.`, once for each file. How the
log is kept short is described in [readjpeg](readjpeg.md#what-the-log-says).

| Reason | What happens |
|--------|--------------|
| `The file is too short` | It has no whole header of 18 bytes. It is refused. |
| `The picture is too large` | It has more than 16384 pixels on a side. It is refused. A file of another format with the name `.TGA` can give this too, because it has other data at the place of the size. |
| `The file ends too early, the rest of the picture is black` | The picture is used up to there. |

A file that is refused also gives a message of the INSANE library, which the menu shows only in its debug box. Other
values of the header are not checked, so a file of another format can also give a picture of noise or none at all,
without a message. A file that is missing is not reported.

## Entry points

| Function | Purpose |
|----------|---------|
| `readtga_Open_53770D`, `readtga_GetFrame_537992`, `readtga_Close_537855` | Open, decode, close |
| `readtga_OpenAndGetFrame_538195` | All three for one file |
| `readtga_DecodeRLE_537FAF` | Run-length packets |

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The log names a damaged file with the reason. The original has only messages of the INSANE library, and none for a file that ends early. | Port change | `src/libs/insane/image/readtga/src/readtga.c` |
| The message of the INSANE library is cut to 199 characters. The original writes past its place. | Guard | `src/libs/insane/resource/img/src/img_report.c` |
| The last run-length packet ends with the picture. The original writes past its bitmap. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |
| What a file that ends early leaves out is black. The original shows what lies in memory. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |
| A file without a whole header is refused with a message. The original takes the values from memory it never filled. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |
| A picture with more than 16384 pixels on a side is refused with a message when it is opened. The size of its bitmap does not fit an `int`. | Guard | `src/libs/insane/image/readtga/src/readtga.c` |

## See also

- [readjpeg](readjpeg.md)
- [FILIO](filio.md): the file service
