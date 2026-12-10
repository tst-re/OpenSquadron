/**
 * @file game_state.c
 * @brief Storage for the @c game_ namespace globals.
 *
 * Holds the thread index, the per-frame counter, the splash overlay
 * pool pointer, the splash animation clock and the held-button
 * bitmasks.
 *
 * See @c include/game/game.h for the full per-global Doxygen.
 *
 * Original source file: game.c (binary, frontend tree).
 */

#include <stddef.h>     /* NULL */

#include "game/game.h"

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image.
 */
int  game_ThreadIndex_704FF0     = 0;
/* game_DataResourceId_7051F0 is defined in gsys_resource_state.c (library gsys). */
int  render_FrameCounter_704FE4  = 0;

/* Splash / front-end globals. */
struct layers_pool *game_shadowPool_6493E0 = NULL;
float               title_ScreenElapsed_64A978     = 0.0f;
/* game_ButtonsPressed_647CF8 is defined in input.lib (input_menu.c). */
int                 game_ButtonsHeld_647D08[4]    = {0, 0, 0, 0};
