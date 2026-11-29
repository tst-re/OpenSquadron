/**
 * @file shuttle_globals.c
 * @brief shuttle.lib-owned data: laser/missile projectile model-scale spread
 *        vectors, HOB model-name literals, wing-rotator + muzzle anchor-name
 *        literals, and assertion-message strings.
 *
 * Faithful 1:1 port of Shuttle.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Shuttle.c). String contents recovered
 * from the shipped EXE .rdata at the labelled virtual addresses.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/shuttle_internal.h"

/* ================================================================== */
/*  Projectile model-scale spread vectors                             */
/* ================================================================== */

/** @brief Tier-0 laser projectile model-scale. Original: shuttle_LaserSpreadTier0_5FEDA8. */
math_vec3 shuttle_LaserSpreadTier0_5FEDA8 = { 0.40000001f, 0.40000001f, 0.80000001f };

/** @brief Tier-1/2 laser projectile model-scale. Original: shuttle_LaserSpreadTier1_5FEDB8. */
math_vec3 shuttle_LaserSpreadTier1_5FEDB8 = { 1.0f, 1.0f, 1.0f };

/** @brief Heavy-missile projectile model-scale. Original: shuttle_MissileSpread_5FEDC8. */
math_vec3 shuttle_MissileSpread_5FEDC8 = { 1.0f, 1.0f, 1.0f };

/** @brief LOD switch depths assigned to object_instance_hdr::lodDepths at INIT. Original: 0x5FEDD8. */
float shuttle_LodDepths_5FEDD8[2] = { 8.0f, 14.0f };

/* ================================================================== */
/*  HOB model-name / node-name / anchor-name literals                 */
/* ================================================================== */

char IMP_SHUTTLE_5FEE48[] = "imp_shuttle";
char V_HLS_HI_5FEE54[]    = "v_hls_hi";
char MSHUTTLE_5FEE60[]    = "mshuttle";
char RAPTOR_5FEE6C[]      = "raptor";

char WNGROT_A_5FEEBC[]    = "wngrot_a";
char WNGROT_B_5FEF18[]    = "wngrot_b";

/* imp_shuttle muzzle anchors. The binary global at 0x5FF04C is named `name`. */
char A_C_5FF04C[]        = "a_c";
char A_C_5FF050[]        = "a_c";
char B_D_5FF054[]        = "b_d";
char B_D_5FF058[]        = "b_d";

/* heavy lifter / boss muzzle anchors. */
char A_B_5FF05C[]        = "a_b";
char A_B_5FF060[]        = "a_b";
char C_D_5FF064[]        = "c_d";
char C_D_5FF068[]        = "c_d";

/* boss missile anchor. */
char SCND_5FF06C[]       = "scnd";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char SHUTTLE_C_5FEDE0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
char SHUTTLE_C_5FEE74[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
char SHUTTLE_C_5FEEC8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
char SHUTTLE_C_5FEF24[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
char SHUTTLE_C_5FEF74[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
char SHUTTLE_C_5FEFB4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
char SHUTTLE_C_5FF000[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";

char SIZEOF_SHUTTLE_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FEE10[] =
    "sizeof(SHUTTLE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
char SHUTTLE_INST_NEQ_NULL_5FEEA4[]        = "shuttle->inst != NULL";
char SHUTTLE_TNODE_WING1_NEQ_NULL_5FEEF8[] = "shuttle->tnode_Wing1 != NULL";
char SHUTTLE_TNODE_WING2_NEQ_NULL_5FEF54[] = "shuttle->tnode_Wing2 != NULL";
char SPLINE_NEQ_NULL_5FEFA4[]              = "Spline != NULL";
char EV_KIND_USER_PARAM2_GT_ZERO_5FEFE4[]  = "ev->Kind.User.Param2 > 0.0f";
char EV_KIND_USER_PARAM2_GT_ZERO_5FF030[]  = "ev->Kind.User.Param2 > 0.0f";
