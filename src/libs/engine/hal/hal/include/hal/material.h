#pragma once

/**
 * @file material.h
 * @brief HAL material catalog API -- 2048 slots of shader+texture
 *        descriptors consumed by the HAL command builder.
 *
 * A material is a 36-byte bundle of (shader-state, optional texture-
 * handle, alpha parameters, name) that the scene-graph + overlay
 * code reference by 16-bit index. Slot 0 is reserved (never
 * allocatable / never freeable) and slots 1..2047 form the working
 * pool. Free slots are indicated by @c type @c == @c 0.
 *
 * The table storage (@c hal_Materials_79AE80) is defined in hal_material.c.
 *
 * Original source file: hal_material.c (binary).
 */

#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Material catalog                                                   */
/* ------------------------------------------------------------------ */

enum { HAL_MATERIAL_COUNT = 2048 }; /**< Table size -- matches binary. */

/** @brief 2048-slot material table. Slot 0 is reserved. */
extern struct hal_material hal_Materials_79AE80[HAL_MATERIAL_COUNT];

/**
 * @brief Release a material slot -- and its texture if no other slot references the same texture index.
 * @param materialIndex Slot index (1..2047).
 * @return 1 on success, 0 if slot is reserved / already free.
 * @details Slot 0 is protected: @c hal_FreeMaterial(0) returns 0 without side-effects. Freeing an
 *          already-free slot (type == 0) also returns 0.
 *
 * Original: hal.c
 */
char __fastcall hal_FreeMaterial_5697E0(uint16_t materialIndex);

/**
 * @brief Release every non-reserved material slot (1..2047).
 * @details Calls @c hal_FreeMaterial on each allocated slot. Slot 0 is preserved. Always returns 1.
 */
char hal_FreeAllMaterials_569850(void);

/**
 * @brief Allocate the first free material slot and initialise it.
 * @param material Material payload to copy into the slot.
 * @param texInfo Texture descriptor (NULL for untextured materials).
 * @param useDefaults If non-zero, @c ambient / @c diffuse / @c specular / @c shininess / @c type are
 *       reset to defaults before copy.
 * @return Slot index (0..2047) or -1 on failure.
 * @details Scans slots 0..2047 for the first entry with @c type @c == @c 0, then forwards to @c
 *          hal_InitMaterial. Returns -1 if the pool is exhausted.
 */
int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material,
                                             struct hal_tex_info *texInfo,
                                             char useDefaults);

/**
 * @brief Populate a specific material slot (allocation already decided).
 * @return @p slotIndex on success, -1 on failure / invalid slot.
 * @details If @p useDefaults, zeroes @c specular / @c shininess and sets @c ambient / @c diffuse to
 *          1.0, @c type to 2. If @p texInfo is non-NULL, creates a texture (via @c
 *          hal_CreateTexture_569700) and stores the index into the slot (setting type bit 0). If @p
 *          reuseTexture is non-zero, the existing texture slot index residing in the material is passed
 *          to @c hal_CreateTexture for backend-side reuse.
 *
 * Original: hal.c
 */
int16_t __fastcall hal_InitMaterial_569900(int slotIndex,
                                           struct hal_material *material,
                                           struct hal_tex_info *texInfo,
                                           char useDefaults,
                                           char reuseTexture);

/**
 * @brief Update an existing material: reuse texture if dimensions + format unchanged; free + recreate
 *        otherwise.
 * @return Material index on success, -1 on failure.
 * @details Handles the textureless case (material has no texture and @p texInfo is NULL) by
 *          re-initialising in place. Otherwise, falls back to free+create.
 */
int16_t __fastcall hal_UpdateMaterial_569A20(uint16_t materialId,
                                             struct hal_material *material,
                                             struct hal_tex_info *texInfo,
                                             char useDefaults);

#ifdef __cplusplus
}
#endif
