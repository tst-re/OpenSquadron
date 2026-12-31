# readjpeg: JPEG files

readjpeg reads `.JPG` files for the menu and for `scoundrel_media_DecodeImage`. It is one of the readers behind the
READANIM service, which picks one by the name of the file.

Source: `src/libs/insane/image/readjpeg/` (main header: `include/readjpeg/readjpeg.h`) and the functions that connect it
to libjpeg-turbo, `src/libs/thirdparty/ijg/src/ijg.c` (`include/ijg/ijg.h`).

## Boundaries

- Uses: libjpeg-turbo 3.2.2 (decoder only, plain C, fetched by `scripts/fetch-deps.ps1`), the services `FILE.io`,
  `MEMORY.workspace` and `BITMAP.work`, `img` for numbered files.
- Used by: `readauto`, and through it `sgfx` (graphics of the menu), `pageres` (font sheets) and `scoundrel_api`.
- Not responsible for: the JPEG pictures of `DATA.DAT`. `jpeg_decoder.c` in the same `ijg` library makes tiles of them,
  with the functions of `ijg.c` described here (see [gsys](../engine/gsys.md#differences-from-the-original)).

No JPEG file is among the original files of the game; its menu pictures are TGA files.

## Data flow

```mermaid
flowchart LR
    caller[Caller] --> reader[readjpeg_Open, readjpeg_GetFrame] --> glue[ijg functions] --> library[libjpeg-turbo]
    file[FILE.io] -- 4096 bytes at a time --> glue
    library -- error, longjmp --> glue
    glue -- 0, text in ijg_error_mgr.message --> reader
    reader -- READJPEG_ERROR_PICTURE --> caller
```

`Open` reads the header and checks size and colors. `GetFrame` decodes the picture into a work bitmap with 3 bytes for
each pixel and copies it to the bitmap of the caller. The library converts YCbCr, RGB and grey to RGB. A file whose name
ends in a number of at least three digits is the first frame of an animation, the next numbers are its other frames.

## How errors come back

libjpeg reports an error by a call that must not return. Every function in `ijg.c` sets the place to go back to itself
(`setjmp`) and returns 0, so its callers need no `setjmp`. The text of the library is then in `ijg_error_mgr.message`.
readjpeg reports it with the name of the file as a message of the INSANE library and returns `READJPEG_ERROR_PICTURE`.
These messages do not go to `OPENSQUADRON.LOG`; the menu shows them only in its debug box.

For the library, damaged data is only a warning, and it fills the rest of the picture with grey. `ijg.c` turns the
warnings that mean damaged data into errors: the file ends too early, a wrong code, too little data, a wrong restart
marker, scans in a wrong order. Other warnings, such as unused bytes between two segments, are ignored.

## Key types

| Type | Purpose |
|------|---------|
| `readjpeg_handle` | An open picture: object of the library, error manager, file, names of the frames |
| `ijg_error_mgr` | Error manager of one object, with the text of the error; must live as long as the object |

## Entry points

| Function | Purpose |
|----------|---------|
| `readjpeg_Open_536FED`, `readjpeg_GetFrame_53721C`, `readjpeg_Close_53713F` | Open, decode, close |
| `readjpeg_OpenAndGetFrame_537455` | All three for one file |
| `jpeg_InitErrorMgr_53DAF0`, `ijg_jpeg_CreateDecompress_53D0F0` | Prepare an object of the library |
| `jpeg_StdioSrc_53D90D`, `ijg_MemorySrc` | Read from the file service or from memory |
| `ijg_ReadCoefficients`, `ijg_GetCoefficientRow` | The coefficients in place of pixels |
| `ijg_jpeg_destroy_decompress_53D26A` | Free the object, in any state and more than once |

## Threading

Single-threaded. The file service and the memory service of `ijg.c` are globals. Several pictures can be open at a time.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The library is libjpeg-turbo 3.2.2 with the interface of version 6b; the original has IJG libjpeg 6b | Port change | `src/libs/thirdparty/ijg/include/ijg/ijg.h` |
| An error of the library comes back to the caller; the original prints it and ends the process | Port change | `src/libs/thirdparty/ijg/src/ijg.c` |
| Each open picture has its own error manager; the original shares one | Port change | `src/libs/thirdparty/ijg/include/ijg/ijg.h` |
| Closing a picture always gives back its memory; the original does so only after decoding | Port change | `src/libs/insane/image/readjpeg/src/readjpeg.c` |
| Damaged data is an error; the original shows the rest in grey | Guard | `src/libs/thirdparty/ijg/src/ijg.c` |
| A read error is an error; the original takes the negative result as a size | Guard | `src/libs/thirdparty/ijg/src/ijg.c` |
| At most 100 scans (`IJG_MAX_SCANS`) | Guard | `src/libs/thirdparty/ijg/src/ijg.c` |
| At most 16384 pixels on a side (`READJPEG_MAX_SIDE`) | Guard | `src/libs/insane/image/readjpeg/src/readjpeg.c` |
| RGB pictures are read and those in CMYK and others are refused; the original handles only YCbCr and grey and writes all others past the end of its bitmap | Guard | `src/libs/insane/image/readjpeg/src/readjpeg.c` |
| A path of 200 characters or more is refused; the original writes past its buffer | Guard | `src/libs/insane/image/readjpeg/src/readjpeg.c` |
| A picture that opens but cannot be decoded is not drawn and not used as a font sheet; the original uses the bitmap that was never filled | Guard | `src/libs/fett/sgfx/src/sgfx.c`, `src/libs/insane/anim/pageres/src/pageres.c` |

## See also

- [readjpeg tests](../../testing/readjpeg.md)
- [FILIO](filio.md): the file service
