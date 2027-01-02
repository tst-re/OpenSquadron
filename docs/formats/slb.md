# SLB: SWE view files

An SLB file is a text file that describes one screen of the menu system (SWE): its objects, their properties and
the scripts that run on them. The SWE view loader reads it when the game opens a menu screen.

| Property | Value |
|----------|-------|
| File names | `*.slb` (the game opens names such as `rogueLogin_P.slb` under `rogue\`), and script files `*.s` included by them; all inside the `BUNDLE.*` files |
| Byte order | text: Windows-1252; lines end with CR LF or with LF alone |
| Read by | `src/libs/fett/swe/src/swe_view.c` (`swe_ParseSLBFile_506B4F`), `src/libs/fett/swe/src/sobj_parse.c` (`sobj_ParseObjList_4ED304`), `src/libs/insane/clami/script/src/script_code.c` (`script_LoadFromText_50E0B5`, `script_FinalizeCode_50F5D2`) and the `Load` function of each object type |
| Written by | the `Save` functions of the same modules (the editor of the original tools); nothing in the game |

## Overview

The file is a sequence of lines. The reader takes them one at a time, in a fixed order: there are no section
markers it searches for, except the ends of the script and text blocks. What each line means follows from its
position.

```mermaid
flowchart TB
    header["Header line"] --> underlay["Underlay reference"]
    underlay --> list["OBJLIST n"]
    list --> objects["n object records:<br/>name, type, 9 property lines,<br/>script block, type data"]
    objects --> scripts["3 view script blocks:<br/>Enter, Loop, Exit"]
    scripts --> overlay["Overlay reference"]
```

The underlay and overlay references name other SLB files, which the reader loads as layers behind and in front of
the view. The script blocks hold source code of the CLAMI script language; a script may include script files
(`*.s`) with `#include`.

## Lines

- A line is the bytes up to and including a LF. Most lines end with CR LF, some with LF alone; both are read the
  same way. CR is part of the line: it is removed with the LF where a value is trimmed, and is a blank between
  tokens where values are scanned.
- Every line is read with a fixed size, the **limit** in the tables below (`maxLen` of `stdfile_ReadLine_51D467`).
  The reader keeps at most limit - 1 bytes of the line, LF included; this engine skips the rest of a longer line, up
  to and including its LF. So a line of exactly the limit loses only its LF. That changes nothing where a value is
  scanned or trimmed; in script code and text blocks, which keep their line ends, the next line then follows without
  a LF between them. The original reader filled the whole buffer without a terminator and read the rest of the line
  as the next line.
- **Tokens** are separated by blanks (space or TAB; CR and LF also end a token). Lines are indented with TABs and
  spaces; indentation has no meaning anywhere except inside text blocks (`TSTART`).
- **Numbers** are read with the C `scanf` conversions given in the tables: `%d` and `%ld` are signed decimal, `%lx`
  is hexadecimal without prefix. A value that is missing or does not parse leaves the field as it was; the defaults
  of a new object are given below.
- **Trimmed** values (paths, names) are the rest of the line from its first non-blank character, without the final
  CR and LF. Blanks inside the value and before the line end are kept.
- An empty line is a line with only blanks and the line end. Lines that the reader skips may hold anything.
- The file may end with one more byte after the last line end, for example a DOS end-of-file mark (0x1A); the
  reader never gets to it.

### Grammar

The grammar is written in EBNF. Each rule that ends in `eol` is one line; the comment gives its limit.
Between the tokens of a line, and before the first one, there may be any number of blanks; the grammar leaves
them out. `any` is the rest of a line, `trimmed` the rest of a line as a trimmed value, `word` a token that is
not checked.

```ebnf
slb file      = header, reference, object list, view script, view script, view script, reference ;
header        = any, eol ;                                       (* 199; ignored *)
reference     = [ base path, file name ], any, eol ;             (* 199 *)
object list   = word, count, any, eol,                           (* 79; word is OBJLIST *)
                { object } ;                                     (* count times *)
object        = word, trimmed, eol,                              (* 79; word is OBJECT, trimmed is the name *)
                tag, [ index ], any, eol,                        (* 79 *)
                property line, property line, property line,     (* 3 x 79: rect, quad, state *)
                property line, property line, property line,     (* 3 x 79: border, colours, timing *)
                trimmed, eol,                                    (* 79: slaveName *)
                trimmed, eol,                                    (* 79: gotoBasePath *)
                trimmed, eol,                                    (* 79: gotoFileName *)
                script block, type data ;
property line = { number }, any, eol ;                           (* 79 *)
view script   = script block ;
script block  = code block | fcode block | xcode block ;
code block    = "CODE", count, [ trimmed ], eol,                 (* 200; trimmed is the name *)
                { any, eol } ;                                   (* count lines of code, 200 each *)
fcode block   = "FCODE", [ trimmed ], eol,                       (* 200 *)
                { any, eol },                                    (* skipped; first token is not FCSTART *)
                "FCSTART", any, eol,                             (* 200 *)
                { any, eol },                                    (* code, 200 each; first token is not FCEND *)
                "FCEND", any, eol ;                              (* 200 *)
xcode block   = "XCODE", path, [ trimmed ], eol ;                (* 200 *)
type data     = ? the lines read by the Load function of the object's type, see "Type data" ? ;
count         = number ;
index         = number ;
number        = [ "-" | "+" ], digit, { digit } | hex digit, { hex digit } ;   (* as the line's format says *)
eol           = [ ? CR ? ], ? LF ? | ? end of file ? ;
```

A tag, word, path, base path or file name is a token: a run of characters other than blanks, CR and LF. The
keywords `CODE`, `FCODE`, `XCODE`, `FCSTART`, `FCEND` and `TEND` are compared with the whole first token of the
line, case included.

## Header

| Line | Limit | Content |
|-----:|------:|---------|
| 1 | 199 | `SWEETVIEW<TAB>1<TAB>0` in every file. The reader ignores the line. |

## Underlay and overlay

The second line (underlay) and the last line (overlay) of the file refer to other SLB files:

| Limit | Format | Fields |
|------:|--------|--------|
| 199 | `%s %s` | base path, file name |

- The reference is followed only when the line has two tokens. An empty line, or one token, is no reference.
- The file opened is the base path and the file name joined without a separator, so the base path ends with `\`.
  Example: `\SCOUNDREL\DATA\FETT\ROGUE\ overlay.slb`.
- The referenced file is read by the same reader, as a layer: its objects are marked `SOBJ_STATE_OVERLAY`, and its
  view scripts are kept per layer (at most 10 layers; the scripts of further layers are read and released). Its
  own underlay and overlay references are followed too.
- The underlay is read before the object list of the file, so its objects are created first; the overlay after the
  view scripts.
- This engine reads at most `SWE_MAX_VIEW_NESTING` (8) views in a chain: the first view and 7 references, each from
  the view before it. The next reference is logged and not followed, so a file that refers to itself does not
  recurse without end. Each token is cut to its buffer (199 and 63 characters).

## Object list

| Line | Limit | Format | Content |
|-----:|------:|--------|---------|
| 1 | 79 | `<word> %d` | `OBJLIST` and the number of objects `n`. The first token is skipped, not checked. |

`n` object records follow. A count below 1, or no number, means no objects. This engine also stops at the end of
the file, whatever the count says.

## Object record

| Line | Limit | Format | Fields |
|-----:|------:|--------|--------|
| 1 | 79 | `<word> <trimmed>` | `OBJECT`, then the object's `name` (first token skipped). Cut to 39 characters. |
| 2 | 79 | `%s %d` | type tag and type index (see below) |
| 3 | 79 | `%d %d %d %d` | `rect`: x, y, width, height in pixels |
| 4 | 79 | `%d` x 8 | `quadVerts[4]`: x and y of four corners in pixels of the menu screen, not relative to `rect`; the area of the hit test when `stateFlags` has `SOBJ_STATE_HITPOLY` |
| 5 | 79 | `%d %ld %d %d %d` | `cursorFrame`, `stateFlags` (decimal), `activateSound`, `rolloverSound`, `unrolloverSound` |
| 6 | 79 | `%d %d %lx` | `borderThickness`, `borderSpacing`, `borderColor` |
| 7 | 79 | `%lx %lx` | `foreColor`, `backColor` |
| 8 | 79 | `%ld` x 4 | `startTime`, `duration`, `easeIn`, `easeOut` in milliseconds |
| 9 | 79 | trimmed | `slaveName`: name of another object; may be empty. Cut to 43 characters. |
| 10 | 79 | trimmed | `gotoBasePath`: base path of the view to open when the object is clicked; may be empty |
| 11 | 79 | trimmed | `gotoFileName`: file name of that view; may be empty. Cut to 63 characters. |
| 12 | | | script block (see "Script blocks"); its code runs for the object |
| 13 | | | type data (see "Type data") |

Fields are those of `struct sobj_instance_base` in `src/libs/fett/swe/include/swe/sobj.h`, where the bits of
`stateFlags` are listed (`enum sobj_state_flag`). Colours are 32-bit values, `ffffffff` for none. A new object
starts with `rect` 0, 0, 100, 100, corners (0, 0), (100, 0), (100, 100), (0, 100), `borderColor` and `foreColor`
`ffffffff`, all other fields 0.

### Type tag and index

| Tag | Index | Object type | Module |
|-----|------:|-------------|--------|
| `GRPH` | 0 | graphic | `sgfx` |
| `TEXT` | 1 | text | `stxt` |
| `FELD` | 2 | text entry field | `sfld` |
| `ARRW` | 3 | arrow | `sarr` |
| `RADO` | 4 | radio buttons | `srad` |
| `MPND` | 5 | map node | `smapn` |
| `NVMP` | 6 | navigation map | `smapn` |
| `SCRL` | 7 | scroll list | `sscr` |
| `ANIM` | 8 | animation | `sanim` |

The index is the type's position in the registry of object types, in the order the modules register (the order
above). When the tag at that index is not the one in the file, the reader looks the tag up by name (case matters).
An index outside the registry is looked up by name too (a guard; the original read outside the registry). A tag
that is not registered ends the object list: the reader logs an error and returns, and the rest of the file is then
read as the view scripts and the overlay line. The game files use `GRPH`, `TEXT` and `ANIM` only.

## Script blocks

A script block holds the source code of one script. Each object has one, and three follow the object list: the
view's Enter, Loop and Exit scripts. The first token of the first line selects the kind.

| Kind | First line | Code |
|------|------------|------|
| `CODE` | `CODE <count> [name]` | the next `count` lines. `CODE 0` is a block without code. |
| `FCODE` | `FCODE [name]` | the lines between a line whose first token is `FCSTART` and a line whose first token is `FCEND`. Lines between the first line and `FCSTART` are skipped. |
| `XCODE` | `XCODE <path> [name]` | the whole file `path`; no further lines belong to the block |

- `name` is the rest of the first line after the count (`CODE`), the keyword (`FCODE`) or the path (`XCODE`),
  trimmed; it may contain spaces. The game files use `Object Code` for objects and `View Enter`, `View Loop`,
  `View Exit` for the view scripts, or no name. It is cut to 39 characters (a guard).
- Each code line is read with the limit 200 and appended with its line end, so the code keeps its line structure. A
  line of 200 bytes or more, line end included, loses its LF (see "Lines"), and the next line is appended directly
  to what is left of it.
- The tools that wrote the files used `FCODE` for scripts of five lines or more and `CODE` below that (as
  `script_SaveToText_50E643` does); the reader takes either kind for any length. The `FCSTART` and `FCEND` lines
  carry a row of `-` after the keyword.
- A block without code (`CODE 0`, `FCODE` with no line between `FCSTART` and `FCEND`) gives no script.
- Errors: a first line with another keyword is logged (`Unknown code type`) and reads no further lines; an `FCODE`
  block without `FCSTART` or `FCEND` reads to the end of the file and is logged. This engine also treats a `CODE`
  count below 0 or above `SCRIPT_MAX_CODE_LINES` (10000) as no code, and reads a missing first line at the end of
  the file as an empty line.

The code is then preprocessed (see "Preprocessor") and compiled when the script first runs.

## Type data

After its script block each object has data of its own type, read by the type's `Load` function. Some types start
with a line that names the type, which the reader skips. "Skipped" lines may hold anything; the `Save` functions
write an empty line.

### GRAPHIC (`GRPH`)

Read by `sgfx_Load_4FF501`.

| Line | Limit | Format | Fields |
|-----:|------:|--------|--------|
| 1 | 79 | | `GRAPHIC` (skipped) |
| 2 | 79 | `%d %d %d %d` | `cropLeft`, `cropTop`, `cropWidth`, `cropHeight` |
| 3 | 79 | `%d %d %d %d` | `horizSlide`, `vertSlide`, `alphaStart`, `alphaEnd` |
| 4 | 79 | `%d %d` | `brightness`, `contrast` |
| 5 | 79 | `%d %ld` | `transparentColor`, `renderFlags` |
| 6 | 79 | `%d %d %d %d` | `animMode`, `animFps`, `fwdLoopDelay`, `revLoopDelay` |
| 7, 8 | 79 | | skipped |
| 9 | 79 | trimmed | `altImagePath`: base path of the image |
| 10 | 79 | trimmed | `imagePath`: file name of the image ([TGA](menu-pictures.md), [BM](bm.md)). Cut to 63 characters. |

### TEXT (`TEXT`)

Read by `stxt_Load_4FC91D`.

| Line | Limit | Format | Fields |
|-----:|------:|--------|--------|
| 1 | 79 | | `TEXT` (skipped) |
| 2 | 199 | `%ld %lx %lx %d %d %d %d` | `displayFlags`, `linkColor`, `linkHighlightColor`, `paddingTop`, `paddingBottom`, `paddingLeft`, `paddingRight` |
| 3 | 79 | `%d %d %d %d %d` | `horizSlide`, `vertSlide`, `alphaStart`, `alphaEnd`, `fontId`; alpha 0 and 0 becomes 255 and 255 |
| 4 | 79 | trimmed | `textPath`: base path of a database file |
| 5 | 79 | trimmed | `textFile`: database file name. Cut to 63 characters. |
| 6 | 79 | `%d %d` | `dbLine`, `dbField` |
| 7 | 199 | | `TSTART` (skipped, not checked) |
| 8... | 4999 | | text lines, up to a line whose first token is `TEND` |

The text is the text lines joined as they are, indentation and line ends included; a line of 4999 bytes or more
loses its LF (see "Lines"). Without a `TEND` line the text goes to the end of the file. When `displayFlags` has bit
`0x80`, the object shows a field of the database file instead of the text. The text of a TEXT object may be a
`/KEY/fallback` string (see "Localized texts").

### ANIM (`ANIM`)

Read by `sanim_Load_4F2E21`.

| Line | Limit | Format | Fields |
|-----:|------:|--------|--------|
| 1 | 199 | | `ANIM` (skipped) |
| 2 | 199 | `%lx %d %d` | `playFlags`, `fps`, `loopCount` |
| 3 | 79 | `%ld %ld %d %d %d` | `maxFrameSize`, `spoolSize`, `offsetX`, `offsetY`, `playOnce` |
| 4 | 79 | | skipped |
| 5 | 79 | trimmed | `animBasePath`: base path of the animation file |
| 6 | 79 | trimmed | `animFileName`: animation file name (`.snm`). Cut to 63 characters. |

### Types not in the game files

The reader of each of these types is in the engine; no game file uses them, and their readers have no guards yet
(see [DEFERRED.md](../DEFERRED.md#d5-slb-types-without-guards)).

| Type | Read by | Lines (limit) |
|------|---------|---------------|
| `FELD` | `sfld_Load_4FC1B2` | `FELD` (199, skipped); `%lx %d %d` `flags`, `maxCharCount`, `unk_1E8` (199); two skipped lines (79) |
| `ARRW` | `sarr_Load_4FB03A` | `AROW` (79, skipped); `%ld %d %d` `animFlags`, `headType`, `directionIndex` (199); `%d %d` `alphaStart`, `alphaEnd` (79); one skipped line (79) |
| `RADO` | `srad_Load_4F9E13` | `%ld %lx` `unk_210`, `textColor` (199); trimmed `onLabel` (79, 20 characters) and `offLabel` (79, 22 characters); two skipped lines (79); `TSTART` (199, skipped); script text up to `TEND` (4999) |
| `MPND` | `smapn_NodeLoad_4F5EAB` | trimmed `nodeName` (199, 49 characters); trimmed `aliasName` (79); `%ld %lx %lx %lx` `nodeFlags`, `textColor`, `circleColor`, `lineColor` (199); `%d %d %d` `nodeRadius`, `labelOffsetX`, `labelOffsetY` (79); three skipped lines (79); `%d` `childCount` (79); `childCount` trimmed child names (79, at most 8) |
| `NVMP` | `smapn_MapLoad_4F797E` | `%d %d %d` `viewCenterX`, `viewCenterY`, `unk_358`; `%ld %lx %lx %lx %lx %lx` `unk_34C`, `textColor`, `hiTextColor`, `nodeColor`, `hiNodeColor`, `linkColor`; `%d %d %d %d` slides and alpha; trimmed `mapPath`, `mapType` (an SLB file loaded as an overlay), `currentNodeName`; all 79 |
| `SCRL` | `sscr_Load_4F3D22` | `SCRL` (79, skipped); `%ld %lx %lx %d %d %d %d %d` `displayFlags`, `selectedTextColor`, `selectedFillColor`, `paddingTop`, `paddingBottom`, `paddingLeft`, `paddingRight`, `lineSpacing` (199); `%d %d %d %d` slides and alpha (79); trimmed `dbPath`, `dbFileName` (79); `%d %d` `selectedItem`, `displayFieldIndex` (79) |

## Script language

The code of a script block is CLAMI source, a C-like language with integer and string variables, procedures and
the builtin functions of the game. This section gives its lexical rules: enough to split the code into tokens and
to find its string literals. The grammar of statements and expressions is in
[CLAMI](../architecture/insane/clami.md).

### Preprocessor

`script_FinalizeCode_50F5D2` rewrites the code before it is compiled. It scans the code as plain text, so it also
acts on directives inside comments and strings.

- `#define NAME value`: the first blank after `NAME` becomes `=` and the LF that ends the line becomes `;`, so the
  line compiles as the declaration `#define NAME=value;`.
- `#include "path"` or `#include <path>`: the named file is opened through the file system of the game (the
  working directory and the bundles, see [FILIO](../architecture/insane/filio.md)) and inserted after the
  directive. In the path, `\\` stands for one `\`, as in a C string. The directive line is marked as a comment and
  the inserted text is closed by a comment, so the result reads:

  ```text
  //$$INCLUDE:#include "rogue\\scripts\\example.s"<CR><LF>
  <the included file><CR><LF>
  //$$ENDINC<CR><LF>
  <rest of the code>
  ```

  NUL bytes of the included file become spaces. Included files may include others: the inserted text is scanned
  too. An include file that cannot be opened is logged and the directive is left as it is. A directive without a
  `"` or `<` after it is logged (`mangled #include`) and ends the preprocessing.
- The game's scripts include shared files such as `GLOBALS.S` from `rogue\scripts\`; these files hold only CLAMI
  code (variables, procedures, `#define`), with no SLB lines.

This engine expands at most `SCRIPT_MAX_INCLUDES` (32) includes in one script, opens no path longer than 199
characters and treats a path without its closing `"` or `>` as mangled.

### Tokens

| Token | Rule |
|-------|------|
| Blank | any byte from 0x01 to 0x20, so also CR, LF, TAB and 0x1A |
| Comment | `/*` to the next `*/` (not nested; an unterminated comment is an error), or `//` to the next CR or LF |
| Identifier | one or more of `A`-`Z`, `a`-`z`, `0`-`9`, `_` |
| Keyword | `for`, `if`, `while`, `break`, `continue`, `do`, `else`, `goto`, `return`, `static`, `public`, `unsigned`, `signed`, `char`, `uchar`, `short`, `ushort`, `long`, `ulong`, `int`, `uint`, `string`, `pchar`, `pshort`, `plong`, `pint`, `#define`, `#proc`; a keyword only when the next character cannot continue an identifier |
| Number | decimal `[0-9]+`; hexadecimal `0x[0-9A-Fa-f]+` (lower-case `x` only); octal `0[0-7]+` (a `0` followed by a digit); 32-bit |
| Character | see below |
| String | see below |
| Operator | `!` `!=` `%` `&` `&&` `*` `+` `++` `-` `--` `/` `:` `<` `<=` `<<` `=` `==` `>` `>=` `>>` `?` `^` `\|` `\|\|` `~`, and the assignments `%=` `&=` `*=` `+=` `-=` `/=` `<<=` `>>=` `^=` `\|=` |
| Punctuation | `{` `}` `(` `)` `[` `]` `,` `;` |

`$` must not start a token: the compiler uses it to mark code it has already compiled in place.

### Character literals

A character literal is a number. The compiler (`script_EvalExpression_51ADF5`) tries these forms in this order:

| Form | Value |
|------|-------|
| `'c'`, `c` any byte | the byte `c` |
| `'\\'`, `'\n'`, `'\r'`, `'\t'` | 92, 10, 13, 9 |
| `'\ooo'`, first digit `0`, `1` or `2` | `(o1 << 6) \| (o2 * 8) \| o3`, where each `o` is the byte minus 48 |

- The first form also takes a quote or a backslash as `c`: `'''` is 39 and `'\'` is 92. There is no escape for the
  quote: `'\''` is read as `'\'`, and its last `'` is left over as the start of the next token.
- In `'\ooo'` only the first digit and the closing quote are checked. Three octal digits give 0 to 191. Other bytes in
  the second and third place are accepted (except a quote in the second); the value is the formula's result as a
  signed 32-bit number, not cut to a byte.
- `'\` with any other character and a closing quote directly after it (`'\x'`, `'\0'`) is an error (`Syntax error.`).
- Any other text after `'` is not a literal: the compiler looks for a name at the quote and logs
  `Syntax Error. Symbol Name expected.`

### String literals

A string literal starts with `"` and ends at the next `"`. There is no escape for `"`, so a string cannot contain
one. A string may run over line ends; a string without its closing `"` is an error (`Missing '"' quote.`). Its
length is at most 65535 bytes.

Escapes in the string are decoded when it is compiled:

| Escape | Byte |
|--------|------|
| `\\` | `\` |
| `\n`, `\r`, `\t` | LF, CR, TAB |
| `\ooo`, first digit `0`, `1` or `2`, all three characters inside the string | the byte `((o1 << 6) \| (o2 * 8) \| o3) & 0xFF`, each `o` as in a character literal; only the first digit is checked |
| `\` and anything else, a `\ooo` cut short by the end of the string included | kept as written, backslash included |

A backslash that is the last character of the string is kept.

## Localized texts

A localized installation of the game replaces the English texts of the views with strings of the form
`/KEY/fallback`. The text that the game shows is looked up in the Polyglot table `language.tab` by `KEY`; the
fallback is shown when the key is not found or no table is loaded. Lookup rules and the table format:
[TAB and LNGM](tab.md#lookup).

The engine looks up only the text of TEXT objects. When a TEXT object draws its text (`stxt_Refresh_4FCF16`), it
passes the whole text to `polyglot_GetString_5511FD`. That text comes from:

- the text lines between `TSTART` and `TEND` of the object's type data, joined with their line ends;
- a script that sets it with `obj_ObjectSetVal(object, TEXT_SETVAL_source_text, text)` (property 2), for example
  from a string literal or from a variable that holds one.

So a `/KEY/fallback` string can appear in two places of the files:

| Place | Form | Example (made up) |
|-------|------|-------------------|
| Text block of a TEXT object | the first text line, starting in column 1 | `/0001EXAMPLE/sample text` |
| String literal in a script block or an included file | the whole literal | `"/TXT_EXAMPLE/{sample}"` |

- The string starts with `/`. Text that starts with anything else, an indent for example, is shown as it is.
- `KEY` is the text up to the second `/`; it cannot contain `/` and is upper-cased for the lookup. Polyglot uses
  at most 98 characters of it. The localized files use two kinds of keys: four digits and the 8.3 short name of
  the script file, and `TXT_` names.
- `fallback` is everything after the second `/`. In a text block that includes the line end and any further text
  lines; in a literal it is the rest of the literal after escapes are decoded.
- A literal can only become a TEXT object's text through a script, and the same literal can be used for other
  purposes (for example compared, or copied with `strcpy`), where it is not looked up. The English files contain no
  `/KEY/` strings.

## Variants

- **`*_P.slb`**: `BUNDLE.002` holds a copy of ten views whose names end in `_P` (the login and title views and the
  configuration views under `rogue\config\`). They differ from the views of the same name in the data bundle only in
  the file names of their `ViewGoto` calls, which name the `_P` copies. The game starts with `rogue\rogueLogin_P.slb`,
  `rogue\rogueTitle2_P.slb` or `rogue\config\general_P.slb` (`FettMain.c`), so it uses the `_P` set. The format is
  the same.
- **Localized installations** replace some views and `GLOBALS.S` (in both sets). Besides the `/KEY/fallback`
  strings they change values of the property lines (wider boxes for longer texts), replace one `FCODE` block by a
  `CODE` block, and some languages add lines of code. Their files may end with a 0x1A byte after the last line.
  The format is the same.

## Constraints

Every valid file:

- has the lines in the order of the grammar, with exactly `n` object records after `OBJLIST n`;
- names only registered type tags, and for each type has exactly the lines its `Load` function reads;
- keeps every line, line end included, within its limit, and every line of script code and of a text block shorter
  than its limit;
- keeps names within their fields (39 characters for an object or script name, 63 for a file name);
- ends each `FCODE` block with `FCEND` and each text block with `TEND`;
- refers to existing files in its references, `XCODE` blocks and `#include` directives, without a chain of
  view references that comes back to itself or holds more than 8 views;
- uses only complete comments and string literals in its scripts.

The reader checks only the type tags and the script block keywords; a file that breaks the other rules is read
line by line all the same and gives objects with wrong values. This engine adds the guards named above, so damaged
files do not make it read or write outside its buffers.

## Open questions

- What `_P` stands for in the names of the copies in `BUNDLE.002`.
- The meaning of `unk_1E8` (FELD), `unk_210` (RADO), `unk_358` and `unk_34C` (NVMP): read and saved, not
  used by the game files.

## See also

- [SWE view loading](../architecture/fett/swe.md): how the engine loads a view, its layers and scripts.
- [CLAMI](../architecture/insane/clami.md): the statements and expressions of the scripts, and how they run.
- [TAB and LNGM](tab.md) and [Polyglot](../architecture/insane/polyglot.md): the table the `/KEY/fallback` strings
  are looked up in.
- [BUNDLE](bundle.md) and [FILIO](../architecture/insane/filio.md): where the files are stored and how their paths
  are opened.
