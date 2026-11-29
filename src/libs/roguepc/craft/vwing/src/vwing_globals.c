/**
 * @file vwing_globals.c
 * @brief vwing.lib-owned data: laser model-scale, trail-emitter entry table +
 *        descriptor, gun-barrel craft-frame offsets, packed gun anchor key,
 *        the deferred-boost carry flag, HOB node-name / model-name literals,
 *        and assertion-message strings.
 *
 * Faithful 1:1 port of vwing.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\vwing.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/vwing_internal.h"

/* ================================================================== */
/*  Vec3 / scale constants (.rdata)                                   */
/* ================================================================== */

/** @brief Primary laser projectile model scale. Original: vwing_LaserModelScale_5EA1A0. */
math_vec3 vwing_LaserModelScale_5EA1A0 = { 1.0f, 1.0f, 2.0f };

/* ================================================================== */
/*  Trail-emitter entry table + descriptor                            */
/* ================================================================== */

/* Node-name keys referenced by the trail-emitter table below. */
char TRL_5EA210[]  = "trl";
char TRL_5EA214[]  = "trl";
char GLWA_5EA218[] = "glwa";
char GLWA_5EA220[] = "glwa";

/**
 * @brief V-Wing engine trail-emitter table (4 entries).
 *
 * Decoded from the executable at 0x5EA1B0: 4 records of 16 bytes span
 * 0x5EA1B0..0x5EA1F0, ending exactly where vwing_TrailDescriptor_5EA1F0
 * begins, which confirms both the entry count and the record layout.
 *
 * Original: vwing_TrailEmitEntries_5EA1B0.
 */
struct trail_emit_entry vwing_TrailEmitEntries_5EA1B0[4] = {
    { TRL_5EA210,  0x00u, 0x03u, { 0u, 0u }, 0.800000011920929f, 0.5f },
    { TRL_5EA214,  0x01u, 0x03u, { 0u, 0u }, 0.800000011920929f, 0.5f },
    { GLWA_5EA218, 0x00u, 0x11u, { 0u, 0u }, 4.0f, 0.800000011920929f },
    { GLWA_5EA220, 0x01u, 0x11u, { 0u, 0u }, 4.0f, 0.800000011920929f }
};

/** @brief V-Wing trail-emitter descriptor. Original: vwing_TrailDescriptor_5EA1F0. */
struct trail_emit_descriptor vwing_TrailDescriptor_5EA1F0 = { 4u, { 0u, 0u, 0u }, vwing_TrailEmitEntries_5EA1B0 };

/* ================================================================== */
/*  Gun-barrel offsets + packed anchor key                            */
/* ================================================================== */

/** @brief Left / right gun-barrel craft-frame offsets (cockpit view). Original: vwing_GunBarrelOffsets_5EA1F8. */
math_vec3 vwing_GunBarrelOffsets_5EA1F8[2] = {
    { -0.550000011920929f, -0.07000000029802322f, -1.0f },
    {  0.550000011920929f, -0.07000000029802322f, -1.0f }
};

/** @brief Gun anchor key "a_b"; the anchor item index (side & 1) selects the gun. Original: vwing_GunAnchorKey_5EA2C8. */
char vwing_GunAnchorKey_5EA2C8[] = { 'a', '_', 'b', '\0' };

/* ================================================================== */
/*  Deferred-boost carry flag                                         */
/* ================================================================== */

/**
 * @brief Deferred-boost carry flag. Original: vwing_DeferredBoostFlag_6461A0.
 *
 * A float in the zero-initialised tail of .data (past the file-backed
 * bytes): 0.0 at start-up. vwing_TickFlight_41FCAE reads it through ftol as
 * the boost argument of craft_InterpolateThrottle_419FB3 and clears it, and
 * sets it to 1.0 when the booster is cut back to throttle 3.0.
 */
float vwing_DeferredBoostFlag_6461A0 = 0.0f;

/* ================================================================== */
/*  HOB node-name / model-name literals                               */
/* ================================================================== */

char F_TRNS_L_5EA228[] = "f_trns_l";
char F_TRNS_R_5EA278[] = "f_trns_r";
char VWING_5EA304[]    = "vwing";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char VWING_C_5EA234[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c";
char VWING_C_5EA284[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c";
char VWING_C_5EA2CC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c";
char VWING_C_5EA30C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c";

char VV_FLAP_L_TN_NEQ_NULL_5EA260[] = "vv->flap_l_tn != NULL";
char VV_FLAP_R_TN_NEQ_NULL_5EA2B0[] = "vv->flap_r_tn != NULL";
char VV_NEQ_NULL_5EA2F8[]           = "vv != NULL";
char CV_INST_NEQ_NULL_5EA338[]      = "cv->inst != NULL";
