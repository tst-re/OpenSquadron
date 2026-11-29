/**
 * @file input_console.c
 * @brief Console single-character input -- the game's private copy of
 *        the MSVC CRT @c _getch / @c _getch_nolock.
 *
 * In the shipped binary these two functions are the statically-linked
 * MSVC CRT @c _getch (thread-safe) and its @c _nolock inner worker:
 * a pushback slot (@c crt_lib_chbuf_642410), a lazily-opened
 * @c CONIN$ handle (@c crt_lib_coninpfh_644C3C), a
 * @c ReadConsoleInputA loop and the DOS extended-key expansion
 * (@c _getextendedkeycode). The decompiler left the underlying @c CRT helpers leaves
 * as external CRT thunks with no body.
 *
 * The reimplementation targets the same CRT, so it delegates straight
 * to the real @c _getch / @c _getch_nolock instead of re-deriving the
 * console read loop + the CRT-internal pushback/handle globals (those
 * globals live inside the runtime, not here).
 *
 * Original source file: input.c (binary).
 */

#include <conio.h>

#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  crt_lib_getch_lk_5A4370                                        */
/* ------------------------------------------------------------------ */

/** @brief Read one console character without locking (CRT _getch_nolock); -1 on failure, extended keys
 *  return a lead byte first. */
int crt_lib_getch_lk_5A4370(void) {
    return _getch_nolock();
}

/* ------------------------------------------------------------------ */
/*  crt_lib_getch_5A4340                                                */
/* ------------------------------------------------------------------ */

/** @brief Read one console character under the console lock (CRT _getch). */
int crt_lib_getch_5A4340(void) {
    return _getch();
}
