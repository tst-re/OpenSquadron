#pragma once

/**
 * @file particle_internal.h
 * @brief Internal declarations for the particle module port (particle.c):
 *        assertion / resource-name string globals, layout mirrors of records
 *        owned by other modules, and cross-module callee externs.
 */

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "particle/particle.h"

#include "math/types.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/vec.h"
#include "math/misc.h"
#include "view/view.h"

#include "message/message.h"
#include "craft/craft.h"

#include "gsys/memory.h"
#include "gsys/log.h"         /* gsys_ReportFatalAssert */

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  HAL sprite flag bits (hal_sprite_flags, 16 bit)                    */
/* ================================================================== */

#ifndef HAL_SPRITE_TRANSLUCENT
#define HAL_SPRITE_TRANSLUCENT  0x0100u
#endif
#ifndef HAL_SPRITE_VERTEX_COLOR
#define HAL_SPRITE_VERTEX_COLOR 0x0200u
#endif
/** rand() & PARTICLE_SPRITE_UV_RANDOM_MASK picks HAL_SPRITE_UV_ROTATE_90 (0x400),
 *  HAL_SPRITE_UV_FLIP_U (0x800) and HAL_SPRITE_UV_FLIP_V (0x1000). */
#define PARTICLE_SPRITE_UV_RANDOM_MASK 0x1C00u

/* ================================================================== */
/*  Assertion message + resource-name string constants                 */
/* ================================================================== */

extern char PARTICLE_C_5F97F4[];
extern char PARTICLE_POOL_NEQ_NULL_5F9824[];
extern char PART_SPR_5F983C[];
extern char PART_PAL_5F9848[];
extern char PARTICLE_C_5F9854[];
extern char PARTICLE_COLORS_NEQ_NULL_5F9884[];
extern char PARTICLE_C_5F989C[];
extern char VARS_NEQ_NULL_5F98CC[];
extern char PARTICLE_C_5F98DC[];
extern char VARS_PARTICLES_EQ_NODE_NIL_5F990C[];

/* ================================================================== */
/*  Layout mirrors of records owned by other modules                   */
/* ================================================================== */

/**
 * @brief MSG_EVENT_RENDER payload built by the mission loop (0x50 bytes).
 *        Original: game_mission_render_payload (owned by game.lib).
 *
 * camera's first field (+0x00 of hal_scene_view) is the head of the camera's
 * scene-node visibility list.
 */
struct game_mission_render_payload
{
    struct hal_scene_view *camera;               /* +0x00 */
    void              **renderListBackground; /* +0x04 */
    void              **renderListSecondary;  /* +0x08 */
    void              **renderListCockpit;    /* +0x0C */
    void              **renderListHud;        /* +0x10 */
    void               *clipRegionList;       /* +0x14 hal_clip_region_list * */
    math_pose           cameraXform;          /* +0x18 */
    struct hal_object  *renderBucket;         /* +0x48 */
    int32_t             field_4C;             /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 0x50, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, cameraXform) == 0x18,
               "game_mission_render_payload.cameraXform @ +0x18");
_Static_assert(offsetof(struct game_mission_render_payload, renderBucket) == 0x48,
               "game_mission_render_payload.renderBucket @ +0x48");

/**
 * @brief Leading part of one world craft slot (world_PerCraftSlot, owned by
 *        the world / controller modules): only cv.msgObjectId is read here.
 */
struct particle_craft_slot_view
{
    uint8_t  deviceActive;          /* +0x00 */
    uint8_t  pad_001;               /* +0x01 */
    uint16_t playerCraftMsgId;      /* +0x02 */
    struct craft_state cv;          /* +0x04 */
};
_Static_assert(offsetof(struct particle_craft_slot_view, cv) == 0x04, "world_PerCraftSlot.cv @ +0x04");
_Static_assert(offsetof(struct particle_craft_slot_view, cv.msgObjectId) == 0xBA,
               "world_PerCraftSlot.cv.msgObjectId @ +0xBA (0x704DFA)");

/** Player craft slots (world_PerCraftSlot[1] at 0x704D40); slot 0 = player craft. */
extern struct particle_craft_slot_view world_CraftSlots_704D40[1];

/* ================================================================== */
/*  Cross-module callees (owned by already-landed sibling libs;        */
/*  EXTERNed here -- never redefined -- to avoid EXE-link duplicates)   */
/* ================================================================== */

/* view module (unported; stubbed in object.lib's object_pending_externs.c). */
struct hal_scene_view;

/* halHelper (real in halHelper.lib; particle.vcxproj references it).
 * Signature matches halHelper/halHelper.h exactly. Return value assigned
 * to particle_MaterialList_704CC4. */
uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName,
                                                    const char *materialNamePrefix,
                                                    uint16_t   *outMaterials,
                                                    int16_t     texFlagsOR,
                                                    int         groupSize);

/* data module (data.lib). */
#include "data/data.h"

/* HAL object cache reset (hal.lib; __thiscall in the binary, ECX = object). */
char __fastcall hal_ClearCacheRef_56E960(struct hal_object *self);

#ifdef __cplusplus
}
#endif
