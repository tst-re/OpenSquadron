#pragma once

/**
 * @file insane_stdfile_internal.h
 * @brief Checks of the layout of the table of the FILE service.
 */

#include <stddef.h>

#include "insane/stdfile.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 13 function pointers x 4 bytes (Win32) == 52 bytes. */
_Static_assert(sizeof(struct stdfile_file_vtable) == 52,
               "stdfile_file_vtable size changed -- binary layout regression.");

/* The libraries polyglot and resource call the FILE service through the table of a FILIO layer, so the first seven
 * functions of both tables have the same order. */
#define STDFILE_CHECK_SLOT(slot, layer_slot)                                                                       \
    _Static_assert(offsetof(struct stdfile_file_vtable, slot) == offsetof(struct insane_filio_vtable, layer_slot), \
                   "stdfile_file_vtable does not start with the functions of a FILIO layer")

STDFILE_CHECK_SLOT(Open_51D360, Open);
STDFILE_CHECK_SLOT(Close_51D378, Close);
STDFILE_CHECK_SLOT(Read_51D38D, Read);
STDFILE_CHECK_SLOT(Write_51D3A9, Write);
STDFILE_CHECK_SLOT(Tell_51D3C5, Tell);
STDFILE_CHECK_SLOT(Seek_51D3DA, Seek);
STDFILE_CHECK_SLOT(Flush_51D3F6, Flush);
_Static_assert(sizeof(struct insane_filio_vtable) == offsetof(struct stdfile_file_vtable, GetSizeViaTell_51D40B),
               "the functions of stdfile itself follow those of a FILIO layer");

#ifdef __cplusplus
}
#endif
