#pragma once

/**
 * @file insane_directory_internal.h
 * @brief Checks the layout of the types of the module directory.
 */

#include <stddef.h>

#include "insane/directory.h"

#ifdef __cplusplus
extern "C" {
#endif

_Static_assert(sizeof(struct directory_drive_entry) == 30,
               "directory_drive_entry size changed -- binary layout regression.");
_Static_assert(offsetof(struct directory_drive_entry, letter) == 0, "directory_drive_entry.letter offset");
_Static_assert(offsetof(struct directory_drive_entry, colon)  == 1, "directory_drive_entry.colon offset");
_Static_assert(offsetof(struct directory_drive_entry, name)   == 2, "directory_drive_entry.name offset");

_Static_assert(offsetof(struct directory_vtable, Delete_520C76) == 0x1C, "directory_vtable.Delete_520C76 offset");
_Static_assert(offsetof(struct directory_vtable, reserved) == 0x20, "directory_vtable.reserved offset");

/* 9 pointers x 4 bytes (Win32) == 36 bytes. */
_Static_assert(sizeof(struct directory_vtable) == 36,
               "directory_vtable size changed -- binary layout regression.");

#ifdef __cplusplus
}
#endif
