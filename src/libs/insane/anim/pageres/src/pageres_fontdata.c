/**
 * @file pageres_fontdata.c
 * @brief The built-in default PRes font sheet (the `PRES_62DF68` .data blob).
 *
 * Binary data of the original EXE .data segment at 0x62DF68: an 18435-byte
 * PRes blob (a 640x64 paletted glyph atlas: the 0x422-byte big-endian
 * pres_header + a 17377-byte RLE pixel stream). pageres_Startup opens it as
 * the built-in fallback font through pageres_Open -> pageres_OpenPres. The
 * bytes are not stored in the repository: the application fills the array at
 * start (pageres/pageres.h).
 *
 * Extent: decoding the stream until it yields the header's unpackedSize
 * (40960 = 640*64) consumes 17377 input bytes, equal to the header's
 * packedSize (0x43E1); 0x422 + 17377 = 18435.
 */

#include "pageres/pageres.h"   /* extern declaration of PRES_62DF68 */

unsigned char PRES_62DF68[18435];
