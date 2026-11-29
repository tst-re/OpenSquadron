/**
 * @file shadows_internal.h
 * @brief Internal declarations of the shadows module: module data, foreign
 *        callees and layout views of foreign globals.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 */
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "shadows/shadows.h"
#include "shadows/shadows_types.h"
#include "hal/types.h"
#include "math/types.h"
#include "view/view.h"
#include "message/message.h"
#include "object/object.h"
#include "gsys/log.h"     /* gsys_ReportFatalAssert */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Module data                                                        */
/* ------------------------------------------------------------------ */

/** @brief The four quad records copied into every new shadow. Original: 0x5FB2B8. */
extern struct shadows_RampElem shadows_StateInteriorTemplate_5FB2B8[4];

/** @brief "pl_crafts/shadows_TM" -- texture blob resource path. Original: 0x5FB358. */
extern const char PL_CRAFTS_SHADOWS_TM_PATH_5FB358[];
/** @brief "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\shadows.c". Original: 0x5FB370. */
extern const char SHADOWS_C_5FB370[];
/** @brief "sv != NULL" -- assertion text. Original: 0x5FB3A0. */
extern const char SV_NEQ_NULL_5FB3A0[];

/** @brief Occlusion rays cast during the current render frame. Original: 0x64BD0C. */
extern uint16_t shadows_TickDebounceCounter_64BD0C;
/** @brief Render frame the counter belongs to. Original: 0x64BD10. */
extern uint32_t shadows_TickDebounceTag_64BD10;

/* ------------------------------------------------------------------ */
/*  gsys.lib                                                           */
/* ------------------------------------------------------------------ */

void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

/* ------------------------------------------------------------------ */
/*  hal.lib                                                            */
/* ------------------------------------------------------------------ */

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material,
                                             struct hal_tex_info *texInfo,
                                             char useDefaults);
/* The binary passes a hal_object (ECX). */
char    __fastcall hal_ClearCacheRef_56E960(struct hal_object *self);

/* ------------------------------------------------------------------ */
/*  math.lib                                                           */
/* ------------------------------------------------------------------ */

void __fastcall math_SetIdentityWithTranslation_5685B0(math_matrix4x3 *m,
                                                       float x, float y, float z);

/* ------------------------------------------------------------------ */
/*  data.lib (landed)                                                  */
/* ------------------------------------------------------------------ */

#include "data/data.h"

/* ------------------------------------------------------------------ */
/*  halHelper.lib                                                      */
/* ------------------------------------------------------------------ */

void __cdecl halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo,
                                                   struct hal_tex_info *relocBase);

/* ------------------------------------------------------------------ */
/*  l3d.lib                                                            */
/* ------------------------------------------------------------------ */

int __cdecl l3d_IsActiveCameraInRangeOf_4CC03B(struct math_vec3 *worldPos);

/* ------------------------------------------------------------------ */
/*  game.lib                                                           */
/* ------------------------------------------------------------------ */

/** @brief Render frame counter. Original: 0x704FE4 (declared int by game.lib). */
extern int render_FrameCounter_704FE4;

/**
 * @brief Leading fields of game_mission_render_payload, the MSG_EVENT_RENDER
 *        payload of mission objects (full layout owned by game.lib).
 */
struct shadows_render_payload_view {
    struct hal_scene_view     *camera;               /**< +0x00. */
    void                  **renderListBackground; /**< +0x04. */
    struct hal_scene_node **renderListSecondary;  /**< +0x08: scene list the shadows are pushed on. */
};
_Static_assert(offsetof(struct shadows_render_payload_view, renderListSecondary) == 0x08,
               "game_mission_render_payload.renderListSecondary at +0x08");

/* ------------------------------------------------------------------ */
/*  camera.lib -- terrain query context + viewport table views         */
/* ------------------------------------------------------------------ */

/** @brief Terrain query context passed by address to the heightmap queries. Original: 0x7064A4. */
extern void *camera_QueryHeightAndNormalContext_7064A4;

/**
 * @brief Leading fields of camera_state; only matrix (+0x28) is read here.
 * Full layout owned by camera.lib.
 */
struct shadows_camera_state_view {
    uint16_t       flagWord;   /* +0x00 */
    uint16_t       type;       /* +0x02 */
    uint16_t       subtype;    /* +0x04 */
    uint16_t       pad06;      /* +0x06 */
    int            mode;       /* +0x08 */
    int            viewport;   /* +0x0C */
    math_vec3      pos;        /* +0x10 */
    math_vec3      hpr;        /* +0x1C */
    math_matrix4x3 matrix;     /* +0x28: m[9..11] = camera position */
};
_Static_assert(offsetof(struct shadows_camera_state_view, matrix) == 0x28,
               "camera_state.matrix at +0x28");

/**
 * @brief Leading fields of viewport_state; activeCamera (+0x04) is read here.
 * Full layout owned by camera.lib.
 */
struct shadows_viewport_state_view {
    uint8_t                           activeFlag;   /* +0x00 */
    uint8_t                           pad01[3];     /* +0x01 */
    struct shadows_camera_state_view *activeCamera; /* +0x04 */
};
_Static_assert(offsetof(struct shadows_viewport_state_view, activeCamera) == 0x04,
               "viewport_state.activeCamera at +0x04");

/** @brief Viewport state table. Original: 0x705000. */
extern struct shadows_viewport_state_view viewport_States_705000[1];

/* ------------------------------------------------------------------ */
/*  world.lib -- terrain queries + heightmap descriptor                */
/*                                                                     */
/*  shadows does not include world headers; the descriptor layout is   */
/*  mirrored here and guarded by offset checks.                        */
/* ------------------------------------------------------------------ */

struct world_query_result;
struct world_HMapCell;
struct world_HMapTCacheEntry;

float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx,
                                                struct world_query_result *result);
int   __cdecl world_RaycastHeightmap_4C9973(struct math_vec3 *rayOrigin, struct math_vec3 *rayDir,
                                            void *ctx, struct world_query_result *result);

/** @brief RGB float triple. Original: world_RGBColor. */
struct world_RGBColor { float r; float g; float b; };

/** @brief Heightmap light entry (32 B). Original: world_HMapLightEntry. */
struct world_HMapLightEntry {
    struct world_RGBColor color;        /* +0x00 */
    uint8_t               type;         /* +0x0C */
    uint8_t               flipFlags;    /* +0x0D */
    uint8_t               coverageFlag; /* +0x0E */
    uint8_t               pad0F;        /* +0x0F */
    math_vec3             vec;          /* +0x10: light direction */
    float                 radius;       /* +0x1C */
};
_Static_assert(sizeof(struct world_HMapLightEntry) == 0x20, "world_HMapLightEntry must be 32 bytes");
_Static_assert(offsetof(struct world_HMapLightEntry, vec) == 0x10, "world_HMapLightEntry.vec at +0x10");

/** @brief Terrain heightmap descriptor (88 B). Original: world_hmap. */
struct world_hmap {
    uint16_t                     *words;         /* +0x00 */
    struct world_HMapCell        *cells;         /* +0x04 */
    uint16_t                     *omap;          /* +0x08 */
    struct world_HMapTCacheEntry *tcache;        /* +0x0C */
    float                         vScale;        /* +0x10 */
    float                         originXCached; /* +0x14 */
    float                         vBias;         /* +0x18 */
    float                         originZCached; /* +0x1C */
    float                         worldOriginX;  /* +0x20 */
    float                         worldMaxX;     /* +0x24 */
    float                         worldWidthM;   /* +0x28 */
    float                         worldOriginZ;  /* +0x2C */
    float                         worldMaxZ;     /* +0x30 */
    float                         worldHeightM;  /* +0x34 */
    uint16_t                      gridWidth;     /* +0x38 */
    uint16_t                      gridHeight;    /* +0x3A */
    struct world_RGBColor         ambientColor;  /* +0x3C */
    struct world_HMapLightEntry  *dirLights[4];  /* +0x48: directional lights */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, gridWidth) == 0x38, "world_hmap.gridWidth at +0x38");
_Static_assert(offsetof(struct world_hmap, ambientColor) == 0x3C, "world_hmap.ambientColor at +0x3C");
_Static_assert(offsetof(struct world_hmap, dirLights) == 0x48, "world_hmap.dirLights at +0x48");

/** @brief The level's heightmap descriptor. Original: 0x703FA0. */
extern struct world_hmap world_hmap_703FA0;

#ifdef __cplusplus
}
#endif
