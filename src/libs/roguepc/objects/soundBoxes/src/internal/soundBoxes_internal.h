#pragma once

/**
 * @file soundBoxes_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        soundBoxes.lib translation units.
 *
 * soundBoxes.lib bundles three tiny, unrelated positional-sound-trigger
 * leaves that share the message_object dispatch pattern and were not worth
 * their own single-function libraries:
 *
 *   - soundBoxes (SoundBoxes.c, D:\Scoundrel\Code\RoguePC\src\Objects\) --
 *     the l3d music-switch-box handler (worldObjects category 0x10):
 *     per-instance message dispatch, per-tick outer/inner AABB query against
 *     the current player target with enter/leave songMgr dispatch, the
 *     def-driven inner-AABB binder, and the mission-restart group broadcast.
 *   - sfxObj (sfxObj.c, D:\Scoundrel\Code\RoguePC\src\sfx\) -- the detached
 *     model-part physics-fragment message handler (init / tick / destroy /
 *     draw): ballistic integration, terrain-bounce reflection, tumble-spin,
 *     and frustum-gated render-list linking.
 *   - sfx (one function, no source-file assertion string)
 *     -- sfx_InitAll_4876F2, the two-line bootstrap that chains
 *     sfxHolger_Init_482082 + sfxJens_Init_482450.
 *
 * It uses math.lib (vector normalize, quaternion build + rotate, matrix
 * orthonormalize / build-from-compact / translate / multiply) via math's
 * public headers + a ProjectReference. Every other callee -- message,
 * songMgr, mission, l3d, object, world, view, sfxHolger, sfxJens -- is
 * declared @c extern here and resolves at the final EXE link (no reverse
 * ProjectReference; avoids graph cycles).
 *
 * None of this is part of the public API; keep it out of include/soundBoxes/.
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/misc.h"
#include "view/view.h"
#include "gsys/log.h"            /* gsys_ReportFatalAssert */
#include "camera/camera_types.h"   /* object_*, hal_scene_view, world_query_result (canonical) */
#include "message/message.h"       /* message_object, message_event_type (canonical) */
#include "l3d/l3d.h"               /* l3d_box_record, l3d_LevelData (canonical) */
#include "songMgr/songMgr.h"       /* songMgr_BoxConfig, songMgr_HandleMusicSwitchBox_48A790 */

#include "soundBoxes/soundBoxes.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ================================================================== */
/*  Cross-module types come from the owners' canonical headers:       */
/*  object_part / object_simple_instance / hal_scene_view /              */
/*  world_query_result (camera_types.h -> object_types.h),            */
/*  message_object + message_event_type (message.h).                  */
/* ================================================================== */

/**
 * @brief Detached model-part physics-fragment state (message_object::vars
 * after sfxObj INIT), 0x94 B. Original: SFX_DETACH_VARS.
 */
typedef struct SFX_DETACH_VARS
{
    uint16_t subscriptionId;         /* +0x00 */
    uint16_t _pad02;                 /* +0x02 */
    struct object_part *part;        /* +0x04 detached model part driven by this fragment */
    math_pose xform;        /* +0x08 position + tumble basis (axisX/axisY) + velocity (velocity) */
    float    gravity;                /* +0x38 */
    float    restitution;            /* +0x3C */
    float    lifeTimer;              /* +0x40 */
    math_matrix4x3 partMatrix;       /* +0x44 saved part-relative rest matrix (translation = negated pivot) */
    math_vec3 partOffset;            /* +0x74 pivot translation re-applied on world-matrix rebuild */
    math_vec3 spinAxis;              /* +0x80 */
    float    spinRate;               /* +0x8C */
    float    settleTimer;            /* +0x90 */
} SFX_DETACH_VARS;

/* ================================================================== */
/*  soundBoxes-owned per-instance state (0x64 B; message_object::vars) */
/* ================================================================== */

/**
 * @brief Sound-box runtime state (message_object::vars, 0x64 B).
 * Original: soundBoxes_state.
 */
struct soundBoxes_state
{
    uint32_t _unk00;                 /* +0x00 */
    struct soundBoxes_def *def;      /* +0x04 */
    math_pose pose;                  /* +0x08 position = box minCorner (message positionPtr points at it) */
    float    innerLeft;              /* +0x38 */
    float    innerBottom;            /* +0x3C */
    float    innerRight;             /* +0x40 */
    float    innerTop;               /* +0x44 */
    float    coolDownTimer;          /* +0x48 seconds */
    uint8_t  inCoolDown;             /* +0x4C */
    uint8_t  currentlyInside;        /* +0x4D */
    uint8_t  hasInnerBox;            /* +0x4E */
    char     _pad4F[21];             /* +0x4F */
};
_Static_assert(sizeof(struct soundBoxes_state) == 0x64, "soundBoxes_state must be 0x64 bytes");
_Static_assert(offsetof(struct soundBoxes_state, def) == 0x04, "soundBoxes_state.def offset");
_Static_assert(offsetof(struct soundBoxes_state, pose) == 0x08, "soundBoxes_state.pose offset");
_Static_assert(offsetof(struct soundBoxes_state, innerLeft) == 0x38, "soundBoxes_state.innerLeft offset");
_Static_assert(offsetof(struct soundBoxes_state, coolDownTimer) == 0x48, "soundBoxes_state.coolDownTimer offset");
_Static_assert(offsetof(struct soundBoxes_state, inCoolDown) == 0x4C, "soundBoxes_state.inCoolDown offset");
_Static_assert(offsetof(struct soundBoxes_state, hasInnerBox) == 0x4E, "soundBoxes_state.hasInnerBox offset");

/**
 * @brief Sound-box level record: the l3d box record (typeCode 0x10) followed by
 * the music-switch payload. Original: soundBoxes_def.
 */
struct soundBoxes_def
{
    struct l3d_box_record box;       /* +0x00 (+0x04 index, +0x10 minCorner, +0x28 size) */
    int      songEnter;              /* +0x3C */
    int      songChoice1;            /* +0x40 */
    int      songFallback;           /* +0x44 */
    int      songLeave;              /* +0x48 */
    float    innerFraction;          /* +0x4C */
    float    enterRampSec2;          /* +0x50 */
    float    enterRampSec1;          /* +0x54 */
    float    leaveRampSec2;          /* +0x58 */
    float    leaveRampSec1;          /* +0x5C */
    float    fadeOutSeconds;         /* +0x60 */
    int      loopMaxBars;            /* +0x64 */
    int      loopMaxRandRange;       /* +0x68 */
    int      triggerCounter;         /* +0x6C */
    float    coolDownSeconds;        /* +0x70 */
    uint8_t  advTriggerNow;          /* +0x74 */
    int8_t   _pad_75[3];             /* +0x75 */
    float    fadeInSeconds;          /* +0x78 */
    int      _unk7C;                 /* +0x7C */
    int      _unk80;                 /* +0x80 */
    int      missionFlagIdx;         /* +0x84 */
    int      missionFlagValue;       /* +0x88 */
    int      missionCounterIdx;      /* +0x8C */
    int      missionCounterMin;      /* +0x90 */
    uint8_t  advKeyIdx;              /* +0x94 */
    int8_t   _pad_95[3];             /* +0x95 */
    uint8_t  advKeyState;            /* +0x98 */
    int8_t   _pad_99[3];             /* +0x99 */
    uint8_t  advCounterIdx;          /* +0x9C */
    int8_t   _pad_9D[3];             /* +0x9D */
    int      advCounterTarget;       /* +0xA0 */
    int      numLnkInnerBoxLinks;    /* +0xA4 */
    int      lnkArrayOffset;         /* +0xA8 */
};
_Static_assert(sizeof(struct soundBoxes_def) == 0xAC, "soundBoxes_def must be 0xAC bytes");
_Static_assert(offsetof(struct soundBoxes_def, box.index) == 0x04, "soundBoxes_def.box.index offset");
_Static_assert(offsetof(struct soundBoxes_def, box.minCorner) == 0x10, "soundBoxes_def.box.minCorner offset");
_Static_assert(offsetof(struct soundBoxes_def, box.size) == 0x28, "soundBoxes_def.box.size offset");
_Static_assert(offsetof(struct soundBoxes_def, songEnter) == 0x3C, "soundBoxes_def.songEnter offset");
_Static_assert(offsetof(struct soundBoxes_def, innerFraction) == 0x4C, "soundBoxes_def.innerFraction offset");
_Static_assert(offsetof(struct soundBoxes_def, fadeOutSeconds) == 0x60, "soundBoxes_def.fadeOutSeconds offset");
_Static_assert(offsetof(struct soundBoxes_def, triggerCounter) == 0x6C, "soundBoxes_def.triggerCounter offset");
_Static_assert(offsetof(struct soundBoxes_def, advTriggerNow) == 0x74, "soundBoxes_def.advTriggerNow offset");
_Static_assert(offsetof(struct soundBoxes_def, fadeInSeconds) == 0x78, "soundBoxes_def.fadeInSeconds offset");
_Static_assert(offsetof(struct soundBoxes_def, missionFlagIdx) == 0x84, "soundBoxes_def.missionFlagIdx offset");
_Static_assert(offsetof(struct soundBoxes_def, advKeyIdx) == 0x94, "soundBoxes_def.advKeyIdx offset");
_Static_assert(offsetof(struct soundBoxes_def, advCounterTarget) == 0xA0, "soundBoxes_def.advCounterTarget offset");
_Static_assert(offsetof(struct soundBoxes_def, lnkArrayOffset) == 0xA8, "soundBoxes_def.lnkArrayOffset offset");

/* ================================================================== */
/*  soundBoxes-owned data globals + assertion strings (globals.c)     */
/* ================================================================== */

/* SoundBoxes.c assertion-message + source-path constants (never renamed). */
extern char SOUND_BOXES_C_5FF074[];
extern char PARAM_NUM_LNK_INNERBOXLINKS_EQ_ONE_5FF0A8[];
extern char SOUND_BOXES_C_5FF0CC[];
extern char LNK_CAT_EQ_L3D_CAT_TYPE_BOX_5FF100[];
extern char SOUND_BOXES_C_5FF120[];
extern char SOUNDBOX_INNERLEFT_GTEQ_PARAM_POSITION_X_5FF154[];
extern char SOUND_BOXES_C_5FF180[];
extern char SOUNDBOX_INNERBOTTOM_GTEQ_PARAM_POSITION_Z_5FF1B4[];
extern char SOUND_BOXES_C_5FF1E0[];
extern char SOUNDBOX_INNERRIGHT_LTEQ_PARAM_POSITION_X_PLUS_PARAM_SCALING_X_5FF214[];
extern char SOUND_BOXES_C_5FF254[];
extern char SOUNDBOX_INNERTOP_LTEQ_PARAM_POSITION_Z_PLUS_PARAM_SCALING_Z_5FF288[];

/* sfxObj.c assertion-message + source-path constants (never renamed). */
extern char SIZEOF_SFX_DETACH_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FB288[];
extern char SFX_OBJ_C_5FB258[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

extern uint16_t message_GroupIds_7071A0[32];
extern int      mission_Counters_70525C[129];
extern uint8_t  mission_GameSystemFlags_70547F[129];
extern struct l3d_LevelData *l3d_LevelData_704040;
extern void    *camera_QueryHeightAndNormalContext_7064A4;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* message: declared by message/message.h (message_NewObject, PingTarget, Subscribe, ...) */
/* message_GetPositionById / FirstByCategory are used by soundBoxes.c via message.h too. */

/* songMgr: songMgr_HandleMusicSwitchBox_48A790 is declared by songMgr/songMgr.h. */

/* object */
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance,
                                                          const char *name, void *outScenePtr);
void __cdecl sfxObj_GetPartWorldMatrix_486C70(struct object_part *part, math_matrix4x3 *dst);
void __cdecl sfxObj_RandomUpConeDir_486CFE(math_vec3 *outDir, int16_t maxPitchDeg);
/**
 * @brief Launch descriptor of a detached model part (48 B). Seeded by
 * sfxObj_SetDefaultDetachArgs_487627; parentMsgId and partName are filled by
 * sfxObj_SpawnDetachedPart_4876B9. Original: sfxObj_detach_init_args.
 */
struct sfxObj_detach_init_args
{
    uint16_t   parentMsgId;          /* +0x00 message id of the owner */
    uint16_t   _pad02;               /* +0x02 */
    const char *partName;            /* +0x04 HOB part name to detach */
    math_vec3  velocity;             /* +0x08 */
    float      gravity;              /* +0x14 */
    float      lifeTimer;            /* +0x18 */
    float      restitution;          /* +0x1C */
    math_vec3  partOffset;           /* +0x20 */
    float      spinRate;             /* +0x2C */
};
_Static_assert(sizeof(struct sfxObj_detach_init_args) == 0x30, "sfxObj_detach_init_args must be 48 bytes");
_Static_assert(offsetof(struct sfxObj_detach_init_args, partName) == 0x04, "sfxObj_detach_init_args.partName offset");
_Static_assert(offsetof(struct sfxObj_detach_init_args, velocity) == 0x08, "sfxObj_detach_init_args.velocity offset");
_Static_assert(offsetof(struct sfxObj_detach_init_args, gravity) == 0x14, "sfxObj_detach_init_args.gravity offset");
_Static_assert(offsetof(struct sfxObj_detach_init_args, lifeTimer) == 0x18, "sfxObj_detach_init_args.lifeTimer offset");
_Static_assert(offsetof(struct sfxObj_detach_init_args, restitution) == 0x1C, "sfxObj_detach_init_args.restitution offset");
_Static_assert(offsetof(struct sfxObj_detach_init_args, partOffset) == 0x20, "sfxObj_detach_init_args.partOffset offset");
_Static_assert(offsetof(struct sfxObj_detach_init_args, spinRate) == 0x2C, "sfxObj_detach_init_args.spinRate offset");

/**
 * @brief MSG_EVENT_PART_EXPIRED payload sent to the owner on lifetime expiry
 * (16 B). The receiver may write 0xFFFF into msgId to keep the fragment.
 * Bytes 2..3 are not written by the sender. Original: sfxObj_part_expired_payload.
 */
struct sfxObj_part_expired_payload
{
    uint16_t  msgId;                 /* +0x00 id of the fragment object */
    uint16_t  pad02;                 /* +0x02 */
    math_vec3 worldPos;              /* +0x04 position + partOffset */
};
_Static_assert(sizeof(struct sfxObj_part_expired_payload) == 16, "sfxObj_part_expired_payload must be 16 bytes");
_Static_assert(offsetof(struct sfxObj_part_expired_payload, worldPos) == 0x04, "sfxObj_part_expired_payload.worldPos offset");

void __cdecl sfxObj_SetDefaultDetachArgs_487627(struct sfxObj_detach_init_args *initData);
uint16_t __cdecl sfxObj_SpawnDetachedPart_4876B9(struct sfxObj_detach_init_args *initData, struct message_object *self,
                                                 const char *anchorName);

/* world */
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx,
                                                struct world_query_result *result);

/* view */

/* sfxHolger / sfxJens -- sfx_InitAll bootstraps both sibling FX banks. */
void __cdecl sfxHolger_Init_482082(void);
void __cdecl sfxJens_Init_482450(void);

#ifdef __cplusplus
}
#endif
