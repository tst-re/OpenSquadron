/**
 * @file interceptor_globals.c
 * @brief interceptor.lib-owned data: laser model-scale + cockpit-muzzle
 *        offset vec3 constants, HOB anchor-name + model-key literals, the
 *        per-instance trail-emitter descriptor, and assertion-message strings.
 *
 * Faithful 1:1 port of interceptor.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\craft\interceptor.c).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/interceptor_internal.h"

/* ================================================================== */
/*  Projectile / muzzle vec3 constants (.data)                        */
/* ================================================================== */

/** @brief Primary-laser projectile model scale. Original: interceptor_laserScale_5E9938. */
math_vec3 interceptor_laserScale_5E9938 = { 2.0f, 2.0f, 4.0f };

/** @brief Cockpit-view muzzle offsets in the craft frame (indexed by volleyIdx & 3). Original: interceptor_secondaryMuzzleOffsets_5E9948. */
math_vec3 interceptor_secondaryMuzzleOffsets_5E9948[4] =
{
    {  0.4000000059604645f, -0.30000001192092896f, 0.0f },
    { -0.4000000059604645f,  0.30000001192092896f, 0.0f },
    {  0.4000000059604645f,  0.30000001192092896f, 0.0f },
    { -0.4000000059604645f, -0.30000001192092896f, 0.0f },
};

/* ================================================================== */
/*  HOB anchor-name / model-key literals                              */
/* ================================================================== */

/** @brief Gun anchor name for barrels 2..3. Original: interceptor_anchorName_cd_5E9978. */
char interceptor_anchorName_cd_5E9978[] = { 'c', '_', 'd', '\0' };
/** @brief Gun anchor name for barrels 0..1. Original: interceptor_anchorName_ab_5E997C. */
char interceptor_anchorName_ab_5E997C[] = { 'a', '_', 'b', '\0' };
/** @brief TIE Interceptor HOB model lookup key. Original: interceptor_hobModelKey_5E99C0. */
char interceptor_hobModelKey_5E99C0[] = "tie_inter";

/* ================================================================== */
/*  Trail-emitter descriptor (.bss, zero: no engine trails)           */
/* ================================================================== */

/** @brief TIE Interceptor trail-emitter descriptor (count 0). Original: interceptor_TrailDescriptor_646148. */
struct trail_emit_descriptor interceptor_TrailDescriptor_646148 = { 0 };

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char INTERCEPTOR_C_5E9980[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\interceptor.c";
char INTERCEPTOR_C_5E99CC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\interceptor.c";
char IV_NEQ_NULL_5E99B4[]   = "iv != NULL";
char CV_INST_NEQ_NULL_5E9A00[] = "cv->inst != NULL";
