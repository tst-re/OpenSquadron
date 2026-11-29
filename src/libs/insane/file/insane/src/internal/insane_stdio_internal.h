#pragma once

/**
 * @file insane_stdio_internal.h
 * @brief Private INSANE Stdio module layout checks.
 *
 * The module has no private state beyond the two module-scope globals
 * already declared in the public header, so this file only carries the
 * struct-layout guards.
 */

#include "insane/filio.h"
#include "insane/stdio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Sanity checks: guard against struct-layout regressions. -- */

/* 7 function pointers x 4 bytes (Win32) == 28 bytes. The canonical
 * filio_vtable from the binary uses Open/Close/Read/Write/Tell/Seek/
 * GetSize at the 7 slots. */
_Static_assert(sizeof(struct insane_filio_vtable) == 28,
               "insane_filio_vtable size changed -- FILIO ABI regression.");

/* The typed stdio vtable has the same 28-byte footprint but slot 6 is
 * Flush, not GetSize. A consumer that holds a @c insane_filio_vtable*
 * resolved from @c FILIO=insane_stdio must not invoke slot 6 --
 * stdio's Flush and the FILIO ABI's GetSize share only the calling
 * convention (@c int (void*)), not the semantics. This is latent in
 * production: stdio always sits below a higher FILIO layer that
 * wraps it. */
_Static_assert(sizeof(struct stdio_filio_vtable) == 28,
               "stdio_filio_vtable size changed -- binary layout regression.");

#include <stddef.h>

_Static_assert(offsetof(struct stdio_filio_vtable, Open_520A93)  == 0x00, "Open offset");
_Static_assert(offsetof(struct stdio_filio_vtable, Close_520ABF) == 0x04, "Close offset");
_Static_assert(offsetof(struct stdio_filio_vtable, Read_520AD0)  == 0x08, "Read offset");
_Static_assert(offsetof(struct stdio_filio_vtable, Write_520AEB) == 0x0C, "Write offset");
_Static_assert(offsetof(struct stdio_filio_vtable, Tell_520B06)  == 0x10, "Tell offset");
_Static_assert(offsetof(struct stdio_filio_vtable, Seek_520B17)  == 0x14, "Seek offset");
_Static_assert(offsetof(struct stdio_filio_vtable, Flush_520B30) == 0x18, "Flush offset");

#ifdef __cplusplus
}
#endif
