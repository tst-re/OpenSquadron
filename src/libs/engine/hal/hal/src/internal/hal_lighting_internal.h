#pragma once

/**
 * @file hal_lighting_internal.h
 * @brief Private light pool, cache and geometry state owned by hal_lighting.c.
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/lighting.h"
#include "hal/types.h"
#include "math/matrix.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Pool capacity: 0x6D2758..0x6D3258, 32 * 0x58 = 0xB00. */
enum { HAL_LIGHT_POOL_CAPACITY = 32 };

/** Lighting cache slots: indexed by the low 10 bits of the normal index. */
enum { HAL_LIGHT_CACHE_SLOTS = 1024 };

/**
 * @brief Lighting cache entry -- 44 B.
 *
 * Holds the accumulated light terms of one normal. The entry stores the full
 * 16-bit normal index and the shininess it was computed with.
 *
 * Original: d3d_light_cache_entry (typelib index 765).
 */
struct hal_light_cache_entry {
    float    ambientR;
    float    ambientG;
    float    ambientB;
    float    diffuseR;
    float    diffuseG;
    float    diffuseB;
    float    specularR;
    float    specularG;
    float    specularB;
    float    shininess;
    uint16_t normalIndex;
    uint16_t _pad;
};

_Static_assert(sizeof(struct hal_light_cache_entry) == 44,
               "hal_light_cache_entry must be 44 bytes");
_Static_assert(offsetof(struct hal_light_cache_entry, normalIndex) == 0x28,
               "hal_light_cache_entry.normalIndex must be at +0x28");

_Static_assert(sizeof(struct hal_light_node) == 88,
               "hal_light_node must be 88 bytes");

/* ------------------------------------------------------------------ */
/*  Light pool and cache                                               */
/* ------------------------------------------------------------------ */

extern struct hal_light_node   hal_LightPool_6D2758[HAL_LIGHT_POOL_CAPACITY];
extern struct hal_light_node  *hal_LightFreeList_6D271C;
extern struct hal_light_node  *hal_LightActiveList_6D2750;
extern struct hal_light_node  *hal_LightSecondaryList_6DE2E0;
extern int                     hal_LightCacheBitmask_6DE258[32];
extern struct hal_light_cache_entry hal_LightCache_6D3258[HAL_LIGHT_CACHE_SLOTS];
extern struct math_matrix4x3   hal_LightViewMatrix_6D2720;

/* ------------------------------------------------------------------ */
/*  Lighting inputs                                                    */
/* ------------------------------------------------------------------ */

extern void                   *hal_LightVertices_6D270C;
extern void                   *hal_LightNormals_6D2708;
extern int                     hal_LightNormalCount_6D2714;
extern struct hal_material    *hal_LightMaterial_6D2710;
extern int                     hal_LightVertexCount_6DE2DC;
extern uint8_t                 hal_LightVerticesAreFloat_6DE2D8;
extern uint8_t                 hal_LightNormalsAreFloat_6D2718;

#ifdef __cplusplus
}
#endif
