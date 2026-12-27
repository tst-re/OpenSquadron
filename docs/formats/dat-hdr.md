# DAT/HDR: resource package archive

`DATA.HDR` and `DATA.DAT` together hold the engine's resource packages: named directory trees of files that the
GSYS resource manager looks up by path and loads into its cache.

| Property | Value |
|----------|-------|
| File names | `DATA.HDR` (package dictionary) and `DATA.DAT` (packages), in `DATA\OUT\` of the game directory |
| Byte order | little-endian |
| Read by | `src/libs/engine/platform/gsys/src/gsys_archive.c` (`gsys_ArchiveOpen`, `gsys_ArchiveRegister`, `gsys_FindResource_587060`, `gsys_ArchiveCheckFile`, `gsys_ArchiveRead`), called by the resource manager in `gsys_resource.c` |
| Written by | nothing |

## Overview

`DATA.HDR` is a table of package names and offsets. Each offset points to a package inside `DATA.DAT`. A package
starts with an 8-byte header, which gives the position and size of the package directory. The directory is a flat
array of 32-byte entries that encodes a tree of directories and files; each file entry points to its data inside the
same package.

```mermaid
flowchart LR
    subgraph hdr["DATA.HDR"]
        d0["dictionary entry 0<br/>name, data_offset"]
        d1["dictionary entry 1"]
    end
    subgraph dat["DATA.DAT"]
        subgraph p0["package 0"]
            h0["package header<br/>data_start, directory_size"]
            f0["file data"]
            e0["directory<br/>32-byte entries"]
        end
        p1["package 1 ..."]
    end
    d0 -- "data_offset" --> h0
    d1 -- "data_offset" --> p1
    h0 -- "data_start" --> e0
    e0 -- "entry data_offset" --> f0
```

All offsets inside a package (`data_start`, an entry's `data_offset`) are relative to the start of the package, that
is, to the dictionary entry's `data_offset`.

## Package dictionary (`DATA.HDR`)

`DATA.HDR` is an array of 32-byte entries with no header. The entry count is the file size divided by 32.
`gsys_ArchiveOpen` reads the whole file into memory; `gsys_ArchiveRegister` finds a package by name in it. The C type is
`struct gsys_resource_dictionary` in `src/libs/engine/platform/gsys/include/gsys/resource.h`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[16]` | `name` | Package name, NUL-terminated, e.g. `data`. Matched with `strcmp` against the name passed to `gsys_RegisterResource_586B90`. |
| 0x10 | `s32` | `reserved_10` | Reserved. Not read. 0 in the observed data. |
| 0x14 | `s32` | `reserved_14` | Reserved. Not read. 0 in the observed data. |
| 0x18 | `s32` | `reserved_18` | Reserved. Not read. 0 in the observed data. |
| 0x1C | `s32` | `data_offset` | Byte offset of the package in `DATA.DAT`. |

## Package header

At the package start (`DATA.DAT` offset = dictionary `data_offset`). Read by `gsys_ArchiveRegister`.
The C type is `struct gsys_resource_file_header` in `gsys_archive.c`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `s32` | `data_start` | Offset of the package directory, relative to the package start. |
| 0x04 | `u32` | `directory_size` | Bits 0-30: size of the directory in bytes (entry count = size / 32). Bit 31: unknown; the reader masks it off. |

Bytes 0x08-0x0F after the header are zero in the observed data. The reader never reads them.

## Directory entry

The directory is an array of 32-byte entries at `data_start`. `gsys_ArchiveRegister` reads it whole and keeps
it in memory while the package is registered. The C type is `struct gsys_resource_entry` in `resource.h`.

| Offset | Type       | Name                | Meaning                                                                                                                                                                |
|-------:|------------|---------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
|   0x00 | `s32`      | `data_offset`       | Files: offset of the file data, relative to the package start. Directories: see [Directory tree](#directory-tree).                                                     |
|   0x04 | `s32`      | `data_size`         | Files: size of the file data in bytes, used when `GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` (`0x04`) is clear.                                                            |
|   0x08 | `s32`      | `uncompressed_size` | Size used when `GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` (`0x04`) is set. `-1` means "not used". See [Encoding and compression](#encoding-and-compression).              |
|   0x0C | `u8`       | `flags`             | Bit flags, see the next table.                                                                                                                                         |
|   0x0D | `u8`       | `reserved_D`        | Reserved. Not read. 0 in the observed data.                                                                                                                            |
|   0x0E | `u16`      | `subtree_bytes`     | Directories: size of the subtree in bytes, the directory entry included. `subtree_bytes / 32` is the subtree span in entries. Files: not read; 0 in the observed data. |
|   0x10 | `char[16]` | `name`              | Entry name, NUL-terminated and zero-padded. No path separators.                                                                                                        |

### Entry flags

| Bit | Mask | Name in the code | Meaning |
|----:|-----:|------------------|---------|
| 1 | `0x02` | `GSYS_ENTRY_FLAG_UNKNOWN_02` | Unknown. Set on most file entries in the observed data; the reader never tests it. |
| 2 | `0x04` | `GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` | The file size is `uncompressed_size` instead of `data_size`. Not set in the observed data. |
| 6 | `0x40` | `GSYS_ENTRY_FLAG_ALWAYS_CACHE` | A load reads the file into the cache even when the caller does not ask for it. Not set in the observed data. |
| 7 | `0x80` | `GSYS_ENTRY_FLAG_DIRECTORY` | The entry is a directory; clear means a file. |

Other bits are 0 in the observed data and the reader ignores them. Observed `flags` values: `0x00`, `0x02`, `0x80`,
`0x82`.

## Directory tree

The directory array stores a tree in pre-order. A directory entry is followed by the entries of its subtree; its
`subtree_bytes / 32` (the span) counts the directory entry and all entries below it, at every depth. Files have no
children. The root level is the sequence of entries reached by stepping from entry 0: one entry for a file, the span
for a directory, until the end of the array.

```mermaid
flowchart TB
    subgraph array["directory array (pre-order)"]
        direction LR
        a0["0: file"] --> a1["1: dir, span 4"] --> a2["2: file"] --> a3["3: dir, span 2"] --> a4["4: file"] --> a5["5: file"]
    end
```

In this example the root level is entries 0, 1 and 5. Entry 1 contains entries 2 and 3; entry 3 contains entry 4.

The `data_offset` and `data_size` of a directory entry cover the byte range of the file data in its subtree,
alignment padding included, in the observed data. The reader does not use them.

### Path lookup

`gsys_FindResource_587060` finds an entry by a slash-separated path such as `dir/file.ext`:

1. The reader prefixes the path with the package's path prefix (empty for packages registered by
   `gsys_RegisterResource_586B90`) and appends `/`. A path that then begins with `/` is rejected.
2. It splits the path at `/` into segments. A segment is truncated to 19 characters. A path longer than 254 characters
   is cut off; when no `/` is left in it, the lookup fails.
3. It walks the current level, starting at entry 0 with the whole array as the level:
   - name matches (`strncmp`, at most 16 bytes) and the entry is a file: the entry is returned, even if path
     segments remain;
   - name matches and the entry is a directory: the next segment becomes current and the walk continues with the
     next entry, limited to the directory's span minus one;
   - no match: the walk steps over the entry, or over the whole span for a directory.
4. If the level ends without a match, the lookup fails.

A path that names a directory is not found: the reader descends into a matching directory only when another
segment follows, so `gsys_GetResourceType_587390` returns `GSYS_RESOURCE_TYPE_MISSING` for it. The unit tests in
`src/tests/gsys/test_gsys.c` cover this behaviour.

`gsys_FindResource_586FF0` with package index `-1` tries every registered package in slot order and returns the first
match.

## File data

A file's data starts at package start + `data_offset` in `DATA.DAT`. Its size is `data_size`, or
`uncompressed_size` when `GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` (`0x04`) is set. The data has no header of its own: the reader passes the bytes to the
caller unchanged.

In the observed data the file data starts at package offset 0x10, right after the header and 8 zero bytes, and the
directory follows the last file. File data, the directory and each package start on a 16-byte boundary. The gaps
between files are padding, zero-filled in all but a few places. The packages follow each other without gaps, and the
last one ends at the end of `DATA.DAT`. The reader relies on none of this: it only follows the offsets.

## Encoding and compression

The data is stored uncompressed. The reader tells a stored-compressed file by its sizes:

| `GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` (`0x04`) | `uncompressed_size` | Reader behaviour |
|-------------|---------------------|------------------|
| set | any | Size = `uncompressed_size`; plain data. |
| clear | `-1` | Size = `data_size`; plain data. Every observed entry has this form. |
| clear | other | Compressed file. It has length 0 and a load fails, before anything is allocated or read. |

The original game reads a compressed file into the cache before it rejects it, and its `gsys_GetResourceLength_5873F0`
adds 64 bytes to the size of such a file. Here both length functions return the same value.

## Variants

None known. All packages in `DATA.DAT` have the same layout.

## Constraints

A valid pair of files meets these rules:

- The size of `DATA.HDR` is a multiple of 32.
- Dictionary and entry names have at most 15 characters, are NUL-terminated and zero-padded; entry names contain
  no `/`.
- Every package, its directory and the data of every file lie inside `DATA.DAT`.
- `directory_size` is a multiple of 32 and not 0, with bit 31 clear.
- A directory's `subtree_bytes` is a multiple of 32; its span is at least 1 and lies inside the span of its parent
  (or inside the directory, at the root level).
- A file is stored plain: `GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` (`0x04`) is set, or it is clear and
  `uncompressed_size` is `-1`. The remaining combination is the compressed form (see
  [Encoding and compression](#encoding-and-compression)).

The alignment and order described in [File data](#file-data) are not required, but the original files follow them.

The engine's reader refuses what breaks these rules:

| Damage | Checked by | Result |
|--------|------------|--------|
| The size of `DATA.HDR` is no multiple of 32 | `gsys_ArchiveOpen` | The resource manager does not start |
| A dictionary name without NUL | `gsys_ArchiveRegister` | The entry is never found |
| A package or its directory outside `DATA.DAT`; a `directory_size` that is 0 or no multiple of 32 | `gsys_ArchiveRegister` | The package is not registered |
| A `subtree_bytes` that is 0, no multiple of 32 or past the parent | `gsys_ArchiveRegister` | The package is not registered |
| A file outside `DATA.DAT`, with a negative size or in the compressed form | `gsys_ArchiveCheckFile` | The file has length 0 and is not loaded; the other files of the package stay usable |

It does not check bit 31 of `directory_size`, the padding of names, a `/` in an entry name or an entry name without NUL,
which it compares up to 16 characters.

## Open questions

- Bit 31 of `directory_size`: masked off by the reader, clear in the observed data. Meaning unknown.
- `GSYS_ENTRY_FLAG_UNKNOWN_02` (`0x02`): set on most file entries, never tested by the reader.
- `reserved_10`, `reserved_14`, `reserved_18` (dictionary) and `reserved_D` (entry): always 0, never read.
- The 8 bytes after the package header: always 0, never read. Possibly reserved header space.
- The compressed form (`GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE` (`0x04`) clear, `uncompressed_size` not `-1`):
  the reader rejects it, so its encoding is not described here.

## See also

- `src/libs/engine/platform/gsys/include/gsys/resource.h`: the resource manager that reads this format, with the C
  types of the records.
- [gsys](../architecture/engine/gsys.md): the module: how a file gets from the archive to the caller.
- [gsys tests](../testing/gsys.md): tests of the reader on synthetic archives and on the files of the player.
- [Formats index](README.md).
- [Glossary](../glossary.md): package, package dictionary, package directory, subtree span.
