/**
 * @file ai_globals.c
 * @brief ai.lib owned data globals + the ai.c ASCII assert/log string
 *        constants.
 *
 * Original: ai.c data segment (D:\Scoundrel\Code\RoguePC\src\ai\ai.c).
 */

#include "internal/ai_internal.h"

/* --- 5 ai_* owned globals (exact data-export types + inits) --- */

/** @brief Per-tier retarget-miss probability (percent). Original: ai.c. */
int ai_RetargetMissProbability_5E8030[4] = { 20, 40, 60, 80 };

/** @brief Per-tier secondary-cone selection probability (percent). Original: ai.c. */
int ai_SecondaryConeProbability_5E8040[4] = { 0, 20, 40, 60 };

/** @brief Raycast category filter: (categoryIdx, useFraction) pairs, 0xFF-terminated. Original: ai.c. */
uint8_t ai_RaycastCategoryFilter_5E8050[16] = { 0u, 1u, 1u, 1u, 5u, 1u, 6u, 0u, 7u, 1u, 8u, 0u, 9u, 1u, 255u, 1u };

/** @brief Persistent aim-jitter yaw offset (degrees). Original: ai.c. */
float ai_AimJitterYaw_645A10 = 0.0f;

/** @brief Persistent aim-jitter pitch offset (degrees). Original: ai.c. */
float ai_AimJitterPitch_645A14 = 0.0f;

/* --- ai.c ASCII assert/log message constants (do not rename) --- */

char AI_C_5E8060[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai.c";
char AI_C_5E809C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai.c";
char AI_C_5E80E0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai.c";
char AI_C_5E8118[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai.c";
char L3DPARAM_NEQ_NULL_5E8088[] = "l3dParam != NULL";
char TARGET_ID_NEQ_AI_COMMON_MY_ID_5E80C4[] = "TargetID != AI->Common.MyID";
char GRP_NEQ_NODE_NIL_5E8108[] = "grp != NODE_NIL";
char GRP_NEQ_NODE_NIL_5E8140[] = "grp != NODE_NIL";
