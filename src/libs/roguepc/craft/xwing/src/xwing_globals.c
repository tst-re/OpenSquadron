/**
 * @file xwing_globals.c
 * @brief xwing.lib-owned data: laser spawn-scale vec3, per-muzzle craft-frame
 *        offsets, S-foils-closed edge flag, trail descriptor, HOB node-name +
 *        anchor-name literals, model name, and assertion-message strings.
 *
 * Faithful 1:1 port of xwing.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\xwing.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/xwing_internal.h"

/* ================================================================== */
/*  Projectile / offset vec3 constants                                */
/* ================================================================== */

/** @brief Primary-laser projectile model-scale. Original: xwing_LaserSpawnScale_5EA538. */
math_vec3 xwing_LaserSpawnScale_5EA538 = { 2.0f, 2.0f, 4.0f };

/** @brief Per-muzzle craft-frame position offsets (cinema mode). Original: xwing_MuzzleOffsets_5EA5D0. */
math_vec3 xwing_MuzzleOffsets_5EA5D0[4] =
{
    { -0.5f, -0.4000000059604645f, -0.800000011920929f },
    {  0.5f, -0.10000000149011612f, -0.800000011920929f },
    { -0.5f, -0.10000000149011612f, -0.800000011920929f },
    {  0.5f, -0.4000000059604645f, -0.800000011920929f }
};

/** @brief S-foils just-closed edge flag (consumed once by TickFlight). Original: xwing_DeferredBoostFlag_6461C8. */
float xwing_DeferredBoostFlag_6461C8;

/**
 * @brief Per-slot S-foils CLOSED latch, broadcast by the X-wing tick
 *        (0 = open attack pose, 1 = closed cruise). Read by
 *        xwing_AreSFoilsNotClosed_424410. Original: xwing_SFoilsClosedLatched_6461A8.
 */
int   xwing_SFoilsClosedLatched_6461A8[4] = { 0 };

/**
 * @brief Per-slot S-foils CLOSED fraction, broadcast by the X-wing tick
 *        (0 = open attack pose, 1 = closed cruise). Original: xwing_SFoilsClosedFraction_6461B8.
 */
float xwing_SFoilsClosedFraction_6461B8[4] = { 0 };

/* ================================================================== */
/*  Trail descriptor + its rodata offset-table entry                  */
/* ================================================================== */

/* Node-name keys referenced by the trail-emitter table below. */
char TRL1_5EA600[] = "trl1";
char TRL2_5EA608[] = "trl2";
char TRL3_5EA610[] = "trl3";
char TRL4_5EA618[] = "trl4";
char GLWA_5EA620[] = "glwa";
char GLWA_5EA628[] = "glwa";
char GLWB_5EA630[] = "glwb";
char GLWB_5EA638[] = "glwb";

/**
 * @brief X-wing engine trail-emitter table (8 entries).
 *
 * Decoded from the executable at 0x5EA548: 8 records of 16 bytes span
 * 0x5EA548..0x5EA5C8, ending exactly where xwing_TrailDescriptor_5EA5C8
 * begins, which confirms both the entry count and the record layout.
 *
 * Original: off_5EA548 (referenced by xwing_TrailDescriptor_5EA5C8).
 */
struct trail_emit_entry xwing_TrailEntries_5EA548[8] = {
    { TRL1_5EA600, 0x00u, 0x02u, { 0u, 0u }, 0.5f, 0.75f },
    { TRL2_5EA608, 0x00u, 0x02u, { 0u, 0u }, 0.5f, 0.75f },
    { TRL3_5EA610, 0x00u, 0x02u, { 0u, 0u }, 0.5f, 0.75f },
    { TRL4_5EA618, 0x00u, 0x02u, { 0u, 0u }, 0.5f, 0.75f },
    { GLWA_5EA620, 0x00u, 0x11u, { 0u, 0u }, 4.0f, 0.4000000059604645f },
    { GLWA_5EA628, 0x01u, 0x11u, { 0u, 0u }, 4.0f, 0.4000000059604645f },
    { GLWB_5EA630, 0x00u, 0x11u, { 0u, 0u }, 4.0f, 0.4000000059604645f },
    { GLWB_5EA638, 0x01u, 0x11u, { 0u, 0u }, 4.0f, 0.4000000059604645f }
};

/** @brief X-wing engine trail-emitter descriptor. Original: xwing_TrailDescriptor_5EA5C8. */
struct trail_emit_descriptor xwing_TrailDescriptor_5EA5C8 = { 8u, { 0u, 0u, 0u }, xwing_TrailEntries_5EA548 };

/* ================================================================== */
/*  HOB node-name / anchor-name / model-name literals                 */
/* ================================================================== */

char WNGROT_A_5EA640[] = "wngrot_a";
char WNGROT_B_5EA68C[] = "wngrot_b";
char aB_0[] = "b";
char aA_1[] = "a";
char XWING_5EA718[] = "xwing";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char XWING_C_5EA64C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c";
char XWING_C_5EA698[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c";
char XWING_C_5EA6E0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c";
char XWING_C_5EA720[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c";

char XV_WING_A_NEQ_NULL_5EA678[] = "xv->wing_a != NULL";
char XV_WING_B_NEQ_NULL_5EA6C4[] = "xv->wing_b != NULL";
char XV_NEQ_NULL_5EA70C[] = "xv != NULL";
char CV_INST_NEQ_NULL_5EA74C[] = "cv->inst != NULL";
