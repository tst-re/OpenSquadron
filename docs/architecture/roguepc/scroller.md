# scroller: the screen before a mission

The scroller shows the screen before the first mission of each of the four chapters: the STAR WARS logo, the text that
runs into the distance, the planet and the squadron that flies in.

Source: `src/libs/roguepc/frontend/scroller/` (main header:
`src/libs/roguepc/frontend/scroller/include/scroller/scroller.h`).

## Boundaries

- Uses: the text table `front_TXT` (`text_GetString_48CD2A`), font 3 `starwars50` (`fonts_GetAlphaMatId_435FE9`,
  `fonts_GetSolidMatId_435F43`, `fonts_GetCharWidth_4360DC`), GSYS memory, HAL for drawing.
- Uses, for the rest of the screen: backdrop (the planet and the fade-out), object and l3d (models, their places and
  routes), craftFx (engine glow), snd and audio.
- Used by: the front end, which calls `scroller_BeginBriefing_43EC30`.
- Not responsible for: loading the font and its materials (fonts), drawing the faces (HAL command lists).

## Steps of the screen

`scroller_BeginBriefing_43EC30` has a frame loop of its own. In each frame it updates the sound, draws the stars and the
planet, runs one step and draws the rest over them.

| Step | What happens | Ends |
|------|--------------|------|
| `SCROLLER_STATE_START` | The text is placed | after one frame |
| `SCROLLER_STATE_LOGO` | The logo moves away at 10 per second; from a distance of 90 the text moves | at a distance of 140 |
| `SCROLLER_STATE_TEXT` | The text moves. Its speed follows from its height, so every text takes about the same time. 82.5 s after the start of the screen the fog gets thicker | at a fog density of 2.5 |
| `SCROLLER_STATE_LIFT` | The camera rises for 4 s and the planet moves up into view | at the top |
| `SCROLLER_STATE_FLYBY` | The squadron flies along its routes for about 7 s | when the first craft is at the end of its route |

Then, or when the player presses a button, the sound and the picture fade out.

## Data flow of the text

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

## Squadron and sound

The level `frontend/starwars` has the places of the logo and the stars and three routes, `route_0` to `route_2`. Chapter 1
has three craft, the others four. The first is the craft of the player; a table has the others. Each craft starts 5% of
the route behind the one before it.

Each craft has the sound of its engines as a 3D source, chosen by the first letter of its model name. So the T-16 sounds
like the TIE interceptor (`tie_inter`). The sources are silent until the camera rises, and then get louder for 5 s. The
camera is the listener.

## Key types

| Type | Purpose |
|------|---------|
| `scroller_briefing` | The screen while it runs: step, positions, times, fog |
| `scroller_obj` | The logo or the stars: model and place |
| `scroller_flyObj` | A craft of the squadron: model, route, position, sound |
| `scroller_trow` | One row: an object of the renderer and its vertices |
| `scroller_letter` | One letter: a face with its material, in the table `scroller_lettersTable_648038` |

## Entry points

| Function | Purpose |
|----------|---------|
| `scroller_BeginBriefing_43EC30` | Runs the whole screen |
| `scroller_RegisterCraftAsset_4411CF` | Puts the craft of the player into the squadron |
| `scroller_BuildScene_440B40` | Creates the logo, the stars and the squadron |
| `scroller_BuildTextRows_43F965` | Builds the rows of the text |
| `scroller_InitAudio_4403D6`, `scroller_UpdateAudio_44089D` | Start the song and the sources; move and fade them in each frame |
| `scroller_FreeObjectChain_4402F4` | Frees the rows and the letters |

## Lifecycle

- Init: `scroller_BeginBriefing_43EC30` loads everything itself. It clears the model directory first
  (`object_InitDirectory_46F820`).
- Per frame: one step, two passes of the renderer.
- Shutdown: it stops all sounds, frees the instances of the models, the rows and letters, the level, the font and the
  layer pools, and marks the chapter as seen. Everything else stays loaded.

## Threading

Single-threaded: everything runs in the thread of the game. The mixer reads the 3D sources in its own thread; snd locks
them.

## Invariants and pitfalls

- The tables of the squadron are changed and never set back: the craft of the player stays in its chapter's table until
  the next call, and its model in the list of models to load. The list has room for four.
- The order of the calculations matters: the game rounds after each of them (x87 with 24 bits).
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
