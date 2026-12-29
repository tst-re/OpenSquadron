# ZNM: gzip-compressed file

A ZNM file is a standard gzip file ([RFC 1952](https://www.rfc-editor.org/rfc/rfc1952)). The ZFilio layer of the
INSANE file I/O chain ([FILIO](../architecture/insane/filio.md)) decompresses it while the game reads it, so the caller
sees the uncompressed bytes.

| Property | Value |
|----------|-------|
| File names | `*.znm` and `*.gz` (any case), as loose files or inside a [BUNDLE](bundle.md) |
| Byte order | little-endian (gzip) |
| Read by | `src/libs/insane/file/insane/src/insane_zfilio.c` (`zfilio_Open_51E1FA`, `zfilio_Read_51E460`) with the zlib 1.0.9 gzip reader in `insane_zlib.c` (`zlib_CheckHeader_521696`, `zlib_Read_521A4B`) |
| Written by | nothing |

The game data of the PC version contains no ZNM file, neither loose nor in a bundle. This document describes what
the reader accepts, from the code.

## Reader

The reader is the gzip file reader of zlib 1.0.9 (`gzio.c`), reading through the next FILIO layer. Compared with
RFC 1952:

- The compression method must be 8 (deflate) and flag bits 5-7 must be 0. The optional header fields (FEXTRA,
  FNAME, FCOMMENT, FHCRC) are skipped; the header CRC is not checked.
- The CRC-32 in the trailer is checked; the length is not.
- Concatenated members are read as one file. Bytes behind the last member are left out.
- A file with a compressed extension that does not start with `1F 8B` is read as plain data.

In a damaged or truncated file the data end where the reader notices it, and what was unpacked up to there can be read.
[FILIO](../architecture/insane/filio.md#zfilio) describes this and the other cases.

ZFilio decompresses a file when it is opened read-only (`r` or `R`, no `+`, `w` or `a`) and the text after the last `.` in its
path is a compressed extension, ignoring case: `.gz`, always, and `.znm`, which the game registers with
`zfilio_Configure_51E061`. Other opens pass to the next layer unchanged, so the engine never writes a ZNM file.

ZFilio takes the last 4 bytes of the file, the trailer length of the last member, as the uncompressed size, or 0 when they
are above `INT_MAX`; a seek from the end uses it.

## Constraints

A valid ZNM file is a gzip file with method 8, no flag bits 5-7, one member and nothing behind it. The reader checks all
but the last two rules. A file that breaks them can be read, but a seek from the end lands at the wrong position.

## See also

- [BUNDLE](bundle.md): the layer below ZFilio; a ZNM file may be stored inside a bundle.
- [FILIO](../architecture/insane/filio.md): the file I/O chain the ZFilio layer belongs to.
- `src/libs/insane/file/insane/include/insane/zfilio.h`: the ZFilio layer.
- [Formats index](README.md).
- [Glossary](../glossary.md): FILIO chain, ZFilio.
