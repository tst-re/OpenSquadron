/* jconfig.vc --- jconfig.h for Microsoft Visual C++ on Windows 95 or NT. */
/* see jconfig.doc for explanations */

#define HAVE_PROTOTYPES
#define HAVE_UNSIGNED_CHAR
#define HAVE_UNSIGNED_SHORT
/* #define void char */
/* #define const */
#undef CHAR_IS_UNSIGNED
#define HAVE_STDDEF_H
#define HAVE_STDLIB_H
#undef NEED_BSD_STRINGS
#undef NEED_SYS_TYPES_H
#undef NEED_FAR_POINTERS	/* we presume a 32-bit flat memory model */
#undef NEED_SHORT_EXTERNAL_NAMES
#undef INCOMPLETE_TYPES_BROKEN

/* "boolean" is int, the jmorecfg.h default. The game's libjpeg build uses
 * int booleans: jpeg_CreateDecompress is called with structsize 464
 * (0x1D0), which is sizeof(struct jpeg_decompress_struct) with 4-byte
 * booleans, and readjpeg's 880-byte handle places its fields after it.
 *
 * rpcndr.h (pulled in by <windows.h> without WIN32_LEAN_AND_MEAN, through
 * ole2.h) declares "typedef unsigned char boolean". If it has already been
 * read, "boolean" is renamed to jpeg_boolean for this translation unit so
 * that every libjpeg declaration still sees int. If rpcndr.h is read after
 * this header, its typedef collides with the one below and the compiler
 * reports a redefinition (C2371): the two widths can never mix silently.
 */
#ifdef __RPCNDR_H__
#define boolean jpeg_boolean
#endif
typedef int boolean;
#define HAVE_BOOLEAN		/* prevent jmorecfg.h from redefining it */


#ifdef JPEG_INTERNALS

#undef RIGHT_SHIFT_IS_UNSIGNED

#endif /* JPEG_INTERNALS */

#ifdef JPEG_CJPEG_DJPEG

#define BMP_SUPPORTED		/* BMP image file format */
#define GIF_SUPPORTED		/* GIF image file format */
#define PPM_SUPPORTED		/* PBMPLUS PPM/PGM image file format */
#undef RLE_SUPPORTED		/* Utah RLE image file format */
#define TARGA_SUPPORTED		/* Targa image file format */

#define TWO_FILE_COMMANDLINE	/* optional */
#define USE_SETMODE		/* Microsoft has setmode() */
#undef NEED_SIGNAL_CATCHER
#undef DONT_USE_B_MODE
#undef PROGRESS_REPORT		/* optional */

#endif /* JPEG_CJPEG_DJPEG */
