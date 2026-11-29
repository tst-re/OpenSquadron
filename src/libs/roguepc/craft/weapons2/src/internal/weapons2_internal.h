#pragma once

/**
 * @file weapons2_internal.h
 * @brief Module-private declarations of weapons2.lib: the secondary-weapon
 *        slot record (the only mirror of it in the port), the module-owned
 *        tuning / HUD table types, layout-faithful mirrors of the foreign
 *        structs the module reads, module-data externs and the callees.
 *
 * weapons2.lib is the secondary-weapon subsystem of the flyable craft. Its
 * public API (include/weapons2/weapons2.h) is called by every craft driver
 * (awing, falcon, interceptor, naboo, speeder, t16, vwing, xwing, ywing) and
 * by camera / cockpit / radar / score / gameLoop / rsmath. Foreign callees
 * that live in same- or higher-tier modules (craft, camera, world, snd,
 * towCable, xwing) are declared here and resolve at the final EXE link.
 *
 * Original source file: weapons2.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#include "hal/types.h"          /* struct hal_color_rgba */
#include "hal/material.h"       /* hal_FreeMaterial_5697E0 */
#include "halHelper/halHelper.h" /* halHelper_LoadAsMaterial_46C343 */
#include "layers/types.h"       /* layer (48 B overlay sprite) */
#include "math/types.h"
#include "math/vec.h"
#include "math/misc.h"
#include "message/message.h"    /* message_object, MSG_EVENT_PROJECTILE_COMMAND */
#include "object/object.h"      /* hal_scene_view, object_GetAnchorTransform_471F3F */
#include "gsys/log.h"           /* gsys_ReportFatalAssert */
#include "weapons/weapons.h"    /* weapons_SpawnProjectile_4C3D33, WPN_TYPE_* */

#include "weapons2/weapons2.h"
#include "craft/craft.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Constants                                                         */
/* ================================================================== */

/** @brief hal_layer_flags bits written into layer::properties. */
#define HAL_LAYER_TRANSLUCENT       0x1
#define HAL_LAYER_USE_COLOR    0x2

/* ================================================================== */
/*  Foreign struct mirrors (layout-faithful; owned elsewhere)          */
/* ================================================================== */

/**
 * @brief 3D positional audio source (68 B). Original: snd_3dSource.
 *        Mirrored because snd/snd_3d.h carries its own math_vec3 copy.
 */
struct snd_3dSource
{
    struct snd_3dSource *next;   /* +0x00 */
    struct snd_3dSource *prev;   /* +0x04 */
    uint32_t  flags;             /* +0x08 */
    math_vec3 pos;               /* +0x0C */
    math_vec3 vel;               /* +0x18 */
    float     maxDistance;       /* +0x24 */
    float     volNear;           /* +0x28 */
    float     volFar;            /* +0x2C */
    float     falloffCurve;      /* +0x30 */
    int       voiceId;           /* +0x34 */
    uint32_t  groupKey;          /* +0x38 */
    int16_t   soundId;           /* +0x3C */
    uint16_t  debounceTicks;     /* +0x3E */
    float     fadeInGain;        /* +0x40 */
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(struct snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(struct snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(struct snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/**
 * @brief Heightmap / sphere ray hit record (40 B). Original: world_query_result.
 */
struct world_query_result
{
    math_vec3 position;          /* +0x00 hit position */
    math_vec3 normal;            /* +0x0C hit surface normal */
    float     fraction;          /* +0x18 */
    float     distance;          /* +0x1C */
    float     targetVolume;      /* +0x20 */
    const char *      hitPartRecord;          /* +0x24 */
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");

/**
 * @brief Payload of MSG_EVENT_PROJECTILE_COMMAND (32 B), read by the
 *        projectile handlers. Original: weapons_ProjectileCommand.
 *        command 0 on a missile / torpedo = lock on (targetMsgId,
 *        trackingPeriod, maxActiveTime, lockParam0C = max speed,
 *        lockParam10 = manoeuvre factor, trackingMode); command 0 on a
 *        cluster missile (type 14) only sets its fan-out flag.
 */
struct weapons_ProjectileCommand
{
    int16_t  command;            /* +0x00 */
    uint16_t targetMsgId;        /* +0x02 */
    float    trackingPeriod;     /* +0x04 */
    float    maxActiveTime;      /* +0x08 */
    float    lockParam0C;        /* +0x0C */
    float    lockParam10;        /* +0x10 */
    uint8_t  trackingMode;       /* +0x14 */
    uint8_t  pad15[3];           /* +0x15 */
    float    value;              /* +0x18 */
    uint8_t  mode;               /* +0x1C */
    uint8_t  pad1D[3];           /* +0x1D */
};
_Static_assert(sizeof(struct weapons_ProjectileCommand) == 32, "weapons_ProjectileCommand must be 32 bytes");
_Static_assert(offsetof(struct weapons_ProjectileCommand, targetMsgId) == 0x02, "targetMsgId @ +0x02");
_Static_assert(offsetof(struct weapons_ProjectileCommand, trackingPeriod) == 0x04, "trackingPeriod @ +0x04");
_Static_assert(offsetof(struct weapons_ProjectileCommand, maxActiveTime) == 0x08, "maxActiveTime @ +0x08");
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam0C) == 0x0C, "lockParam0C @ +0x0C");
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam10) == 0x10, "lockParam10 @ +0x10");
_Static_assert(offsetof(struct weapons_ProjectileCommand, trackingMode) == 0x14, "trackingMode @ +0x14");
_Static_assert(offsetof(struct weapons_ProjectileCommand, value) == 0x18, "value @ +0x18");
_Static_assert(offsetof(struct weapons_ProjectileCommand, mode) == 0x1C, "mode @ +0x1C");

/** @brief Render context handed to the HUD pass (12 B). Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;  /* +0x00 */
    void   *_unused4;            /* +0x04 */
    void  **shadowList;          /* +0x08 shadows_state ** */
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/**
 * @brief Camera controller record (248 B). Original: camera_state.
 *        Only subtype and matrix are read here; the rest stays opaque.
 */
struct camera_state
{
    uint16_t flagWord;           /* +0x00 */
    uint16_t type;               /* +0x02 enum camera_type (2 B) */
    uint16_t subtype;            /* +0x04 3 = cockpit-style camera */
    uint16_t pad06;              /* +0x06 */
    int      mode;               /* +0x08 */
    int      viewport;           /* +0x0C */
    math_vec3 pos;               /* +0x10 */
    math_vec3 hpr;               /* +0x1C */
    math_matrix4x3 matrix;       /* +0x28 world matrix; m[9..11] = camera position */
    uint8_t  _rest058[248 - 0x58]; /* +0x58 */
};
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype @ +0x04");
_Static_assert(offsetof(struct camera_state, matrix) == 0x28, "camera_state.matrix @ +0x28");
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

/** @brief Per-viewport render state (300 B). Original: viewport_state. */
struct viewport_state
{
    uint8_t  activeFlag;                 /* +0x000 */
    uint8_t  pad01[3];                   /* +0x001 */
    struct camera_state *activeCamera;   /* +0x004 */
    struct hal_scene_view viewCamera;       /* +0x008 (92 B) */
    void    *renderListBackground;       /* +0x064 */
    void    *renderListSecondary;        /* +0x068 */
    void    *renderListCockpit;          /* +0x06C */
    void    *renderListHud;              /* +0x070 */
    uint8_t  clipRegionList[8];          /* +0x074 hal_clip_region_list */
    uint8_t  field_tail_rest[176];       /* +0x07C */
};
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera @ +0x04");
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

/** @brief Per-craft world slot (672 B). Original: world_PerCraftSlot (viewport_controller_state). */
struct viewport_controller_state
{
    uint8_t  deviceActive;       /* +0x000 */
    uint8_t  pad_001;            /* +0x001 */
    uint16_t playerCraftMsgId; /* +0x002 */
    struct craft_state cv;       /* +0x004 */
};
_Static_assert(offsetof(struct viewport_controller_state, cv) == 0x04, "viewport_controller_state.cv @ +0x04");
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");

/* ================================================================== */
/*  Module-owned types                                                */
/* ================================================================== */

/** @brief Pixel pivot of one lock-on bracket sprite (640x480 space). Original: weapons2_hud_corner_anchor. */
struct weapons2_hud_corner_anchor
{
    uint8_t x;
    uint8_t y;
};
_Static_assert(sizeof(struct weapons2_hud_corner_anchor) == 2, "weapons2_hud_corner_anchor must be 2 bytes");

/** @brief Spread direction of one lock-on bracket sprite (pixels at spread 1). Original: weapons2_hud_corner_offset. */
struct weapons2_hud_corner_offset
{
    float x;
    float y;
};
_Static_assert(sizeof(struct weapons2_hud_corner_offset) == 8, "weapons2_hud_corner_offset must be 8 bytes");

/** @brief Launch speed / power per upgrade tier. Original: weapons2_secondary_tuning. */
struct weapons2_secondary_tuning
{
    float speed[2];              /* +0x00 */
    float power[2];              /* +0x08 */
};
_Static_assert(sizeof(struct weapons2_secondary_tuning) == 16, "weapons2_secondary_tuning must be 16 bytes");

/** @brief Guided-launch tuning per upgrade tier. Original: weapons2_secondary_seeker_tuning. */
struct weapons2_secondary_seeker_tuning
{
    float maxSpeed[2];           /* +0x00 lock command lockParam0C */
    float maneuverFactor[2];     /* +0x08 lock command lockParam10 */
    float power[2];              /* +0x10 spawn power scale */
};
_Static_assert(sizeof(struct weapons2_secondary_seeker_tuning) == 24, "weapons2_secondary_seeker_tuning must be 24 bytes");

/**
 * @brief Runtime state of one secondary-weapon slot (632 B).
 *        Original: weapons2_secondary_weapon_slot.
 *
 * Every sprite member is a 48-byte overlay `layer`. While a sprite is on the
 * camera overlay list, its +0x00 member (`backdrop`) holds the link to the
 * previous list head and +0x04 (`next`) the back link written by the node
 * pushed after it; the HUD pass rewrites both every frame.
 */
struct weapons2_secondary_weapon_slot
{
    uint8_t  weaponType;         /* +0x000 enum craft_secondary_weapon_type */
    uint8_t  substate;           /* +0x001 per-type state machine state */
    uint8_t  ammo;               /* +0x002 0xFF = unlimited */
    uint8_t  initialAmmo;        /* +0x003 */
    uint8_t  upgradeTier;        /* +0x004 tuning table index (0/1) */
    uint8_t  activeFlag;         /* +0x005 loadsave_Flags bit 0x100 */
    uint8_t  fireOnReleaseFlag;  /* +0x006 l3d_VisibilityFlags bit 0x400 */
    uint8_t  buttonEdgeFlag;     /* +0x007 button released since the last press */
    uint8_t  rampLevel;          /* +0x008 reticle ramp 0..190 (seeker) / 0..200 (bomb) */
    uint8_t  pad_9;              /* +0x009 */
    uint16_t hudMaterialIds[10]; /* +0x00A overlay materials ov/ov_target .. ov/ov_mtrack */
    uint16_t pad_1E;             /* +0x01E */
    float    phaseTimer;         /* +0x020 opening / closing timer */
    float    fadeAlpha;          /* +0x024 HUD fade 0..1 */
    layer    reticleSprite;      /* +0x028 material ids[0] */
    layer    targetBoxSprite;    /* +0x058 material ids[1] */
    layer    extraHudA;          /* +0x088 bomb impact marker, material ids[2] */
    layer    lockCornerSprites[5]; /* +0x0B8 lock-on brackets, material ids[3..7] */
    layer    extraHudB;          /* +0x1A8 seeker reticle, material ids[8] */
    layer    extraHudC;          /* +0x1D8 seeker target box, material ids[9] */
    uint16_t lockedTargetMsgId;  /* +0x208 0xFFFF none */
    int16_t  field_20A;          /* +0x20A */
    float    lockOnTimer;        /* +0x20C lock delay / lost-target grace */
    uint8_t  lockOnActive;       /* +0x210 */
    uint8_t  unguidedShotFlag;   /* +0x211 */
    uint16_t subscriptionMsgId;  /* +0x212 */
    float    targetSwitchGraceTimer; /* +0x214 */
    float    openElapsed;        /* +0x218 time since the opening press */
    math_vec3 lockTargetPos;     /* +0x21C lock target / predicted bomb impact */
    uint8_t  impactPredicted;    /* +0x228 */
    char     field_229[3];       /* +0x229 */
    float    ionChargeTime;      /* +0x22C */
    struct snd_3dSource ionChargeSound; /* +0x230 */
    uint8_t  soundActive;        /* +0x274 */
    char     pad_275[3];         /* +0x275 */
};
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, substate) == 0x001, "slot.substate");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, ammo) == 0x002, "slot.ammo");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, initialAmmo) == 0x003, "slot.initialAmmo");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, upgradeTier) == 0x004, "slot.upgradeTier");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, activeFlag) == 0x005, "slot.activeFlag");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, fireOnReleaseFlag) == 0x006, "slot.fireOnReleaseFlag");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, buttonEdgeFlag) == 0x007, "slot.buttonEdgeFlag");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, rampLevel) == 0x008, "slot.rampLevel");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, pad_9) == 0x009, "slot.pad_9");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, hudMaterialIds) == 0x00A, "slot.hudMaterialIds");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, pad_1E) == 0x01E, "slot.pad_1E");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, phaseTimer) == 0x020, "slot.phaseTimer");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, fadeAlpha) == 0x024, "slot.fadeAlpha");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, reticleSprite) == 0x028, "slot.reticleSprite");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, targetBoxSprite) == 0x058, "slot.targetBoxSprite");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, extraHudA) == 0x088, "slot.extraHudA");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, lockCornerSprites) == 0x0B8, "slot.lockCornerSprites");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, extraHudB) == 0x1A8, "slot.extraHudB");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, extraHudC) == 0x1D8, "slot.extraHudC");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, lockedTargetMsgId) == 0x208, "slot.lockedTargetMsgId");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, field_20A) == 0x20A, "slot.field_20A");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, lockOnTimer) == 0x20C, "slot.lockOnTimer");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, lockOnActive) == 0x210, "slot.lockOnActive");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, unguidedShotFlag) == 0x211, "slot.unguidedShotFlag");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, subscriptionMsgId) == 0x212, "slot.subscriptionMsgId");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, targetSwitchGraceTimer) == 0x214, "slot.targetSwitchGraceTimer");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, openElapsed) == 0x218, "slot.openElapsed");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, lockTargetPos) == 0x21C, "slot.lockTargetPos");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, impactPredicted) == 0x228, "slot.impactPredicted");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, field_229) == 0x229, "slot.field_229");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, ionChargeTime) == 0x22C, "slot.ionChargeTime");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, ionChargeSound) == 0x230, "slot.ionChargeSound");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, soundActive) == 0x274, "slot.soundActive");
_Static_assert(offsetof(struct weapons2_secondary_weapon_slot, pad_275) == 0x275, "slot.pad_275");
_Static_assert(sizeof(struct weapons2_secondary_weapon_slot) == 632, "weapons2_secondary_weapon_slot must be 632 bytes");

/* ================================================================== */
/*  Module-owned data (weapons2_globals.c)                             */
/* ================================================================== */

extern struct weapons2_hud_corner_anchor       weapons2_HudCornerAnchors_5EA350[5];
extern struct weapons2_hud_corner_offset       weapons2_HudCornerOffsets_5EA360[5];
extern char                                   *weapons2_OvResources_5EA388[10];
extern struct weapons2_secondary_tuning        weapons2_ArmedTuning_5EA3B0[2];
extern struct weapons2_secondary_seeker_tuning weapons2_SeekerTuning_5EA3D0[2];
extern struct weapons2_secondary_tuning        weapons2_ClusterTuning_5EA400;
extern float                                   weapons2_BombPower_5EA410[2];
extern uint16_t                                weapons2_TargetCategoryList_5EA418[8];
extern math_vec3                               weapons2_UnitScaleVec3_5EA428;
extern math_vec3                               weapons2_ChaseShotOffset_5EA438;
extern struct weapons2_secondary_weapon_slot   weapons2_SecondaryWeaponSlots_707AE0[2];

extern char OV_OV_TARGET_PATH_5EA444[];
extern char OV_OV_TRACK_PATH_5EA454[];
extern char OV_OV_BOMB_PATH_5EA460[];
extern char OV_OV_LOCKC_PATH_5EA46C[];
extern char OV_OV_LOCKL_PATH_5EA478[];
extern char OV_OV_LOCKR_PATH_5EA484[];
extern char OV_OV_LOCKT_PATH_5EA490[];
extern char OV_OV_LOCKB_PATH_5EA49C[];
extern char OV_OV_MTARGET_PATH_5EA4A8[];
extern char OV_OV_MTRACK_PATH_5EA4B8[];
extern char WEAPONS2_C_5EA4C8[];
extern char L_MID_I_NEQ_HAL_MATERR_5EA4F8[];
extern char aA_0[];          /* "a"    (0x5EA510) bomb drop anchor of the predictor */
extern char SCND_5EA514[];   /* "scnd" guided launch anchor */
extern char ZB_5EA51C[];     /* "zb"   bomb release anchor */
extern char SCND_5EA520[];   /* "scnd" unguided missile / torpedo anchor */
extern char SCND_5EA528[];   /* "scnd" cluster missile anchor */
extern char SCND_5EA530[];   /* "scnd" ion cannon anchor */

/* ================================================================== */
/*  Foreign data (owned elsewhere; link-resolved)                      */
/* ================================================================== */

#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern uint32_t l3d_VisibilityFlags_704D24;     /* bit 0x100 hide HUD, bit 0x400 fire on release */
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern struct viewport_state            viewport_States_705000[1];
extern struct viewport_controller_state world_CraftSlots_704D40[1];

/* ================================================================== */
/*  Foreign callees (same / higher tier; link-resolved)                */
/* ================================================================== */

/* camera */
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);

/* craft: prototypes in craft/craft.h. */

/* snd */
int  __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(unsigned int vidHandle, uint16_t pitch14);
int  __fastcall snd_GetVoiceId_58AE40(struct snd_3dSource *sourceSlot);
int  __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);
int  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127,
                                         uint8_t maxVol127);
char __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);
char __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);

/* towCable */
int towCable_IsIdleOrReleased_41E33C(void);

/* world */
int __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);
int __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx,
                                          struct world_query_result *result);

/* xwing */
bool __cdecl xwing_AreSFoilsNotClosed_424410(uint8_t craftSlot);

#ifdef __cplusplus
}
#endif
