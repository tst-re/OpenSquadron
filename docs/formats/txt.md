# TXT: encrypted text tables

A TXT resource holds the game's texts in up to five languages: menu and mission texts, and the subtitles of the
voice lines. The text loader of the game (`TextResource.c`) reads the block of the selected language from the
resource package and decrypts it.

| Property | Value |
|----------|-------|
| File names | `front_TXT`, `game_TXT` and `voice_TXT` in `DATA.HDR` / `DATA.DAT` ([DAT/HDR](dat-hdr.md)) |
| Byte order | little-endian |
| Read by | `src/libs/roguepc/main/text/src/text_resource.c` (`text_LoadResource_48CA90`, `text_GetString_48CD2A`, `text_DecodeSayEntry_48CD69`) |
| Written by | nothing |

## Overview

A 28-byte header gives the number of languages, the number of strings per language and where each language's
block starts. A block holds an offset table and the strings it points to. Every language has the same number of
strings, and string `i` of every language is the same text translated.

| Offset | Size | Region |
|-------:|-----:|--------|
| 0x00 | 28 | [Header](#header) |
| `languageOffsets[0]` | `languageOffsets[1] - languageOffsets[0]` | [Block](#language-block) of language 0 |
| ... | ... | one block per language, in language order |

The game reads two kinds of tables from the same layout:

- a **string table** (`front_TXT`, `game_TXT`): the whole text of a block is encrypted as one run and decrypted
  when the table is loaded;
- a **SAY table** (`voice_TXT`, the subtitles): each string is encrypted on its own and decrypted when its voice
  line plays.

The file does not say which kind it is: the caller chooses (`isSayText` of `text_LoadResource_48CA90`).

## Header

The C type is `struct text_resource_header` in `src/libs/roguepc/main/text/include/text/resource.h`.

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `u16` | `languageCount` | Number of language blocks, 1 to 5. 5 in the observed data. |
| 0x02 | `u16` | `stringCount` | Number of strings in each block. 117 to 549 in the observed data. |
| 0x04 | `s32[6]` | `languageOffsets` | File offset of each block. Block `i` ends where block `i + 1` starts, so slot `languageCount` holds the end of the last block (the file size in the observed data). Slots after it are not read. |

The blocks follow the header without gaps in the observed data. The block of language `i` is read from
`languageOffsets[i]` to `languageOffsets[i + 1]`.

The languages are, in order:

| Index | Language | Constant |
|------:|----------|----------|
| 0 | English | `TEXT_LANGUAGE_ENGLISH` |
| 1 | German | `TEXT_LANGUAGE_GERMAN` |
| 2 | French | `TEXT_LANGUAGE_FRENCH` |
| 3 | Italian | `TEXT_LANGUAGE_ITALIAN` |
| 4 | Spanish | `TEXT_LANGUAGE_SPANISH` |

The constants are in `src/libs/engine/state/include/game/level_state.h` (`enum text_language`).

The same order is used by `title_SetupMissionStatusBanner_4583E4` (`title_tally.c`), which adds `_d`, `_f`, `_i`
or `_s` for languages 1 to 4 to the names of the mission complete and failed banners; a `LANGID` value in
`lngm.dat` ([TAB](tab.md)) takes precedence.

## Language block

| Block offset | Type | Name | Meaning |
|-------------:|------|------|---------|
| 0x00 | `u16[stringCount]` | offset table | Offset of each string, **from the start of the block** |
| `2 * stringCount` | bytes | text | The strings, encrypted |

Each string is NUL-terminated and starts at an even block offset. A string whose length with the NUL is odd is
followed by one pad byte: in a string table it decrypts to `*` (0x2A); in a SAY table its value is random. The
strings are stored in table order, one after the other. Some language blocks end with one to three more bytes
(mostly zero), left over by the writer; no offset points to them and the game does not read them.

The text is 8-bit; the accented letters in the observed data are in the Windows-1252 code page.

## Encryption

Each plain byte is the encrypted byte XOR the encrypted byte before it; before the first byte of a run that
"previous byte" is `0xF5`:

```text
plain[i] = encrypted[i] XOR encrypted[i - 1]      encrypted[-1] = 0xF5
```

Encrypting reverses it: `encrypted[i] = plain[i] XOR encrypted[i - 1]`. The loader writes the decryption as a
rolling key (`key = 0xF5; plain = encrypted XOR key; key ^= plain`), which leaves the encrypted byte in the key.
The offset table is not encrypted.

- In a **string table** the run is the whole text of the block, from block offset `2 * stringCount` to the end of
  the block, pad bytes included.
- In a **SAY table** each string is a run of its own, from its offset to the offset of the next string (the last
  string runs to the end of the block). The decoder also turns the letters `a`-`z` into upper case.

## Strings

A string is either plain text or a key with a default text:

```text
\KEY\Default text
```

The game resolves every string through the language override file `lngm.dat` (see
[TAB and LNGM](tab.md)): the text after the second backslash is used unless `lngm.dat` has an entry for `KEY`. A
string that does not start with a backslash is used as it is. In the observed data the strings of language 0 have
keys and those of the other languages are plain text; localized installations translate language 0 through
`lngm.dat`, in all three tables.

Strings are up to 741 bytes in the observed string tables and up to 351 bytes in the SAY table; the SAY decoder
copies an entry into a 384-byte buffer.

## Constraints

- `languageCount` is 1 to 5: `languageOffsets` has six slots and block `i` ends at slot `i + 1`.
- Every block lies after the header and inside the file, and the blocks are in order.
- A block holds its offset table: its size is at least `2 * stringCount`.
- Every string offset points past the offset table and inside its block, and every string ends with a NUL inside
  its block.
- A SAY entry, with its NUL, fits the 384-byte buffer.

The original loader checks none of these. This engine checks the header and the offset table when it loads a table
and loads an empty table when they do not fit; it ends a string at the end of its block and cuts a SAY entry to
the buffer (see the guards in `text_resource.c`).

## See also

- [TAB and LNGM](tab.md): the override file `lngm.dat` that resolves the `\KEY\` strings.
- [DAT/HDR](dat-hdr.md): the resource packages that hold the TXT resources.
- [config](../architecture/engine/config.md): the lookup of `\KEY\default` strings.
