/**
 * @file stormTrooper_globals.c
 * @brief stormTrooper.lib-owned data: forward reference axis, laser projectile
 *        model-scale, the no-link sentinel, HOB model-name literals, and
 *        assertion source-file + condition strings.
 *
 * Faithful 1:1 port of StormTrooper.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\StormTrooper.c). String contents
 * recovered from the shipped EXE .rdata at the labelled virtual addresses;
 * assertion-condition texts (empty in the pseudocode export) are reconstructed
 * from the symbol names.
 *
 * NOTE: stormTrooper_animSet_7041B0[4] is owned by worldObjects.lib and is NOT
 * declared here (referenced only, via extern in stormTrooper_internal.h).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/stormTrooper_internal.h"

/* ================================================================== */
/*  Reference axis + projectile model-scale                           */
/* ================================================================== */

/** @brief Model-space +Z forward reference axis. Original: stormTrooper_ForwardRef_5FF2C8. */
math_vec3 stormTrooper_ForwardRef_5FF2C8 = { 0.0f, 0.0f, 1.0f };

/** @brief Heavy-laser projectile model-scale spread. Original: stormTrooper_LaserScatter_5FF2D8. */
math_vec3 stormTrooper_LaserScatter_5FF2D8 = { 0.5f, 0.5f, 0.5f };

/** @brief "-" sentinel used when the trooper has no link box. Original: stormTrooper_NoLinkSentinel_5FF2E4. */
char stormTrooper_NoLinkSentinel_5FF2E4[4] = { '-', '\0', '\0', '\0' };

/* ================================================================== */
/*  HOB model-name literals                                           */
/* ================================================================== */

char GT_STRUN_5FF2E8[]  = "gt_strun";
char GT_RPRUN_5FF2F4[]  = "gt_rprun";
char GT_CIVRUN_5FF300[] = "gt_civrun";
char GT_IBURUN_5FF30C[] = "gt_iburun";
char GT_STRUN_5FF440[]  = "gt_strun";
char GT_STSHT_5FF44C[]  = "gt_stsht";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char STORM_TROOPER_C_5FF318[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";
char STORM_TROOPER_C_5FF368[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";
char STORM_TROOPER_C_5FF3B0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";
char STORM_TROOPER_C_5FF3EC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";
char STORM_TROOPER_C_5FF458[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";

/* Condition texts reconstructed from symbol names (export bytes empty). */
char TROOPER_INST_NEQ_NULL_5FF350[]    = "trooper->inst != NULL";
char LINKOBJ_NEQ_NULL_5FF3A0[]         = "LinkObj != NULL";
char STORM_TROOPER_UNKNOWNLINK_5FF3E8[] = "0";
char TROOPER_MOVESPEED_GT_ZERO_5FF424[] = "trooper->MoveSpeed > 0.0f";
char TROOPER_INST_5FF490[]             = "trooper->inst";
