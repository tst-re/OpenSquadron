/**
 * @file atpt_globals.c
 * @brief atpt.lib-owned data: the module constants blob, forward axis,
 *        projectile spawn scale, the per-gait footfall threshold + pattern
 *        LUTs, the gun muzzle anchor name, the level-scoped reaction-speech
 *        throttle timestamp, the HOB model / bone name literals, the animation
 *        resource paths, and the assertion source-file + condition-message
 *        constants.
 *
 * Faithful 1:1 port of ATPT.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\ATPT.c). Numeric tables are byte-exact
 * from the shipped EXE .rdata. Condition-message texts that are empty in the
 * pseudocode export are reconstructed from the symbol names.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/atpt_internal.h"

/* ================================================================== */
/*  Numeric tables (byte-exact from .rdata)                           */
/* ================================================================== */

/** @brief AT-PT module constants (footprint + trailing pad). Original: atpt_InstanceModuleData_5FCCB0. */
const float atpt_InstanceModuleData_5FCCB0[4] = { 6.0f, 12.0f, 12.0f, 0.0f };

/** @brief Model-space +Z forward reference axis. Original: atpt_ForwardAxisZ_5FCCC0. */
const math_vec3 atpt_ForwardAxisZ_5FCCC0 = { 0.0f, 0.0f, 1.0f };

/** @brief Projectile model-scale vector. Original: atpt_ProjectileSpawnScale_5FCCD0. */
const math_vec3 atpt_ProjectileSpawnScale_5FCCD0 = { 2.0f, 2.0f, 2.0f };

/** @brief Walk-gait footfall phase thresholds. Original: atpt_FootfallThresholds_Walk_5FCCE0. */
const float atpt_FootfallThresholds_Walk_5FCCE0[5] = { 0.16f, 0.333f, 0.67000002f, 0.84500003f, 2.0f };
/** @brief Walk-gait light/heavy footfall pattern. Original: atpt_FootfallPattern_Walk_5FCCF4. */
const uint8_t atpt_FootfallPattern_Walk_5FCCF4[4] = { 0u, 1u, 0u, 1u };

/** @brief Start-gait footfall phase thresholds. Original: atpt_FootfallThresholds_Start_5FCCF8. */
const float atpt_FootfallThresholds_Start_5FCCF8[4] = { 0.185f, 0.60500002f, 0.82499999f, 2.0f };
/** @brief Start-gait light/heavy footfall pattern. Original: atpt_FootfallPattern_Start_5FCD08. */
const uint8_t atpt_FootfallPattern_Start_5FCD08[4] = { 1u, 0u, 1u, 0u };

/** @brief Stop-gait footfall phase thresholds. Original: atpt_FootfallThresholds_Stop_5FCD10. */
const float atpt_FootfallThresholds_Stop_5FCD10[2] = { 0.38999999f, 2.0f };

/** @brief Gun muzzle anchor bone name ("a_b"). Original: atpt_GunAnchorName_5FD1A0. */
const char atpt_GunAnchorName_5FD1A0[4] = { 'a', '_', 'b', '\0' };

/** @brief Path name meaning "no spline" ("-"). Original: atpt_NoNameSentinel_5FCD78. */
const char atpt_NoNameSentinel_5FCD78[2] = { '-', '\0' };

/* ================================================================== */
/*  Writable module-scoped runtime state                              */
/* ================================================================== */

/**
 * @brief Reaction-speech throttle timestamp. Original: atpt_LastReactionTime_64C3AC.
 *
 * The shipped .data image is 0xFFFFFFFF (-NaN); zero-initialised here per the
 * project convention. atpt_ResetModuleState_4906C0 resets it to 0 at level
 * start, so the initial value is never observed by gameplay.
 */
float atpt_LastReactionTime_64C3AC = 0.0f;

/** @brief Stop-gait footfall pattern (runtime-populated). Original: atpt_FootfallPattern_Stop_64C3B0. */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
uint8_t atpt_FootfallPattern_Stop_64C3B0[4] = { 0 };

/* ================================================================== */
/*  HOB model / bone name literals                                    */
/* ================================================================== */

char ATPT_IMP_5FCD7C[] = "atpt_imp";
char ROHR_TRA_5FCDCC[] = "rohr_tra";
char BARREL_T_5FCE24[] = "barrel_t";

/* ================================================================== */
/*  Animation resource path literals                                  */
/* ================================================================== */

char REB_STUFF_ATPT_WALK_PATH_5FCEBC[]  = "reb_stuff/atpt_walk";
char REB_STUFF_ATPT_START_PATH_5FCF2C[] = "reb_stuff/atpt_start";
char REB_STUFF_ATPT_STOP_PATH_5FCFA4[]  = "reb_stuff/atpt_stop";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (empty-in-export condition texts reconstructed from symbol names) */
/* ================================================================== */

const char ATPT_C_5FCD18[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char SIZEOF_ATPT_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FCD48[] =
    "sizeof(ATPT_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
const char ATPT_C_5FCD88[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_INST_NEQ_NULL_5FCDB8[]                          = "atpt->inst != NULL";
const char ATPT_C_5FCDD8[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_TNODE_GUNS_NEQ_NULL_5FCE08[]                    = "atpt->tnode_Guns != NULL";
const char ATPT_C_5FCE30[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_TNODE_BARRELS_NEQ_NULL_5FCE60[]                 = "atpt->tnode_Barrels != NULL";
const char ATPT_C_5FCE7C[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char SPLINE_NEQ_NULL_5FCEAC[]                             = "Spline != NULL";
const char ATPT_C_5FCED0[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_DATA_ANIM_TYPE_WALK_NEQ_NULL_5FCF00[]  = "atpt->AnimationData[ANIM_TYPE_WALK] != NULL";
const char ATPT_C_5FCF44[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_DATA_ANIM_TYPE_START_NEQ_NULL_5FCF74[] = "atpt->AnimationData[ANIM_TYPE_START] != NULL";
const char ATPT_C_5FCFB8[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_DATA_ANIM_TYPE_STOP_NEQ_NULL_5FCFE8[]  = "atpt->AnimationData[ANIM_TYPE_STOP] != NULL";
const char ATPT_C_5FD014[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FD044[]       = "atpt->AnimationObjectHandle != 0";
const char ATPT_C_5FD068[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_HANDLE_NEQ_ZERO_5FD098[]             = "atpt->AnimationHandle != 0";
const char ATPT_C_5FD0B4[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_L3DPARAM_SPLINE_SPEED_NEQ_ZERO_5FD0E4[]         = "atpt->l3dParam->SplineSpeed != 0.0f";
const char ATPT_C_5FD108[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char EV_KIND_SPEED_NOW_NEQ_ZERO_5FD138[]                  = "ev->Kind.Speed.Now != 0.0f";
const char ATPT_C_5FD154[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_TRACKING_SPEED_GT_ZERO_5FD184[]                 = "atpt->TrackingSpeed > 0.0f";
const char ATPT_C_5FD1A4[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FD1D4[]       = "atpt->AnimationObjectHandle != 0";
const char ATPT_C_5FD1F8[]                                      = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";
const char ATPT_ANIMATION_HANDLE_NEQ_ZERO_5FD228[]             = "atpt->AnimationHandle != 0";
