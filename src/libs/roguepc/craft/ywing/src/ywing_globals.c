/**
 * @file ywing_globals.c
 * @brief ywing.lib-owned data: laser-scale + muzzle-offset vec3 constants,
 *        the trail-emitter descriptor + its two glow-anchor entries, the
 *        local X-axis + secondary-muzzle offset vectors, and the HOB
 *        anchor-name / model-name / assertion-message string literals.
 *
 * Faithful 1:1 port of ywing.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\ywing.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/ywing_internal.h"

/* ================================================================== */
/*  Projectile / offset vec3 constants (.data)                        */
/* ================================================================== */

/** @brief Primary-laser projectile model-scale. Original: ywing_LaserSpawnScale_5EA760. */
math_vec3 ywing_LaserSpawnScale_5EA760 = { 1.2000000476837158f, 1.2000000476837158f, 1.7999999523162842f };

/** @brief Left/right muzzle craft-frame offsets. Original: ywing_MuzzleOffsets_5EA798. */
math_vec3 ywing_MuzzleOffsets_5EA798[2] = {
    { -0.10000000149011612f, 0.0f, -0.30000001192092896f },
    {  0.10000000149011612f, 0.0f, -0.30000001192092896f }
};

/** @brief Turret-local X (yaw reference) axis. Original: ywing_LocalXAxis_5EA7B0. */
math_vec3 ywing_LocalXAxis_5EA7B0 = { 1.0f, 0.0f, 0.0f };

/** @brief Secondary-muzzle craft-frame offset. Original: ywing_SecondaryMuzzleOffset_5EA7C0. */
math_vec3 ywing_SecondaryMuzzleOffset_5EA7C0 = { 0.0f, -0.10000000149011612f, -1.2000000476837158f };

/* ================================================================== */
/*  Trail-emitter descriptor + its two glow-anchor entries            */
/* ================================================================== */

/** @brief Engine-glow HOB anchor names of the two trail entries (items 0 and 1). */
char GLWA_5EA7CC[] = "glwa";
char GLWA_5EA7D4[] = "glwa";

/** @brief Y-Wing trail-emitter entry table (2 engine-glow anchors). Original: off_5EA770. */
struct trail_emit_entry ywing_TrailEntries_5EA770[2] = {
    { GLWA_5EA7CC, 0x00u, 0x11u, { 0u, 0u }, 6.0f, 0.60000002384185791f },
    { GLWA_5EA7D4, 0x01u, 0x11u, { 0u, 0u }, 6.0f, 0.60000002384185791f }
};

/** @brief Y-Wing trail-emitter descriptor. Original: ywing_TrailDescriptor_5EA790. */
struct trail_emit_descriptor ywing_TrailDescriptor_5EA790 = { 2u, { 0u, 0u, 0u }, ywing_TrailEntries_5EA770 };

/* ================================================================== */
/*  HOB anchor-name / model-name literals                             */
/* ================================================================== */

char TPGN_TRN_5EA7DC[] = "tpgn_trn";
char aA_2[]            = "a";
char SCND_5EA82C[]     = "scnd";
char YWING_5EA86C[]    = "ywing";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char YWING_C_5EA7E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\ywing.c";
char YWING_C_5EA834[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\ywing.c";
char YWING_C_5EA874[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\ywing.c";

char YV_GUN_TN_NEQ_NULL_5EA814[] = "yv->gun_tn != NULL";
char YV_NEQ_NULL_5EA860[]        = "yv != NULL";
char CV_INST_NEQ_NULL_5EA8A0[]   = "cv->inst != NULL";
