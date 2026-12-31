# Polyglot: localized string table of the INSANE library

The Polyglot module loads a table of localized strings and resolves `/KEY/fallback` strings against it. The game
loads one table, `language.tab`, at startup and resolves the texts of script text objects and the disk swap prompt
through it.

Source: `src/libs/insane/resource/polyglot/` (header: `include/polyglot/polyglot.h`). File format:
[TAB and LNGM](../../formats/tab.md).

## Boundaries

- Uses: the `lecshare` service table, the INSANE memory service (`MEMORY.workspace`) and file service
  (`FILE.io`), the C runtime (`qsort`, `bsearch`, `_strupr`).
- Used by: the game startup (`game_roguepc.c`, loads `.\language.tab` into the default table), the text script
  objects (`stxt`) and the disk swap prompt (`game_script_builtins.c`), all through the `POLYGLOT=insane_polyglot`
  service (`insane_Polyglot_708648`).
- Not responsible for: the game's own text tables (`front_TXT`, `game_TXT`, `voice_TXT`), which the text loader of
  `roguepc` reads ([TXT](../../formats/txt.md)), and their overrides in `lngm.dat`, which the engine's
  [config](../engine/config.md) module reads.

## Data flow

```mermaid
flowchart LR
    file["language.tab"] --> load["polyglot_Load<br/>decrypt, split lines,<br/>upper-case keys, sort"] --> table["polyglot_handle"]
    caller["/KEY/fallback"] --> get["polyglot_GetString<br/>bsearch"] --> table
    get --> result["value, fallback<br/>or the string itself"]
```

`polyglot_Load_550E4D` reads the whole file into one buffer, decrypts it when it starts with the signature, and turns
it into NUL-separated keys and values in place. The handle keeps the buffer and a sorted array of pointers to the
keys; a value is found as the bytes after its key's NUL.

## Key types

| Type | Purpose |
|------|---------|
| `struct polyglot_handle` | One loaded table: the text buffer, the sorted key pointers, their count and the lookup mode. Owned by the module, freed by `polyglot_Free_55113D`. |
| `struct polyglot_vtable` | The four functions of the `POLYGLOT` service: Load, Free, GetString, SetMode. |

## Entry points

| Function | Purpose |
|----------|---------|
| `polyglot_Load_550E4D` | Load a table from a file into a new handle (NULL: the default handle). |
| `polyglot_GetString_5511FD` | Resolve a `/KEY/fallback` string. |
| `polyglot_SetMode_551354` | Set the lookup mode: 0 normal, 1 return the string itself, 2 return the fallback. |
| `polyglot_Free_55113D` | Free a table and its handle. |

## Lifecycle

- Init: registered as an INSANE module from the game's module table; Startup acquires the memory and file
  services.
- The game loads `.\language.tab` once at startup. The table of an active [mod](../engine/mods.md#languagetab) comes
  before it and replaces it as a whole. The file is in the observed German, French, Italian and
  Spanish installations. In the English one it is absent, so the table is empty and every lookup returns its
  fallback.
- Shutdown: Cleanup releases the services. The default table is not freed.

## Threading

Called from the game thread only.

## Invariants and pitfalls

- A lookup string longer than 99 bytes is cut before the key is looked up.
- A value is returned as a pointer into the table's buffer: it stays valid until the table is freed.
- A value is text from a file, also from that of a mod: never use it as a `printf` format, and check its length before
  copying it. The disk swap prompt builds its text with `game_FormatDiskPrompt` for that reason.
- A missing file still gives a handle (with no buffer), and lookups return the fallback.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The handle's buffer, key array and count are zeroed before the open; the original leaves them uninitialised when the open fails. | Guard | `polyglot_Load_550E4D` |
| A file shorter than the signature is plain text; the original compares uninitialised stack bytes. | Guard | `polyglot_Load_550E4D` |
| The buffer ends with two NULs: a last line without CR LF ends there; the original reads past the buffer. | Guard | `polyglot_Load_550E4D` |
| A line without TAB is a key with an empty value; the original reads from address 1. | Guard | `polyglot_Load_550E4D` |
| An empty file gives an empty table; the original counts one line before the buffer. | Guard | `polyglot_Load_550E4D` |
| A failed allocation or size query gives an empty table; the original writes through NULL. | Guard | `polyglot_Load_550E4D` |
| A key of 99 or more bytes is terminated before the search. | Guard | `polyglot_GetString_5511FD` |

## See also

- [TAB and LNGM](../../formats/tab.md): the file format.
- [config](../engine/config.md): the same kind of table for `lngm.dat`.
- [FILIO](filio.md): the file service the module reads through.
