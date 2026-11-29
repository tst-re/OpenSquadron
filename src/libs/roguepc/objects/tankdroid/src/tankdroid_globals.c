/**
 * @file tankdroid_globals.c
 * @brief tankdroid.lib-owned data: the forward-axis + primary/secondary
 *        projectile-scale constants, the HOB model / node / anchor name
 *        literals, and the assertion source-file + condition-message
 *        constants.
 *
 * Faithful 1:1 port of Tankdroid.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Tankdroid.c). The three math_vec3
 * constants are byte-exact from the shipped EXE .rdata. Short node/anchor name
 * literals and empty-in-export condition texts are reconstructed from the
 * symbol names + the byte gaps between adjacent data items in the export.
 * @c tankdroid_LodDistances_5FF4A0 is the two-entry LOD switch-distance table
 * the INIT path stores into @c inst->header.lodDepths; the renderer's LOD
 * picker (object_QueueIfVisible_4715B2) indexes it per LOD level.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/tankdroid_internal.h"

/* ================================================================== */
/*  Vector constants (byte-exact from .rdata)                         */
/* ================================================================== */

/**
 * @brief Per-instance LOD switch-distance table (rdata @ 0x5FF4A0).
 *
 * Installed into object_instance_hdr::lodDepths on INIT; read back by
 * object_QueueIfVisible_4715B2, which advances the LOD index while
 * table[lod] <= cameraDepth. Entry 0 (12.0) is the LOD0 -> LOD1 switch
 * distance; entry 1 is only consulted for models that ship an fgLOD2, which
 * tankdroid.HOB does not. Byte-exact from the shipped EXE .rdata:
 * 00 00 40 41 | 00 00 00 00.
 *
 * Original: unk_5FF4A0.
 */
float tankdroid_LodDistances_5FF4A0[2] = { 12.0f, 0.0f };

/** @brief Turret reference forward axis. Original: tankdroid_ForwardAxis_5FF4A8. */
math_vec3 tankdroid_ForwardAxis_5FF4A8 = { 0.0f, 0.0f, 1.0f };
/** @brief Primary-gun muzzle scale. Original: tankdroid_PrimaryProjectileScale_5FF4B8. */
math_vec3 tankdroid_PrimaryProjectileScale_5FF4B8 = { 1.0f, 1.0f, 1.5f };
/** @brief Secondary-gun muzzle scale. Original: tankdroid_SecondaryProjectileScale_5FF4C8. */
math_vec3 tankdroid_SecondaryProjectileScale_5FF4C8 = { 0.5f, 0.5f, 0.8999999761581421f };

/* ================================================================== */
/*  HOB model / node / anchor name literals                           */
/*  (short strings reconstructed from symbol names + export byte      */
/*   gaps; single-letter turret anchors match the AT-ST 'a'/'b' pair) */
/* ================================================================== */

char TANKDROID_5FF53C[10] = "tankdroid";
char TOPTRNS_5FF594[8]    = "toptrns";
char BARRELTR_5FF5EC[9]   = "barreltr";
char aA_9[2]              = "a";
char aB_10[2]             = "b";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (empty-in-export condition texts reconstructed from symbol names) */
/* ================================================================== */

const char TANKDROID_C_5FF4D4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";
const char SIZEOF_TDROID_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FF508[] =
    "sizeof(TDROID_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
const char TANKDROID_C_5FF548[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";
const char TDROID_INST_NEQ_NULL_5FF57C[]     = "tdroid->inst != NULL";
const char TANKDROID_C_5FF59C[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";
const char TDROID_TNODE_GUNS_NEQ_NULL_5FF5D0[]    = "tdroid->tnode_Guns != NULL";
const char TANKDROID_C_5FF5F8[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";
const char TDROID_TNODE_BARRELS_NEQ_NULL_5FF62C[] = "tdroid->tnode_Barrels != NULL";
const char TANKDROID_C_5FF64C[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";
const char SPLINE_NEQ_NULL_5FF680[]          = "Spline != NULL";
const char TANKDROID_C_5FF690[]              = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";
const char TDROID_TRACKINGSPEED_GT_ZERO_5FF6C4[]  = "tdroid->TrackingSpeed > 0.0f";
