/**
 * @file glide_ready.c
 * @brief glide_sub_573D40, the per-frame renderer-ready predicate.
 *
 * The 3-byte body sits at 0x573D40, after the TSC helpers (0x573D10) and
 * before glide_SwapBuffers_573D50, with 16-byte alignment on both sides, so
 * its object file is not certain. It is kept in its own file so that the
 * frame loops that call it do not pull the Glide command interpreter
 * (glide_draw.c) into links that do not use the Glide backend.
 */

#include "internal/glide_internal.h"

char glide_sub_573D40(void)
{
    return 1;
}
