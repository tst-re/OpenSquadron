# readbm: BM files

readbm reads `.BM` files, the format of the menu fonts ([BM](../../formats/bm.md)). It is one of the readers behind the
READANIM service, which picks one by the name of the file, otherwise by its first bytes.

Source: `src/libs/insane/image/readbm/` (main header: `include/readbm/readbm.h`). Tests: `src/tests/readbm/`, and
`src/tests/menu_pictures/` for the sheet of letters.

## Boundaries

- Uses: the services `FILE.io`, `MEMORY.workspace` and `BITMAP.workspace`, `img` for the messages.
- Used by: `readauto`, and through it `pageres` (fonts), `sgfx` (graphics of the menu) and `scoundrel_api`.
- Not responsible for: finding the letters in the picture. `pageres` does that.

## Data flow

```mermaid
flowchart LR
    open[readbm_Open: header, size] --> frame[readbm_GetFrame]
    frame --> work[work bitmap in the format of the file] -- bitmap_BlitUp --> caller[bitmap of the caller]
    frame --> palette[palette of the caller]
```

`GetFrameInfo` tells the caller which bitmap to make. `GetFrame` converts to any other format, too. Each call goes on by
one frame. A call without a bitmap reads the palette only and does not skip the pixels, so no frame can follow it.

## Damaged files

`OPENSQUADRON.LOG` names a damaged file with the reason, `[pictures] "<file>": <reason>.`, once for each file. How the
log is kept short is described in [readjpeg](readjpeg.md#what-the-log-says).

| Reason | What happens |
|--------|--------------|
| `The file is too short` | It has no whole header and size. It is refused. |
| `Not a BM file` | The first bytes are wrong. It is refused. |
| `Its kind of color is not supported` | Color model, bits for each pixel or channels are wrong. It is refused. |
| `Its kind of compression is not supported` | The compression is not 0, 1 or 2. It is refused. |
| `Its number of frames is wrong` | It has no frame, or more than 1000. It is refused. |
| `The picture has no pixels`, `The picture is too large` | A side of a frame is 0 or has more than 16384 pixels. It is refused. |
| `The file ends too early` | Pixels or palette are not all there. Nothing of it is used, because a palette at its end is lost. |
| `The picture has no palette, it is black` | The picture is used, all its colors are black. As a font it works. |

A file that is missing is not reported.

What a refused font means depends on its place in the list, because `text_LoadFontList_55351D` loads the whole list again
for each font:

| Font | Result |
|------|--------|
| The first | No font is loaded. All texts have the small built-in letters. |
| The last | All fonts are freed again. The same. |
| Another | Only this one is missing. Its texts have the first font. |

## Entry points

| Function | Purpose |
|----------|---------|
| `readbm_Open_5384DF`, `readbm_GetFrame_538902`, `readbm_Close_538724` | Open, decode, close |
| `readbm_OpenAndGetFrame_539294` | All three for one file |
| `readbm_GetFrameInfo_538790` | Size, number of frames, format of the bitmap |
| `readbm_DecodeRLE_538EE3` | Run-length packets |
| `pageres_Open_50AC88`, `pageres_ParseFrame_50B3F3` | Sheet of letters |

## Threading

Single-threaded. Several files can be open at a time. The scan of `pageres` keeps its position in globals.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The log names a damaged file with the reason. The original has no message. | Port change | `src/libs/insane/image/readbm/src/readbm.c` |
| The header is checked when the file is opened. The original checks only the magic, and writes past its bitmap or shows what lies in memory. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| The size of each later frame is checked. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| The last run-length packet ends with the picture. The original writes past its bitmap. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| The packets have the pixel size of the file. The original takes the one of the caller's bitmap, which can be larger. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| A file that ends early is refused. The original shows what lies in memory, with pixels as the palette. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| A missing palette is black. The original leaves the palette as it is. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| The frame behind the last one is refused. The original reads it from what follows. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| A file shorter than 4 bytes is not taken for a BM file by chance. | Guard | `src/libs/insane/image/readbm/src/readbm.c` |
| Sheets with 16-bit RGB pixels can be scanned. The original writes past the room for one pixel. | Guard | `src/libs/insane/anim/pageres/src/pageres.c` |
| In the scan for letters everything outside of the sheet is line color. The original reads past the picture, and a sheet without lines can keep it busy for ever. | Guard | `src/libs/insane/anim/pageres/src/pageres.c` |

## See also

- [BM](../../formats/bm.md)
- [readtga](readtga.md), [readjpeg](readjpeg.md)
- [FILIO](filio.md): the file service
