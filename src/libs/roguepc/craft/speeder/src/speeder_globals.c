/**
 * @file speeder_globals.c
 * @brief speeder.lib-owned data: active-vars pointer, trail descriptor, tuning
 *        float constants, HOB node-name + anchor-name literals, projectile /
 *        offset vec3 constants, and assertion-message strings.
 *
 * Faithful 1:1 port of speeder.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\speeder.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/speeder_internal.h"

/* ================================================================== */
/*  Runtime globals                                                   */
/* ================================================================== */

/** @brief Active Snowspeeder per-craft vars (consulted by OnOwnerDeath). Original: speeder_ActiveVars_646190. */
struct speeder_vars *speeder_ActiveVars_646190 = NULL;

/** @brief Snowspeeder trail-emitter descriptor. Original: speeder_TrailDescriptor_646198. */
struct trail_emit_descriptor speeder_TrailDescriptor_646198 = { 0 };

/* ================================================================== */
/*  Tuning float constants (.rdata)                                   */
/* ================================================================== */

/** @brief pi/2. Original: speeder_HalfPi_5BF70C. */
float speeder_HalfPi_5BF70C = 1.5707963705062866f;
/** @brief radians -> degrees. Original: speeder_RadToDeg_5BF728. */
float speeder_RadToDeg_5BF728 = 57.2957763671875f;
/** @brief Laser auto-aim damping factor. Original: speeder_LaserAimDamping_5BF72C. */
float speeder_LaserAimDamping_5BF72C = 0.6000000238418579f;

/* ================================================================== */
/*  Projectile / offset vec3 constants                                */
/* ================================================================== */

/** @brief Primary-laser projectile model scale. Original: speeder_LaserSpawnScale_5E9BD0. */
math_vec3 speeder_LaserSpawnScale_5E9BD0 = { 0.8999999761581421f, 0.8999999761581421f, 1.7999999523162842f };
/** @brief First muzzle craft-frame offset (cinema camera). Original: speeder_CockpitMuzzleOffsetA_5E9BE0. */
math_vec3 speeder_CockpitMuzzleOffsetA_5E9BE0 = { -0.1899999976158142f, 0.0f, -0.30000001192092896f };
/** @brief Second muzzle craft-frame offset (cinema camera). Original: speeder_CockpitMuzzleOffsetB_5E9BEC. */
math_vec3 speeder_CockpitMuzzleOffsetB_5E9BEC = { 0.1899999976158142f, 0.0f, -0.30000001192092896f };

/* ================================================================== */
/*  HOB node-name / anchor-name / model-name literals                 */
/* ================================================================== */

char BOTRNS_L_5E9BF8[] = "botrns_l";
char BOTRNS_R_5E9C48[] = "botrns_r";
char UPTRNS_L_5E9C98[] = "uptrns_l";
char UPTRNS_R_5E9CE8[] = "uptrns_r";
char aAb[]   = "ab";
char aAb_0[] = "ab";
char aAb_1[] = "ab";
char aAb_2[] = "ab";
char SCND_5E9D48[] = "scnd";
char SCND_5E9D50[] = "scnd";
char SNOWSPEEDER_5E9D94[] = "snowspeeder";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char SPEEDER_C_5E9C04[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";
char SPEEDER_C_5E9C54[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";
char SPEEDER_C_5E9CA4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";
char SPEEDER_C_5E9CF4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";
char SPEEDER_C_5E9D58[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";
char SPEEDER_C_5E9DA0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";

char SV_FLAP_A_NEQ_NULL_5E9C34[] = "sv->flap_a != NULL";
char SV_FLAP_B_NEQ_NULL_5E9C84[] = "sv->flap_b != NULL";
char SV_FLAP_C_NEQ_NULL_5E9CD4[] = "sv->flap_c != NULL";
char SV_FLAP_D_NEQ_NULL_5E9D24[] = "sv->flap_d != NULL";
char SV_NEQ_NULL_5E9D88[] = "sv != NULL";
char CV_INST_NEQ_NULL_5E9DD0[] = "cv->inst != NULL";
