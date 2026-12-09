#pragma once

/**
 * @file scoundrel.h
 * @brief Scoundrel game layer -- public entry points.
 *
 * Namespace prefixes: game_, app_, swe_, sobj_, script_, config_, text_,
 *                     smapn_, stxt_, sgfx_, sanim_, sscr_, srad_, sarr_,
 *                     sfld_, slnk_
 * Original source files: Main.c, FettMain.c, app.c, swe.c, Object.c,
 *                        script.c, config.c, text.c, O_*.c, ...
 *
 * Placeholder: only scoundrel_Init is declared here (see docs/DEFERRED.md, D4).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Placeholder initialiser. Does nothing and returns 0 (success).
 * @return 0 on success, non-zero on failure.
 */
int scoundrel_Init(void);

#ifdef __cplusplus
}
#endif
