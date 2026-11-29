/**
 * @file t16_globals.c
 * @brief t16.lib-owned data: the laser-projectile model-scale vec3, the
 *        trail-emitter descriptor + its 4-entry emitter table (with the four
 *        separate node-name literal copies the image keeps), the gun-anchor
 *        key, the HOB model key, and the assertion-message strings.
 *
 * Faithful 1:1 port of t16.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\t16.c).
 *
 * Contents match the retail image's .data section. Emitter table bytes at
 * file offset 0x1E85E8 (RVA 0x5E9DE8, struct trail_emit_entry[4]):
 *
 *   3C 9E 5E 00  00 03 00 00  CD CC 4C 3F  00 00 00 3F   -> "trl"  0 0x03 0.8 0.5
 *   40 9E 5E 00  01 03 00 00  CD CC 4C 3F  00 00 00 3F   -> "trl"  1 0x03 0.8 0.5
 *   44 9E 5E 00  02 03 00 00  CD CC 4C 3F  00 00 00 3F   -> "trl"  2 0x03 0.8 0.5
 *   48 9E 5E 00  00 11 00 00  00 00 80 40  CD CC CC 3E   -> "glwa" 0 0x11 4.0 0.4
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/t16_internal.h"

/* ================================================================== */
/*  Projectile model-scale constant (.data)                           */
/* ================================================================== */

/** @brief Primary-laser projectile model-scale (Z stretched). Original: t16_LaserModelScale_5E9E30. */
math_vec3 t16_LaserModelScale_5E9E30 = { 1.0f, 1.0f, 1.5f };

/* ================================================================== */
/*  Trail-emitter descriptor + emitter table                          */
/* ================================================================== */

/**
 * @brief Engine-exhaust trail-emitter node names.
 *
 * The image keeps three separate copies of "trl" (0x5E9E3C / 0x5E9E40 /
 * 0x5E9E44) plus "glwa" (0x5E9E48); each emitter entry points at its own
 * copy, so they are kept as distinct objects here rather than merged.
 */
static const char TRL_5E9E3C[]  = "trl";
static const char TRL_5E9E40[]  = "trl";
static const char TRL_5E9E44[]  = "trl";
static const char GLWA_5E9E48[] = "glwa";

/**
 * @brief T-16 engine-exhaust trail-emitter table (4 entries).
 * Original: t16_TrailEmitterTable_5E9DE8 (referenced by t16_TrailDescriptor_5E9E28).
 */
static struct trail_emit_entry t16_TrailEmitterTable_5E9DE8[4] = {
    { TRL_5E9E3C,  0x00u, 0x03u, { 0u, 0u }, 0.800000011920929f, 0.5f },
    { TRL_5E9E40,  0x01u, 0x03u, { 0u, 0u }, 0.800000011920929f, 0.5f },
    { TRL_5E9E44,  0x02u, 0x03u, { 0u, 0u }, 0.800000011920929f, 0.5f },
    { GLWA_5E9E48, 0x00u, 0x11u, { 0u, 0u }, 4.0f,               0.4000000059604645f }
};

/** @brief T-16 trail-emitter descriptor (count 4). Original: t16_TrailDescriptor_5E9E28. */
struct trail_emit_descriptor t16_TrailDescriptor_5E9E28 = {
    4u, { 0u, 0u, 0u }, t16_TrailEmitterTable_5E9DE8
};

/* ================================================================== */
/*  HOB anchor-name / model-name literals                             */
/* ================================================================== */

/** @brief Gun-muzzle anchor key; bit 0 of `side` indexes 'a' / 'b'. Original: t16_GunAnchorKey_5E9E50. */
char t16_GunAnchorKey_5E9E50[] = "a_b";
/** @brief T-16 HOB model lookup key. Original: T16_5E9E8C. */
char T16_5E9E8C[] = "t16";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char T16_C_5E9E54[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\t16.c";
char T16_C_5E9E90[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\t16.c";

char TV_NEQ_NULL_5E9E80[]      = "tv != NULL";
char CV_INST_NEQ_NULL_5E9EBC[] = "cv->inst != NULL";
