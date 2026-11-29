#pragma once

/**
 * @file sfxHolger_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        sfxHolger.lib translation unit.
 *
 * sfxHolger.lib spawns FX trail streaks and animates craft glow anchors. It
 * uses math.lib (matrix build / transform / vector helpers) via math's public
 * headers + a ProjectReference. Every other callee -- message, object,
 * particle, view, viewport, gsys, hal -- is declared @c extern here and
 * resolves at the final EXE link.
 *
 * None of this is part of the public API; keep it out of include/sfxHolger/.
 *
 * Original source file: sfx_holger.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/misc.h"
#include "view/view.h"

#include "gsys/log.h"            /* gsys_ReportFatalAssert */
#include "gsys/memory.h"         /* gsys_Malloc_5846F0, gsys_free_584960 */
#include "camera/camera_types.h" /* camera_state, hal_scene_view, object_* instances, hob_* (canonical) */
#include "particle/particle.h"   /* hal_sprite_node, hal_object, hal_scene_node, message_object (canonical) */
#include "object/object.h"
#include "trails/trails.h"       /* struct trails_rgba */

#include "sfxHolger/sfxHolger.h"
#include "sfxHolger/sfxHolger_types.h"
#include "craft/craft.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief abs32 helper (decompiler pseudocode intrinsic). */
static __inline int abs32(int x) { return x < 0 ? -x : x; }

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/* message_object, message_event_type (MSG_EVENT_*), message_omem_flag (MSG_OMEM_*):
 * message/message.h. hal_sprite_node / hal_object / hal_scene_node: particle/particle.h.
 * hal_scene_view, hob_*, object_* instances: object/object_types.h via camera/camera_types.h. */

/**
 * @brief Viewport state slice (the trail handler reads [0].activeCamera).
 *        Original: viewport_state.
 *
 * Canonical layout (camera_internal.h): activeFlag@0x00 + pad[3],
 * activeCamera@0x04.
 */
struct viewport_state_slice
{
    uint8_t       _pad0[4];
    camera_state *activeCamera; /* +0x04 */
};
_Static_assert(offsetof(struct viewport_state_slice, activeCamera) == 0x04, "viewport_state.activeCamera @ +0x04");

/** @brief Viewport controller-state slice (trail handler reads [0].cv.stateFlags).
 *  Original: viewport_controller_state.
 *
 *  0x704D40 is ONE 672-byte object: deviceActive/pad/playerCraftMsgId, then a
 *  0x29C-byte craft_state payload at +0x04. The binary's cv_704D44 is that cv
 *  member, and cv.stateFlags sits at cv +0x180 -- i.e. 0x704EC4. Declaring that
 *  flag word as its own global gave it private storage that nothing else wrote,
 *  so the bit-0x100 test below always read 0 while every craft module updated
 *  the real shared block. */
struct sfxHolger_viewport_controller_mirror
{
    uint8_t  deviceActive;       /* +0x000 */
    uint8_t  pad_001;            /* +0x001 */
    uint16_t playerCraftMsgId;   /* +0x002 */
    struct craft_state cv;       /* +0x004 (0x29C B) */
};
_Static_assert(offsetof(struct sfxHolger_viewport_controller_mirror, cv) == 0x04,
               "viewport cv offset");
_Static_assert(sizeof(struct sfxHolger_viewport_controller_mirror) == 0x2A0,
               "viewport_controller_state is 672 B (0x704D40 .. 0x704FE0)");

/**
 * @brief MSG_EVENT_RENDER payload built by the mission loop (and by the cutscene
 *        / title callers with the same layout).
 *
 * Only the camera pose (+0x18) and the render bucket (+0x48) are read. The
 * full layout is owned by game.lib. Original: game_mission_render_payload.
 */
struct game_mission_render_payload
{
    struct hal_scene_view *camera;               /* +0x00 */
    void               *renderListBackground; /* +0x04 */
    void               *renderListSecondary;  /* +0x08 */
    void               *renderListCockpit;    /* +0x0C */
    void               *renderListHud;        /* +0x10 */
    void               *clipRegionList;       /* +0x14 */
    math_pose           cameraXform;          /* +0x18: position +0x18, axisX +0x24 */
    struct hal_object  *renderBucket;         /* +0x48: meshGroupList (+0x20) = sprite list head */
    int32_t             field_4C;             /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 0x50, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, cameraXform) == 0x18,
               "game_mission_render_payload.cameraXform @ +0x18");
_Static_assert(offsetof(struct game_mission_render_payload, renderBucket) == 0x48,
               "game_mission_render_payload.renderBucket @ +0x48");

/* ================================================================== */
/*  sfxHolger-owned struct types                                      */
/* ================================================================== */

/* sfxHolger_glow_anim (56 B): sfxHolger/sfxHolger_types.h. */

/** @brief One int16 vertex of the trail ring (8 B). Original: hal_vertex_int16. */
struct hal_vertex_int16
{
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t _pad06;
};
_Static_assert(sizeof(struct hal_vertex_int16) == 8, "hal_vertex_int16 must be 8 bytes");

/**
 * @brief INIT payload of the trail handler (28 B), built by
 *        sfxHolger_SpawnTrail_481277 and sfxImpact_SpawnImpactTrail_47FFA3.
 *        Original: sfxHolger_init_args.
 */
struct sfxHolger_init_args
{
    uint16_t            parentMsgId;    /* +0x00 */
    int16_t             segmentPeriod;  /* +0x02 */
    uint8_t             anchorItemIdx;  /* +0x04 */
    uint8_t             pad05[3];       /* +0x05 */
    int                 anchorIdx;      /* +0x08 (< 0 = pose + anchorOffset mode) */
    float               halfWidth;      /* +0x0C */
    math_vec3          *anchorOffset;   /* +0x10 */
    struct trails_rgba *color;          /* +0x14 uniform colour, or 8-entry track when trackColor */
    uint8_t             orphan;         /* +0x18 */
    uint8_t             trackColor;     /* +0x19 */
    uint8_t             pad1A[2];       /* +0x1A */
};
_Static_assert(sizeof(struct sfxHolger_init_args) == 28, "sfxHolger_init_args must be 28 bytes");
_Static_assert(offsetof(struct sfxHolger_init_args, segmentPeriod) == 0x02, "init_args.segmentPeriod @ +0x02");
_Static_assert(offsetof(struct sfxHolger_init_args, anchorIdx) == 0x08, "init_args.anchorIdx @ +0x08");
_Static_assert(offsetof(struct sfxHolger_init_args, halfWidth) == 0x0C, "init_args.halfWidth @ +0x0C");
_Static_assert(offsetof(struct sfxHolger_init_args, color) == 0x14, "init_args.color @ +0x14");
_Static_assert(offsetof(struct sfxHolger_init_args, orphan) == 0x18, "init_args.orphan @ +0x18");
_Static_assert(offsetof(struct sfxHolger_init_args, trackColor) == 0x19, "init_args.trackColor @ +0x19");

/** @brief One trail quad segment (52 B). Original: sfxHolger_TrailSegment (struct 1134). */
struct sfxHolger_TrailSegment
{
    uint32_t halOpcode;
    uint32_t halHeader04;
    uint16_t reserved08;
    uint16_t spriteId;
    uint16_t posIdxV0;
    uint16_t posIdxV1;
    uint16_t posIdxV2;
    uint16_t posIdxV3;
    uint16_t uvV0v;
    uint16_t uvV0u;
    uint16_t uvV1v;
    uint16_t uvV1u;
    uint16_t uvV2v;
    uint16_t uvV2u;
    uint16_t uvV3v;
    uint16_t uvV3u;
    struct hal_color_rgba vertexColor[4];
};

/**
 * @brief Trail render-node prototype (0x20C B): scene node + hal_object + mesh
 *        group header + 7 quad commands. Original: sfxHolger_TrailPrototype (struct 1133).
 */
struct sfxHolger_TrailPrototype
{
    struct hal_scene_node node;                   /* +0x00 */
    struct hal_object object;                     /* +0x4C */
    void *groupNext;                              /* +0x90: mesh group header (object.meshGroupList points here) */
    int groupField94;                             /* +0x94 */
    struct sfxHolger_TrailSegment *cmdList;       /* +0x98 */
    int cmdCount;                                 /* +0x9C */
    struct sfxHolger_TrailSegment segmentRing[7]; /* +0xA0 */
};

/**
 * @brief Trail-streak runtime state (message_object::vars, 712 B). Original:
 *        sfxHolger_trail_vars (struct 1132). templateState is a copy of the
 *        module TrailPrototype; ringVertices holds the 8 slots x 2 edge
 *        vertices of the quad ring.
 */
struct sfxHolger_trail_vars
{
    uint16_t parentWatchHandle;      /* +0x00 */
    uint16_t parentMsgId;            /* +0x02 */
    uint16_t writeIdx;               /* +0x04 */
    uint16_t tailLen;                /* +0x06 */
    uint8_t  activeFlag;             /* +0x08 */
    uint8_t  targetDeadFlag;         /* +0x09 */
    uint8_t  pendingFadeOut;         /* +0x0A */
    uint8_t  anchorItemIdx;          /* +0x0B */
    int      anchorIdx;              /* +0x0C (anchor-table index; < 0 = pose + anchorOffset mode) */
    float    halfWidth;              /* +0x10 */
    float    subFrameAccum;          /* +0x14 */
    float    subFrameStep;           /* +0x18 */
    math_vec3 lastOrigin;            /* +0x1C */
    math_vec3 anchorOffset;          /* +0x28 */
    struct hal_color_rgba color;     /* +0x34 */
    struct trails_rgba *colorTrack;  /* +0x38 */
    struct sfxHolger_TrailPrototype templateState; /* +0x3C (524 B copy) */
    struct hal_vertex_int16 ringVertices[16];      /* +0x248 */
};

/** @brief Model -> glow-bit binding. Original: sfxHolger_modelGlowBinding (struct 1135). */
struct sfxHolger_modelGlowBinding
{
    const char  *modelKey;
    unsigned int glowBits;
};
_Static_assert(sizeof(struct sfxHolger_modelGlowBinding) == 8, "sfxHolger_modelGlowBinding must be 8 bytes");

/* ================================================================== */
/*  Struct-size guards (binary layout parity)                         */
/* ================================================================== */

_Static_assert(sizeof(struct sfxHolger_TrailSegment) == 52, "sfxHolger_TrailSegment must be 52 bytes");
_Static_assert(sizeof(struct sfxHolger_TrailPrototype) == 524, "sfxHolger_TrailPrototype must be 524 bytes");
_Static_assert(offsetof(struct sfxHolger_TrailPrototype, object) == 0x4C, "TrailPrototype.object @ +0x4C");
_Static_assert(offsetof(struct sfxHolger_TrailPrototype, groupNext) == 0x90, "TrailPrototype.groupNext @ +0x90");
_Static_assert(offsetof(struct sfxHolger_TrailPrototype, cmdList) == 0x98, "TrailPrototype.cmdList @ +0x98");
_Static_assert(offsetof(struct sfxHolger_TrailPrototype, cmdCount) == 0x9C, "TrailPrototype.cmdCount @ +0x9C");
_Static_assert(offsetof(struct sfxHolger_TrailPrototype, segmentRing) == 0xA0, "TrailPrototype.segmentRing @ +0xA0");
_Static_assert(sizeof(struct sfxHolger_trail_vars) == 712, "sfxHolger_trail_vars must be 712 bytes (0x2C8)");
_Static_assert(offsetof(struct sfxHolger_trail_vars, anchorItemIdx) == 0x0B, "trail_vars.anchorItemIdx @ +0x0B");
_Static_assert(offsetof(struct sfxHolger_trail_vars, anchorIdx) == 0x0C, "trail_vars.anchorIdx @ +0x0C");
_Static_assert(offsetof(struct sfxHolger_trail_vars, halfWidth) == 0x10, "trail_vars.halfWidth @ +0x10");
_Static_assert(offsetof(struct sfxHolger_trail_vars, lastOrigin) == 0x1C, "trail_vars.lastOrigin @ +0x1C");
_Static_assert(offsetof(struct sfxHolger_trail_vars, anchorOffset) == 0x28, "trail_vars.anchorOffset @ +0x28");
_Static_assert(offsetof(struct sfxHolger_trail_vars, color) == 0x34, "trail_vars.color @ +0x34");
_Static_assert(offsetof(struct sfxHolger_trail_vars, colorTrack) == 0x38, "trail_vars.colorTrack @ +0x38");
_Static_assert(offsetof(struct sfxHolger_trail_vars, templateState) == 0x3C, "trail_vars.templateState @ +0x3C");
_Static_assert(offsetof(struct sfxHolger_trail_vars, ringVertices) == 0x248, "trail_vars.ringVertices @ +0x248");

/* ================================================================== */
/*  sfxHolger-owned globals (defined in sfxHolger_globals.c)          */
/* ================================================================== */

extern uint16_t sfxHolger_PhaseStep_5FA818[19][4];
extern struct hal_color_rgba sfxHolger_GlowTypeColor_5FA8B0[20];
extern float    sfxHolger_GlowTypeSize_5FA900[20];
extern float    sfxHolger_GlowTypeOffset_5FA950[20];
extern struct sfxHolger_modelGlowBinding sfxHolger_ModelGlowBindings_5FA9A0[41];
extern struct sfxHolger_TrailPrototype   sfxHolger_TrailPrototype_64BA68;
extern uint8_t  sfxHolger_GlowFreeListCount_64BC74;
extern math_vec3 (*sfxHolger_GlowCachePool_64BC78)[4];
extern int      sfxHolger_LiveInstanceCount_64BC7C;
extern uint8_t *sfxHolger_GlowFreeList_64BC80;

/* sfxHolger-owned rodata string constants. */
extern char SFX_HOLGER_C_5FAD00[];
extern char VARS_NEQ_NULL_5FAD30[];
extern char SFX_HOLGER_C_5FAD40[];
extern char TRAIL_NEW_MSG_MSG_PARENT_CANT_DIE_OR_VARS_WATCH_GROUP_NEQ_NODE_NIL_5FAD70[];
extern char SFX_HOLGER_C_5FADBC[];
extern char GV_VARS_MORE_NEQ_NULL_5FADEC[];
extern char GLWA_5FAE04[];
extern char GLWA_5FAE0C[];
extern char GLWA_5FAE14[];
extern char GLWA_5FAE1C[];
extern char GLWB_5FAE24[];
extern char GLWB_5FAE2C[];
extern char GLWA_5FAE34[];
extern char GLWB_5FAE3C[];
extern char GLWC_5FAE44[];
extern char GLWA_5FAE4C[];
extern char GLWA_5FAE54[];
extern char GLWA_5FAE5C[];
extern char GLWB_5FAE64[];
extern char GLWA_5FAE6C[];
extern char GLWB_5FAE74[];
extern char GLWA_5FAE7C[];
extern char GLWA_5FAE84[];
extern char GLWA_5FAE8C[];
extern char GLWA_5FAE94[];
extern char GLWB_5FAE9C[];
extern char GLWA_5FAEA4[];
extern char GLWA_5FAEAC[];
extern char GLWA_5FAEB4[];
extern char GLWB_5FAEBC[];
extern char GNRC_STUFF_SFX_PATH_5FAEC4[];


/* ================================================================== */
/*  Cross-module data globals (owning module unported; link-resolved) */
/* ================================================================== */

/* particle.lib material list (Init reads [17]/[18]; BindGlowAnchor reads [18]).
 * MUST be `uint16_t *` (a POINTER) -- particle.lib defines it as a pointer that
 * particle_Init sets to the loaded list. Declaring it `uint16_t[]` (array) here
 * made `[17]` read the pointer's own storage bytes instead of dereferencing it,
 * yielding 0 -> the trail baked material=0 -> no texture -> solid opaque red. */
extern uint16_t *particle_MaterialList_704CC4;

/* viewport.lib camera state array (trail handler reads [0].activeCamera). */
extern struct viewport_state_slice viewport_States_705000[1];

/* viewport.lib per-player controller state (pro-tem home in controller.lib,
 * controller_pending_externs.c; relocates to viewport.lib when ported). */
extern struct sfxHolger_viewport_controller_mirror world_CraftSlots_704D40[1];

/* cv state-flags word: a field of the object above, NOT a global of its own.
 * 0x704EC4 = 0x704D40 + 0x04 (cv) + 0x180 (cv.stateFlags). */
#define viewport_CvStateFlags_704EC4 (world_CraftSlots_704D40[0].cv.stateFlags)

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* world / viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* hal */
char __fastcall hal_ClearCacheRef_56E960(void *cacheRef);

#ifdef __cplusplus
}
#endif
