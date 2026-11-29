/**
 * @file game_state.c
 * @brief Storage for the @c game_ namespace globals.
 *
 * M14.1 seeded 4 zero-init globals (resource handle ids, Expansion
 * Pak flag, per-frame counter). M14.2 adds 4 more (splash overlay
 * pool pointer, splash animation clock, per-controller button
 * bitmasks).
 *
 * See @c include/game/game.h for the full per-global Doxygen.
 *
 * Original source file: game.c (binary, frontend tree).
 */

#include <stddef.h>     /* NULL */

#include "game/game.h"

/* M14.1 globals. */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
int  game_ThreadIndex_704FF0     = 0;
/* game_DataResourceId_7051F0 is defined in gsys_resource_state.c (library gsys). */
int  render_FrameCounter_704FE4  = 0;

/* M14.2 globals. */
struct layers_pool *game_shadowPool_6493E0 = NULL;
float               title_ScreenElapsed_64A978     = 0.0f;
/* game_ButtonsPressed_647CF8 is defined in input.lib (input_menu.c). */
int                 game_ButtonsHeld_647D08[4]    = {0, 0, 0, 0};
