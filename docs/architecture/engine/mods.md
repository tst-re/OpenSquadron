# mods: files of mods

The mods module lists the files of the active mods and gives them out in place of files in `DATA.DAT` and in the BUNDLE
files. A mod can also add files that the archives do not have, and bring its own `language.tab`, the string table of the
menu.

The game uses it for both: through a source of GSYS for `DATA.DAT`, and through a layer of FILIO for the BUNDLE
files and `language.tab`.

Source: `src/libs/engine/platform/mods/` (header: `include/mods/mods.h`). Archives:
[DAT/HDR](../../formats/dat-hdr.md), [BUNDLE](../../formats/bundle.md). String table:
[TAB](../../formats/tab.md).

## Boundaries

- Uses: Windows (folders and files), the C runtime, the log of [gsys](gsys.md).
- Used by: `src/app/OpenSquadron/app_mods.c`, a [source](gsys.md#sources) of GSYS, and `modfilio`, a
  [layer of FILIO](../insane/filio.md#modfilio).
- Not responsible for: the content of the files, and for which packages exist. It knows nothing of the
  [sources](gsys.md#sources) of GSYS and of the layers of [FILIO](../insane/filio.md).

## Folders

```
mods\
  mods.txt                    the active mods
  better-tie\                 a mod (made-up name)
    dat\<package>\<path>      files of DATA.DAT
    bundle\SCOUNDREL\DATA\... files of the BUNDLE files
    language.tab              string table of the menu
    readme.txt                anything else is ignored
```

`dat` and `bundle` look like the archives when they are unpacked. The files `dat\dat-hdr.json` and
`bundle\bundle.json`, which the [tools](https://github.com/tst-re/OpenSquadron-Tools) write next to the unpacked files,
are left out without a message.

### mods.txt

Each line holds the name of one folder. The mod in the first line has the highest priority. Without memory for the
whole list there are no mods either.

| Case | Result |
|------|--------|
| No `mods.txt` | no mods |
| It cannot be read, is larger than 65536 bytes, is UTF-16 or has a zero byte | no mods |
| The folder that holds it cannot be listed | no mods |
| UTF-8 with or without a mark at the start, lines that end in CR LF or LF, no line end after the last name | accepted |
| Spaces and tabs around a name, empty lines | left out |
| `#` as the first character of a line | the line is a comment |
| A name that is no folder next to `mods.txt`, a path, a drive, `.` or `..` | skipped |
| A name with characters outside ASCII, or one that differs from the folder in case | skipped |
| The same name twice | the first line counts |
| A folder that no line names | the mod is off |

### Files of a mod

Names match exactly, case included, for folders as well as for files. "ASCII" here and in the messages means the
printable characters from space to `~`.

| Case | Result |
|------|--------|
| A folder that differs from `dat` or `bundle` only in case | skipped |
| A name with characters outside ASCII | skipped |
| A lower case letter below `bundle` | skipped: the BUNDLE files have none |
| A file or folder below `bundle` that is not below `SCOUNDREL\DATA` | skipped: the game asks for nothing there |
| A file directly in `dat` | skipped: it is in no package |
| A file next to `dat` and `bundle` that differs from `language.tab` only in case | skipped |
| `language.tab` anywhere else in a mod | not used as the string table |
| A link to a file or folder inside a mod | skipped: it can lead out of the mod or in a circle |
| The folder of the mod is itself a link | allowed |
| A file of more than 2147483647 bytes | skipped |
| An empty file | used, as an empty file |
| A folder that cannot be listed | the whole mod is off |
| A path of more than 259 characters, counted as in the archive with the package | the whole mod is off |

A folder that is skipped gives one message, and its files are not looked at. A mod is off as a whole because half of it
could mix files that belong together.

### language.tab

The file lies next to `dat` and `bundle` because it is in no archive: the localized versions of the game have it in the
folder of the game. There its name is in upper case, so a copy has to be renamed. It is the only file outside the two
folders that the game takes from a mod.

The file of the first mod that has one replaces the table of the game as a whole. For a text that it does not
have, the game shows the English fallback of the code or script, not the text of its own table.

Only texts of the form `/KEY/fallback` are looked up. The code of the game has them for the help line, the messages and
the names of keys and axes. The views of the English version hold plain texts instead, so for these a mod also needs
views with keys, in `bundle` ([Localized texts](../../formats/slb.md#localized-texts)).

## Data flow

```mermaid
flowchart LR
    text["mods.txt"] --> start["mods_Start"]
    folders["folders of the mods"] --> start
    start --> list["sorted list:<br/>archive, path, mod, size"]
    request["archive, package, path"] --> open["mods_OpenFile"]
    list --> open
    open --> file["open file"] --> read["mods_ReadFile"]
    open -- "no mod has it" --> none["NULL"]
```

- **List.** It holds the files of every active mod, not only those that win. It is sorted by archive, by path without
  regard to case, by exact path and by priority. One search therefore finds the files with the exact path in the order
  of the mods, and next to them those that differ only in case.
- **Request.** A path is only compared with the list. The name on the disk comes from the listing, so no request reaches
  a file outside the mods.
- **Open.** The mods are asked in their order. A file that cannot be opened, or has another size than in the list,
  counts as not there, and the next mod is asked. After an open that succeeded there is no fallback.
- **Read.** A read names its first byte. It gives all bytes or fails.

### DATA.DAT

`app_StartMods` starts the module on the folder `mods` in the working directory and installs one source for all mods.
`main.c` calls it after the start of the resource manager, before a package is registered and a file is loaded. The
functions of the source pass on to the module:

| Source | Module |
|--------|--------|
| `find` | `mods_OpenFile` with the package and the path, `mods_GetFileSize`, `mods_GetFileMod` as the origin |
| `read` | `mods_ReadFile` |
| `release` | `mods_CloseFile` |

The source does not ask for the cache, because a file of a mod can be larger than the cache. When the resource manager
does not take the source, the module is stopped and the game runs without mods.

### BUNDLE files

The layer `modfilio` stands above the bundle layer and asks the module for each file the game opens only for reading:
[modfilio](../insane/filio.md#modfilio). It neither starts nor stops the module: `app_StartMods` has done so before the
game thread, which starts the layers, exists. When the resource manager does not take the source, there are no mods for
the BUNDLE files either.

### String table

The game loads `.\language.tab` once at the start ([Polyglot](../insane/polyglot.md)). modfilio asks the module for it
under `MODS_ARCHIVE_NONE`, for this path only.

## Key types

| Type | Meaning |
|------|---------|
| `mods_archive` | The archive that a path belongs to: `DATA.DAT`, the BUNDLE files, or none for `language.tab`. |
| `mods_file` | An open file. The caller owns it until `mods_CloseFile`. |

## Entry points

| Function | Purpose |
|----------|---------|
| `mods_Start` | Read `mods.txt` and build the list. |
| `mods_Stop` | Free the list. |
| `mods_OpenFile` | Open the file that stands for a path. |
| `mods_GetFileSize`, `mods_GetFileMod` | Size of an open file, and the mod it belongs to. |
| `mods_ReadFile` | Read a part of an open file. |
| `mods_CloseFile` | Close it. |

## Messages

All messages go to the log of gsys and start with `[mods]`. A file is named by its mod, its archive (`dat` or `bundle`)
and its path in the archive; the string table is `file "language.tab"`. Characters outside ASCII are shown as `?`.

Why there are no mods, one line at the start. All begin with `No mods:`. When the active mods have no files, only the
lines with their number of files (below) show it.

| Message | Cause |
|---------|-------|
| `there is no "mods\mods.txt".` | The file or the folder is missing. |
| `"mods\mods.txt" cannot be read (error <n>).`, `"mods\mods.txt" is larger than 65536 bytes.`, `"mods\mods.txt" is UTF-16 or no text. Save it as UTF-8 or ANSI.` | The file is not usable. |
| `the folder "mods" cannot be listed (error <n>).`, `no full path for the folder "mods".` | The folder is not usable. |
| `none is active.` | `mods.txt` names no mod that can be used. |
| `out of memory.` | There is no memory for the whole list. |
| `the resource manager does not take their files.` | The source could not be installed (`app_mods.c`). |

Names and folders of mods, at the start:

| Message | Cause |
|---------|-------|
| `mods.txt: there is no folder "<name>"; skipped.` | A line names no folder. |
| `mods.txt: "<name>" differs from the folder "<folder>" only in case; skipped.` | Wrong case in a line. |
| `mods.txt: the name "<name>" has characters outside ASCII; skipped.` | A line has such a character. |
| `mods.txt: "<name>" is there twice; the first line counts.` | The same mod twice. |
| `"<mod>" is off: mods.txt does not name it.`, `"<mod>" is off: the name has characters outside ASCII.` | A folder that is not active. |
| `"<mod>" is off: its folder cannot be listed (error <n>).`, `"<mod>" is off: the folder dat "<path>" cannot be listed (error <n>).`, `"<mod>" is off: a path in dat "<path>" is longer than 259 characters.` | The files of the mod cannot all be listed. |
| `"<mod>": the folder "Dat" differs from "dat" only in case; skipped.`, `"<mod>": the folder "dat" is a link; skipped.` | The folder of an archive is not used. |
| `"<mod>": the file "LANGUAGE.TAB" differs from "language.tab" only in case; skipped.`, `"<mod>": the file "language.tab" is a link; skipped.` | The string table is not used. |

Files, at the start. Each message begins with `"<mod>", dat "<path>":` and ends with `skipped.`: `it is a link`,
`the name has characters outside ASCII`, `it is in no package`, `names in the BUNDLE files have no lower case letters`,
`the game asks only for files below \SCOUNDREL\DATA`, `the file is larger than 2147483647 bytes`.

Then the result: `Mod 1 of 2: "<mod>", 12 files (10 in dat, 2 in bundle).` for each active mod, with a string table
`13 files (10 in dat, 2 in bundle, language.tab)`, and
`dat "<path>": taken from "<mod>", skipped in "<mod>", "<mod>".` for each path that several mods have. A long list of
mods ends in `and <n> more`.

Later, about one file, also beginning with `"<mod>", dat "<path>":`

| Message | How often |
|---------|-----------|
| `opened.` (not for `DATA.DAT`) | once for a file, at its first open |
| `differs from "<path>" only in case; skipped.` | once for a file |
| `the file cannot be opened (error <n>); skipped.`, `the size has changed from <n> to <n> bytes; skipped.` | once for a file, whichever comes first |
| `the file cannot be read (error <n>).` | once for each open file |

A second start logs `The mods are listed already; the list stays as it is.`

For `DATA.DAT` the module does not log which file was used. GSYS does so at each load of a file from a mod, with the
name of the mod: [Sources](gsys.md#sources). The game opens one file of the BUNDLE files several times, so for these the
module logs only the first time. `opened.` tells that the game asked for the file and got that of the mod, not that its
content is good.

A name with the wrong case in `dat` shows only when the path is asked for: the module does not read the archives. Below
`bundle` a lower case letter is wrong in any case and is logged at the start. So is a file outside `SCOUNDREL\DATA`, for
example when the mod lacks these two folders.

## Lifecycle

- The list is built once and does not change until the stop. The game keeps whole files and parts of them in caches, so
  a list that changes could mix two files.
- Before the start, after the stop and without mods every open gives NULL.
- A second start is refused while there is a list.
- The game does not stop the module. The game thread can still load a file while the program ends, and the end of the
  process closes all files. `app_StopMods` is there for the tests.
- An open file needs nothing of the list and stays usable after the stop.

## Threading

Start and stop run while no other thread uses the module. The other functions can be called from any thread and take no
locks. The only state that changes after the start are the marks of the messages, which are set atomically.

## Invariants and pitfalls

- The memory comes from the C runtime. The heap of gsys does not fit: `gsys_FreeSecondaryBlocks_5846C0` frees memory
  there when display settings are applied.
- While a file is open, other programs can read it but not write, rename or delete it.
- All paths start with `\\?\`. Windows then opens no device for a file named `NUL` and does not drop a dot at the end of
  a name.
- The size comes from the file, not from the listing of the folder, which can have an old size for a file with several
  hard links.
- A relative folder counts from the current folder at the time of the start.

## Differences from the original

The original has no mods; the whole module is new.

| Change | Kind | Where |
|--------|------|-------|
| Files of mods come before those of `DATA.DAT` | Port change | `src/app/OpenSquadron/main.c`, `src/app/OpenSquadron/app_mods.c` |
| Files of mods come before those of the BUNDLE files, and their `language.tab` before that of the game | Port change | `src/libs/roguepc/game/game/src/game_module_table.c`, `src/libs/insane/file/modfilio/` |
| `app_StopMods` ends the use of mods | Test hook | `src/app/OpenSquadron/app_mods.c` |

## See also

- [Making mods](../../MODDING.md): the guide for people who make mods.
- [gsys](gsys.md): the resource manager for `DATA.DAT`, its sources and its log.
- [FILIO](../insane/filio.md): the layers that read the BUNDLE files, and the layer for mods.
