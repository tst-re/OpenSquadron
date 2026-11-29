#pragma once
/**
 * @file score_types.h
 * @brief Struct surface for the score / HUD-overlay module (score_*).
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 *
 * Despite the "score" namespace, this module owns the in-flight HUD
 * overlay (radar, player-id, ammo, craft-status and secondary-weapon
 * indicators, full-screen wipe) and the in-mission pause screen (menu
 * pages, option toggles, volume sliders, spinning rebel logo).
 */

#include <stddef.h>
#include <stdint.h>

/* layer / layer_tile_offset / hal_color_rgba */
#include "layers/types.h"
#include "hal/types.h"

/* math_matrix4x3 / math_vec3 / math_pose */
#include "math/types.h"

/* object_simple_instance / object_part / object_mesh_dir_entry /
   object_instance_hdr / hal_object / hob_face_header / hob_face_chain_node */
#include "object/object_types.h"
/* hob_vertex */
#include "object/hob.h"
/* hal_scene_node (canonical layout mirror) */
#include "particle/particle.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Radar-owned types (radar.lib). score_state holds only pointers to
   these, so a forward declaration is sufficient here. */
struct radar_state;
struct radar_geo_pool;

/* -------------------------------------------------------------------- */
/*  HAL layer flag bits (mirrors enum hal_layer_flags, typelib 3383).   */
/*  The layers module stores layer.properties as a plain int; these     */
/*  named bits are the HUD-element layer flags score sets. The enum     */
/*  belongs to a HAL header; it lives here until HAL exports it.        */
/* -------------------------------------------------------------------- */
enum hal_layer_flags {
    HAL_LAYER_TRANSLUCENT       = 0x1,
    HAL_LAYER_USE_COLOR    = 0x2,
    HAL_LAYER_CUSTOM_RM_NEAR= 0x4,
    HAL_LAYER_CUSTOM_RM_FAR = 0x8,
    HAL_LAYER_TILE_DIRECT   = 0x10,
    HAL_LAYER_PRIORITY_TOP  = 0x20,
    HAL_LAYER_BACK_TO_FRONT = 0x400000,
    HAL_LAYER_HUD_OVERLAY   = 0x2000000,
};

/* -------------------------------------------------------------------- */
/*  UV anchor (2x int16)                                                */
/* -------------------------------------------------------------------- */

/** Original: score_uv_anchor (typelib index 1296). 4 B. */
struct score_uv_anchor {
    int16_t u;
    int16_t v;
};

/* -------------------------------------------------------------------- */
/*  HUD element colour cache                                            */
/* -------------------------------------------------------------------- */

/** Original: score_hud_element_color (typelib index 1293). 4 B RGBA. */
struct score_hud_element_color {
    uint8_t R;
    uint8_t G;
    uint8_t B;
    uint8_t A;
};

/* -------------------------------------------------------------------- */
/*  HUD element (one overlay slot; 48 B, layout of struct layer)        */
/* -------------------------------------------------------------------- */

/** Original: score_hud_element (typelib index 1292). 0x30 B. Same layout
 *  as the engine's struct layer (layers.lib): the slots are linked
 *  straight into camera->overlayPass1. */
struct score_hud_element {
    struct score_hud_element *next;       /**< +0x00 render-list forward link. */
    struct score_hud_element *prev;       /**< +0x04 render-list back link. */
    uint16_t                  xTileCount; /**< +0x08. */
    uint16_t                  yTileCount; /**< +0x0A. */
    uint16_t                 *tileMap;    /**< +0x0C material id(s) of the tiles. */
    layer_tile_offset        *tileOffsets;/**< +0x10 per-tile pixel offsets, or NULL. */
    enum hal_layer_flags      properties; /**< +0x14. */
    float                     left;       /**< +0x18 screen X (centre-relative). */
    float                     top;        /**< +0x1C screen Y (centre-relative). */
    float                     zOffset;    /**< +0x20. */
    float                     xScale;     /**< +0x24 horizontal scale. */
    float                     yScale;     /**< +0x28 vertical scale. */
    struct hal_color_rgba     color;      /**< +0x2C. */
};

/* -------------------------------------------------------------------- */
/*  Cockpit quad (72 B): a 40-byte hob face record + its colour         */
/* -------------------------------------------------------------------- */

/** Original: score_craft_icon_mesh (typelib index 1294). 0x48 B. The
 *  face record starting at +0x20 (header, 4 vertex indices, 4 UV pairs,
 *  colour) is pointed at by the face chain of a 4-vertex cockpit mesh. */
struct score_craft_icon_mesh {
    uint8_t  unused00[32];                /**< +0x00. */
    struct hob_face_header face;          /**< +0x20 flags, layoutWord, materialIdx. */
    int16_t  cornerIdxTL;                 /**< +0x2C. */
    int16_t  cornerIdxTR;                 /**< +0x2E. */
    int16_t  cornerIdxBR;                 /**< +0x30. */
    int16_t  cornerIdxBL;                 /**< +0x32. */
    int16_t  uvCorner[4][2];              /**< +0x34. */
    struct score_hud_element_color color; /**< +0x44 face colour. */
};

/* -------------------------------------------------------------------- */
/*  Pause-screen background quad face (24 B)                            */
/* -------------------------------------------------------------------- */

/** Original: score_quad_face (typelib index 1565). 0x18 B. */
struct score_quad_face {
    struct hob_face_header header;   /**< +0x00. */
    int16_t                vertexIdx[4]; /**< +0x0C. */
    struct hal_color_rgba  color;    /**< +0x14. */
};

/* -------------------------------------------------------------------- */
/*  Pause-menu row (8 B)                                                */
/* -------------------------------------------------------------------- */

/** Original: score_pause_menu_row (typelib index 1566). One row of a
 *  pause-menu page table; a row whose flags dword == 0xFFFF ends the
 *  table. Flags: 0x1 selectable; 0x2/0x4/0x8 ON/OFF option on
 *  l3d_VisibilityFlags / loadsave_Flags[player] / game_Options (bit
 *  index = param), 0x100 inverts; 0x10 mission goal; 0x20 goto page
 *  param; 0x40 continue; 0x80 abort level; 0x200 volume slider; 0x400
 *  volume caption; 0x800 volume bar; 0x1000 spacer; 0x2000 header;
 *  0x4000 gold; 0x8000 white; 0x10000 abort game. */
struct score_pause_menu_row {
    uint32_t flags;   /**< +0x00. */
    int16_t  textId;  /**< +0x04. */
    int16_t  param;   /**< +0x06. */
};

/* -------------------------------------------------------------------- */
/*  Score module heap state (self->vars; 3940 B / 0xF64)               */
/* -------------------------------------------------------------------- */

/** Original: score_state (typelib index 1295). 0xF64 B. */
struct score_state {
    int16_t  ovRadarMaterials[4];      /**< +0x000. */
    int16_t  ovPlayerIdMaterial;       /**< +0x008. */
    int16_t  _pad_00A;                 /**< +0x00A. */
    int16_t  _pad_00C;                 /**< +0x00C. */
    int16_t  ovCraftMaterial;          /**< +0x00E. */
    int16_t  ovSecondaryWeaponMaterial;/**< +0x010. */
    int16_t  ovSecondaryWeaponVariantMaterial;/**< +0x012. */
    int16_t  cachedDigitHi;            /**< +0x014. */
    int16_t  cachedDigitLo;            /**< +0x016. */
    int16_t  fontGlyphs[16];           /**< +0x018. */
    int16_t  ovWbMaterial;             /**< +0x038. */
    int16_t  ovWpMaterial;             /**< +0x03A. */
    struct score_hud_element hudElement[9]; /**< +0x03C. */
    struct score_uv_anchor slot4DigitUV[2]; /**< +0x1EC. */
    struct score_uv_anchor slot7StripUV[4]; /**< +0x1F4. */
    struct score_hud_element_color hudElementColor[9]; /**< +0x204. */
    uint16_t livesDigitTimer;          /**< +0x228. */
    int16_t  _pad_22A;                 /**< +0x22A. */
    struct radar_geo_pool *radarGeoPool;   /**< +0x22C. */
    struct radar_state    *radarGeoHandle; /**< +0x230. */
    int      craftIdx;                 /**< +0x234. */
    float    damagePulsePhase;         /**< +0x238. */
    float    hitFlashTimer;            /**< +0x23C. */
    float    prevHealthFraction;       /**< +0x240. */
    float    damageOverlayBaseAmp;     /**< +0x244. */
    float    wipeRate;                 /**< +0x248. */
    float    wipeProgress;             /**< +0x24C. */
    struct object_simple_instance *logoRef;      /**< +0x250. */
    struct object_mesh_dir_entry  *logoWindowMesh;/**< +0x254. */
    uint8_t  pauseMenuState;           /**< +0x258 0 closed, 1 fading in, 3 open, 2 fading out. */
    uint8_t  _pad_259[3];              /**< +0x259. */
    float    pauseMenuFade;            /**< +0x25C open progress 0..1. */
    float    pauseMenuPhase;           /**< +0x260 logo key-light spin angle. */
    struct layer layerPool[16];        /**< +0x264. */
    int16_t  layoutBufA[300];          /**< +0x564. */
    int16_t  savedDeviceActiveState[3];/**< +0x7BC. */
    uint8_t  goalCueIdx;               /**< +0x7C2. */
    uint8_t  goalCueSpeakingIdx;       /**< +0x7C3. */
    int16_t  layoutBufB[600];          /**< +0x7C4. */
    struct hal_scene_node      pauseQuadNode;      /**< +0xC74. */
    struct hal_object          pauseQuadObject;    /**< +0xCC0. */
    struct hob_face_chain_node pauseQuadFaceChain; /**< +0xD04. */
    struct score_quad_face     pauseQuadFace;      /**< +0xD14. */
    struct hob_vertex          pauseQuadVerts[4];  /**< +0xD2C. */
    int16_t  menuCursorRow;            /**< +0xD4C. */
    uint8_t  menuPage;                 /**< +0xD4E. */
    uint8_t  menuInputLatch;           /**< +0xD4F. */
    uint8_t  saveSettingsDelay;        /**< +0xD50. */
    uint8_t  _pad_D51[3];              /**< +0xD51. */
    float    cursorBlinkPhaseA;        /**< +0xD54. */
    float    cursorBlinkPhaseB;        /**< +0xD58. */
    float    navRepeatTimer;           /**< +0xD5C. */
    float    menuSettleTimer;          /**< +0xD60. */
    float    goalCueTimer;             /**< +0xD64. */
    struct score_craft_icon_mesh cockpitQuad[7]; /**< +0xD68. */
    uint8_t  cockpitQuadsBound;        /**< +0xF60. */
    uint8_t  secondaryWeaponIconGroup; /**< +0xF61. */
    uint8_t  secondaryWeaponIconVariant;/**< +0xF62. */
    uint8_t  wipeRandBit;              /**< +0xF63. */
};

_Static_assert(sizeof(struct score_uv_anchor)         ==    4, "score_uv_anchor must be 4 bytes");
_Static_assert(sizeof(struct score_hud_element_color) ==    4, "score_hud_element_color must be 4 bytes");
_Static_assert(sizeof(struct score_hud_element)       ==   48, "score_hud_element must be 48 bytes");
_Static_assert(offsetof(struct score_hud_element, xScale) == 0x24, "score_hud_element.xScale @ +0x24");
_Static_assert(offsetof(struct score_hud_element, color)  == 0x2C, "score_hud_element.color @ +0x2C");
_Static_assert(sizeof(struct score_craft_icon_mesh)   ==   72, "score_craft_icon_mesh must be 72 bytes");
_Static_assert(offsetof(struct score_craft_icon_mesh, face)        == 0x20, "score_craft_icon_mesh.face @ +0x20");
_Static_assert(offsetof(struct score_craft_icon_mesh, cornerIdxTL) == 0x2C, "score_craft_icon_mesh.cornerIdxTL @ +0x2C");
_Static_assert(offsetof(struct score_craft_icon_mesh, color)       == 0x44, "score_craft_icon_mesh.color @ +0x44");
_Static_assert(sizeof(struct score_quad_face)         ==   24, "score_quad_face must be 24 bytes");
_Static_assert(sizeof(struct score_pause_menu_row)    ==    8, "score_pause_menu_row must be 8 bytes");
_Static_assert(offsetof(struct score_state, slot4DigitUV)       == 0x1EC, "score_state.slot4DigitUV @ +0x1EC");
_Static_assert(offsetof(struct score_state, hudElementColor)    == 0x204, "score_state.hudElementColor @ +0x204");
_Static_assert(offsetof(struct score_state, pauseMenuFade)      == 0x25C, "score_state.pauseMenuFade @ +0x25C");
_Static_assert(offsetof(struct score_state, pauseQuadNode)      == 0xC74, "score_state.pauseQuadNode @ +0xC74");
_Static_assert(offsetof(struct score_state, pauseQuadObject)    == 0xCC0, "score_state.pauseQuadObject @ +0xCC0");
_Static_assert(offsetof(struct score_state, pauseQuadFaceChain) == 0xD04, "score_state.pauseQuadFaceChain @ +0xD04");
_Static_assert(offsetof(struct score_state, pauseQuadFace)      == 0xD14, "score_state.pauseQuadFace @ +0xD14");
_Static_assert(offsetof(struct score_state, pauseQuadVerts)     == 0xD2C, "score_state.pauseQuadVerts @ +0xD2C");
_Static_assert(offsetof(struct score_state, menuCursorRow)      == 0xD4C, "score_state.menuCursorRow @ +0xD4C");
_Static_assert(offsetof(struct score_state, cockpitQuad)        == 0xD68, "score_state.cockpitQuad @ +0xD68");
_Static_assert(sizeof(struct score_state)             == 0xF64, "score_state must be 3940 bytes");

#ifdef __cplusplus
}
#endif
