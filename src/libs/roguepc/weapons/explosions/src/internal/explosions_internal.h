#pragma once

/**
 * @file explosions_internal.h
 * @brief Module-private state: sprite state layouts, spawn payloads,
 *        cross-module struct views and external-callee declarations for the
 *        explosions.lib translation units.
 *
 * Every callee is an @c extern symbol owned by another module (message /
 * view / halHelper / data / gsys) resolved at the final EXE link.
 *
 * None of this is part of the public API; keep it out of include/explosions/.
 *
 * Original source file: explosions.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 */

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdlib.h>

#include "explosions/explosions.h"
#include "math/types.h"
#include "view/view.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Message-event constants (only the ones referenced)                */
/* ================================================================== */

#define MSG_EVENT_INIT    0x1u
#define MSG_EVENT_TICK    0x3u
#define MSG_EVENT_RENDER  0x4u

/** @brief message_NewObject flag word: small OMEM slot (128-byte pool). Original: MSG_OMEM_SMALL. */
#define MSG_OMEM_SMALL    0x1

/** @brief Message object priority used by every explosions spawner. */
#define EXPLOSIONS_PRIORITY  10u

/** @brief Message group the sprites join (pinged with MSG_EVENT_RENDER by the mission loop). */
#define EXPLOSIONS_SPRITE_GROUP  10

/** @brief message_NewObject_46DB96 failure id. Original: NODE_NIL. */
#define EXPLOSIONS_NODE_NIL  0xFFFFu

/* ================================================================== */
/*  HAL sprite flags (frameFlags). Original: hal_sprite_flags          */
/* ================================================================== */

#define HAL_SPRITE_TRANSLUCENT   0x0100u  /**< Translucent depth bucket. */
#define HAL_SPRITE_VERTEX_COLOR  0x0200u  /**< Per-sprite RGBA at +0x2C. */
#define HAL_SPRITE_UV_ROTATE_90  0x0400u  /**< Rotate UVs by 90 degrees. */
#define HAL_SPRITE_UV_FLIP_U     0x0800u  /**< Mirror U. */
#define HAL_SPRITE_UV_FLIP_V     0x1000u  /**< Mirror V. */
/** @brief Random orientation bits ORed in at INIT (rand() & 0x1C00). */
#define HAL_SPRITE_UV_RANDOM_MASK  (HAL_SPRITE_UV_ROTATE_90 | HAL_SPRITE_UV_FLIP_U | HAL_SPRITE_UV_FLIP_V)

/* ================================================================== */
/*  Cross-module struct mirrors / views (layout-faithful; not owned)  */
/* ================================================================== */

/**
 * @brief L3DP message object (explosions touches vars and Id).
 * Original: message_object.
 */
struct message_object
{
    int   (__cdecl *callback)(struct message_object *, uint16_t, void *);
    void *vars;
    struct math_vec3 *positionPtr;
    void *target;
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
_Static_assert(offsetof(struct message_object, vars) == 0x04, "message_object.vars @ +0x04");
_Static_assert(offsetof(struct message_object, Id) == 0x16, "message_object.Id @ +0x16");

/**
 * @brief Link words at the head of every HAL sprite record (+0x00 next,
 *        +0x04 prev); used to patch the old list head's prev pointer.
 */
struct explosions_sprite_link
{
    void *next;
    void *prev;
};

/**
 * @brief Leading fields of hal_object up to meshGroupList (+0x20), the head
 *        of the render bucket's sprite list. Full layout owned by hal.lib.
 */
struct explosions_hal_object_view
{
    uint8_t pad00[0x20];
    void   *meshGroupList;          /* +0x20: sprite list head */
};
_Static_assert(offsetof(struct explosions_hal_object_view, meshGroupList) == 0x20,
               "hal_object.meshGroupList @ +0x20");

/**
 * @brief MSG_EVENT_RENDER payload built by the mission loop. Full layout
 *        owned by game.lib. Original: game_mission_render_payload.
 *
 * cameraXform is a math_pose: its first three floats (+0x18/+0x1C/+0x20) are
 * the camera's world position.
 */
struct explosions_render_payload_view
{
    struct hal_scene_view                *camera;               /* +0x00 */
    void                             **renderListBackground; /* +0x04 */
    void                             **renderListSecondary;  /* +0x08 */
    void                             **renderListCockpit;    /* +0x0C */
    void                             **renderListHud;        /* +0x10 */
    void                              *clipRegionList;       /* +0x14 */
    math_pose                          cameraXform;          /* +0x18 */
    struct explosions_hal_object_view *renderBucket;         /* +0x48 */
    int32_t                            field_4C;             /* +0x4C */
};
_Static_assert(sizeof(struct explosions_render_payload_view) == 0x50, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct explosions_render_payload_view, cameraXform) == 0x18,
               "game_mission_render_payload.cameraXform @ +0x18");
_Static_assert(offsetof(struct explosions_render_payload_view, renderBucket) == 0x48,
               "game_mission_render_payload.renderBucket @ +0x48");

/* ================================================================== */
/*  explosions-owned sprite state (message_object::vars)              */
/* ================================================================== */

/*
 * All three states start with the same 0x30-byte HAL sprite record, which is
 * linked into the render bucket and drawn by the HAL billboard path:
 *   +0x00 next, +0x04 prev           sprite list links
 *   +0x08 relPosX/Y/Z                camera-relative position, signed 8.8 fixed
 *   +0x10 frameFlags                 hal_sprite_flags
 *   +0x12 bitmapId                   material id
 *   +0x14 rotAxisX/Y/Z, +0x1C angleDeg  rotation (only with HAL_SPRITE_ROTATE)
 *   +0x20 sizeX/sizeY, +0x28 anchorX/Y
 *   +0x2C color                      per-sprite RGBA (HAL_SPRITE_VERTEX_COLOR)
 */

/** @brief Fire-burst sprite state (0x40 bytes). Original: explosions_FireSparkState. */
typedef struct explosions_FireSparkState
{
    void            *next;          /* +0x00 */
    void            *prev;          /* +0x04 */
    int16_t          relPosX;       /* +0x08 */
    int16_t          relPosY;       /* +0x0A */
    int16_t          relPosZ;       /* +0x0C */
    uint16_t         pad0E;         /* +0x0E */
    uint16_t         frameFlags;    /* +0x10: hal_sprite_flags */
    uint16_t         bitmapId;      /* +0x12 */
    int16_t          rotAxisX;      /* +0x14 */
    int16_t          rotAxisY;      /* +0x16 */
    int16_t          rotAxisZ;      /* +0x18 */
    uint16_t         pad1A;         /* +0x1A */
    float            angleDeg;      /* +0x1C */
    float            sizeX;         /* +0x20 */
    float            sizeY;         /* +0x24 */
    uint16_t         anchorX;       /* +0x28 */
    uint16_t         anchorY;       /* +0x2A */
    explosions_RGBA  color;         /* +0x2C */
    math_vec3        worldPos;      /* +0x30 */
    float            age;           /* +0x3C: flipbook frame (20 per second) */
} explosions_FireSparkState;
_Static_assert(sizeof(explosions_FireSparkState) == 0x40, "explosions_FireSparkState must be 64 bytes");
_Static_assert(offsetof(explosions_FireSparkState, relPosX) == 0x08, "FireSpark.relPosX @ +0x08");
_Static_assert(offsetof(explosions_FireSparkState, frameFlags) == 0x10, "FireSpark.frameFlags @ +0x10");
_Static_assert(offsetof(explosions_FireSparkState, bitmapId) == 0x12, "FireSpark.bitmapId @ +0x12");
_Static_assert(offsetof(explosions_FireSparkState, angleDeg) == 0x1C, "FireSpark.angleDeg @ +0x1C");
_Static_assert(offsetof(explosions_FireSparkState, sizeX) == 0x20, "FireSpark.sizeX @ +0x20");
_Static_assert(offsetof(explosions_FireSparkState, color) == 0x2C, "FireSpark.color @ +0x2C");
_Static_assert(offsetof(explosions_FireSparkState, worldPos) == 0x30, "FireSpark.worldPos @ +0x30");
_Static_assert(offsetof(explosions_FireSparkState, age) == 0x3C, "FireSpark.age @ +0x3C");

/** @brief Ion-flash sprite state (0x58 bytes). Original: explosions_IonFlashState. */
typedef struct explosions_IonFlashState
{
    void                    *next;            /* +0x00 */
    void                    *prev;            /* +0x04 */
    int16_t                  relPosX;         /* +0x08 */
    int16_t                  relPosY;         /* +0x0A */
    int16_t                  relPosZ;         /* +0x0C */
    uint16_t                 pad0E;           /* +0x0E */
    uint16_t                 frameFlags;      /* +0x10: hal_sprite_flags */
    uint16_t                 bitmapId;        /* +0x12 */
    int16_t                  rotAxisX;        /* +0x14 */
    int16_t                  rotAxisY;        /* +0x16 */
    int16_t                  rotAxisZ;        /* +0x18 */
    uint16_t                 pad1A;           /* +0x1A */
    float                    angleDeg;        /* +0x1C */
    float                    sizeX;           /* +0x20 */
    float                    sizeY;           /* +0x24 */
    uint16_t                 anchorX;         /* +0x28 */
    uint16_t                 anchorY;         /* +0x2A */
    explosions_RGBA          color;           /* +0x2C */
    math_vec3                worldPos;        /* +0x30 */
    float                    age;             /* +0x3C: flipbook frame */
    float                    framePhase;      /* +0x40: seconds since spawn */
    float                    colorAlphaFloat; /* +0x44: alpha before truncation to color.a */
    float                    scale1;          /* +0x48: current size */
    float                    scaleDelta;      /* +0x4C: size growth per second */
    explosions_IonFlashMode  mode;            /* +0x50 */
    uint8_t                  pad51[7];        /* +0x51 */
} explosions_IonFlashState;
_Static_assert(sizeof(explosions_IonFlashState) == 0x58, "explosions_IonFlashState must be 88 bytes");
_Static_assert(offsetof(explosions_IonFlashState, color) == 0x2C, "IonFlash.color @ +0x2C");
_Static_assert(offsetof(explosions_IonFlashState, worldPos) == 0x30, "IonFlash.worldPos @ +0x30");
_Static_assert(offsetof(explosions_IonFlashState, framePhase) == 0x40, "IonFlash.framePhase @ +0x40");
_Static_assert(offsetof(explosions_IonFlashState, colorAlphaFloat) == 0x44, "IonFlash.colorAlphaFloat @ +0x44");
_Static_assert(offsetof(explosions_IonFlashState, scale1) == 0x48, "IonFlash.scale1 @ +0x48");
_Static_assert(offsetof(explosions_IonFlashState, scaleDelta) == 0x4C, "IonFlash.scaleDelta @ +0x4C");
_Static_assert(offsetof(explosions_IonFlashState, mode) == 0x50, "IonFlash.mode @ +0x50");

/** @brief Smoke sprite state (0x48 bytes). Original: explosions_SmokeState. */
typedef struct explosions_SmokeState
{
    void            *next;            /* +0x00 */
    void            *prev;            /* +0x04 */
    int16_t          relPosX;         /* +0x08 */
    int16_t          relPosY;         /* +0x0A */
    int16_t          relPosZ;         /* +0x0C */
    uint16_t         pad0E;           /* +0x0E */
    uint16_t         frameFlags;      /* +0x10: hal_sprite_flags */
    uint16_t         bitmapId;        /* +0x12 */
    int16_t          rotAxisX;        /* +0x14 */
    int16_t          rotAxisY;        /* +0x16 */
    int16_t          rotAxisZ;        /* +0x18 */
    uint16_t         pad1A;           /* +0x1A */
    float            angleDeg;        /* +0x1C */
    float            sizeX;           /* +0x20 */
    float            sizeY;           /* +0x24 */
    uint16_t         anchorX;         /* +0x28 */
    uint16_t         anchorY;         /* +0x2A */
    explosions_RGBA  color;           /* +0x2C */
    math_vec3        worldPos;        /* +0x30 */
    float            age;             /* +0x3C: written, never read */
    float            framePhase;      /* +0x40: written, never read */
    float            colorAlphaFloat; /* +0x44 */
} explosions_SmokeState;
_Static_assert(sizeof(explosions_SmokeState) == 0x48, "explosions_SmokeState must be 72 bytes");
_Static_assert(offsetof(explosions_SmokeState, angleDeg) == 0x1C, "Smoke.angleDeg @ +0x1C");
_Static_assert(offsetof(explosions_SmokeState, color) == 0x2C, "Smoke.color @ +0x2C");
_Static_assert(offsetof(explosions_SmokeState, worldPos) == 0x30, "Smoke.worldPos @ +0x30");
_Static_assert(offsetof(explosions_SmokeState, colorAlphaFloat) == 0x44, "Smoke.colorAlphaFloat @ +0x44");

/* ================================================================== */
/*  Spawn payloads (MSG_EVENT_INIT data)                              */
/* ================================================================== */

/** @brief Fire-burst INIT payload (20 bytes). Original: explosions_FireSparkInitArgs. */
typedef struct explosions_FireSparkInitArgs
{
    const math_vec3 *origin;        /* +0x00 */
    int              pad04;         /* +0x04: never written or read */
    float            sizeScale;     /* +0x08: sprite size scale */
    float            sizeScaleCopy; /* +0x0C: written by SpawnFireBurstSized only, never read */
    float            pad10;         /* +0x10: never written or read */
} explosions_FireSparkInitArgs;
_Static_assert(sizeof(explosions_FireSparkInitArgs) == 20, "explosions_FireSparkInitArgs must be 20 bytes");
_Static_assert(offsetof(explosions_FireSparkInitArgs, sizeScale) == 0x08, "FireSparkInitArgs.sizeScale @ +0x08");
_Static_assert(offsetof(explosions_FireSparkInitArgs, sizeScaleCopy) == 0x0C, "FireSparkInitArgs.sizeScaleCopy @ +0x0C");

/** @brief Ion-flash INIT payload (20 bytes). Original: explosions_IonInitArgs. */
typedef struct explosions_IonInitArgs
{
    const math_vec3         *origin;        /* +0x00 */
    const explosions_RGBA   *colorOverride; /* +0x04: optional; r,g,b copied */
    float                    scale1;        /* +0x08 */
    float                    scaleDelta;    /* +0x0C */
    explosions_IonFlashMode  mode;          /* +0x10 */
} explosions_IonInitArgs;
_Static_assert(sizeof(explosions_IonInitArgs) == 20, "explosions_IonInitArgs must be 20 bytes");
_Static_assert(offsetof(explosions_IonInitArgs, mode) == 0x10, "IonInitArgs.mode @ +0x10");

/** @brief Smoke INIT payload (12 bytes). Original: explosions_SmokeInitArgs. */
typedef struct explosions_SmokeInitArgs
{
    const math_vec3        *origin;     /* +0x00 */
    float                   intensity;  /* +0x04: sprite size scale */
    const explosions_RGBA  *palette;    /* +0x08: only entry 0 is read */
} explosions_SmokeInitArgs;
_Static_assert(sizeof(explosions_SmokeInitArgs) == 12, "explosions_SmokeInitArgs must be 12 bytes");

/* ================================================================== */
/*  Cross-module data globals (link-resolved)                          */
/* ================================================================== */

/* message.lib group id table. */
extern uint16_t message_GroupIds_7071A0[32];

/* game.lib current level id (read as a dword). */
extern int game_levelId_704264;

/* Assertion and resource-name string constants (explosions_globals.c). */
extern char EXPLOSIONS_C_601A90[];
extern char EXPLOSIONS_C_601AD8[];
extern char EXPLOSIONS_C_601B20[];
extern char EXPLOSIONS_C_601B68[];
extern char EXPLOSIONS_C_601BB0[];
extern char EXPLOSIONS_C_601C80[];
extern char TMP_ID_NEQ_NODE_NIL_601AC4[];
extern char TMP_ID_NEQ_NODE_NIL_601B0C[];
extern char TMP_ID_NEQ_NODE_NIL_601B54[];
extern char TMP_ID_NEQ_NODE_NIL_601B9C[];
extern char TMP_ID_NEQ_NODE_NIL_601BE4[];
extern char SMKEXPLO_PAL_NEQ_NULL_601CB4[];
extern char EXPLO2_IMGS_601C04[];
extern char EXPLO_TEX_601BF8[];
extern char EXPLO2HI_IMGS_601C1C[];
extern char EXPLH_TEX_601C10[];
extern char IONEXP_IMGS_601C38[];
extern char IEXPLO_TX_601C2C[];
extern char IONEX2_IMGS_601C50[];
extern char IEXPL2_TX_601C44[];
extern char SMKEXP_IMGS_601C68[];
extern char SEXPLO_TX_601C5C[];
extern char SMKEXP_PAL_601C74[];

/* ================================================================== */
/*  External callees (resolved at final EXE link)                      */
/* ================================================================== */

/* message */
uint16_t __cdecl message_NewObject_46DB96(int (__cdecl *callback)(struct message_object *, uint16_t, void *),
                                          void *initData, uint32_t flagWordInit, uint8_t priority);
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void     __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* halHelper */
uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName, const char *materialNamePrefix,
                                                    uint16_t *outMaterials, int16_t texFlagsOR, int groupSize);

/* data */
#include "data/data.h"

/* gsys */
void __stdcall gsys_free_584960(void *ptr);

/**
 * @brief Fatal-assert reporter (gsys, src/libs/gsys/include/gsys/log.h).
 *
 * Stands in for the binary's _assert(msg, file, line). Every call site sits
 * inside the original's failure test; the code after it follows the
 * original, which continues when _assert returns.
 */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

#ifdef __cplusplus
}
#endif
