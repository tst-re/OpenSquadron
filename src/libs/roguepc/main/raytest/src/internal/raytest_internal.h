#pragma once

/**
 * @file raytest_internal.h
 * @brief Module-private declarations of raytest.lib: the x87 compare
 *        macros, the world_query_result layout mirror, layout guards on the
 *        object.lib types the ray tests read, and the cross-module globals.
 *
 * object_simple_instance, object_part, object_instance_hdr and hob_object
 * come from object/object_types.h; math_TransformPoint_568950,
 * math_Vec3Normalize_568A80, math_Vec3NormalizeTo_568AC0 and
 * math_MultiplyMatrix4x3_5682E0 from math.lib. The CRT sqrt (crt_lib_sqrt_59E274
 * in the original image, double in / double out) is <math.h> sqrt.
 *
 * Original file: unnamed object file between camera.c and controller.c
 * (no assert strings).
 */

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#include "math/types.h"
#include "math/vec.h"
#include "math/matrix.h"
#include "object/object_types.h"
#include "raytest/raytest.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * x87 compares. The original compares with fcom/fcomp, fnstsw ax and
 * test ah,<mask>. An unordered result (a NaN operand) sets C3, C2 and C0, so
 * a branch on C0 (mask 01h) or on C3 (mask 40h) is also taken for NaN, while
 * the plain C relational operators are false for NaN. These macros give the
 * original outcome; operands are evaluated more than once, so pass plain
 * values (a local, a field), never a call. Same meaning as the AI_X87_*
 * macros of ai.lib / aiMovement.lib.
 */
/** test ah,01h branch taken: a < b or unordered. */
#define RAYTEST_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
/** test ah,41h branch taken: a <= b or unordered. */
#define RAYTEST_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))
/** test ah,40h branch taken: a == b or unordered. */
#define RAYTEST_X87_EQ_OR_UNORD(a, b)   (!((a) < (b) || (a) > (b)))

/* ================================================================== */
/*  Cross-module struct mirrors (layout of the original; not owned)    */
/* ================================================================== */

/**
 * @brief Ray / height query hit record (40 bytes). Original: world_query_result.
 *
 * hitPartRecord is the address of the hit part's 10-byte record in the
 * model's part-name table (hob_object +0x28), or NULL.
 */
typedef struct world_query_result
{
    math_vec3   position;      /* +0x00 */
    math_vec3   normal;        /* +0x0C */
    float       fraction;      /* +0x18 */
    float       distance;      /* +0x1C */
    float       targetVolume;  /* +0x20 */
    const char *hitPartRecord; /* +0x24 */
} world_query_result;
_Static_assert(sizeof(world_query_result) == 40, "world_query_result must be 40 bytes");
_Static_assert(offsetof(world_query_result, normal) == 0x0C, "world_query_result.normal at +0x0C");
_Static_assert(offsetof(world_query_result, fraction) == 0x18, "world_query_result.fraction at +0x18");
_Static_assert(offsetof(world_query_result, distance) == 0x1C, "world_query_result.distance at +0x1C");
_Static_assert(offsetof(world_query_result, targetVolume) == 0x20, "world_query_result.targetVolume at +0x20");
_Static_assert(offsetof(world_query_result, hitPartRecord) == 0x24, "world_query_result.hitPartRecord at +0x24");

/* Offsets of the object.lib fields read here (object/object_types.h). */
_Static_assert(offsetof(struct hob_object, partNameTable) == 0x28, "hob_object.partNameTable at +0x28");
_Static_assert(offsetof(struct hob_object, boundingRadiusSquared) == 0x48, "hob_object.boundingRadiusSquared at +0x48");
_Static_assert(offsetof(struct hob_object, boundingSphereCenter) == 0x4C, "hob_object.boundingSphereCenter at +0x4C");
_Static_assert(offsetof(struct hob_object, shapeTable) == 0x58, "hob_object shape table at +0x58");
_Static_assert(offsetof(struct object_part, links) == 0x00, "object_part.links at +0x00");
_Static_assert(offsetof(struct object_part, matrix) == 0x1C, "object_part.matrix at +0x1C");
_Static_assert(sizeof(struct object_part) == 0x4C, "object_part must be 76 bytes");
_Static_assert(offsetof(struct object_instance_hdr, flagWord) == 0x08, "object_instance_hdr.flagWord at +0x08");
_Static_assert(offsetof(struct object_instance_hdr, poolSlotIdx) == 0x0B, "object_instance_hdr.poolSlotIdx at +0x0B");
_Static_assert(offsetof(struct object_simple_instance, part0) == 0x0C, "object_simple_instance.part0 at +0x0C");

/* hob_object +0x58: the model's collision shape table (relocated at load). */
#define RAYTEST_HOB_SHAPE_TABLE(model)  ((model)->shapeTable)

/** object_part.links[2] is the parent part (NULL at the root). */
#define RAYTEST_PART_PARENT(part)       ((struct object_part *)(part)->links[2])

/* ================================================================== */
/*  Cross-module globals (defined by object.lib; extern only here)     */
/* ================================================================== */

/* Instance pool free list: head is a u16 count, empty at 0. */
extern uint16_t object_InstancePoolFreeListHead_7079E0;   /* 0x7079E0 */
extern char     object_InstancePoolFreeList_707A00[128];  /* 0x707A00 */

#ifdef __cplusplus
}
#endif
