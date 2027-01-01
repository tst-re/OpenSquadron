# scroller: the text crawl before a mission

The scroller shows the screen before some missions: the STAR WARS logo, the text that runs into the distance, the planet
and the squadron that flies in.

Source: `src/libs/roguepc/frontend/scroller/` (main header:
`src/libs/roguepc/frontend/scroller/include/scroller/scroller.h`).

This document covers how the text is laid out. The logo, the camera, the flight of the squadron and the sound are still to
be written.

## Boundaries

- Uses: the text table `front_TXT` (`text_GetString_48CD2A`), font 3 `starwars50` (`fonts_GetAlphaMatId_435FE9`,
  `fonts_GetSolidMatId_435F43`, `fonts_GetCharWidth_4360DC`), GSYS memory, HAL for drawing.
- Used by: the front end, which calls `scroller_BeginBriefing_43EC30`.
- Not responsible for: loading the font and its materials (fonts), drawing the faces (HAL command lists).

## Data flow

```mermaid
flowchart LR
    text[String 62 to 65] --> rows[scroller_BuildTextRows_43F965]
    font[Widths and materials of font 3] --> rows
    rows --> row[One scroller_trow per row]
    row --> letter[One scroller_letter per character]
    row --> draw[HAL draws each row as an object]
```

`scroller_BuildTextRows_43F965` goes through the text once, before the first frame. Each row becomes an object of the
renderer with four vertices for each letter; each letter is a face with the material of its character.

## Layout of a row

A letter at size 1 is a square with a side of 1. The next letter follows after the width of the character in the font,
divided by 64. A row is 8.7 wide and rows are 1.2 apart.

| Character | Effect |
|-----------|--------|
| Line feed | Ends the row |
| Space | 0.28 wide; ends the row once the row is wider than 7.7 |
| `*` | Centers the row |
| `{` | Large letters for the rest of the row: 1.2 wide, 1.8 high |
| `}` | Small letters for the rest of the row: 0.87 wide, 0.77 high |
| Any other | A letter, or a gap when the font lacks the character |

A row that is too wide is built again and ends at its last space. A row that ends at a space is justified: the free width
is shared among its spaces. A centered row is neither built again nor justified; when it is too wide, it sticks out on
both sides. `{` and `}` also set the next letter back to the start of the row, so they belong in front of its text, and
what does not fit into the row goes on at size 1.

### Characters the font lacks

The font has A-Z, a-z, 0-9, the characters `! ? , . : ; ' / \ - _ ( )`, `ÄÖÜ`, `äöüß`, many lower-case letters with
accents, and `¡¿Çç`. Other characters, for example `"`, `&`, `Ó`, `Ñ` or `…`, leave a gap about as wide as a
letter: 0.4, times the width of the letters of the row.

## Key types

| Type | Purpose |
|------|---------|
| `scroller_trow` | One row: an object of the renderer and its vertices |
| `scroller_letter` | One letter: a face with its material, in the table `scroller_lettersTable_648038` |

## Entry points

| Function | Purpose |
|----------|---------|
| `scroller_BeginBriefing_43EC30` | Runs the whole screen |
| `scroller_BuildTextRows_43F965` | Builds the rows of the text |
| `scroller_FreeObjectChain_4402F4` | Frees the rows and the letters |

## Invariants and pitfalls

- The renderer does not check the material of a face: `0xFFFF`, "no material", must not get into a face.
- A row holds at most 127 letters. More of them, for example a word that long, fail an assertion.

## Differences from the original

| Change | Kind | Where |
|--------|------|-------|
| A character the font lacks leaves a gap. The original gives the letter the material `0xFFFF`, and the renderer reads outside its table of materials and crashes. | Guard | `src/libs/roguepc/frontend/scroller/src/scroller.c` (`scroller_BuildTextRows_43F965`) |
| A word wider than a row stays whole and sticks out on the right, unless the row is centered. The original builds the row again without end. | Guard | as above |
| At most 16 spaces of a row take part in its justification; further ones keep their width. The original writes their places past the end of its list. | Guard | as above |

## See also

- [TXT](../../formats/txt.md): the text tables.
- [roguepc index](README.md)
