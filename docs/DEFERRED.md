# Deferred and skipped work

State as checked in the source. Deferred = planned later; skipped = out of
scope for now.

## Deferred

### D1. Glide renderer

- State: source in `src/libs/engine/hal/glide` (about 4100 lines,
  `glide.vcxproj`), not in the solution and not linked. Stand-ins:
  `src/app/OpenSquadron/glide_stub.c` (`glide_sub_573D40` returns 1) and
  `glide_RestoreAllTextures_570FD0` in `main.c` (returns 0). Switch `-d` can
  still select a Glide device, with no backend behind it.
- To do: no Glide port; an OpenGL renderer is planned instead (a new backend
  behind `hal/backend.h`, see [ROADMAP.md](ROADMAP.md)).

### D2. Floating-point (non-MMX) sound mixer

- State: music and the integer (MMX) mixer are ported; the MMX code is
  bit-exact scalar C. The float path is not: `snd_fpu.c` has 20+ empty `STUB`
  functions, the FPU branches in `snd_channel.c` and the float bus in
  `snd_mmx.c` (`snd_MixUseFloat_7C173B`) are never taken.
  `snd_AllocMixer_59AA30` always selects the integer path.
- To do: port the float kernels or delete the dead branches. The header
  comment in `snd/snd.h` ("deferred indefinitely") is out of date.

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

## Skipped

### S1. Menu layout editor (swe)

- State: the menu runtime (`src/libs/fett`, built into `swe.lib`) is complete.
  The layout editor is not included: its dialogs, editing commands and menus
  are removed, and the entry points the runtime still references are stubs
  (`gui_dialog_stubs.c`, `swe_editor_stubs.c`, the `*Edit*` slots of the object
  types). The editor could not be started anyway: `editorMode` is only ever
  set to 0.
- To do: bring back the original editor or replace it with external tools.
