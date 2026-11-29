/**
 * @file craftFx_globals.c
 * @brief craftFx.lib-owned data: LOD depth thresholds + their 9-slot table,
 *        the glow normal / view-direction vertex caches, the latched glow
 *        material index, HOB model-name literals, mesh-anchor names, and
 *        assertion-message strings.
 *
 * Data of craft_fx.c (D:\Scoundrel\Code\RoguePC\src\craft\craft_fx.c).
 * String sizes are the exact byte sizes of the original .data items.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/craftFx_internal.h"

/* ================================================================== */
/*  LOD depth thresholds + 9-slot table                               */
/* ================================================================== */

/**
 * @brief LOD depth thresholds stored into the craft instance header (+0x04) by
 *        craftFx_GlowEmitterHandler_4155DF. Original: craftFx_LodDepths_5E95D0.
 */
struct craftFx_lod_depths craftFx_LodDepths_5E95D0 = { { 1000.0f, 2.0f, 3.0f, 200.0f } };

/** @brief 9-slot table, every slot -> craftFx_LodDepths_5E95D0; no code reads it. Original: craftFx_LodDepthsTable_5E95E0. */
struct craftFx_lod_depths *craftFx_LodDepthsTable_5E95E0[9] = {
    &craftFx_LodDepths_5E95D0, &craftFx_LodDepths_5E95D0, &craftFx_LodDepths_5E95D0,
    &craftFx_LodDepths_5E95D0, &craftFx_LodDepths_5E95D0, &craftFx_LodDepths_5E95D0,
    &craftFx_LodDepths_5E95D0, &craftFx_LodDepths_5E95D0, &craftFx_LodDepths_5E95D0,
};

/* ================================================================== */
/*  Glow billboard per-frame vertex caches (reset every transform)    */
/* ================================================================== */

/** @brief Transformed glow normal cache (16 slots). Original: craftFx_GlowNormalCache_645F80. */
math_vec3 craftFx_GlowNormalCache_645F80[16];

/** @brief Glow normal cache vertex-index tags. Original: craftFx_GlowNormalCacheIdx_646040. */
uint16_t craftFx_GlowNormalCacheIdx_646040[16];

/** @brief Glow view-direction cache vertex-index tags. Original: craftFx_GlowViewDirCacheIdx_646060. */
uint16_t craftFx_GlowViewDirCacheIdx_646060[16];

/** @brief Transformed glow view-direction cache (16 slots). Original: craftFx_GlowViewDirCache_646080. */
math_vec3 craftFx_GlowViewDirCache_646080[16];

/* ================================================================== */
/*  HOB model-name literals (used for craft-type identification)      */
/* ================================================================== */

char AWING_5E9644[8]        = "awing";
char VWING_5E964C[8]        = "vwing";
char XWING_5E9654[8]        = "xwing";
char YWING_5E965C[8]        = "ywing";
char SNOWSPEEDER_5E9664[12] = "snowspeeder";
char FALCON_5E9670[8]       = "falcon";
char TIE_INTER_5E9678[12]   = "tie_inter";
char KOELSCH_5E9684[8]      = "koelsch";
char T16_5E968C[4]          = "t16";

/* Mesh-anchor names and the eng_a / eng_b name format. */
char WND_A_5E9690[8] = "wnd_a";
char ENG_C_5E96E4[8] = "eng_%c";
char CRM_A_5E96EC[8] = "crm_a";
char CRM_B_5E96F4[6] = "crm_b";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char CRAFT_FX_X_5E9604[48] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\craft_fx.c";
char DATA_NEQ_NULL_5E9634[16] = "data != NULL";
char CRAFT_FX_X_5E9698[48] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\craft_fx.c";
char VAR_ENG_VERT_I_NEQ_NULL_5E96C8[28] = "var->eng_vert[i] != NULL";

/**
 * @brief Glow material index latched by craftFx_LoadMaterialFromPath_414850 and
 *        applied to the wnd_a faces by craftFx_InitState_414F04 (zero-filled
 *        .data tail). Original: craftFx_NewMatIdx_70815C.
 */
uint16_t craftFx_NewMatIdx_70815C;
