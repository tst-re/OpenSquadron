# Deferred and skipped work

State as checked in the source. Deferred = planned later; skipped = out of
scope for now.

## Deferred

### D1. Glide renderer

- State: source in `src/libs/engine/hal/glide` (about 3900 lines,
  `glide.vcxproj`), not in the solution and not linked. Stand-ins:
  `src/app/OpenSquadron/glide_stub.c` (`glide_sub_573D40` returns 1) and
  `glide_RestoreAllTextures_570FD0` in `main.c` (returns 0). Switch `-d` can
  still select a Glide device, with no backend behind it.
- To do: no Glide port; an OpenGL renderer is planned instead (a new backend
  behind `hal/backend.h`, see [ROADMAP.md](ROADMAP.md)).

### D2. Floating-point sound mixer

- State: only the integer (MMX) mixer of the original is ported, as bit-exact
  scalar C. It is the best quality level of the original. The other levels
  (`-s 1..3`, the 3D sound option turned off) and a CPU without MMX use float
  busses there, and levels 1 to 3 leave out the aux busses (surround), the
  interpolation or both. In the port these settings change nothing:
  `snd_AllocMmxRingBuffers_59AB6C` ignores the level, so turning the 3D sound
  option off does not turn the surround effect off.
  A second, x87 mixer of the original is never selected there and is not
  planned.
- To do: port the float busses, with a way to select them that is not tied to
  the level, and compare both mixers on the same sounds. Separately: make the
  levels leave out the aux busses and the interpolation in the integer mixer.

### D3. Force feedback

- State: no force feedback. The game's effect code (`pcCifr.c`, DirectInput
  effects) is ported, but it first loads effect files through the Immersion
  I-Force runtime, and those four calls (`src/libs/engine/input/iforce`) are
  empty and return 0. So no effect is ever loaded. Switch `-i` only turns off
  this already inactive path.
- To do: load the effects without the I-Force runtime (or through
  `IFORCE2.DLL` from the user's game), and test with a force-feedback device.

### D4. Leftover placeholders

Small functions that only exist so the program links, and empty files:

- `src/app/OpenSquadron/menu_app_leaves.c`: placeholders for the joystick
  axis code.
- `scoundrel_Init` (`scoundrel.c`) and `input_PollJoysticks`
  (`scoundrel_api`) do nothing and return 0.
- `game_builtin_stubs.c` and `game_helper_stubs.c` are empty and can be
  deleted.

### D5. SLB types without guards

- State: the reader of SLB view files has guards against damaged input for
  the file, its object list, its script blocks and the types the game files
  use (GRAPHIC, TEXT, ANIM). The `Load` functions of the other six types
  (`sfld`, `sarr`, `srad`, `smapn` node and map, `sscr`) are as in the
  original: names longer than their fields (`onLabel`, `offLabel`,
  `nodeName`, `aliasName`, child names, `mapType`, `dbFileName`) and a map
  node `childCount` above 8 write past the object. No game file uses these
  types ([SLB](formats/slb.md#types-not-in-the-game-files)).
- To do: the same guards when a tool or a mod writes these types.

### D6. Model readers after loading

- State: `object_LoadModel_46FA6C` checks the HMT and HOB files before it
  uses them ([HOB](formats/hob.md#constraints)). The code that reads a model
  later trusts what the check does not cover: instance creation
  (`object_LookupAndAllocInstance_4706D7`) takes the part links of
  `graphLinkBits` and one LOD 0 group per part with at most `extraCount`
  meshes, and needs a part table and a LOD 0 table; the anchor iterator
  copies a 6-character anchor name into a 6-byte field with its NUL. The
  game files meet all of these.
- To do: the same checks at load when a tool or a mod writes models.

### D7. Damaged GIF files

- State: `readgif` does not check its data. A damaged GIF file can write past
  its picture or run through the tables of its decoder. No view of the game
  shows a GIF file ([TGA and GIF](formats/menu-pictures.md#gif)).
- To do: the checks and tests that `readbm` and `readtga` have.

## Skipped

### S1. Menu layout editor (swe)

- State: the menu runtime (`src/libs/fett`, built into `swe.lib`) is complete.
  The layout editor is not included: its dialogs, editing commands and menus
  are removed, and the entry points the runtime still references are stubs
  (`gui_dialog_stubs.c`, `swe_editor_stubs.c`, the `*Edit*` slots of the object
  types). The editor could not be started anyway: `editorMode` is only ever
  set to 0.
- To do: bring back the original editor or replace it with external tools.
