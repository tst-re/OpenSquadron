#pragma once

/**
 * @file towCable_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        towCable.lib translation unit.
 *
 * towCable.lib implements the Snowspeeder tow-cable weapon (fire / pay out /
 * catch / release against AT-AT legs). It links only math.lib (ProjectReference);
 * the object / camera / world / gsys / hal / app public headers are included
 * for their type definitions and prototypes only -- every callee outside math
 * resolves at the final EXE link (speeder + craft call back into towCable, so
 * no reverse ProjectReference is possible).
 *
 * None of this is part of the public API; keep it out of include/towCable/.
 *
 * Original source file: towcable.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"

#include "object/object_types.h"   /* object_instance_hdr, object_part, object_simple_instance, hal_scene_view, hob_object */
#include "object/object.h"         /* object_LoadModel / LookupSimpleModel / AllocSimpleInstance / DisposeInstance / QueueIfVisible */
#include "camera/camera_types.h"   /* camera_state */
#include "world/world.h"           /* world_QueryHeightAndNormal_4C8BA0, world_query_result */
#include "gsys/memory.h"           /* gsys_Malloc_5846F0, gsys_free_584960 (__stdcall) */

#include <assert.h>

#include "towCable/towCable.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  CRT runtime shims + decompiler pseudocode primitives                     */
/* ================================================================== */

#define qmemcpy memcpy

#include "gsys/log.h"              /* gsys_ReportFatalAssert */

/** @brief Stand-in for the binary's _assert(msg,file,line); execution continues after the report in the original. */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  towCable-owned types                                              */
/* ================================================================== */

/** @brief Values of tow_cable_state_record.state. Original: tow_cable_state. */
enum tow_cable_state
{
    TOWCABLE_IDLE       = 0,   /* no cable */
    TOWCABLE_FIRED      = 1,   /* fired; waits for the speeder to move off the firing point */
    TOWCABLE_PAYING_OUT = 2,   /* links laid behind the speeder */
    TOWCABLE_CAUGHT     = 3,   /* wrapped around the AT-AT legs */
    TOWCABLE_RELEASED   = 4,   /* dropped; links fall onto the terrain, then idle */
};

/**
 * @brief One tow-cable link slot: link point, fall speed and segment matrix
 *        at the head, paired with an object_simple_instance at the tail
 *        (224 B). Original: tow_cable_instance (struct 1272).
 *
 * basis is the link's segment matrix: column 2 (m[2], m[5], m[8]) is the
 * link direction scaled by its length, row 2 (m[6], m[7], m[8]) is used as
 * the render bounds offset.
 */
struct tow_cable_instance
{
    math_vec3      position;   /* +0x00 link start point */
    float          fallSpeed;  /* +0x0C vertical speed in state RELEASED (+Y is down) */
    math_matrix4x3 basis;      /* +0x10 segment matrix (BuildSegmentBasis) */
    struct object_simple_instance inst; /* +0x40 */
    uint8_t        isActive;   /* +0xDC */
    uint8_t        grounded;   /* +0xDD set once the link rests on the terrain */
    uint8_t        pad[2];     /* +0xDE */
};
_Static_assert(sizeof(struct tow_cable_instance) == 224, "tow_cable_instance must be 224 bytes");
_Static_assert(offsetof(struct tow_cable_instance, fallSpeed) == 0x0C, "tow_cable_instance.fallSpeed @ +0x0C");
_Static_assert(offsetof(struct tow_cable_instance, basis)     == 0x10, "tow_cable_instance.basis @ +0x10");
_Static_assert(offsetof(struct tow_cable_instance, inst)      == 0x40, "tow_cable_instance.inst @ +0x40");
_Static_assert(offsetof(struct tow_cable_instance, isActive)  == 0xDC, "tow_cable_instance.isActive @ +0xDC");
_Static_assert(offsetof(struct tow_cable_instance, grounded)  == 0xDD, "tow_cable_instance.grounded @ +0xDD");

/** @brief Preallocated 60-slot cable link pool. Original: tow_cable_fleet (struct 1271). */
struct tow_cable_fleet
{
    struct tow_cable_instance instances[60];
};
_Static_assert(sizeof(struct tow_cable_fleet) == 13440, "tow_cable_fleet must be 13440 bytes");

/** @brief 4 AT-AT leg anchor transforms (position first). Original: atat_leg_anchor_set (struct 1274). */
struct atat_leg_anchor_set
{
    math_vec3 anchors[4];
};
_Static_assert(sizeof(struct atat_leg_anchor_set) == 48, "atat_leg_anchor_set must be 48 bytes");

/**
 * @brief Tow-cable state machine record (84 B). Original: tow_cable_state_record
 *        (struct 1270). state holds an enum tow_cable_state value.
 */
struct tow_cable_state_record
{
    uint8_t   state;               /* +0x00 enum tow_cable_state */
    uint8_t   activeSlot;          /* +0x01 newest link slot */
    uint8_t   segmentCount;        /* +0x02 links in use (<= 60) */
    uint8_t   hasTargetPos;        /* +0x03 */
    math_pose xform;               /* +0x04 launch pose (48 B) */
    math_vec3 targetPos;           /* +0x34 */
    math_vec3 leadAnchor;          /* +0x40 */
    float     leadAnchorFallSpeed; /* +0x4C */
    uint32_t  fireSerial;          /* +0x50 incremented by every FireCable */
};
_Static_assert(sizeof(struct tow_cable_state_record) == 84, "tow_cable_state_record must be 84 bytes");
_Static_assert(offsetof(struct tow_cable_state_record, xform)               == 0x04, "state.xform @ +0x04");
_Static_assert(offsetof(struct tow_cable_state_record, targetPos)           == 0x34, "state.targetPos @ +0x34");
_Static_assert(offsetof(struct tow_cable_state_record, leadAnchor)          == 0x40, "state.leadAnchor @ +0x40");
_Static_assert(offsetof(struct tow_cable_state_record, leadAnchorFallSpeed) == 0x4C, "state.leadAnchorFallSpeed @ +0x4C");
_Static_assert(offsetof(struct tow_cable_state_record, fireSerial)          == 0x50, "state.fireSerial @ +0x50");

/* ================================================================== */
/*  Cross-module struct mirrors (no public header carries them)       */
/* ================================================================== */

/**
 * @brief MSG_EVENT_RENDER payload (12 B). Original: view_render_context.
 *
 * Mirror: the type is owned by the unported viewport/render dispatcher and
 * only exists as private mirrors (craft, speeder, weapons2, ...). RenderSegments
 * reads ->camera only.
 */
struct view_render_context
{
    struct hal_scene_view *camera;      /* +0x00 */
    void               *_unused4;    /* +0x04 */
    void              **shadowList;  /* +0x08 */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/**
 * @brief Viewport record (partial mirror; RenderSegments reads
 *        [0].activeCamera). Original: viewport_state (300 B).
 *
 * Mirror: viewport.lib is unported and no public header defines
 * viewport_state; every consumer carries a private copy. Only activeCamera
 * (+0x04) is laid out here.
 */
struct viewport_state_slice
{
    uint8_t  activeFlag;               /* +0x00 */
    uint8_t  pad01[3];                 /* +0x01 */
    struct camera_state *activeCamera; /* +0x04 */
    uint8_t  _tail[292];               /* +0x08: opaque remainder to 300 B */
};
_Static_assert(sizeof(struct viewport_state_slice) == 300,
               "viewport_state_slice must be 300 bytes");
_Static_assert(offsetof(struct viewport_state_slice, activeCamera) == 0x04,
               "viewport_state.activeCamera must be at +0x04");
_Static_assert(offsetof(struct camera_state, pos) == 0x10, "camera_state.pos @ +0x10");

/* ================================================================== */
/*  towCable-owned globals (defined in towCable_globals.c)            */
/* ================================================================== */

extern struct tow_cable_fleet        *towCable_FleetPtr_7080F8;
extern struct tow_cable_state_record  towCable_State_708100;

/* Tuning constants (rdata). */
extern float towCable_ZeroLength_5BF764;        /* 0.0f */
extern float towCable_LinkLength_5BF768;        /* 0.33f (0x3EA8F5C3) */
extern float towCable_WrapPullSpeed_5BF76C;     /* 0.42f (0x3ED70A3D) */
extern float towCable_WrapMinAnchorDist_5BF770; /* 0.17f (0x3E2E147B) */
extern float towCable_FallGravity_5BF774;       /* 0.22f (0x3E6147AE) */
extern float towCable_RenderDistBase_5BF778;    /* 1.2f */
extern float towCable_RenderScaleMul_5BF77C;    /* 6.2f */
extern float towCable_RenderMinScale_5BF780;    /* 1.0f */
extern float towCable_RenderMaxScale_5BF784;    /* 15.0f */
extern float towCable_RenderBoundsOffset_5BF788; /* 0.165f (0x3E28F5C3) */

/* Cable-mesh resource-name string constants (rodata). */
extern char GNRC_STUFF_TOW_CABLE_PATH_5E9F1C[];
extern char CABLE_5E9F34[];
extern char TC_INFO_NEQ_NULL_5E9F0C[];
extern char OPNEQNULL_5E9F6C[];
extern char TOWCABLE_C_5E9EDC[];
extern char TOWCABLE_C_5E9F3C[];

/** @brief World Y axis (0,1,0) crossed with the link direction in BuildSegmentBasis. */
extern math_vec3 towCable_WorldAxisY_5E9ED0;

/* ================================================================== */
/*  Cross-module data globals (owning module unported; link-resolved) */
/* ================================================================== */

/* viewport.lib state array (RenderSegments reads [0].activeCamera). */
extern struct viewport_state_slice viewport_States_705000[1];

/* camera.lib heightmap-query context. */
extern void *camera_QueryHeightAndNormalContext_7064A4;

#ifdef __cplusplus
}
#endif
