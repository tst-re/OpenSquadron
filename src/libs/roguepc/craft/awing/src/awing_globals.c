/**
 * @file awing_globals.c
 * @brief awing.lib-owned data: model-scale vec3, gun-anchor craft-frame
 *        offsets, right/down reference axes, the trail-emitter descriptor +
 *        its 6-entry emitter table, HOB node-name / anchor-name / model-name
 *        literals, and assertion-message strings.
 *
 * Faithful 1:1 port of awing.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\awing.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/awing_internal.h"

/* ================================================================== */
/*  Vec3 tuning / geometry constants (.data)                          */
/* ================================================================== */

/** @brief Laser-projectile model-scale (Z doubled). Original: awing_ModelScaleVec_5E8988. */
math_vec3 awing_ModelScaleVec_5E8988 = { 1.0f, 1.0f, 2.0f };

/** @brief Left/right gun-muzzle craft-frame offsets. Original: awing_GunAnchorOffsets_5E8A10. */
math_vec3 awing_GunAnchorOffsets_5E8A10[2] = {
    { -0.3499999940395355f, -0.10000000149011612f, -0.75f },
    {  0.3499999940395355f, -0.10000000149011612f, -0.75f }
};

/** @brief Down reference axis (0,-1,0). Original: awing_DownAxis_5E8A28. */
math_vec3 awing_DownAxis_5E8A28 = { 0.0f, -1.0f, 0.0f };

/** @brief Right reference axis (1,0,0). Original: awing_RightAxis_5E8A38. */
math_vec3 awing_RightAxis_5E8A38 = { 1.0f, 0.0f, 0.0f };

/* ================================================================== */
/*  Trail-emitter descriptor + emitter table                          */
/* ================================================================== */

/** @brief Engine-exhaust trail-emitter node names. Original: TRL2/GLWA/GLWB literals. */
static const char TRL2_5E8A44[] = "trl2";
static const char TRL2_5E8A4C[] = "trl2";
static const char TRL2_5E8A54[] = "trl2";
static const char TRL2_5E8A5C[] = "trl2";
static const char GLWA_5E8A64[] = "glwa";
static const char GLWB_5E8A6C[] = "glwb";

/**
 * @brief A-wing engine-exhaust trail-emitter table (6 entries).
 * Original: off_5E8998 (referenced by awing_TrailDescriptor_5E89F8).
 */
static struct trail_emit_entry awing_TrailEmitterTable_5E8998[6] = {
    { TRL2_5E8A44, 0x00u, 0x01u, { 0u, 0u }, 0.5f, 0.4000000059604645f },
    { TRL2_5E8A4C, 0x01u, 0x01u, { 0u, 0u }, 0.5f, 0.4000000059604645f },
    { TRL2_5E8A54, 0x00u, 0x02u, { 0u, 0u }, 0.4000000059604645f, 0.25f },
    { TRL2_5E8A5C, 0x01u, 0x02u, { 0u, 0u }, 0.4000000059604645f, 0.25f },
    { GLWA_5E8A64, 0x00u, 0x31u, { 0u, 0u }, 4.0f, 0.20000000298023224f },
    { GLWB_5E8A6C, 0x00u, 0x31u, { 0u, 0u }, 4.0f, 0.20000000298023224f }
};

/** @brief A-wing trail-emitter descriptor (count 6). Original: awing_TrailDescriptor_5E89F8. */
struct trail_emit_descriptor awing_TrailDescriptor_5E89F8 = {
    6u, { 0u, 0u, 0u }, awing_TrailEmitterTable_5E8998
};

/* ================================================================== */
/*  HOB node-name / anchor-name / model-name literals                 */
/* ================================================================== */

char F_TRNS_L_5E8A74[] = "f_trns_l";
char F_TRNS_R_5E8AC4[] = "f_trns_r";
char ROT_B_5E8B14[]    = "rot_b";
char ROT_A_5E8B60[]    = "rot_a";
char L_GN_TRN_5E8BAC[] = "l_gn_trn";
char R_GN_TRN_5E8BFC[] = "r_gn_trn";
char aA[] = "a";
char aB[] = "b";
char AWING_5E8C8C[] = "awing";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char AWING_C_5E8A80[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8AD0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8B1C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8B68[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8BB8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8C08[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8C54[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";
char AWING_C_5E8C94[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c";

char AV_FLAP_L_TN_NEQ_NULL_5E8AAC[] = "av->flap_l_tn != NULL";
char AV_FLAP_R_TN_NEQ_NULL_5E8AFC[] = "av->flap_r_tn != NULL";
char AV_ENG_L_TN_NEQ_NULL_5E8B48[]  = "av->eng_l_tn != NULL";
char AV_ENG_R_TN_NEQ_NULL_5E8B94[]  = "av->eng_r_tn != NULL";
char AV_GUN_L_TN_NEQ_NULL_5E8BE4[]  = "av->gun_l_tn != NULL";
char AV_GUN_R_TN_NEQ_NULL_5E8C34[]  = "av->gun_r_tn != NULL";
char AV_NEQ_NULL_5E8C80[] = "av != NULL";
char CV_INST_NEQ_NULL_5E8CC0[] = "cv->inst != NULL";
