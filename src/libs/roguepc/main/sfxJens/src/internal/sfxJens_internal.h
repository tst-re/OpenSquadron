#pragma once

/**
 * @file sfxJens_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        sfxJens.lib translation units.
 *
 * sfxJens.lib is the impact / water / wake / ion FX spawner family (sibling of
 * the landed sfxImpact.lib). It uses math.lib heavily (matrix / quaternion /
 * vector helpers, pulled via math's public headers + a ProjectReference). Every
 * other callee -- particle, object, world, message, snd, shadows, l3d, camera,
 * viewport, weapons, explosions, game, texAnim/tileLight, view, mission, and the
 * landed sibling sfxImpact -- is declared @c extern here and resolves at the
 * final EXE link (no reverse ProjectReference; avoids graph cycles).
 *
 * None of this is part of the public API; keep it out of include/sfxJens/.
 *
 * Original source file: sfx_jens.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/vec.h"
#include "math/misc.h"
#include "math/trig.h"
#include "view/view.h"
#include "sfxJens/sfxJens.h"
#include "object/object_types.h"   /* hob_object, object_part, object_instance_hdr, object_simple_instance, hal_scene_view, hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

#define qmemcpy                 memcpy


/* ================================================================== */
/*  Message-event enum constants + message flag-words                 */
/* ================================================================== */

#define MSG_EVENT_INIT     0x1u
#define MSG_EVENT_DESTROY  0x2u
#define MSG_EVENT_TICK     0x3u
#define MSG_EVENT_RENDER   0x4u

/** @brief message_NewObject flag-words (small-vars budget vs heap-vars skip). */
/* 0x1, NOT 0x0 -- the shipped image pushes 1 at every message_NewObject_46DB96
 * call site that uses it (0x004C2D65, 0x004C3025, 0x00485040, 0x004257DC,
 * 0x004257F4). 0x0 selected the 256-byte omem pool instead of the 128-byte
 * one, so every small object drained the wrong pool. */
#define MSG_OMEM_SMALL     0x1
#define MSG_OMEM_SKIP      0x4

/** @brief game_level_id: GERRARD_V water level (splash palette index 48). */
#define GAME_LV_GERRARD_V  4

/** @brief sfxImpact shock-ring type/flag constants used by sfxJens callers. */
enum sfxImpact_shock_ring_type
{
    SHOCK_RING_SMALL       = 0x0,
    SHOCK_RING_BIG         = 0x1,
    SHOCK_RING_SPHERE_FIRE = 0x2,
    SHOCK_RING_SPHERE_ION  = 0x3,
    SHOCK_RING_FLAG_PULSE  = 0x8000,
};

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */


/** @brief Packed RGBA colour (sfxJens-owned white constant). Original: sfx_rgba. */
struct sfx_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct sfx_rgba) == 4, "sfx_rgba must be 4 bytes");
typedef struct sfx_rgba sfx_rgba;

/** @brief explosions.lib palette element. Original: explosions_RGBA. */
struct explosions_RGBA
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct explosions_RGBA) == 4, "explosions_RGBA must be 4 bytes");
typedef struct explosions_RGBA explosions_RGBA;

/* hal_material, hal_tex_info, hal_cache_ref, hal_color_rgba: hal/types.h (via object/object_types.h). */
typedef struct hal_material hal_material;
typedef struct hal_tex_info hal_tex_info;
typedef struct hal_color_rgba hal_color_rgba;


/** @brief texAnim raw-frame header (Init consumes ->texInfo). Original: texAnim_frame_header. */
struct texAnim_frame_header
{
    int payloadSize;
    struct hal_tex_info texInfo;
};
_Static_assert(sizeof(struct texAnim_frame_header) == 56, "texAnim_frame_header must be 56 bytes");

/** @brief L3DP message object (vars/positionPtr/Id/priority/target used). Original: message_object (struct 848). */
struct message_object
{
    int   (__cdecl *callback)(struct message_object *, uint16_t, void *);
    void *vars;
    math_vec3 *positionPtr;
    struct object_simple_instance *target;
    void *aiVars;
    uint16_t flagWord;
    uint16_t Id;
    uint8_t  omemSlotIdx;
    uint8_t  priority;
    uint8_t  dispatchDepth;
    uint8_t  nodeCount;
    uint16_t nodeIds[16];
};
_Static_assert(sizeof(struct message_object) == 60, "message_object must be 60 bytes");

/** @brief Heightmap / target query result. Original: world_query_result (struct 940). */
struct world_query_result
{
    math_vec3 position;
    math_vec3 normal;
    float fraction;
    float distance;
    float targetVolume;
    int   reserved;
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");


/**
 * @brief Emitter spawn descriptor. Original: particle_emitter_init (struct 975).
 * Field names + order mirror the binary; sfxJens writes a subset.
 */
struct particle_emitter_init
{
    float    visRadius;
    math_vec3 pos;
    math_vec3 baseVel;
    float    velRandomness;
    math_vec3 axisX;
    math_vec3 axisSide;
    float    spawnDiscRadius;
    int16_t  axisXSpreadDeg;
    int16_t  axisSideSpreadDeg;
    float    spawnRate;
    float    spawnRateRandom;
    float    spawnRateDecay;
    float    particleLifetime;
    float    particleLifetimeRand;
    float    drag;
    float    reserved58;
    float    reserved5C;
    int    (__cdecl *childHandler)(struct message_object *, uint16_t, void *);
    uint16_t *spriteFrameArray;
    void    *colorPaletteArray;
    uint8_t  spriteFrameCount;
    uint8_t  colorAnimFrameCount;
    uint16_t  spriteFrameRate;
    uint16_t baseSize;
    uint16_t endSize;
    uint16_t  particleCountdown;
    int16_t  _pad76;
    unsigned      halObjectFlags;
    uint16_t  flags;
    int16_t  _pad7E;
};

/** @brief Particle action block (module-owned instances live in globals). Original: particle_action_block (struct 1102). */
struct particle_action_block
{
    math_vec3 center;       /* +0x00 attractor centre (local mode) */
    math_vec3 accel;        /* +0x0C acceleration */
    float     radiusSq;     /* +0x18 squared attractor radius */
    float     pullStrength; /* +0x1C pull toward the centre */
    uint8_t   isLocal;      /* +0x20 0 = uniform acceleration, else local attractor */
    uint8_t   _pad21[3];
};
_Static_assert(sizeof(struct particle_action_block) == 36, "particle_action_block must be 36 bytes");
_Static_assert(offsetof(struct particle_action_block, accel) == 0xC, "particle_action_block.accel @ +0xC");
_Static_assert(offsetof(struct particle_action_block, radiusSq) == 0x18, "particle_action_block.radiusSq @ +0x18");
_Static_assert(offsetof(struct particle_action_block, pullStrength) == 0x1C, "particle_action_block.pullStrength @ +0x1C");
_Static_assert(offsetof(struct particle_action_block, isLocal) == 0x20, "particle_action_block.isLocal @ +0x20");
typedef struct particle_action_block particle_action_block;


/** @brief snd 3D source slot (zeroed + passed by drip-sound path). Original: snd_3dSource. */
struct snd_3dSource
{
    uint8_t opaque[60];

    uint8_t  _guardpad[8];        /* +0x3C: opaque remainder to the real 68 B record */
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
typedef struct snd_3dSource snd_3dSource;

/**
 * @brief Camera state (sfxJens reads ->matrix rows + ->subtype). Original:
 *        camera_state (struct 936). Only the leading region is modelled; the
 *        matrix begins at the same offset as the binary.
 */
struct camera_state
{
    uint16_t flagWord;
    uint16_t type;
    uint16_t subtype;
    uint16_t pad06;
    int      mode;
    int      viewport;
    math_vec3 pos;
    math_vec3 hpr;
    math_matrix4x3 matrix;
    math_vec3 targetOffset;
    math_vec3 targetOffsetDefault;
    uint8_t  _tail[0xFC - 0x7C];

    uint8_t  _guardpad[8];        /* +0xF0: opaque remainder to the real 248 B record */
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");


/**
 * @brief Viewport state (sfxJens reads [0].activeCamera). Original:
 *        viewport_state (struct 937). Trailing region padded to full size.
 */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;
    struct hal_scene_view viewCamera;
    void *renderListBackground;
    void *renderListSecondary;
    void *renderListCockpit;
    void *renderListHud;
    uint8_t clipRegionList[8];
    uint8_t field_tail_rest[176];
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

/**
 * @brief l3d per-level data block. Original: l3d_LevelData.
 *
 * The lava-vent tick walks the AUXILIARY object array, and the binary reads it
 * at +0x10 / +0x14:
 *
 *   00485BD5  3b 42 10   cmp eax, [edx + 0x10]    numAuxObjects
 *   00485BE4  8b 51 14   mov edx, [ecx + 0x14]    auxObjects
 *
 * This mirror previously declared those two fields at +0x00 / +0x04, which are
 * numObjects and objects -- so the vents were placed from the MAIN object
 * array: 113 candidates instead of 40 on lv.d, at the positions of turrets and
 * capacitors. It was also named `struct l3d_object`, which is a real and
 * different type (the per-placement record), so the name contradicted the
 * contents. Layout below matches l3d/include/l3d/l3d.h field for field.
 */
struct l3d_LevelData
{
    int    numObjects;              /* +0x00 */
    void **objects;                 /* +0x04 */
    char   pad08[8];                /* +0x08 */
    int    numAuxObjects;           /* +0x10 */
    char **auxObjects;              /* +0x14 */
    int    numGroups;               /* +0x18 */
    void **groups;                  /* +0x1C */
    char   pad20[16];               /* +0x20 */
    int    numBoxes;                /* +0x30 */
    void **boxes;                   /* +0x34 */
    int    numSplines;              /* +0x38 */
    void **splines;                 /* +0x3C */
    char   pad40[4];                /* +0x40 */
    void  *hashBuckets;             /* +0x44 */
};
_Static_assert(sizeof(struct l3d_LevelData) == 72, "l3d_LevelData must be 72 bytes");
typedef struct l3d_LevelData l3d_LevelData;

/* ================================================================== */
/*  sfxJens-owned init-payload + vars structs (from sfx_jens.h)       */
/* ================================================================== */

/** @brief Water-spray spawn payload. Original: sfxJens_water_spray_init_args (struct 1137). */
struct sfxJens_water_spray_init_args
{
    math_vec3 *sizeTriple;
    math_vec3 *origin;
    uint32_t  *modeColor;
    float sizeDelta;
    float invLifetime;
    int   field_14;
    float peakHeight;       /* +0x18 arc apex height (spray modes) */
    uint16_t parentMsgId;
    uint16_t mode;          /* +0x1E the handler reads the low byte */
};
_Static_assert(sizeof(struct sfxJens_water_spray_init_args) == 32, "sfxJens_water_spray_init_args must be 32 bytes");

/** @brief Water-drip spawn payload. Original: sfxJens_water_drip_init_args (struct 1138). */
struct sfxJens_water_drip_init_args
{
    math_vec3 *position;     /* +0x00 */
    uint32_t  *dripColor;    /* +0x04 -> sprite colour */
    uint32_t  *splashColor;  /* +0x08 -> vars.splashColor */
    float      size;         /* +0x0C -> sprite width / height */
    int16_t    parentMsgId;  /* +0x10 written (-1) by the spawners, never read */
    int16_t    pad12;        /* +0x12 */
};
_Static_assert(sizeof(struct sfxJens_water_drip_init_args) == 20, "sfxJens_water_drip_init_args must be 20 bytes");

/** @brief Ion-flash spawn payload. Original: sfxJens_ion_flash_init_args (struct 1139). */
struct sfxJens_ion_flash_init_args
{
    float scaleBase;
    float intensity;
    uint16_t targetMsgId;
    char  pad[2];
};
_Static_assert(sizeof(struct sfxJens_ion_flash_init_args) == 12, "sfxJens_ion_flash_init_args must be 12 bytes");

/** @brief Impact-streak spawn payload. Original: sfxJens_impact_streak_init_args (struct 1140). */
struct sfxJens_impact_streak_init_args
{
    math_vec3 *position;
    float baseSize;
    float peakSize;
    float invLifetime;
    float sizeFactor;
    float sinAmpX;
    float sinAmpY;
    float cameraDrift;
    float fadeStart;
    uint16_t parentMsgId;   /* +0x24 written by the spawner, never read */
    uint16_t pad26;         /* +0x26 */
};
_Static_assert(sizeof(struct sfxJens_impact_streak_init_args) == 40, "sfxJens_impact_streak_init_args must be 40 bytes");

/** @brief Wake spawn payload. Original: sfxJens_wake_init_args (struct 1141). */
struct sfxJens_wake_init_args
{
    const math_pose *xform;
    math_vec3 *targetOffset;
    sfx_rgba  *rgbPalette;
    void      *colorPaletteOverride;
    float axisAmplitude;
    float drift;
    float yawDeg;
    float pitchDeg;
    float fadeRate;
    float emitterSize;
    float emitterGravity;
    uint16_t targetMsgId;
    char  pad[2];
};
_Static_assert(sizeof(struct sfxJens_wake_init_args) == 48, "sfxJens_wake_init_args must be 48 bytes");

/** @brief Water-spray runtime vars (message_object::vars). Original: sfxJens_water_spray_vars (struct 1148). */
struct sfxJens_water_spray_vars
{
    math_pose xform;
    struct object_simple_instance *instance;
    math_vec3 sizeTriple;
    hal_color_rgba color;
    float visRadius;
    float ageAccum;
    float peakSize;
    float bobAngle;
    float bobDuration;
    float bobAmplitude;
    float sizeDelta;
    float invLifetime;
    uint16_t parentMsgId;
    uint16_t parentSubId;
    uint8_t  mode;
    uint8_t  stateFlag;
    char pad106[2];
};
_Static_assert(sizeof(struct sfxJens_water_spray_vars) == 108, "sfxJens_water_spray_vars must be 108 bytes");

/** @brief Water-drip runtime vars. Original: sfxJens_water_drip_vars (struct 1149).
 *  The decompiler types +0x30..+0x5F as a hal_sprite_node (next, prev, posX/Y/Z, flags,
 *  materialIdx, ..., angle at +0x4C, width/height at +0x50/+0x54, anchorX/Y,
 *  color at +0x5C); this mirror keeps the flat fields. */
struct sfxJens_water_drip_vars
{
    math_pose xform;
    void *renderLinkNext;
    void *renderLinkPrev;
    int16_t screenX;
    int16_t screenY;
    int16_t screenZ;
    int16_t _pad62;
    uint16_t renderFlags;
    uint16_t spriteFrameId;
    int   _scratch68;
    int   _scratch72;
    float billboardPitchDeg;
    int   velocityRaw80;
    int   velocityRaw84;
    uint16_t _flag88;
    uint16_t _flag90;
    uint32_t colorWord;     /* +0x5C sprite colour */
    uint32_t splashColor;   /* +0x60 */
    int   _scratch100;
    float frame;            /* +0x68 0..5 frame offset */
};
_Static_assert(sizeof(struct sfxJens_water_drip_vars) == 108, "sfxJens_water_drip_vars must be 108 bytes");

/** @brief Ion-flash runtime vars (heap-allocated 0xF8 B). Original: sfxJens_ion_flash_vars (struct 1150).
 *  The decompiler types +0x10..+0x5B as a hal_scene_node, +0x5C..+0x9F as a hal_object
 *  and +0xA0..+0xCF as a hal_sprite_node; this mirror keeps the flat fields. */
struct sfxJens_ion_flash_vars
{
    math_vec3 position;
    float frame;
    int   _halListBlock1[4];
    void *halSlotSelfRef;
    int   _halListBlock1Tail;
    int   _gap40;
    math_matrix4x3 renderTransform;
    int   halSlot[8];
    void *halSubSlotSelfRef;
    int   _halSubBlockHeader[8];
    int   halSubSlot[2];
    int16_t _halSubSlotZero[3];
    int16_t _pad174;
    uint16_t halRenderFlags;
    uint16_t spriteFrameId;
    char  _scratch180[12];
    float minSpawnSize;
    float spawnSize;
    int   _scratch200;
    hal_color_rgba color;
    float phase;
    float alpha;
    float intensity;
    float radius;
    float radiusDelta;
    float scaleBase;
    math_vec3 bboxOffset;
    uint16_t targetMsgId;
    uint16_t subscriptionId;
};
_Static_assert(sizeof(struct sfxJens_ion_flash_vars) == 248, "sfxJens_ion_flash_vars must be 248 bytes");

/** @brief Impact-streak runtime vars. Original: sfxJens_impact_streak_vars (struct 1151). */
struct sfxJens_impact_streak_vars
{
    void *renderLinkNext;
    void *renderLinkPrev;
    int16_t screenX;
    int16_t screenY;
    int16_t screenZ;
    int16_t _pad14;
    uint16_t renderFlags;
    uint16_t spriteFrameId;
    char  _scratch20[8];
    int   _scratch28;
    float currentSizeX;
    float currentSizeY;
    int16_t _flag40;
    int16_t _flag42;
    hal_color_rgba color;
    math_vec3 position;
    float baseSize;
    float invLifetime;
    float sizeFactor;
    float sinAmpX;
    float sinAmpY;
    float cameraDrift;
    float peakSizeDelta;
    float sizeXTarget;
    float sizeYTarget;
    float age;
    float fadeStart;
};
_Static_assert(sizeof(struct sfxJens_impact_streak_vars) == 104, "sfxJens_impact_streak_vars must be 104 bytes");

/** @brief Wake runtime vars (primary + mirror + spray). Original: sfxJens_wake_vars (struct 1152). */
struct sfxJens_wake_vars
{
    math_pose primary;
    math_pose mirror;
    math_vec3 initialAxisXSnapshot;
    math_vec3 initialAxisYSnapshot;
    struct object_simple_instance *wakeInstPrimary;
    struct object_simple_instance *wakeInstMirror;
    math_vec3 currentScale;
    math_vec3 scaleRate;
    hal_color_rgba color;
    float visRadius;
    float invLifetime;
    float age;
    math_vec3 _unusedAxisY;
    math_vec3 _unusedAux;
};
_Static_assert(sizeof(struct sfxJens_wake_vars) == 192, "sfxJens_wake_vars must be 192 bytes");

/* ================================================================== */
/*  Struct-size guards (binary layout parity)                         */
/* ================================================================== */

_Static_assert(sizeof(struct particle_emitter_init) == 0x80, "particle_emitter_init must be 128 bytes");
_Static_assert(offsetof(struct particle_emitter_init, axisSide) == 0x2C, "particle_emitter_init.axisSide @ +0x2C");
_Static_assert(offsetof(struct particle_emitter_init, spawnDiscRadius) == 0x38, "particle_emitter_init.spawnDiscRadius @ +0x38");
_Static_assert(offsetof(struct particle_emitter_init, axisXSpreadDeg) == 0x3C, "particle_emitter_init.axisXSpreadDeg @ +0x3C");
_Static_assert(offsetof(struct particle_emitter_init, axisSideSpreadDeg) == 0x3E, "particle_emitter_init.axisSideSpreadDeg @ +0x3E");
_Static_assert(offsetof(struct particle_emitter_init, drag) == 0x54, "particle_emitter_init.drag @ +0x54");
_Static_assert(offsetof(struct particle_emitter_init, reserved58) == 0x58, "particle_emitter_init.reserved58 @ +0x58");
_Static_assert(offsetof(struct particle_emitter_init, reserved5C) == 0x5C, "particle_emitter_init.reserved5C @ +0x5C");
_Static_assert(offsetof(struct particle_emitter_init, childHandler) == 0x60, "particle_emitter_init.childHandler @ +0x60");
_Static_assert(offsetof(struct particle_emitter_init, spriteFrameRate) == 0x6E, "particle_emitter_init.spriteFrameRate @ +0x6E");
_Static_assert(offsetof(struct particle_emitter_init, particleCountdown) == 0x74, "particle_emitter_init.particleCountdown @ +0x74");
_Static_assert(offsetof(struct particle_emitter_init, halObjectFlags) == 0x78, "particle_emitter_init.halObjectFlags @ +0x78");
_Static_assert(offsetof(struct particle_emitter_init, flags) == 0x7C, "particle_emitter_init.flags @ +0x7C");
_Static_assert(sizeof(struct hal_material) == 0x24, "hal_material must be 36 bytes");
_Static_assert(offsetof(struct sfxJens_water_spray_vars, sizeTriple) == 0x34, "spray_vars.sizeTriple @ +0x34");
_Static_assert(offsetof(struct sfxJens_ion_flash_vars, targetMsgId) == 0xF4, "ion_flash_vars.targetMsgId @ +0xF4");

/* ================================================================== */
/*  Module-owned globals (defined in sfxJens_globals.c)               */
/* ================================================================== */

extern sfx_rgba                sfxJens_Color_5FAED4;
extern uint8_t                 sfxJens_initialized_64BC88;
extern particle_action_block   sfxJens_glowAction_64BC90;
extern float                   sfxJens_calamariDripCooldown_64BCB4;
extern particle_action_block   sfxJens_splashAction_64BCB8;
extern float                   sfxJens_waterHitCooldown_64BCDC;
extern float                   sfxJens_wakeSpawnCooldown_64BCE0;

/* sfxJens Init-scratch splashAction extension (BSS at 0x64BCF4.. and 0x64BD08). */
extern particle_action_block   sfxJens_unusedAction_64BCE8;   /* 0x64BCE8, written only by Init */

/** @brief gsys.lib: report a failed assertion (the original _assert continues). */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/* Module-owned rodata resource-name strings (defined in sfxJens_globals.c). */
extern char GNRC_STUFF_WTRSPRAY_PATH_5FAED8[];
extern char WTRSPRAY_5FAEEC[];
extern char WATERWHITE_1_5FAEF8[];
extern char GNRC_STUFF_WTRSPRAY_ANM_PATH_5FAF4C[];
extern char WATERWHITE_1_5FAF64[];
extern char WATERWHITE_1_5FAFD0[];
extern char GNRC_STUFF_WTRSPRAY_ANM_PATH_5FAFB8[];
extern char WTRSPRAY_5FB028[];
extern char WTRSPRAY_5FB080[];
extern char WAKE_5FB17C[];
extern char WAKE_5FB1C8[];

/* Assertion message + source-path constants (never renamed). */
extern char ID_NEQ_HAL_MATERR_5FAF38[];
extern char SFX_JENS_C_5FAF08[];
extern char NEWID_NEQ_HAL_MATERR_5FAFA4[];
extern char SFX_JENS_C_5FAF74[];
extern char ID_NEQ_TEX_ANIM_ERROR_5FB010[];
extern char SFX_JENS_C_5FAFE0[];
extern char WATER_INST_SIMPLE_NEQ_NULL_5FB0BC[];
extern char SFX_JENS_C_5FB08C[];
extern char WATER_INST_NORMAL_NEQ_NULL_5FB064[];
extern char SFX_JENS_C_5FB034[];
extern char OBJ_DATA_5FB108[];
extern char SFX_JENS_C_5FB0D8[];
extern char SIZEOF_STRUCT_WAKE_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FB14C[];
extern char SFX_JENS_C_5FB11C[];
extern char WAKE_INST_NEQ_NULL_5FB1B4[];
extern char SFX_JENS_C_5FB184[];
extern char SFX_JENS_C_5FB1D0[];
extern char WAKE_INST2_NEQ_NULL_5FB200[];
extern char PARENT_NEQ_NODE_NIL_5FB244[];
extern char SFX_JENS_C_5FB214[];

/* ================================================================== */
/*  Cross-module data globals (owning module unported; link-resolved) */
/* ================================================================== */

/* explosions.lib material tables + palettes. */
extern uint16_t explosions_Explo2Mats_704120[32];
extern uint16_t explosions_Ion2Mats_704190[8];
extern explosions_RGBA explosions_PaletteWater_704080[16];
extern explosions_RGBA explosions_PaletteGround_7040E0[16];

/* particle.lib material list + colour palette. */
extern uint16_t *particle_MaterialList_704CC4;
extern void     *particle_ColorPalette_704CC8;   /* particle_color[]; sfxJens indexes &[32]/&[48]/&[64]. */

/* weapons.lib per-tile-light palette. */
extern void *weapons_LightsPalette_704070;

/* game.lib flags / level id / clock. */
extern uint8_t game_LowFxMode_64AF0C;
extern int     game_levelId_704264;
extern float   game_ElapsedSeconds_704268;

/* world.lib water-surface tolerance band + heightmap-query context. */
extern float world_WaterToleranceHeight_703DC8;
extern void *camera_QueryHeightAndNormalContext_7064A4;

/* mission.lib pause flag. */
extern int mission_PauseFlag_704D28;

/* message.lib group id table. */
extern uint16_t message_GroupIds_7071A0[32];

/* viewport.lib active-viewport table. */
extern struct viewport_state viewport_States_705000[1];

/* l3d.lib active level-data block (aux-object list). */
extern l3d_LevelData *l3d_LevelData_704040;

/* raw-data little-float constants referenced by the __asm blocks. */
extern float flt_5C06D0;
extern float flt_5C06EC;
extern float flt_5C06FC;
extern float flt_5C06F0;
extern float flt_5C06F4;
extern float flt_5C06F8;
extern float flt_5C0700;
extern float flt_5C0704;
extern float flt_5C0708;
extern float flt_5C070C;
extern float flt_5C0710;
extern float flt_5C071C;
extern float flt_5C0720;
extern float flt_5C0730;

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* message */
uint16_t __cdecl message_NewObject_46DB96(int (__cdecl *callback)(struct message_object *, uint16_t, void *),
                                          void *initData, uint32_t flagWordInit, uint8_t priority);
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void     __cdecl message_DestroyObject_46E051(uint16_t msgId);
struct message_object *__cdecl message_GetById_46E422(uint16_t id);
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_Subscribe_46E8D2(uint16_t selfId, uint16_t targetId);
void     __cdecl message_ReleaseSubscription_46E945(uint16_t msgId);
uint16_t __cdecl message_GetSubscriptionTarget_46EACF(uint16_t id);

/* particle */
uint16_t __cdecl particle_SpawnEmitter_473344(struct particle_emitter_init *initData);
void     __cdecl particle_BindTarget_473404(uint16_t emitterId, uint16_t targetId, math_vec3 *targetOffset, float velocityScale);
void     __cdecl particle_BindAction_47337B(uint16_t emitterId, particle_action_block *action);

/* object */
void __cdecl object_LoadModel_46FA6C(const char *path, float *tint, char lodFlags, int meshFlagsOrMask);
struct object_simple_instance   *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
struct object_deepcopy_instance *__cdecl object_LookupAndDeepCopy_470C63(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(struct hal_scene_view *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
void __cdecl object_RetintInstance_470E81(struct object_simple_instance *instance, const struct hal_color_rgba *tintRGBA);
void __cdecl object_RemapFaceMaterials_471DCC(void *mesh, uint16_t matchMatIdx, uint16_t newMatIdx);
void __cdecl object_SetFlags_471D89(struct object_instance_hdr *instance, void *mesh, uint32_t setMask, uint32_t clearMask);

/* world */
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, struct world_query_result *result);
int   __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);

/* hal + halHelper + data + texAnim + gsys (Init path) */
/* hal_FindMaterialByName / hal_ClearCacheRef are __thiscall in the binary; C
 * cannot spell __thiscall on a free function, so they are declared __cdecl here
 * (link-resolved by name against hal.lib -- the single-ptr-in-ECX ABI is a
 * callee-side detail). */
uint16_t __fastcall hal_FindMaterialByName_569B00(const char *name);
char     __fastcall hal_FreeMaterial_5697E0(uint16_t materialIndex);
int16_t  __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo, char useDefaults);
char     __fastcall hal_ClearCacheRef_56E960(void *self);
void     __cdecl halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo, struct hal_tex_info *relocBase);
#include "data/data.h"
uint16_t __cdecl texAnim_LoadAnimation_48C617(char *materialName, char *resourcePath);
void __cdecl texAnim_SetAnimParams_48C451(uint16_t index, float speed, uint16_t flags);
void     __stdcall gsys_free_584960(void *ptr);
void    *__stdcall gsys_Malloc_5846F0(uint32_t size, int flags);

/* view */

/* shadows */
uint16_t __cdecl shadows_SpawnGroundAnchored_4885F3(float originX, float originZ, float dimX, float dimY,
                                                    uint16_t textureClass);

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* snd */
int __fastcall snd_PlayOneShot3D_58A6E3(snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                        float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                        uint8_t minVol127, uint8_t maxVol127);

/* tileLight (message handler passed to message_NewObject) */
int __cdecl tileLight_HandleMessage_4D40E1(struct message_object *self, uint16_t eventType, void *data);

/* explosions -- landed sibling FX; extern (no ProjectReference). */
void __cdecl explosions_SpawnSmoke_4C359B(const math_vec3 *origin, float intensity, const explosions_RGBA *palette);
void __cdecl explosions_SpawnIonFlashLarge_4C3534(const math_vec3 *origin, float intensity, float scale,
                                                  const explosions_RGBA *colorOverride);
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);

/* sfxImpact -- landed sibling; extern (no ProjectReference). */
uint16_t __cdecl sfxImpact_SpawnShockRingOriented_47FECD(math_vec3 *origin, math_vec3 *upAxis, void *colorWord,
                                                         float baseScale, float peakScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis,
                                                       void *colorWord, float ffStrength, float ffRadius,
                                                       float scaleZ, float lifetime);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate,
                                                   float chunkScale, float lifetime);
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale,
                                                int pitchRangeDeg, int basePitchDeg, int yawDeg);
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);

#ifdef __cplusplus
}
#endif
