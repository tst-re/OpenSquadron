# readjpeg: tests of the reader for JPEG files

`test_readjpeg` tests the reader for `.JPG` files (`src/libs/insane/image/readjpeg/`), the functions that connect it to
libjpeg-turbo (`src/libs/thirdparty/ijg/src/ijg.c`) and `scoundrel_media_DecodeImage` of `scoundrel_api.dll`. How they
work is described in [readjpeg](../architecture/insane/readjpeg.md). `test_menu_pictures` tests what the menu does when a
reader cannot decode a picture, `test_img` the messages about damaged pictures in the log. The JPEG pictures of
`DATA.DAT` are tested by `test_jpeg_resource` and `test_backdrop`, see [gsys tests](gsys.md).

They need no files of the game and no JPEG encoder: `src/tests/jpeg_resource/jpeg_test_file.c` writes each picture
from blocks of one color, and `test_menu_pictures` has a reader of its own. Run them with all other tests, as described
in the [README](../../README.md).

## What the tests cover

| Subject | Tests |
|---------|-------|
| Pictures the reader takes | YCbCr, grey, RGB, progressive, with restart markers; every pixel is compared |
| Files it refuses | missing, empty, of another kind, CMYK, too large, too many scans, each kind of damaged data, a read error, cut at every length, a path that is too long |
| After a refused file | the memory, the file and the bitmap are as before, the message names the file and the reason, a good file still loads |
| The log of the game | a damaged file is named once with the reason, a good or missing one never; the list of named files, long paths and the full list in `test_img` |
| Two readers open at a time | the error of one does not reach the other |
| A picture that is opened and not decoded | its memory comes back |
| A picture in memory | `ijg_MemorySrc`, whole and cut at every length; no change to a file |
| `scoundrel_media_DecodeImage` | pictures, a missing file (`SCOUNDREL_MEDIA_ERR_OPEN`), damaged files (`SCOUNDREL_MEDIA_ERR_DECODE`) |
| Graphics and font sheets of the menu (`test_menu_pictures`) | a picture that opens but cannot be decoded is not drawn and gives its memory back |

## Memory of the library

The library takes its memory from the C runtime. The tests compare the bytes in use on the heap of the process before and
after 20 refused files. With AddressSanitizer the C runtime uses another heap, so there this comparison finds nothing;
the rest of the tests works the same.

## See also

- [readjpeg](../architecture/insane/readjpeg.md)
- [Documentation index](../README.md)
- [gsys tests](gsys.md)
