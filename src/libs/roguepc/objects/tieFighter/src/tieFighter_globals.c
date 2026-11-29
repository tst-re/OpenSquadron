/**
 * @file tieFighter_globals.c
 * @brief tieFighter.lib-owned data: instance meta block, projectile unit-scale
 *        vec3, per-variant HOB model-name lookup keys, anchor-name literals,
 *        the module registry name, and assertion / source-file constants.
 *
 * Data of TIE_Fighter.c (D:\Scoundrel\Code\RoguePC\src\Objects\TIE_Fighter.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/tieFighter_internal.h"

/* ================================================================== */
/*  Instance meta block + projectile unit-scale vec3                  */
/* ================================================================== */

/**
 * @brief object_instance_hdr.lodDepths meta block: { boundingRadiusScale,
 *        lodBias } assigned to every spawned TIE instance.
 * Original: tieFighter_InstMetaBlock_5FF7A0.
 */
float tieFighter_InstMetaBlock_5FF7A0[2] = { 2.0f, 8.0f };

/** @brief Unit model-scale for spawned primary-fire projectiles. Original: tieFighter_ProjectileScaleUnit_5FF7A8. */
math_vec3 tieFighter_ProjectileScaleUnit_5FF7A8 = { 1.0f, 1.0f, 1.0f };

/* ================================================================== */
/*  HOB anchor-name literals ("a_b" pre-aim/fire, "c_d" dual, "c" muz) */
/* ================================================================== */

char tieFighter_FallbackCraftName_5FF898[2] = "-";

char tieFighter_AnchorPreAimSingle_5FF8E0[4] = { 'a', '_', 'b', '\0' };
char tieFighter_AnchorFireSingle_5FF8E4[4]   = { 'a', '_', 'b', '\0' };
char tieFighter_AnchorPreAimDualL_5FF8E8[4]  = { 'a', '_', 'b', '\0' };
char tieFighter_AnchorPreAimDualR_5FF8EC[4]  = { 'a', '_', 'b', '\0' };
char tieFighter_AnchorFireDualL_5FF8F0[4]    = { 'c', '_', 'd', '\0' };
char tieFighter_AnchorFireDualR_5FF8F4[4]    = { 'c', '_', 'd', '\0' };
char tieFighter_AnchorPreAimHi_5FF8F8[4]     = { 'a', '_', 'b', '\0' };
char tieFighter_AnchorFireHi_5FF8FC[4]       = { 'a', '_', 'b', '\0' };
char tieFighter_AnchorBomberMuzzle_5FF900[4] = "c";

/* ================================================================== */
/*  Per-variant HOB model-name lookup keys                            */
/* ================================================================== */

char TIE_BOMBER_5FF818[] = "tie_bomber";
char TIE_INTER_5FF824[]  = "tie_inter";
char TIE_D_5FF830[]      = "tie_d";
char V_TCC_HI_5FF838[]   = "v_tcc_hi";
char TIE_FIGHTER_5FF844[] = "tie_fighter";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char TIE_FIGHTER_C_5FF7B4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TIE_Fighter.c";
char TIE_FIGHTER_C_5FF850[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TIE_Fighter.c";
char TIE_FIGHTER_C_5FF89C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TIE_Fighter.c";

char SIZEOF_TIE_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FF7E8[] =
    "sizeof(TIE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
char TIE_INST_NEQ_NULL_5FF884[] = "tie->inst != NULL";
char SPLINE_NEQ_NULL_5FF8D0[]   = "Spline != NULL";
