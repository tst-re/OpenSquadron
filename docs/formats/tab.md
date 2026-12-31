# TAB and LNGM: key-value text tables

`language.tab` and `lngm.dat` are text files of `KEY<TAB>value` lines, optionally encrypted. `language.tab` is the
string table of the INSANE Polyglot module; `lngm.dat` holds overrides for the game's text strings (see
[TXT](txt.md)) and is read by the engine's config module.

| Property | Value |
|----------|-------|
| File names | `language.tab` and `lngm.dat`, opened from the working directory; localized installations have them, the English one has neither. A [mod](../architecture/engine/mods.md#languagetab) can bring a `language.tab`. |
| Byte order | the signature is compared as a little-endian `u32`; the rest is text |
| Read by | `src/libs/insane/resource/polyglot/src/polyglot.c` (`polyglot_Load_550E4D`, `polyglot_GetString_5511FD`) for `language.tab`; `src/libs/engine/platform/config/src/config.c` (`config_LoadFile_4C8210`, `config_FindEntry_4C8516`) for `lngm.dat` |
| Written by | nothing |

## Overview

| Offset | Size | Region |
|-------:|-----:|--------|
| 0x00 | 4 | Signature `RCNE`, only in an encrypted file |
| 0x00 or 0x04 | rest of the file | Text: one entry per line |

Both readers load the whole file, decrypt it, split it into lines, cut each line at its first TAB into a key and a
value, upper-case the key and sort the keys for a binary search.

## Header

| Offset | Type | Name | Meaning |
|-------:|------|------|---------|
| 0x00 | `char[4]` | signature | `RCNE` (bytes `52 43 4E 45`): the file is encrypted. The readers compare the first four bytes, read as a little-endian `u32`, with `0x454E4352`, the MSVC constant `'ENCR'`. Any other value: the file is plain text from offset 0, and these four bytes are part of it. |

## Encryption

In an encrypted file every byte after the signature is XOR `0xDD`. The signature is not part of the text: the
text starts at offset 4.

## Entries

After decryption the text is a list of lines:

```text
KEY<TAB>value<CR><LF>
```

- The key is the text before the first TAB. The readers upper-case it (`a`-`z` only), so lookups ignore case.
- The value is the text after the first TAB, up to the end of the line. A line without TAB is a key with an empty
  value.
- The lines need not be sorted: the readers sort the keys.

The two readers differ in the details:

| | `language.tab` (Polyglot) | `lngm.dat` (config) |
|---|---|---|
| Line end | CR; the next line starts two bytes later (CR LF expected) | any run of CR and LF bytes |
| Escapes | none | C escapes in the whole line, decoded before the TAB is found: `\n`, `\t`, `\\`, `\xHH`, three octal digits `\ooo`, and others |
| VT (0x0B) in a value | becomes LF (0x0A) | kept (`\v` is an escape for it) |
| Lookup string | `/KEY/fallback` | `\KEY\fallback` |
| Longest key looked up | 99 bytes | 254 bytes |

## Lookup

Both modules resolve a string of the form `<sep>KEY<sep>fallback`, where `<sep>` is `/` for Polyglot and `\` for
config:

- a string that is empty or does not start with `<sep>` is returned as it is;
- otherwise the key (between the first and the second `<sep>`, upper-cased) is searched for;
- if it is found and its value is not empty, the value is returned;
- if it is found with an empty value, the whole lookup string is returned;
- if it is not found, or no file is loaded, the fallback (the text after the second `<sep>`) is returned. Without a
  second `<sep>` the fallback is the whole lookup string for Polyglot and an empty string for config (a guard of
  this engine; the original returns an invalid pointer).

Polyglot also has two modes, set with `polyglot_SetMode_551354`: mode 1 returns the whole lookup string, mode 2
always the fallback.

When `lngm.dat` is present, the game also turns subtitles on by default, and the mission status banner reads the
key `LANGID` (values `de`, `fr`, `sp`, `it`) to pick a localized image (see [TXT](txt.md)).

## Variants

- No encrypted file is observed: all are plain text. Both kinds are read the same way after decryption.
- `lngm.dat` lines may end with LF alone; `language.tab` lines end with CR LF.
- One byte after the last line end (for example a DOS end-of-file mark `0x1A`) is not read as a line: both readers
  stop looking for a new line one byte before the end of the text.
- An octal escape always takes the three characters after the backslash, digits or not, so `\1` followed by other
  text becomes one unrelated byte (original behaviour, kept).
- `Launcher.tab` in localized installations has the same kind of lines but is read by the launcher, not the game.

## Constraints

- Every line ends with CR LF (`language.tab`) or with CR or LF (`lngm.dat`); the last one too.
- Every line has a TAB between key and value.
- No NUL bytes in the text, and an escape in `lngm.dat` is complete.

The original readers need all of these: a line without CR or TAB in `language.tab`, a last line of two or more
bytes without CR or LF, or an empty file makes them read outside the buffer. This engine ends the text with NUL
bytes, treats a line without TAB as a key with an empty value and an empty file as one without entries, and stops
an escape at the end of its line (see the guards in `polyglot.c` and `config.c`).

Files that do not harm the readers but give wrong texts:

- A `language.tab` whose lines end with LF alone is read as one line: only its first key is found, with the rest of the
  file as its value.
- The text has one byte for each character, which selects the glyph of the font. A file in UTF-8 gives wrong glyphs for
  characters outside ASCII, and a mark at its start becomes part of the first key.

The value of `TXT_REINSERT_CD` in `language.tab` is the prompt that the game shows when a BUNDLE file cannot be
opened. At most 199 characters of it are shown. `%d` in it stands for the number of the disk and `%%` for a percent
sign; every other `%` is shown as it is. The original uses the value as a `printf` format without a limit: another
conversion, such as `%s`, or a text of more than 199 characters can crash it.

## See also

- [TXT](txt.md): the text tables whose `\KEY\` strings `lngm.dat` overrides.
- [config](../architecture/engine/config.md) and [Polyglot](../architecture/insane/polyglot.md): the modules
  that read these files.
