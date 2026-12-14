# config: language override table

The config module loads `lngm.dat`, a table of text overrides, and resolves `\KEY\default` strings against it. The
game's text strings ([TXT](../../formats/txt.md)) and a few title screen keys go through this lookup.

Source: `src/libs/engine/platform/config/` (header: `include/config/config.h`). File format:
[TAB and LNGM](../../formats/tab.md).

## Boundaries

- Uses: the C runtime (`fopen`, `qsort`, `bsearch`, `_strupr`).
- Used by: the text loader of `roguepc` (`text_resource.c`: loads `lngm.dat` in `text_Init_48CCF2`, resolves every
  string of a text table and every subtitle) and the title tally screen (`title_tally.c`, key `LANGID`).
- Not responsible for: the game settings and their files; the Polyglot table `language.tab`
  ([Polyglot](../insane/polyglot.md)).

## Data flow

```mermaid
flowchart LR
    file["lngm.dat"] --> load["config_LoadFile<br/>decrypt, split lines,<br/>unescape, upper-case keys, sort"] --> table["one global table"]
    caller["\KEY\default"] --> find["config_FindEntry<br/>bsearch"] --> table
    find --> result["override, default<br/>or the string itself"]
```

The module keeps one table in globals: the decrypted text of the file, a sorted array of pointers to the keys and
their count. A value is found as the bytes after its key's NUL.

## Entry points

| Function | Purpose |
|----------|---------|
| `config_LoadFile_4C8210` | Load a table from a file; returns 1 when the file was opened. |
| `config_FindEntry_4C8516` | Resolve a `\KEY\default` string. |
| `config_Cleanup_4C84E2` | Free the table. |

## Lifecycle

- Init: `text_Init_48CCF2` loads `lngm.dat` each time it loads a text table and stores the result in
  `game_ForceOption_64C724`; a present file turns subtitles on in the default settings.
- `lngm.dat` is in the observed German, French, Italian and Spanish installations, where it holds the translated
  text. In the English one it is absent, so the table is empty and every lookup returns its default.
- Shutdown: `text_Shutdown_48CE2C` calls `config_Cleanup_4C84E2`.

## Threading

Called from the game thread only.

## Invariants and pitfalls

- A loaded table is not freed when the next file is loaded: values handed out earlier stay valid (and the memory is
  not reused).
- A lookup string longer than 254 bytes is cut before the key is looked up.
- The escapes are decoded in the whole line before the TAB is found, so an escaped TAB (`\t`) in the key ends it.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| A lookup string without a second backslash returns an empty string; the original returns address 1. | Guard | `config_FindEntry_4C8516` |
| A file shorter than the signature is plain text; the original compares uninitialised stack bytes. | Guard | `config_LoadFile_4C8210` |
| The text ends with two NULs: a last line without CR or LF and its value end there; the original reads past the block. | Guard | `config_LoadFile_4C8210` |
| An empty file gives an empty table; the original counts one line before the block. | Guard | `config_LoadFile_4C8210` |
| A failed allocation or size query loads nothing; the original writes through NULL. | Guard | `config_LoadFile_4C8210` |
| An octal escape stops at the end of its line; the original reads past it. | Guard | `config_LoadFile_4C8210` |
| A key of 254 or more bytes is terminated before the search. | Guard | `config_FindEntry_4C8516` |
| Cleanup resets the pointers and the count, so later lookups return the default; the original reads the freed memory. | Guard | `config_Cleanup_4C84E2` |

## See also

- [TAB and LNGM](../../formats/tab.md): the file format.
- [TXT](../../formats/txt.md): the text tables whose strings are resolved here.
- [Polyglot](../insane/polyglot.md): the same kind of table in the INSANE library.
