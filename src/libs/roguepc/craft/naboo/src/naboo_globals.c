/**
 * @file naboo_globals.c
 * @brief naboo.lib-owned data: laser spawn-scale vec3, engine trail descriptor,
 *        per-side laser anchor offsets, HOB flap node-name + anchor-name
 *        literals, model name, and assertion-message strings.
 *
 * Faithful 1:1 port of naboo.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\naboo.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/naboo_internal.h"

/* ================================================================== */
/*  Projectile / offset vec3 + trail descriptor                       */
/* ================================================================== */

/** @brief Naboo laser projectile model-scale. Original: naboo_LaserScaleVec_5E9A18. */
math_vec3 naboo_LaserScaleVec_5E9A18 = { 2.0f, 2.0f, 4.0f };

/* Node-name keys referenced by the trail-emitter table below. */
char TRL_5E9A88[]  = "trl";
char TRL_5E9A8C[]  = "trl";
char GLWA_5E9A90[] = "glwa";
char GLWA_5E9A98[] = "glwa";

/**
 * @brief Naboo engine trail-emitter table (4 entries).
 *
 * Decoded from the executable at 0x5E9A28: 4 records of 16 bytes span
 * 0x5E9A28..0x5E9A68, ending exactly where naboo_TrailDesc_5E9A68 begins,
 * which confirms both the entry count and the record layout.
 *
 * Original: off_5E9A28 (referenced by naboo_TrailDesc_5E9A68).
 */
struct trail_emit_entry naboo_TrailEntries_5E9A28[4] = {
    { TRL_5E9A88,  0x00u, 0x02u, { 0u, 0u }, 0.5f, 0.75f },
    { TRL_5E9A8C,  0x01u, 0x02u, { 0u, 0u }, 0.5f, 0.75f },
    { GLWA_5E9A90, 0x00u, 0x11u, { 0u, 0u }, 4.0f, 0.800000011920929f },
    { GLWA_5E9A98, 0x01u, 0x11u, { 0u, 0u }, 4.0f, 0.800000011920929f }
};

/** @brief Naboo engine trail-emitter descriptor. Original: naboo_TrailDesc_5E9A68. */
struct trail_emit_descriptor naboo_TrailDesc_5E9A68 = { 4u, { 0u, 0u, 0u }, naboo_TrailEntries_5E9A28 };

/** @brief Per-side (L/R) laser anchor local offset triples. Original: naboo_LaserAnchorOffsetsLR_5E9A70. */
math_vec3 naboo_LaserAnchorOffsetsLR_5E9A70[2] =
{
    { -0.3499999940395355f, -0.07000000029802322f, -1.0f },
    {  0.3499999940395355f, -0.07000000029802322f, -1.0f }
};

/* ================================================================== */
/*  HOB flap node-name / anchor-name / model-name literals            */
/* ================================================================== */

char F_TRNS_L_5E9AA0[] = "f_trns_l";
char F_TRNS_R_5E9AF0[] = "f_trns_r";
char naboo_AnchorPartName_5E9B40[] = "a_b";
char KOELSCH_5E9B7C[] = "koelsch";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char NABOO_C_5E9AAC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c";
char NABOO_C_5E9AFC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c";
char NABOO_C_5E9B44[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c";
char NABOO_C_5E9B84[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c";

char NV_FLAP_L_TN_NEQ_NULL_5E9AD8[] = "nv->flap_l_tn != NULL";
char NV_FLAP_R_TN_NEQ_NULL_5E9B28[] = "nv->flap_r_tn != NULL";
char NV_NEQ_NULL_5E9B70[] = "nv != NULL";
char CV_INST_NEQ_NULL_5E9BB0[] = "cv->inst != NULL";
