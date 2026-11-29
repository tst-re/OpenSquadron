#pragma once

/**
 * @file camera_types.h
 * @brief Camera-module struct + enum catalog (in-game view / camera system).
 *
 * Faithful layout mirror of the binary's camera.c types. Sizes are
 * asserted in camera_state.c. All matrix/vector members reuse the
 * canonical math typedefs (math_matrix4x3 / math_vec3 / math_quat).
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include <stdint.h>

#include "math/types.h"

/* hal_scene_view is shared with the object module's visibility API; reuse
 * its canonical (layout-identical) definition rather than redefining it. */
#include "object/object_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations for cross-module pointer members. */
struct object_instance_hdr;
struct object_simple_instance;
struct object_deepcopy_instance;
struct layer;

/**
 * @brief Camera mode discriminant (camera_state::type).
 *
 * Original: enum camera_type (camera.c). The binary stores this field as
 * a 16-bit value, so struct members that carry it are declared @c uint16_t
 * and these constants are used as the assigned/compared ordinals.
 */
enum camera_type
{
    CAM_LOOK_AT       = 0x0,
    CAM_FOLLOW        = 0x1,
    CAM_FOLLOW_TARGET = 0x2,
    CAM_FOLLOW_INTERP = 0x3,
    CAM_HANDOFF       = 0x4,
};

/**
 * @brief camera_state::flagWord / camera_template::flagWord bits.
 *
 * Original: enum camera_flags (camera.c, 16-bit storage). Bit 0x04 (orbit
 * in the target's local frame, camera_TickOrbitFollow_45EEA3) and bit 0x100
 * have no enumerator in the original.
 */
enum camera_flags
{
    CAM_FLAG_ACTIVE        = 0x1,
    CAM_FLAG_ROLL_OVERRIDE = 0x2,
    CAM_FLAG_WORLD_ALIGN   = 0x8,
    CAM_FLAG_CINEMATIC     = 0x10,
    CAM_FLAG_CYCLE_TIMER   = 0x20,
    CAM_FLAG_LOS_ADJUST    = 0x40,
    CAM_FLAG_CINE_INPUT    = 0x80,
    CAM_FLAG_BANK_STABLE   = 0x200,
    CAM_FLAG_NO_VELOCITY   = 0x400,
    CAM_FLAG_BANKED_ORBIT  = 0x800,
};

/* hal_scene_view (0x5C bytes) is defined by object/object_types.h and shared
 * with the object visibility API. camera.c uses it via that definition. */
typedef struct hal_scene_view hal_scene_view;

/**
 * @brief Per-camera runtime state slot.
 *
 * Original: struct camera_state (camera.c). 0xF8 bytes.
 */
typedef struct camera_state
{
    uint16_t            flagWord;  /* enum camera_flags bits (16-bit storage) */
    uint16_t            type;      /* enum camera_type ordinal (16-bit storage) */
    uint16_t            subtype;
    uint16_t            pad06;
    int32_t             mode;
    int32_t             viewport;
    math_vec3           pos;
    math_vec3           hpr;
    math_matrix4x3      matrix;
    math_vec3           targetOffset;
    math_vec3           targetOffsetDefault;
    math_matrix4x3     *matrixSrc;
    math_matrix4x3     *targetMatrix;
    math_vec3           targetVec;
    math_vec3           targetVecDefault;
    math_vec3          *altPos;
    float               prevTargetDist;
    float               dampingFactor;
    float               maxAccelFactor;
    float               defaultDamping;
    float               catchUpTimer;
    float               rollOverride;
    float               rollMultiplier;
    float               unknown_B0;
    float               losDebounceTimer;
    float               minTerrainClearance;
    struct camera_state *transSrc;
    struct camera_state *transDst;
    float               transProgress;
    float               transDuration;
    float               postTransTimer;
    /* +0xD0..+0xE8. These two axis slots were named the other way round until
     * the machine code settled it; do NOT "correct" them back. Four
     * independent lines of evidence, all from disassembly:
     *
     *  1. camera_StepPitchYawInput_46078C feeds controller axis 1 into +0xD0
     *     (`fld [ecx+0x706924]` -> `fstp [eax+0xd0]`) and axis 0 into +0xE0.
     *     Axis 1 is the LATERAL stick, proved by vwing_TickFlight_41FCAE
     *     giving the two ailerons equal-and-opposite deflection from it
     *     (+45.0 / -45.0 at 0x5BF7F0 / 0x5BF7F4) -- that is roll, i.e. the
     *     horizontal axis.
     *  2. At 0x46118F the pair goes into math_BuildPureRotation as
     *     (arg2 = +0xD0, arg3 = +0xE0). Holding the others at zero, arg2
     *     leaves the local Y column invariant and arg3 leaves the local X
     *     column invariant -- rotation about the vertical axis is yaw.
     *  3. camera_TickOrbitFollow_45EEA3 passes +0xD0 with axisIndex 1 and
     *     +0xE0 with axisIndex 0 to math_QuatFromAxisIndex_568BB0.
     *  4. camera_SetupRandomOrbitCam_462EC7 gives +0xD0 a full +/-360 deg
     *     range (64 / 0.17777778) and +0xE0 only +/-60 (64 / 1.0666667).
     *
     * The clamp fields follow from the same offsets: the per-craft table at
     * 0x5E8D98 makes +0xD4 a SYMMETRIC limit (45/47/60/...) and +0xE4/+0xE8
     * an ASYMMETRIC min/max (-40..+3, -27..+10, ...) -- symmetric left/right
     * look versus asymmetric up/down look. orbitYawRate at +0xD8 was already
     * named correctly: camera_transform.c integrates it into +0xD0. */
    float               yawAxisInput;           /* +0xD0 */
    float               yawAxisInputLimit;      /* +0xD4 */
    float               orbitYawRate;           /* +0xD8 */
    float               orbitDistanceRate;      /* +0xDC */
    float               pitchAxisInput;         /* +0xE0 */
    float               pitchAxisInputLimitMin; /* +0xE4 */
    float               pitchAxisInputLimitMax; /* +0xE8 */
    float               cycleTimer;
    char               *scriptedActionName;
    uint16_t            targetId;
    uint16_t            pad_F6;
} camera_state;

/**
 * @brief Result of a world-space ray/height query.
 *
 * Original: struct world_query_result. 0x28 bytes. The heightmap queries
 * write only position / normal (+0x00..0x17, QueryHeightAndNormal) or
 * +0x00..0x1F (RaycastHeightmap, on a hit).
 */
#ifndef WORLD_QUERY_RESULT_DEFINED
#define WORLD_QUERY_RESULT_DEFINED
/* Same layout as the owner's definition in world/world.h; whichever header
 * comes first defines the tag. */
struct world_query_result
{
    math_vec3 position;
    math_vec3 normal;
    float     fraction;
    float     distance;
    float     targetVolume;
    const char *hitPartRecord; /* +0x24 hit part record (raytest shape hits), else NULL */
};
#endif
typedef struct world_query_result world_query_result;

/**
 * @brief Per-craft-type input clamp triplet.
 *
 * Original: struct camera_input_limits (camera.c). 0xC bytes.
 */
typedef struct camera_input_limits
{
    /* Storage is camera_InputLimitsByType_5E8D98. The first slot is a single
     * symmetric magnitude and the other two are an asymmetric min/max pair,
     * which is what identifies them: left/right look is symmetric, up/down
     * look is not. See the evidence note on camera_state's axis fields. */
    float yawLimit;      /* -> camera_state.yawAxisInputLimit      (+0xD4) */
    float pitchLimitMin; /* -> camera_state.pitchAxisInputLimitMin (+0xE4) */
    float pitchLimitMax; /* -> camera_state.pitchAxisInputLimitMax (+0xE8) */
} camera_input_limits;

/**
 * @brief Camera ring template entry (one per ring slot per craft type).
 *
 * Original: struct camera_template (camera.c). 0x3C bytes.
 */
typedef struct camera_template
{
    uint16_t         subtype;
    uint16_t         type;      /* enum camera_type ordinal (16-bit storage) */
    uint16_t         flagWord;
    uint16_t         pad06;
    float            damping;
    math_vec3        pos;
    math_vec3        hpr;
    math_vec3        anchorOffset;
    math_vec3        anchorVec;
} camera_template;

/**
 * @brief Default viewport rectangle (width/height + half extents).
 *
 * Original: struct camera_DefaultViewportRects (camera.c). 0x10 bytes.
 */
typedef struct camera_DefaultViewportRects
{
    int32_t viewportWidth;
    int32_t viewportHeight;
    int32_t halfWidth;
    int32_t halfHeight;
} camera_DefaultViewportRects;

#ifdef __cplusplus
}
#endif
