/**
 * @file game_misc.c
 * @brief Notes on the @c rogueVideo / @c app_LogPrintf builtin handlers.
 *
 * The TU defines no bodies; both handlers are resolved at link time:
 *   - @c rogueVideo handler (@c SetGamma -- mutex + scaled
 *     conversion to @c float + delegate to gfx), in rogue.lib.
 *   - @c app handler (@c LogPrintf -- variadic formatter that
 *     writes both to the debug window (if open) and to the log
 *     file), in boot.lib.
 *
 * Original source files: rogueVideo.c, app.c.
 */

#include <stdarg.h>
#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* vsprintf */

#include "game/builtins.h"
#include "game/m12_5c_state.h"

#include "internal/game_helper_decls.h"

/* rogueKeyboard_ScanToString_4E933B (ctl_KeyboardScanToString) is in
 * rogue.lib (rogueKeyboard.c). */

/* ------------------------------------------------------------------ */
/*  rogueVideo.c handler                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief @c SetGamma(gammaX10) builtin -- adjust display gamma.
 *
 * @p gammaX10 is the gamma value scaled by 10 (so 12 = 1.2, 23 = 2.3);
 * the binary divides by @c 10.0 to recover the @c float passed to
 * @c hal_SetGammaCorrection_56EAD0. Wrapped in a video-lock /
 * unlock pair that guards against concurrent video access.
 *
 * @return @c rogueVideo_Unlock's return (non-zero if the unlock
 *         actually released a lock).
 *
 * Original: rogueVideo_SetGamma (rogueVideo.c @ 0x4E82E2). FCode: SetGamma.
 *
 * Defined in rogue.lib (rogueVideo.c); the builtin-table entry binds to it
 * at link time. Do not define it in game.lib as well (LNK2005).
 */

/* ------------------------------------------------------------------ */
/*  app.c handler                                                      */
/* ------------------------------------------------------------------ */

/* @c app_LogPrintf_587A50 lives in @c boot.lib (boot_log.c); the FCode
 * @c log_printf entry in @c game_BuiltinFuncs_60B470 binds to it at link
 * time. */
