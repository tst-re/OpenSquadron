#pragma once

/**
 * @file raytest.h
 * @brief Ray tests against object instances: world bounding sphere (cached
 *        per instance pool slot) and the per-part collision shapes of a
 *        model (oriented boxes and world-Y cylinders).
 *
 * Callers pass a ray as an origin plus an unnormalized ray vector whose
 * length is the ray length; hit fractions are along that vector.
 *
 * Original file: unnamed object file between camera.c and controller.c
 * (no assert strings).
 */

#include <stdint.h>
#include <stddef.h>

#include "math/types.h"   /* math_vec3, math_matrix4x3 */

#ifdef __cplusplus
extern "C" {
#endif

struct object_simple_instance;
struct object_part;
struct world_query_result;

/**
 * @brief World-space bounding sphere of an instance (16 bytes).
 *
 * Original: raytest_bsphere.
 */
typedef struct raytest_bsphere
{
    math_vec3 center;        /* +0x00 world-space centre */
    float     radiusSquared; /* +0x0C world-space radius^2 */
} raytest_bsphere;
_Static_assert(sizeof(raytest_bsphere) == 16, "raytest_bsphere must be 16 bytes");
_Static_assert(offsetof(raytest_bsphere, radiusSquared) == 0x0C, "raytest_bsphere.radiusSquared at +0x0C");

/**
 * @brief One record of a model's collision shape table (28 bytes).
 *
 * The table hangs off hob_object +0x58 and ends at partIdx 0xFF.
 * shapeType 0: oriented box, boxMin / boxMax are opposite corners in part
 * space. shapeType 1: cylinder along world Y, boxMin is the base centre in
 * part space, boxMax.x the height, boxMax.y the radius^2, boxMax.z unused.
 *
 * Original: raytest_shape_entry.
 */
typedef struct raytest_shape_entry
{
    uint8_t   shapeType; /* +0x00 0 = box, 1 = Y cylinder, other = end of walk */
    uint8_t   partIdx;   /* +0x01 instance part index, 0xFF ends the table */
    uint8_t   pad02[2];  /* +0x02 */
    math_vec3 boxMin;    /* +0x04 */
    math_vec3 boxMax;    /* +0x10 */
} raytest_shape_entry;
_Static_assert(sizeof(raytest_shape_entry) == 28, "raytest_shape_entry must be 28 bytes");
_Static_assert(offsetof(raytest_shape_entry, partIdx) == 0x01, "raytest_shape_entry.partIdx at +0x01");
_Static_assert(offsetof(raytest_shape_entry, boxMin) == 0x04, "raytest_shape_entry.boxMin at +0x04");
_Static_assert(offsetof(raytest_shape_entry, boxMax) == 0x10, "raytest_shape_entry.boxMax at +0x10");

/** World bounding spheres, indexed by instance poolSlotIdx - 1 (0x7071E0). */
extern raytest_bsphere raytest_BoundingSphereCache_7071E0[128];
/** Shared sphere returned when the instance pool is exhausted (0x64AEB0). */
extern raytest_bsphere raytest_BSphereFallback_64AEB0;

/**
 * @brief Ray versus target test: bounding-sphere reject, then either the per-part shape test or a
 *        sphere hit.
 * @param target Instance tested (header.modelData must be valid).
 * @param sourcePos Ray origin, world space.
 * @param rayDir Ray vector, world space; its length is the ray length.
 * @param outResult Optional hit record (40 bytes); NULL skips it.
 * @return 1 on hit, 0 on miss.
 * @details The world bounding sphere comes from raytest_GetCachedBoundingSphere_465E74. Three rejects,
 *          in order: origin outside the sphere and the ray pointing away (a NaN projection also
 *          rejects), discriminant <= 0 or NaN, hit distance beyond the ray length. A model with a shape
 *          table (hob_object +0x58 nonzero) then returns raytest_TestRayVsShapes_464AE4, which decides
 *          the result and fills outResult itself.
 */
int __cdecl raytest_TestSphereVsRay_464840(struct object_simple_instance *target, math_vec3 *sourcePos,
                                           math_vec3 *rayDir, struct world_query_result *outResult);
/**
 * @brief Ray versus the per-part collision shapes of a model.
 * @param target Instance with a shape table.
 * @param sourcePos Ray origin, world space.
 * @param rayDir Ray vector, world space; its length is the ray length.
 * @param outResult Optional hit record (40 bytes); NULL skips it.
 * @return 1 on hit, 0 when no shape hits.
 *
 * Original: camera.c
 */
int __cdecl raytest_TestRayVsShapes_464AE4(struct object_simple_instance *target, math_vec3 *sourcePos,
                                           math_vec3 *rayDir, struct world_query_result *outResult);
/**
 * @brief World matrix of a model part: the part matrix multiplied by every parent matrix up to the
 *        root.
 * @param part Part to resolve (object_part, parent link at links[2]).
 * @param scratch Caller-owned buffer of two matrices (96 bytes).
 * @return Read-only pointer to the world matrix (part->matrix or scratch).
 * @details A root part (links[2] == NULL) returns the address of its own matrix. Otherwise each step
 *          computes parent.matrix x accum into scratch[1], scratch[0], ... alternately and returns the
 *          last product, which lives in the caller's scratch.
 *
 * Original: camera.c
 */
math_matrix4x3 *__cdecl raytest_GetPartWorldMatrix_465E03(struct object_part *part, math_matrix4x3 *scratch);
/**
 * @brief World bounding sphere of an instance, computed once per instance pool slot.
 * @param instance Instance (header.modelData must be valid).
 * @return Read-only pointer to the sphere entry (16 bytes).
 * @details header.poolSlotIdx (1-based byte) nonzero: returns
 *          raytest_BoundingSphereCache_7071E0[poolSlotIdx - 1] without recomputing. Otherwise pops a
 *          slot from object_InstancePoolFreeList_707A00 (head is
 *          object_InstancePoolFreeListHead_7079E0, empty at 0, so entry [0] is never handed out),
 *          stores it in poolSlotIdx and fills the entry. When the pool is empty the shared
 *          raytest_BSphereFallback_64AEB0 is filled and returned; the next call overwrites it.
 *
 * Original: camera.c
 */
raytest_bsphere *__cdecl raytest_GetCachedBoundingSphere_465E74(struct object_simple_instance *instance);
/**
 * @brief Ray versus bounding sphere, returning only the hit fraction.
 * @param target Instance tested (header.modelData must be valid).
 * @param sourcePos Ray origin, world space.
 * @param rayDir Ray vector, world space; its length is the ray length.
 * @return Hit fraction, or -1.0f on miss.
 * @details Same sphere and rejects as raytest_TestSphereVsRay_464840, but never uses the shape table
 *          and writes nothing. The fraction is hitDistance / rayLength (negative when the origin is
 *          inside the sphere).
 */
float __cdecl raytest_GetSphereRayHitFraction_465FEB(struct object_simple_instance *target, math_vec3 *sourcePos,
                                                     math_vec3 *rayDir);
/**
 * @brief World-space centre of an instance's bounding sphere.
 * @param instance Instance (header.modelData must be valid).
 * @param outCenter Receives the centre (12 bytes).
 * @details outCenter = part0.matrix applied to modelData->boundingSphereCenter (no caching, no radius).
 */
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);

#ifdef __cplusplus
}
#endif
