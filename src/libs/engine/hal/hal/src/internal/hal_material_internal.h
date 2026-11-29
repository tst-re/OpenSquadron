#pragma once

/**
 * @file hal_material_internal.h
 * @brief Private layout guards and the assert macro for the HAL material
 *        catalog (hal_material.c).
 */

#include <stddef.h>

#include "gsys/log.h"

#include "hal/material.h"
#include "hal/types.h"

/** Assert that reports and returns; execution continues after it. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Struct layout guards                                               */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct hal_material) == 36,
               "hal_material size changed -- regenerate layout guard.");
_Static_assert(offsetof(struct hal_material, type) == 0x00,
               "hal_material.type offset mismatch.");
_Static_assert(offsetof(struct hal_material, index) == 0x02,
               "hal_material.index offset mismatch.");
_Static_assert(offsetof(struct hal_material, ambient) == 0x04,
               "hal_material.ambient offset mismatch.");
_Static_assert(offsetof(struct hal_material, diffuse) == 0x08,
               "hal_material.diffuse offset mismatch.");
_Static_assert(offsetof(struct hal_material, specular) == 0x0C,
               "hal_material.specular offset mismatch.");
_Static_assert(offsetof(struct hal_material, shininess) == 0x10,
               "hal_material.shininess offset mismatch.");
_Static_assert(offsetof(struct hal_material, field_11) == 0x11,
               "hal_material.field_11 offset mismatch (unaligned).");
_Static_assert(offsetof(struct hal_material, field_13) == 0x13,
               "hal_material.field_13 offset mismatch.");
_Static_assert(offsetof(struct hal_material, name) == 0x14,
               "hal_material.name offset mismatch.");

#ifdef __cplusplus
}
#endif
