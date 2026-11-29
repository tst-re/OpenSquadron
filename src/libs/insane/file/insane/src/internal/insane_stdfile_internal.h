#pragma once

/**
 * @file insane_stdfile_internal.h
 * @brief Private INSANE StdFile struct-layout guards.
 */

#include "insane/stdfile.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 13 function pointers x 4 bytes (Win32) == 52 bytes. */
_Static_assert(sizeof(struct stdfile_file_vtable) == 52,
               "stdfile_file_vtable size changed -- binary layout regression.");

#ifdef __cplusplus
}
#endif
