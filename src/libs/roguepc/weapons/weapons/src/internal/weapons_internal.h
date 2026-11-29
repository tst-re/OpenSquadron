/**
 * @file weapons_internal.h
 * @brief Internal declarations for weapons.lib: module-owned structs,
 *        event payloads, cross-module struct mirrors, globals and the
 *        cross-module callee declarations.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 *
 * This header is private to the weapons library. Public entry points are
 * declared in include/weapons/weapons.h; everything here is implementation
 * detail (the per-projectile vars layouts, the event payloads, the
 * sound-channel pool globals and the callees the module reaches into).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Platform headers (via hal/types.h -> windows.h) first. */
#include "hal/types.h"     /* struct hal_color_rgba */

#include "math/types.h"    /* math_vec3, math_pose, math_quat, math_matrix4x3 */
#include "view/view.h"
#include "message/message.h"
#include "object/object.h" /* object_simple_instance, hob_object, hob_node, hob_meshdef0, hal_object, hal_scene_view */
#include "gsys/log.h"      /* gsys_ReportFatalAssert */

#include "weapons/weapons.h"
#include "craft/craft.h"

/* ================================================================== */
/*  Constants                                                         */
/* ================================================================== */

/** @brief message_NewObject_46DB96 failure id. Original: NODE_NIL. */
#define WEAPONS_NODE_NIL 0xFFFFu

/**
 * @brief Bits of weapons_LaserInstance::weaponTypeAndFlags.
 *        Original: weapons_LaserFlags.
 */
enum weapons_LaserFlags
{
    WPN_LASER_TYPE_MASK        = 0x1F, /**< weapons_ProjectileType */
    WPN_LASER_IMPACT_AT_EXPIRY = 0x40, /**< impact (not fade) at end of life */
    WPN_LASER_NO_TERRAIN_HIT   = 0x80, /**< skip the terrain-height test */
};

/**
 * @brief Laser hit-test phase kept in message_object::flagWord & 0x600: the
 *        hit test runs on the frames whose render_FrameCounter_704FE4 % 3
 *        equals the phase. Original: weapons_LaserPhase.
 */
enum weapons_LaserPhase
{
    WPN_LASER_PHASE_0 = 0x000,
    WPN_LASER_PHASE_1 = 0x200,
    WPN_LASER_PHASE_2 = 0x400,
};

/** @brief flagWord bits holding the weapons_LaserPhase. */
#define WPN_LASER_PHASE_MASK 0x600u

/** @brief HAL sprite flags (hal_sprite_node::flags). Original: hal_sprite_flags. */
#define HAL_SPRITE_TRANSLUCENT  0x0100u
#define HAL_SPRITE_VERTEX_COLOR 0x0200u

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; owned elsewhere)    */
/* ================================================================== */

/**
 * @brief Ray / sphere hit record filled by raytest_TestSphereVsRay_464840
 *        (0x28 bytes). Original: world_query_result.
 */
struct world_query_result
{
    math_vec3 position;      /* +0x00 hit position         */
    math_vec3 normal;        /* +0x0C hit surface normal   */
    float     fraction;      /* +0x18 hit fraction of ray  */
    float     distance;      /* +0x1C hit distance         */
    float     targetVolume;  /* +0x20                      */
    const char *      hitPartRecord;      /* +0x24                      */
};
_Static_assert(sizeof(struct world_query_result) == 0x28, "world_query_result must be 40 bytes");
_Static_assert(offsetof(struct world_query_result, normal) == 0x0C, "world_query_result.normal @ +0x0C");
_Static_assert(offsetof(struct world_query_result, fraction) == 0x18, "world_query_result.fraction @ +0x18");

/**
 * @brief One 3D sound voice slot (0x44 bytes). Original: snd_3dSource.
 */
struct snd_3dSource
{
    struct snd_3dSource *next;          /* +0x00 */
    struct snd_3dSource *prev;          /* +0x04 */
    unsigned int         flags;         /* +0x08 */
    math_vec3            pos;           /* +0x0C */
    math_vec3            vel;           /* +0x18 */
    float                maxDistance;   /* +0x24 */
    float                volNear;       /* +0x28 */
    float                volFar;        /* +0x2C */
    float                falloffCurve;  /* +0x30 */
    int                  voiceId;       /* +0x34 */
    unsigned int         groupKey;      /* +0x38 */
    int16_t              soundId;       /* +0x3C */
    uint16_t             debounceTicks; /* +0x3E */
    float                fadeInGain;    /* +0x40 */
};
_Static_assert(sizeof(struct snd_3dSource) == 0x44, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(struct snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(struct snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(struct snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/**
 * @brief tileLight MSG_EVENT_INIT payload (0x20 bytes); also sent with
 *        MSG_EVENT_PRIVATE to move a live light. Original: tileLight_SpawnInit.
 */
struct tileLight_SpawnInit
{
    float           position[3];    /* +0x00 */
    float           radius;         /* +0x0C */
    uint16_t        updateFlags;    /* +0x10 tileLight_UpdateFlags */
    uint16_t        pad12;          /* +0x12 */
    void           *palette;        /* +0x14 hal_color_rgba * */
    unsigned char   animFrameStart; /* +0x18 */
    unsigned char   animFrameEnd;   /* +0x19 */
    uint16_t        pad1A;          /* +0x1A */
    float           animSpeed;      /* +0x1C */
};
_Static_assert(sizeof(struct tileLight_SpawnInit) == 0x20, "tileLight_SpawnInit must be 32 bytes");
_Static_assert(offsetof(struct tileLight_SpawnInit, updateFlags)    == 0x10, "tileLight_SpawnInit.updateFlags must be at +0x10");
_Static_assert(offsetof(struct tileLight_SpawnInit, palette)        == 0x14, "tileLight_SpawnInit.palette must be at +0x14");
_Static_assert(offsetof(struct tileLight_SpawnInit, animFrameStart) == 0x18, "tileLight_SpawnInit.animFrameStart must be at +0x18");
_Static_assert(offsetof(struct tileLight_SpawnInit, animSpeed)      == 0x1C, "tileLight_SpawnInit.animSpeed must be at +0x1C");

/* struct damage_event (MSG_EVENT_HIT payload) comes from craft/craft.h. */

/**
 * @brief One HAL billboard sprite record (0x30 bytes), linked into a render
 *        bucket's sprite list. Original: hal_sprite_node.
 */
struct hal_sprite_node
{
    struct hal_sprite_node *next;   /* +0x00 */
    struct hal_sprite_node *prev;   /* +0x04 */
    int16_t                 posX;   /* +0x08 camera-relative, signed 8.8 fixed */
    int16_t                 posY;   /* +0x0A */
    int16_t                 posZ;   /* +0x0C */
    int16_t                 _pad0E; /* +0x0E */
    uint16_t                flags;  /* +0x10 hal_sprite_flags */
    uint16_t                materialIdx; /* +0x12 */
    int16_t                 axisX;  /* +0x14 */
    int16_t                 axisY;  /* +0x16 */
    int16_t                 axisZ;  /* +0x18 */
    int16_t                 _pad1A; /* +0x1A */
    float                   angle;  /* +0x1C */
    float                   width;  /* +0x20 */
    float                   height; /* +0x24 */
    uint16_t                anchorX;/* +0x28 */
    uint16_t                anchorY;/* +0x2A */
    struct hal_color_rgba   color;  /* +0x2C */
};
_Static_assert(sizeof(struct hal_sprite_node) == 0x30, "hal_sprite_node must be 48 bytes");
_Static_assert(offsetof(struct hal_sprite_node, posX) == 0x08, "hal_sprite_node.posX @ +0x08");
_Static_assert(offsetof(struct hal_sprite_node, flags) == 0x10, "hal_sprite_node.flags @ +0x10");
_Static_assert(offsetof(struct hal_sprite_node, materialIdx) == 0x12, "hal_sprite_node.materialIdx @ +0x12");
_Static_assert(offsetof(struct hal_sprite_node, width) == 0x20, "hal_sprite_node.width @ +0x20");
_Static_assert(offsetof(struct hal_sprite_node, anchorX) == 0x28, "hal_sprite_node.anchorX @ +0x28");
_Static_assert(offsetof(struct hal_sprite_node, color) == 0x2C, "hal_sprite_node.color @ +0x2C");

/**
 * @brief MSG_EVENT_RENDER payload built by the mission loop (0x50 bytes).
 *        Original: game_mission_render_payload (owned by game.lib).
 *
 * cameraXform.position is the camera's world position; renderBucket's
 * meshGroupList (+0x20) heads the HAL sprite list.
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
_Static_assert(offsetof(struct hal_object, meshGroupList) == 0x20, "hal_object.meshGroupList @ +0x20");

/**
 * @brief Per-mission counters (0x10 bytes). Original: mission_run_stats.
 */
struct mission_run_stats
{
    int           completionTime;    /* +0x00 */
    int           shotsFired;        /* +0x04 */
    int           shotsHit;          /* +0x08 */
    uint16_t      enemiesDestroyed;  /* +0x0C */
    uint8_t       friendlySaves;     /* +0x0E */
    uint8_t       bonusesCollected;  /* +0x0F */
};
_Static_assert(sizeof(struct mission_run_stats) == 16, "mission_run_stats must be 16 bytes");

/* ================================================================== */
/*  weapons-owned structs                                             */
/* ================================================================== */

/**
 * @brief MSG_EVENT_INIT payload of every projectile handler (0x20 bytes),
 *        built on the stack by weapons_SpawnProjectile_4C3D33.
 *        Original: weapons_ProjectileSpawnData.
 *
 * Only the low word of power is written; pad1E stays uninitialised. The
 * laser handler masks weaponType and may clear emitTileLight in place.
 */
struct weapons_ProjectileSpawnData
{
    math_vec3                    scale;         /* +0x00 model scale        */
    const math_pose             *xform;         /* +0x0C spawn pose         */
    float                        speed;         /* +0x10 speed along axisX  */
    enum weapons_ProjectileType  weaponType;    /* +0x14 (dword)            */
    uint16_t                     sourceMsgId;   /* +0x18 shooter            */
    int16_t                      emitTileLight; /* +0x1A                    */
    uint16_t                     power;         /* +0x1C -> hp              */
    uint16_t                     pad1E;         /* +0x1E never written      */
};
_Static_assert(sizeof(struct weapons_ProjectileSpawnData) == 0x20, "weapons_ProjectileSpawnData must be 32 bytes");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, xform) == 0x0C, "SpawnData.xform @ +0x0C");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, speed) == 0x10, "SpawnData.speed @ +0x10");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, weaponType) == 0x14, "SpawnData.weaponType @ +0x14");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, sourceMsgId) == 0x18, "SpawnData.sourceMsgId @ +0x18");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, emitTileLight) == 0x1A, "SpawnData.emitTileLight @ +0x1A");
_Static_assert(offsetof(struct weapons_ProjectileSpawnData, power) == 0x1C, "SpawnData.power @ +0x1C");

/**
 * @brief MSG_EVENT_PROJECTILE_COMMAND payload (0x20 bytes).
 *        Original: weapons_ProjectileCommand.
 *
 * Laser: command 0 = lock on (targetMsgId, lockParam0C, lockParam10),
 * 1 = hp *= value, 2 = lifetime = value / speed plus mode flags.
 * Bomb: 1 = hp *= value, 6 = splashRadius = value.
 */
struct weapons_ProjectileCommand
{
    int16_t  command;          /* +0x00 (read with movsx) */
    uint16_t targetMsgId;      /* +0x02 */
    float    trackingPeriod;          /* +0x04 */
    float    maxActiveTime;          /* +0x08 */
    float    lockParam0C;      /* +0x0C */
    float    lockParam10; /* +0x10 */
    uint8_t  trackingMode;     /* +0x14 */
    uint8_t  pad15[3];         /* +0x15 */
    float    value;            /* +0x18 */
    uint8_t  mode;             /* +0x1C */
    uint8_t  pad1D[3];         /* +0x1D */
};
_Static_assert(sizeof(struct weapons_ProjectileCommand) == 0x20, "weapons_ProjectileCommand must be 32 bytes");
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam0C) == 0x0C, "Command.lockParam0C @ +0x0C");
_Static_assert(offsetof(struct weapons_ProjectileCommand, lockParam10) == 0x10, "Command.lockParam10 @ +0x10");
_Static_assert(offsetof(struct weapons_ProjectileCommand, value) == 0x18, "Command.value @ +0x18");
_Static_assert(offsetof(struct weapons_ProjectileCommand, mode) == 0x1C, "Command.mode @ +0x1C");

/** @brief One power row of the weapon_info table. Original: weapons_WeaponInfoRow. */
struct weapons_WeaponInfoRow
{
    uint16_t byDifficulty[4]; /* column = game_DifficultyIndex_705508 */
};
_Static_assert(sizeof(struct weapons_WeaponInfoRow) == 8, "weapons_WeaponInfoRow must be 8 bytes");

/**
 * @brief "weapon_info" resource (64 bytes). Original: weapons_WeaponInfoTable.
 *
 * Rows: 0 non-player lasers, 1 heavy laser (6), 2 bombs (8/9), 3 missiles
 * (10/11) and cluster missile (14), 4 ion cannon (12), 5 proton torpedo (13),
 * 6 never read, 7 player lasers.
 */
struct weapons_WeaponInfoTable
{
    struct weapons_WeaponInfoRow row[8];
};
_Static_assert(sizeof(struct weapons_WeaponInfoTable) == 64, "weapons_WeaponInfoTable must be 64 bytes");

/**
 * @brief Laser-class projectile vars (0x108 bytes). Original:
 *        weapons_LaserInstance.
 *
 * pose.axisX is the forward axis, pose.axisY the up axis and pose.velocity the
 * velocity. Non-homing types live in the 256-byte omem slot, so lockGroupId,
 * lockLinkId and hasLockOn (+0x100..+0x107) lie past the slot and are only
 * touched for the homing types 1, 4 and 5 (whose vars are malloc'ed).
 */
struct weapons_LaserInstance
{
    struct object_simple_instance inst;   /* +0x00 (0x9C) */
    math_pose     pose;                   /* +0x9C */
    math_vec3     scale;                  /* +0xCC */
    float         ageTimer;               /* +0xD8 */
    float         maxLifetime;            /* +0xDC */
    uint16_t      sourceMsgId;            /* +0xE0 */
    uint16_t      tileLightId;            /* +0xE2 */
    uint16_t      hp;                     /* +0xE4 */
    uint8_t       weaponTypeAndFlags;     /* +0xE6 weapons_LaserFlags */
    uint8_t       soundChIdx;             /* +0xE7 0xFF = none */
    math_vec3     lockOnForward;          /* +0xE8 */
    float         homingSpeed;            /* +0xF4 */
    float         lockOnConeCos;          /* +0xF8 */
    float         homingTurnRateDeg;      /* +0xFC */
    uint16_t      lockGroupId;            /* +0x100 */
    uint16_t      lockLinkId;             /* +0x102 */
    uint8_t       hasLockOn;              /* +0x104 */
    uint8_t       pad105[3];              /* +0x105 */
};
_Static_assert(sizeof(struct weapons_LaserInstance) == 0x108, "weapons_LaserInstance must be 264 bytes");
_Static_assert(offsetof(struct weapons_LaserInstance, pose) == 0x9C, "LaserInstance.pose @ +0x9C");
_Static_assert(offsetof(struct weapons_LaserInstance, scale) == 0xCC, "LaserInstance.scale @ +0xCC");
_Static_assert(offsetof(struct weapons_LaserInstance, ageTimer) == 0xD8, "LaserInstance.ageTimer @ +0xD8");
_Static_assert(offsetof(struct weapons_LaserInstance, sourceMsgId) == 0xE0, "LaserInstance.sourceMsgId @ +0xE0");
_Static_assert(offsetof(struct weapons_LaserInstance, weaponTypeAndFlags) == 0xE6, "LaserInstance.weaponTypeAndFlags @ +0xE6");
_Static_assert(offsetof(struct weapons_LaserInstance, lockOnForward) == 0xE8, "LaserInstance.lockOnForward @ +0xE8");
_Static_assert(offsetof(struct weapons_LaserInstance, homingTurnRateDeg) == 0xFC, "LaserInstance.homingTurnRateDeg @ +0xFC");
_Static_assert(offsetof(struct weapons_LaserInstance, lockGroupId) == 0x100, "LaserInstance.lockGroupId @ +0x100");
_Static_assert(offsetof(struct weapons_LaserInstance, lockLinkId) == 0x102, "LaserInstance.lockLinkId @ +0x102");
_Static_assert(offsetof(struct weapons_LaserInstance, hasLockOn) == 0x104, "LaserInstance.hasLockOn @ +0x104");

/**
 * @brief Bomb projectile vars (0xDC bytes, malloc'ed). Original:
 *        weapons_BombInstance.
 *
 * Three HAL sprites (head, two tail sprites) followed by the ballistic state.
 */
struct weapons_BombInstance
{
    struct hal_sprite_node segments[3];   /* +0x00 (3 * 0x30) */
    math_vec3     headPos;                /* +0x90 */
    math_vec3     trailPos[2];            /* +0x9C */
    math_vec3     velocity;               /* +0xB4 */
    math_vec3     spawnScale;             /* +0xC0 written, never read */
    float         ageTimer;               /* +0xCC never advanced */
    float         splashRadius;           /* +0xD0 */
    uint16_t      sourceMsgId;            /* +0xD4 */
    uint16_t      hp;                     /* +0xD6 */
    uint8_t       weaponType;             /* +0xD8 */
    uint8_t       hitFlag;                /* +0xD9 */
    uint8_t       pad218[2];              /* +0xDA */
};
_Static_assert(sizeof(struct weapons_BombInstance) == 0xDC, "weapons_BombInstance must be 220 bytes");
_Static_assert(offsetof(struct weapons_BombInstance, headPos) == 0x90, "BombInstance.headPos @ +0x90");
_Static_assert(offsetof(struct weapons_BombInstance, trailPos) == 0x9C, "BombInstance.trailPos @ +0x9C");
_Static_assert(offsetof(struct weapons_BombInstance, velocity) == 0xB4, "BombInstance.velocity @ +0xB4");
_Static_assert(offsetof(struct weapons_BombInstance, spawnScale) == 0xC0, "BombInstance.spawnScale @ +0xC0");
_Static_assert(offsetof(struct weapons_BombInstance, ageTimer) == 0xCC, "BombInstance.ageTimer @ +0xCC");
_Static_assert(offsetof(struct weapons_BombInstance, splashRadius) == 0xD0, "BombInstance.splashRadius @ +0xD0");
_Static_assert(offsetof(struct weapons_BombInstance, sourceMsgId) == 0xD4, "BombInstance.sourceMsgId @ +0xD4");
_Static_assert(offsetof(struct weapons_BombInstance, hp) == 0xD6, "BombInstance.hp @ +0xD6");
_Static_assert(offsetof(struct weapons_BombInstance, weaponType) == 0xD8, "BombInstance.weaponType @ +0xD8");
_Static_assert(offsetof(struct weapons_BombInstance, hitFlag) == 0xD9, "BombInstance.hitFlag @ +0xD9");

/**
 * @brief Storage of the adjacent .data items at 0x601D20..0x601D3B:
 *        weapons_LaserLodDistances_601D20 (float[4]) immediately followed by
 *        weapons_WorldDown_601D30 (math_vec3).
 *
 * Kept as one object because the player's laser LOD table starts at
 * weapons_LaserLodDistances_601D20[2] and object_QueueIfVisible_4715B2 reads
 * four floats from there, the last two of which are worldDown.x / .y
 * ({2.0, 4.0, 0.0, 1.0}).
 */
struct weapons_LaserLodBlock
{
    float     LaserLodDistances_601D20[4]; /* +0x00 {0.7, 1.2, 2.0, 4.0} */
    math_vec3 WorldDown_601D30;            /* +0x10 (0, 1, 0) -- Y is down */
};
_Static_assert(offsetof(struct weapons_LaserLodBlock, WorldDown_601D30) == 0x10,
               "weapons_WorldDown_601D30 must follow weapons_LaserLodDistances_601D20");

/* ================================================================== */
/*  Module-owned globals (defined in weapons_module.c)                 */
/* ================================================================== */

extern uint8_t               weapons_LightPaletteBand_601CD0[16];
extern char                 *weapons_ModelName_601CE0[15];
extern struct weapons_LaserLodBlock weapons_LaserLodBlock_601D20;
/** float[4] at 0x601D20 (see struct weapons_LaserLodBlock). */
#define weapons_LaserLodDistances_601D20 (weapons_LaserLodBlock_601D20.LaserLodDistances_601D20)
/** math_vec3 at 0x601D30 (see struct weapons_LaserLodBlock). */
#define weapons_WorldDown_601D30 (weapons_LaserLodBlock_601D20.WorldDown_601D30)

extern uint8_t                         weapons_LaserChannelStackTop_64C460;
extern math_vec3                       weapons_ProbeRayDir_64C468;
extern uint8_t                         weapons_LaserChannelStack_64C474[4];
extern struct weapons_WeaponInfoTable *weapons_WeaponInfo_64C478;
extern struct world_query_result       weapons_ProbeHitResult_64C480;
extern struct snd_3dSource             weapons_LaserSources_64C4A8[4];
extern struct hob_object              *weapons_ModelData_64C5B8[15];
extern uint8_t                         weapons_LaserPhaseCounter_64C5F4;
extern int16_t                         weapons_TieBombSpriteId_64C5F8;
extern void                           *weapons_LightsPalette_704070;

/* ================================================================== */
/*  Module-internal functions (not part of the public API)             */
/* ================================================================== */

int  __cdecl weapons_LaserHandler_4C418F(struct message_object *self, enum message_event_type eventType, void *data);
void __cdecl weapons_LaserHomingStep_4C546F(struct weapons_LaserInstance *inst, float dt);
int  __cdecl weapons_BombHandler_4C56D3(struct message_object *self, enum message_event_type eventType, void *data);
void __cdecl weapons_BombSplashDamage_4C619B(struct weapons_BombInstance *inst, uint16_t directHitId);
void __cdecl weapons_LoadTieBombSprite_4C6313(void);
int  __cdecl weapons_TestCraftForwardRay_4C64E4(struct craft_state *craft, int unusedArg,
                                                math_vec3 *outNormal, uint16_t category);

/* ================================================================== */
/*  String constants owned by weapons.c (weapons_pending_externs.c).   */
/*  Uppercase string-literal names are kept verbatim.                  */
/* ================================================================== */

extern char WEAPONS_C_601DC8[];
extern char TMP_ID_NEQ_NODE_NIL_601DF8[];
extern char WEAPONS_C_601E0C[];
extern char OBJ_DATA_NEQ_NULL_601E3C[];
extern char WEAPONS_C_601E50[];
extern char SIZEOF_LASER_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_601E80[];
extern char WEAPONS_C_601EAC[];
extern char WV_NEQ_NULL_601EDC[];
extern char WEAPON_SPR_TIE_BOMB_601EE8[];
extern char WEAPONS_601EFC[];
extern char WEAPONS_C_601F04[];
extern char WPN_EXPLO_COLORS_NEQ_NULL_601F34[];
extern char LIGHTS_PAL_601F50[11];
extern char WEAPON_INFO_601F5C[12];
extern char WEAPONS_C_601F68[48];
extern char WEAPONPOWERTAB_NEQ_NULL_601F98[23];

/* ================================================================== */
/*  Cross-module callees and globals (resolved at the final EXE link). */
/* ================================================================== */

/* ---- gsys.lib ---- */
void  *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void   __stdcall gsys_free_584960(void *ptr);
int    __stdcall gsys_LoadResource_586E60(int threadId, int a2, int resourceId, const char *name, int16_t loadFlags);
char   __stdcall gsys_GetData_587500(int threadId, int a2, int handleIndex,
                                     int offset, int length, void *dst);
char   __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);

/* ---- game / mission / render globals ---- */
extern unsigned char game_CutsceneActive_7041CF;
extern int           game_DifficultyIndex_705508;
extern int           game_levelId_704264;          /* read as a dword */
extern int           game_DataResourceId_7051F0;
extern int           game_ThreadIndex_704FF0;
extern unsigned int  render_FrameCounter_704FE4;
extern float         mission_TieLaserTurnRate_70406C;
extern struct mission_run_stats mission_RunStats_7041D0;

/* ---- camera.lib ---- */
extern math_vec3 audio_ListenerPos_707A80;
extern unsigned char camera_QueryHeightAndNormalContext_7064A4[];
int   __cdecl raytest_TestSphereVsRay_464840(struct object_simple_instance *target,
                                            const math_vec3 *sourcePos,
                                            const math_vec3 *rayDir,
                                            struct world_query_result *outResult);
void  __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance,
                                                   math_vec3 *outCenter);

/* ---- world.lib ---- */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx,
                                                struct world_query_result *result);
int   __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);

/* ---- tileLight.lib ---- */
int   __cdecl tileLight_HandleMessage_4D40E1(struct message_object *self,
                                             enum message_event_type eventType, void *data);

/* ---- explosions.lib ---- */
void  __cdecl explosions_Init_4C38CA(void);
uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const math_vec3 *origin);

/* ---- sfxJens.lib ---- */
char  __cdecl sfxJens_DispatchSurfaceImpact_4839D9(const math_vec3 *origin,
                                                   const float *velocity,
                                                   uint16_t sourceMsgId);
void  __cdecl sfxJens_SpawnGroundImpactBurst_484EA2(const math_vec3 *origin, float scale);
void  __cdecl sfxJens_SpawnWaterImpact_4830A1(const math_vec3 *origin, float baseSize, float peakSize,
                                              float scaleY, float intensity, float duration);

/* ---- snd.lib ---- */
void  __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, const math_vec3 *position,
                                          math_vec3 *velocity, float maxDist, float falloff, int sourceFlags,
                                          int16_t soundId, uint8_t minVol127, uint8_t maxVol127);
void  __fastcall snd_StartLoopSource3D_58AD55(struct snd_3dSource *callerSlot, const math_vec3 *position,
                                              const math_vec3 *velocity, float maxDist, float falloff,
                                              int sourceFlags, int16_t soundId, uint16_t loopFlags,
                                              uint8_t minVol127, uint8_t maxVol127);
void  __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);
void  __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position,
                                           const math_vec3 *velocity, uint8_t volume127);

/* ---- halHelper.lib ---- */
int16_t __cdecl halHelper_LoadAsMaterial_46C343(const char *resourceName,
                                                char       *materialName,
                                                int16_t     texFlagsOR);

/* ---- wpnMissile.lib ---- */
void  __cdecl wpnMissile_InitChannelPool_4C81CD(void);
int   __cdecl wpnMissile_MissileHandler_4C6630(struct message_object *self,
                                               enum message_event_type eventType, void *data);

/* ---- nop.lib ---- */
/* The original pushes one argument (0xFA, cdecl, caller cleans) that the
 * empty body never reads. */
void  __cdecl nop_NonArcadeHook_48AEEF(void);

/* ---- CRT ---- */
/* sqrt / cos come from <math.h> (crt_lib_sqrt_59E274 / crt_lib_cos_59E094);
 * crt_lib_ftol_59E130 is the C (int32_t) conversion of an x87 value. */
#include <math.h>

/* ---- data.lib ---- */
#include "data/data.h"

#ifdef __cplusplus
}
#endif
