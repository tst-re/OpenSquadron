# exedata: data from the original game executable

The exedata library finds, in a loaded copy of the original `Rogue Squadron.EXE` v1.01.00, the seven items the
engine needs that are not in the game's data files, and provides placeholder data for builds that run without that
file. The application calls it once at start.

Source: `src/libs/engine/core/exedata/` (main header: `src/libs/engine/core/exedata/include/exedata/exedata.h`).
Caller: `src/app/OpenSquadron/app_exedata.c`.

## Boundaries

- Uses: the C runtime only (`memcpy`, `memset`, `memchr`, `memcmp`); no other engine library, no file or platform
  calls.
- Used by: the application, which reads the file, calls the library and owns the destinations.
- Not responsible for: finding or reading the file, deciding what happens without it (the application does both),
  and using the data (title screens, pageres, the GUI font list).

## Data flow

```mermaid
flowchart LR
    file[Rogue Squadron.EXE] --> app[app_LoadExeData] --> check[exedata_CheckImage]
    check --> extract[exedata_Extract] --> symbols[Engine symbols]
    app -->|no matching file, Debug| placeholders[exedata_LoadPlaceholders] --> symbols
    app -->|no matching file, Release| message[Message box, exit]
```

The application reads the file into memory, checks its size and CRC-32, and lets the library locate the items
through the PE section table and fill the destinations. The items are:

| Item | Engine symbol | Used by |
|------|---------------|---------|
| End-credits markup script | `CREDITS_5EB3DC` (pointer) | credits scroller (title) |
| Copyright lines, 2 variants x 10 | `app_CopyrightStrings_5F2ED0` (pointers) | copyright screen (title) |
| Four GUI font sheets (PRes) | `game_FontPres0_61A648` .. `game_FontPres3_629B60` | GUI font list of the menus |
| Built-in PRes sheet | `PRES_62DF68` | `pageres_Startup_50AB77` |

The sheets are copied; the text pointers point into the loaded file, which the application keeps for the whole run.

## Key types

| Type | Purpose |
|------|---------|
| `struct exedata_targets` | The destinations: five sheet buffers with their sizes, the credits pointer and the two arrays of ten copyright line pointers. Owned by the caller. |
| `enum exedata_sheet` | Index of a sheet in `exedata_targets`. |
| `enum exedata_result` | Result of a check or a fill: size, checksum, layout or argument error. |

## Entry points

| Function | Purpose |
|----------|---------|
| `exedata_CheckImage` | Size and CRC-32 of the whole file. |
| `exedata_Extract` | Locates every item and fills the targets; on any error writes nothing. |
| `exedata_LoadPlaceholders` | Fills the targets with placeholder data. |
| `exedata_BuildPlaceholderSheet` | Writes the placeholder PRes sheet. |
| `exedata_VaToOffset` | Maps a virtual address to a file offset (used by `exedata_Extract`). |

Details of each contract are in the Doxygen comments of `exedata.h`.

## Placeholder data

Valid data that the consumers handle, so that a Debug build runs without the game executable:

- end credits: the script `#q`: one empty page, after which the credits end;
- copyright lines: empty strings (empty text layers are hidden);
- sheets: one 772x10 PRes sheet with 128 frames of 5x8 pixels in one row, with background around every frame, for
  all five sheets (the rest of each buffer is zero). Every glyph is a box in the text colour; frame 32 (space) is
  not drawn. The GUI therefore gets a character width and height that are not zero.

## Lifecycle

- Init: `app_LoadExeData` in `WinMain`, before the log is opened and before any module that uses the data starts;
  the result is logged later as a line starting with `[exedata]`.
- Shutdown: nothing is released; the loaded file lives until the process ends.

## Threading

Called once on the main thread before any other thread starts; no shared state in the library.

## Invariants and pitfalls

- The destinations have the sizes of the items in the executable; `exedata_Extract` rejects other sizes.
- The engine symbols are zero until `app_LoadExeData` has run; nothing may use them earlier.
- Only v1.01.00 is supported (one size and CRC-32). Other releases would need their own addresses.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| The data is read from the original executable at start instead of being part of the program | Port change | `src/app/OpenSquadron/app_exedata.c` |
| A Debug build without the original executable runs with placeholder data | Port change | `src/app/OpenSquadron/app_exedata.c` |

## Tests

`src/tests/exedata/test_exedata.c` covers the CRC-32, the file check, address mapping and extraction on a synthetic
executable (also truncated and damaged ones: headers, ranges, unterminated text, pointers outside the file, wrong
sheet magic, wrong destinations), the placeholder sheet (decoded and scanned frame by frame) and placeholder loading.
One data-level test reads the player's executable when the `OsqGameExe` environment variable holds its path, and is
skipped otherwise.

## See also

- [Runtime options](../../RUNTIME-OPTIONS.md): where the game looks for `Rogue Squadron.EXE`.
- [README: Tests](../../../README.md#tests): how to build and run the unit tests.
