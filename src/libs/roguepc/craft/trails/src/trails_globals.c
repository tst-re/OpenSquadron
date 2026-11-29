/**
 * @file trails_globals.c
 * @brief trails.lib-owned rodata: trail colour palettes, glow tuning table,
 *        world up-axis reference, node-name + assertion-message constants.
 *
 * Faithful 1:1 port of trails.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\trails.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "trails/trails.h"

/** @brief Secondary engine-glow trail colour. Original: trails_SecondaryColor_5E9F78. */
struct trails_rgba trails_SecondaryColor_5E9F78 = { 255u, 255u, 255u, 105u };

/** @brief Primary trail colour palette (mode A). Original: trails_PrimaryMode1Colors_5E9F80. */
struct trails_rgba trails_PrimaryMode1Colors_5E9F80[4] =
{
    { 255u, 255u, 255u, 85u },
    { 255u, 50u, 50u, 85u },
    { 0u, 190u, 255u, 85u },
    { 255u, 255u, 90u, 100u }
};

/** @brief Primary trail colour palette (mode B). Original: trails_PrimaryMode2Colors_5E9F90. */
struct trails_rgba trails_PrimaryMode2Colors_5E9F90[4] =
{
    { 255u, 255u, 255u, 100u },
    { 255u, 50u, 50u, 100u },
    { 0u, 190u, 255u, 100u },
    { 255u, 255u, 90u, 120u }
};

/** @brief Per-craftType glow-mesh deformation tuning (9 rows). Original: trails_GlowTuning_5E9FA0. */
struct trails_glow_tuning trails_GlowTuning_5E9FA0[9] =
{
    { 2.25f, 3.75f, 0.949999988079071f, 0.18000000715255737f, 1.7999999523162842f, 0.5f, 2.0f, 0.3499999940395355f, 15.0f },
    { 1.6875f, 3.375f, 0.949999988079071f, 0.18000000715255737f, 2.5999999046325684f, 0.8999999761581421f, 2.0f, 0.3499999940395355f, 15.0f },
    { 2.25f, 5.625f, 0.949999988079071f, 0.18000000715255737f, 1.7999999523162842f, 0.5f, 2.0f, 0.3499999940395355f, 15.0f },
    { 2.25f, 4.5f, 0.949999988079071f, 0.23999999463558197f, 0.9800000190734863f, 1.5f, 25.0f, 0.4000000059604645f, 15.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 2.25f, 5.625f, 0.949999988079071f, 0.18000000715255737f, 1.7999999523162842f, 0.5f, 2.0f, 0.3499999940395355f, 15.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 1.875f, 6.0f, 0.949999988079071f, 0.18000000715255737f, 1.7999999523162842f, 0.5f, 2.0f, 0.3499999940395355f, 15.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }
};

/** @brief (0,1,0) reference axis (world Y, pointing down in the Y-down world) dotted with the craft's
 *  axisY to get the glow-quad rotation angle. Original: trails_vec_5EA0E8. */
math_vec3 trails_vec_5EA0E8 = { 0.0f, 1.0f, 0.0f };

/* Assertion source-file + ring-alloc message constants. */
char TRAILS_C_5EA0F4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\trails.c";
char TRAILS_C_5EA13C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\trails.c";
char TRAIL_TN_LOC_0_NEQ_NULL_5EA124[] = "trail[tn].loc[0]!=NULL";
char TRAIL_TN_LOC_1_NEQ_NULL_5EA16C[] = "trail[tn].loc[1]!=NULL";

/* Glow-mesh HOB node-name constants. */
char GLW_A_5EA184[] = "glw_a";
char GLW_B_5EA18C[] = "glw_b";
char GLW_A_5EA194[] = "glw_a";
