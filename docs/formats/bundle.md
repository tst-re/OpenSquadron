# BUNDLE: file archive of the INSANE file layer

A `BUNDLE.nnn` file holds a set of game files under their paths. The bundle layer of the INSANE file I/O chain
([FILIO](../architecture/insane/filio.md)) reads the directories of all bundles at start and serves a file from a bundle
when the game opens it for reading; a file that no bundle holds is opened from the disk.

| Property | Value |
|----------|-------|
| File names | `BUNDLE.000` to `BUNDLE.049` (`BUNDLE.%03d`, set by `bundle_SetConfig_51E765`), in the game directory |
| Byte order | Chunk ids and lengths big-endian; all other fields little-endian |
| Read by | `src/libs/insane/file/insane/src/insane_bundle.c` (`bundle_Startup_51E8EB`, `bundle_GetFullPath`, `bundle_Open_51ED88`, `bundle_HashFilename_51F621`, `bundle_Read_51F725`, `bundle_FindLastDataBundle_51EC8A`, `bundle_ReopenFile_51FA04`) |
| Written by | nothing |

## Overview

A bundle is a chunk file in the style of IFF: every chunk starts with a four-character id and a 32-bit big-endian
length. The outer chunk `BUND` holds two chunks: `BNHD`, the directory, and `BNDT`, the file data. The directory has
a fixed header, a hash table and an array of 252-byte entries. Each entry holds a file's path (obfuscated with XOR),
its length and its offset inside `BNDT`.

| File offset | Size | Region |
|------------:|-----:|--------|
| 0x00 | 8 | `BUND` chunk header |
| 0x08 | 8 | `BNHD` chunk header |
| 0x10 | 0x22 | [Directory header](#directory-header) |
| 0x32 | 2 x `slotCount` | [Hash table](#hash-table) |
| 0x32 + 2 x `slotCount` | 252 x `entryCount` | [Entries](#entry) |
| 0x10 + `bnhdLength` | 8 | `BNDT` chunk header |
| `bnhdLength` + 24 | rest of the file | [File data](#file-data) |

The hash table points to entries, and each entry points to its data in `BNDT`.

The engine keeps the `BNHD` chunk of every bundle in memory and opens the bundle file again only to read file data.

## Chunk headers

The file starts with a 16-byte prologue: the header of the `BUND` chunk and the header of the `BNHD` chunk inside
it. The C type is `struct bundle_chunk_prologue` in `src/libs/insane/file/insane/include/insane/bundle.h`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[4]` | `bundId` | `BUND`. The reader compares it as the big-endian value `0x42554E44`. |
| 0x04 | `u32` BE | `bundLength` | Length of the `BUND` payload: file size - 8. Not checked by `bundle_Startup_51E8EB`; see [Variants](#variants). |
| 0x08 | `char[4]` | `bnhdId` | `BNHD`. Not checked. |
| 0x0C | `u32` BE | `bnhdLength` | Length of the `BNHD` payload in bytes. |

The `BNDT` chunk follows the `BNHD` payload at file offset `0x10 + bnhdLength`:

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[4]` | - | `BNDT`. Not read. |
| 0x04 | `u32` BE | - | Length of the `BNDT` payload. Not read. In the observed data the chunk ends at the end of the file. |

The `BNDT` payload starts at file offset `bnhdLength + 24` (`baseOffset` in `struct bundle_header`). Chunk lengths
are not padded: the observed `bnhdLength` values are not multiples of 2 or 4.

## Directory header

The `BNHD` payload starts with a 0x22-byte header. Its fields are little-endian and unaligned. The C type is
`struct bundle_raw_header` in `bundle.h`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u8` | `hashMode` | Selects the filename hash: 0 = sum, any other value = rolling hash (see [Name hash](#name-hash)). Only the first bundle's value is used, for all bundles. `0x0C` in the observed data. |
| 0x01 | `u8[5]` | `reserved_01` | Reserved. Not read. 0 in the observed data. |
| 0x06 | `s32` | `slotCount` | Number of hash table slots. The reader masks hashes with `slotCount - 1` as a 16-bit value, so it must be a power of two up to 0x10000. `0x8000` in the observed data. |
| 0x0A | `s32` | `entryCount` | Number of entries. 10 to 124 in the observed data. |
| 0x0E | `char` | `xorKey` | Key of the name obfuscation. `0xAA` in the observed data. |
| 0x0F | `u8[19]` | `reserved_0F` | Reserved. Not read. 0 in the observed data. |

The hash table follows at payload offset 0x22 and the entries after it, at `0x22 + 2 * slotCount`. The payload has
no other content: `bnhdLength = 0x22 + 2 * slotCount + 252 * entryCount` in the observed data.

## Hash table

An array of `slotCount` little-endian `u16` values (`entryHashTable`). Slot `s` holds the index of the first entry
whose name hash, masked with `slotCount - 1`, equals `s`. A slot that no name hashes to holds `entryCount`.

The entries are sorted by their slot, so the entries of one slot are contiguous. The reader does not depend on
the order: it scans from the slot's first entry to the end of the array and compares names (see
[Lookup](#lookup)). An entry is found as long as its slot's value is not greater than its own index.

## Entry

An array of `entryCount` entries of 252 bytes each. The C type is `struct bundle_entry` in `bundle.h`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[200]` | `encryptedName` | File path, obfuscated (see [File names](#file-names)). |
| 0xC8 | `s32` | `dataLength` | Length of the file data in bytes. |
| 0xCC | `s32` | `dataOffset` | Offset of the file data, relative to the start of the `BNDT` payload. |
| 0xD0 | `char[44]` | `reserved_D0` | Reserved. Not read. 0 in the observed data. |

## File data

A file's data is the `dataLength` bytes at file offset `bnhdLength + 24 + dataOffset`. The data has no header of its
own: the reader passes the bytes to the caller unchanged. A file stored compressed, such as a [ZNM](znm.md) file, is
decompressed by a higher layer of the FILIO chain, not by the bundle layer.

In the observed data the files follow each other without gaps or alignment, the first at `dataOffset` 0, and the
last ends at the end of the file. Their order in `BNDT` differs from the order of the entries.

## File names

An entry's name is the full path of the file as the game opens it, in upper case, for example
`\DIR\SUBDIR\NAME.EXT` (see [Lookup](#lookup) for how the reader builds that path). Each byte, the terminating NUL
included, is XORed with `xorKey`; the terminator is therefore stored as the byte `xorKey`. The bytes after it are
not read; in the observed data they are mostly not zero.

To decode a name, XOR bytes with `xorKey` until the byte that decodes to 0.

In the observed data names have up to 55 characters, start with `\`, use `\` as the separator and contain only
characters that are not changed by upper-casing.

## Name hash

`bundle_HashFilename_51F621` computes a 32-bit unsigned hash of the path, with every character upper-cased
(ASCII `a`-`z` only):

- `hashMode` 0: `hash = length + sum of the characters`.
- `hashMode` not 0:

  ```text
  hash = length
  rolling = 0xABCD
  for each character c:
      rolling = rolling * 37 + c        (32-bit, wraps)
      hash = hash XOR rolling
  ```

The slot is `hash & (slotCount - 1)`.

## Lookup

`bundle_Open_51ED88` serves an open from a bundle only when the mode is read-only (`r` or `R`, no `+`) and at least
one bundle was loaded. It:

1. Builds the full path (`bundle_GetFullPath`): a path that does not start with `\` or a drive letter gets the data
   path in front (`\scoundrel\data\fett\` in the game, set by `bundle_SetConfig_51E765`); repeated backslashes become
   one; a leading drive (`X:`) is dropped.
2. Hashes the full path with the first bundle's `hashMode`.
3. Searches the bundles in three passes: first the bundle whose file is open, then the main data bundle (see
   [Variants](#variants)), then the others, each in load order. In each bundle it scans the entries from the slot's
   first entry to the last entry and compares the obfuscated, upper-cased path with `encryptedName` up to the key
   byte. The first match wins.
4. If no bundle holds the path, opens the original path in the next FILIO layer.

An optional extra path (`bundle_SetConfig_51E765`, not set by the game) is tried as a loose file before the bundles.

## Encoding and compression

Only the names are encoded (XOR, above). The bundle layer stores file data as it is.

## Variants

The game opens `BUNDLE.000`, `BUNDLE.001` and so on in its directory and stops at the first number that does not
open. A file in that sequence is one of:

- **Data bundle**: the layout above, with a `BNDT` chunk.
- **Directory-only bundle**: a `BUND` chunk with only the `BNHD` chunk (`bundLength = bnhdLength + 8`). The game
  loads its directory at start, but its file data is in a data bundle of the same name in another folder, the
  installation source: `bundle_ReopenFile_51FA04` opens the bundle again under each configured path prefix and
  accepts a file longer than `bnhdLength + 24`; if none fits, it asks for the disk to be swapped. The prefixes are
  the empty prefix (the working directory) and, in the game, the registry value `Source Dir` followed by
  `Rogue\Data\`.
- **Not a bundle**: a file without `BUND` at offset 0. The reader prints "Bundle Module: Invalid Bundle file found."
  and goes on with the next number.

`bundle_FindLastDataBundle_51EC8A` picks the main data bundle: the highest number below 10 whose
`bundLength > bnhdLength + 100`. Its directory is searched before the other bundles whose files are closed.

## Constraints

A valid bundle meets these rules:

- The file starts with `BUND`, then `BNHD`; the chunk lengths are big-endian and `bundLength` is the file size - 8.
- `slotCount` is a power of two not greater than 0x10000, and `bnhdLength` equals
  `0x22 + 2 * slotCount + 252 * entryCount`.
- Every name is the upper-case full path, shorter than 200 bytes with its terminator, XORed with `xorKey`.
- For every entry, the hash table value of its slot is not greater than its index; slots no name hashes to hold
  `entryCount`. The original files also keep the entries sorted by slot.
- A data bundle has a `BNDT` chunk right after `BNHD`, and every file's data lies inside its payload.

The original reader checks only the `BUND` id at start and, when it reopens a bundle for data, that the file is
longer than `bnhdLength + 24`. The engine also skips a bundle whose directory length, slot count or entry count
breaks the rules above, and reads nothing for an entry with a negative offset or length; it does not check that the
data lies inside `BNDT` (see [FILIO](../architecture/insane/filio.md#differences-from-the-original)).

## Open questions

- `hashMode`: the reader tests only whether it is 0. The meaning of the observed value `0x0C` is unknown.
- `reserved_01`, `reserved_0F` and the entry field `reserved_D0`: always 0 in the observed data, never read.
- The bytes after a name's terminator: not zero and not read. Possibly left over from the tool that wrote the files.
- The game's own bundles do not use the sum hash (`hashMode` 0), so that variant is described from the code only.

## See also

- [FILIO](../architecture/insane/filio.md): the file I/O chain the bundle layer belongs to.
- `src/libs/insane/file/insane/include/insane/bundle.h`: the bundle layer and the C types of the records.
- [FILIO tests](../testing/filio.md): tests of the reader on synthetic bundles and on the files of the player.
- [ZNM](znm.md): compressed files, decompressed by the layer above the bundle layer.
- [DAT/HDR](dat-hdr.md): the resource packages of the GSYS resource manager, a separate archive format.
- [Formats index](README.md).
- [Glossary](../glossary.md): bundle, FILIO chain, data bundle, directory-only bundle.
