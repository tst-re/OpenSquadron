/**
 * @file game_misc.c
 * @brief Ports of the @c rogueVideo / @c app_LogPrintf builtin handlers
 *        (cross-namespace tail of the M12.5 cycle).
 *
 * Bodies in this TU:
 *   - 1 @c rogueVideo handler (@c SetGamma -- mutex + scaled
 *     conversion to @c float + delegate to gfx).
 *   - 1 @c app handler (@c LogPrintf -- variadic formatter that
 *     writes both to the debug window (if open) and to the log
 *     file).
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
 * Unit 4b de-stub: the real implementation now lives in rogue.lib
 * (rogueVideo.c). The game.lib duplicate was removed to resolve LNK2005;
 * the builtin-table entry binds to rogue.lib's definition at link time.
 */

/* ------------------------------------------------------------------ */
/*  app.c handler                                                      */
/* ------------------------------------------------------------------ */

/* @c app_LogPrintf_587A50 already lives in @c boot.lib (M11.1 port:
 * see @c src/libs/boot/src/boot_log.c). The FCode @c log_printf
 * builtin entry in @c game_BuiltinFuncs_60B470 resolves to that
 * body at link time -- no game.lib-side definition needed. The
 * earlier @c game_builtin_stubs.c stub was a deferred no-op shim
 * that the M11.1 link was still satisfying via the boot.lib copy
 * (the stub never won the link because boot.lib pulled the symbol
 * first). With the stub now removed (M12.5c), boot.lib's
 * @c app_LogPrintf body is the unique definition. */
