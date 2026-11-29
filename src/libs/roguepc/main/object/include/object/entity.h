#pragma once

/**
 * @file entity.h
 * @brief Common state prefix of the level-entity vars structs.
 *
 * Every level entity handler (gun turrets, walkers, AI craft, static
 * objects, ...) keeps its state in a per-type struct whose first 52 bytes
 * are the same: the object's pose followed by the pointer to its render
 * instance. `message_object.positionPtr` points into the pose and
 * `message_object.target` is a copy of `inst`.
 *
 * Original: object_vars_hdr
 */

#include <stddef.h>

#include "math/types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct object_simple_instance;

/** State prefix shared by the entity vars structs (52 B). */
struct object_vars_hdr
{
    math_pose pose;                          /* +0x00 position, axes, velocity */
    struct object_simple_instance *inst;     /* +0x30 render instance */
};
_Static_assert(sizeof(struct object_vars_hdr) == 52, "object_vars_hdr must be 52 bytes");
_Static_assert(offsetof(struct object_vars_hdr, pose) == 0x00, "object_vars_hdr.pose at +0x00");
_Static_assert(offsetof(struct object_vars_hdr, inst) == 0x30, "object_vars_hdr.inst at +0x30");

#ifdef __cplusplus
}
#endif
