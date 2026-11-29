/**
 * @file wingmen_globals.c
 * @brief wingmen.lib-owned data: per-craft projectile model-scale offset table,
 *        per-class AI priority scalars, HOB model-name literals, wing-rotator
 *        part-name + muzzle/anchor-name literals, the forward-axis constant, and
 *        assertion-message strings.
 *
 * Faithful 1:1 port of Wingmen.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Wingmen.c). String contents recovered
 * from the shipped EXE .rdata at the labelled virtual addresses.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/wingmen_internal.h"

/* ================================================================== */
/*  Per-craft projectile spread offsets + per-class AI priority        */
/* ================================================================== */

/** @brief Per-craft (behaviorClass 0..7) projectile model-scale offsets. Original: wingmen_perCraftFireOffsets_600288. */
math_vec3 wingmen_perCraftFireOffsets_600288[8] =
{
    { 2.0f, 2.0f, 4.0f },
    { 1.0f, 1.0f, 2.0f },
    { 2.0f, 2.0f, 4.0f },
    { 2.0f, 2.0f, 4.0f },
    { 2.0f, 2.0f, 4.0f },
    { 2.0f, 2.0f, 4.0f },
    { 2.0f, 2.0f, 4.0f },
    { 2.0f, 2.0f, 4.0f },
};

/** @brief Per-class AI turn-rate priority scalar. Original: wingmen_aiPriorityScalar_6002E8. */
float wingmen_aiPriorityScalar_6002E8[8] =
{
    16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f, 16.0f
};

/* ================================================================== */
/*  HOB model-name literals                                            */
/* ================================================================== */

const char wingmen_hobKey_XWing_60036C[7]   = "wmxwng";
const char wingmen_hobKey_YWing_600374[7]   = "wmywng";
const char wingmen_hobKey_AWing_60037C[7]   = "wmawng";
const char wingmen_hobKey_VWing_600384[7]   = "wmvwng";
const char wingmen_hobKey_Speeder_60038C[7] = "wmspdr";
const char wingmen_hobKey_Falcon_600394[7]  = "wmfalc";
const char wingmen_hobKey_Tie_60039C[4]     = "tie";
const char wingmen_hobKey_T16_6003A0[4]     = "t16";

/* ================================================================== */
/*  Part-name / muzzle-anchor-name literals                            */
/* ================================================================== */

const char wingmen_anchorName_DeathZb_600428[3]        = "zb";
const char wingmen_partName_WingRotA_60042C[9]         = "wngrot_a";
const char wingmen_partName_WingRotB_600438[9]         = "wngrot_b";
const char wingmen_anchorName_XWingA0_600444[2]        = "a";
const char wingmen_anchorName_XWingA1_600448[2]        = "a";
const char wingmen_anchorName_XWingB0_60044C[2]        = "b";
const char wingmen_anchorName_XWingB1_600450[2]        = "b";
const char wingmen_anchorName_XWingSecondary_600454[5] = "scnd";
const char wingmen_anchorName_YWingA0_60045C[2]        = "a";
const char wingmen_anchorName_YWingA1_600460[2]        = "a";
const char wingmen_anchorName_YWingSecondary_600464[5] = "scnd";
const char wingmen_anchorName_YWingBomb_60046C[3]      = "zb";
const char wingmen_anchorName_AWingA_600470[2]         = "a";
const char wingmen_anchorName_AWingB_600474[2]         = "b";
const char wingmen_anchorName_VWingAb0_600478[4]       = "a_b";
const char wingmen_anchorName_VWingAb1_60047C[4]       = "a_b";
const char wingmen_anchorName_SpeederAb0_600480[3]     = "ab";
const char wingmen_anchorName_SpeederAb1_600484[3]     = "ab";
const char wingmen_anchorName_FalconAb_600488[4]       = "a_b";
const char wingmen_anchorName_FalconCd_60048C[4]       = "c_d";
const char wingmen_anchorName_T16Ab0_600490[4]         = "a_b";
const char wingmen_anchorName_T16Ab1_600494[4]         = "a_b";

/** @brief Forward (+Z) axis constant. Original: wingmen_forwardAxis_600498. */
math_vec3 wingmen_forwardAxis_600498 = { 0.0f, 0.0f, 1.0f };

/* ================================================================== */
/*  Assertion source-file + condition-message constants                */
/* ================================================================== */

char WINGMEN_C_600308[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Wingmen.c";
char WINGMEN_C_6003A4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Wingmen.c";
char WINGMEN_C_6003E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Wingmen.c";

char SIZEOF_WINGMAN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600338[] =
    "sizeof(WINGMAN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
char WMAN_INST_NEQ_NULL_6003D4[] = "wman->inst != NULL";
char SPLINE_NEQ_NULL_600418[]    = "Spline != NULL";
