# Data formats

This section describes the formats of the game's data files that the engine reads.

| Format | Files | Covers | Status |
|--------|-------|--------|--------|
| [DAT/HDR](dat-hdr.md) | `DATA.HDR`, `DATA.DAT` | Resource packages read by the GSYS resource manager | complete |
| [BUNDLE](bundle.md) | `BUNDLE.000`-`BUNDLE.049` | File archives read by the bundle layer of the INSANE file I/O chain | complete |
| TXT | `*.TXT` in `DATA.DAT` | Encrypted text tables | planned |
| [ZNM](znm.md) | `*.znm`, `*.gz` | gzip-compressed files, decompressed by the ZFilio layer | complete |

## See also

- [Documentation index](../README.md)
- [Glossary](../glossary.md)
