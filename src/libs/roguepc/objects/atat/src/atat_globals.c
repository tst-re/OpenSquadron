/**
 * @file atat_globals.c
 * @brief atat.lib-owned data: the module-wide AT-AT tuning constants
 *        (atat_ModuleProps), the neck/head/turret bone + anchor name literals,
 *        the animation resource paths, and the assertion source-file +
 *        condition-message constants.
 *
 * Faithful 1:1 port of ATAT.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\ATAT.c). The atat_ModuleProps blob is
 * byte-exact from the shipped EXE .rdata at 0x5FC6A0. Short anchor/bone name
 * literals and empty-in-export condition texts are reconstructed from the
 * symbol names + the byte gaps between adjacent data items in the export.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/atat_internal.h"

/* ================================================================== */
/*  Module-wide tuning constants (byte-exact from .rdata 0x5FC6A0)    */
/* ================================================================== */

/** @brief AT-AT module constants. Original: atat_ModuleProps_5FC6A0. */
struct atat_module_props atat_ModuleProps_5FC6A0 =
{
    { 22.0f, 22.0f },
    { 0.0f, 0.0f, 1.0f },
    { 0, 0, 0, 0 },
    { 3.0f, 3.0f, 3.0f },
    { 0, 0, 0, 0 },
    {
        0.13899999856948853f,
        0.20200000703334808f,
        0.3779999911785126f,
        0.44699999690055847f,
        0.6320000290870667f,
        0.7120000123977661f,
        0.8809999823570251f,
        0.9539999961853027f,
        2.0f,
        0.0f
    },
    { 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u },
    { "llft", "llrt", "rlrt", "rlft", "llfb", "llrb", "rlrb", "rlfb", NULL }
};

/* ================================================================== */
/*  HOB model / bone / anchor name literals                           */
/*  (short strings reconstructed from symbol names + export byte      */
/*   gaps; single-letter turret anchors match the AT-ST 'a'/'b' pair) */
/* ================================================================== */

char       ATAT_5FC7C0[5]  = "atat";
const char asc_5FC7BC[2]   = "-";
char       JOINT_4_5FC80C[8] = "joint_4";
char       HEAD_5FC860[5]  = "head";
char       JOINT_4_5FC8B4[8] = "joint_4";
char       HEAD_5FC908[5]  = "head";
const char JOINT_4_5FCB70[8] = "joint_4";
char       SB_5FCB78[3]    = "sb";
char       BODY_5FCB7C[5]  = "body";
char       HEAD_5FCB84[5]  = "head";
char       NECK_5FCB8C[5]  = "neck";
const char JOINT_4_5FCB94[8] = "joint_4";
char       aA_5FCBE8[2]    = "a";
char       aB_8[2]         = "b";
char       aA_5[2]         = "a";
char       SB_5FCC94[3]    = "sb";
char       SH_5FCC98[3]    = "sh";
char       SB_5FCC9C[3]    = "sb";
char       SH_5FCCA0[3]    = "sh";
char       SH_5FCCA4[3]    = "sh";
char       SB_5FCCA8[3]    = "sb";

/* ================================================================== */
/*  Animation resource path literals                                  */
/* ================================================================== */

char IMP_STUFF_ATAT_WALK_PATH_5FC99C[] = "imp_stuff/atat_walk";
char IMP_STUFF_ATAT_DIE_PATH_5FCA0C[]  = "imp_stuff/atat_die";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (empty-in-export condition texts reconstructed from symbol names) */
/* ================================================================== */

const char ATAT_C_5FC75C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char SIZEOF_ATAT_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FC78C[] =
    "sizeof(atat_object_vars) <= OBJ_UMEM_SMALL_SIZE";
const char ATAT_C_5FC7C8[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_INST_NEQ_NULL_5FC7F8[]                      = "atat->inst != NULL";
const char ATAT_C_5FC814[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_NODE_NECK_NEQ_NULL_5FC844[]                 = "atat->tnode_Neck != NULL";
const char ATAT_C_5FC868[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_NODE_HEAD_NEQ_NULL_5FC898[]                 = "atat->tnode_Head != NULL";
const char ATAT_C_5FC8BC[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_NODE_NECK_NEQ_NULL_5FC8EC[]                 = "atat->tnode_Neck != NULL";
const char ATAT_C_5FC910[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_NODE_HEAD_NEQ_NULL_5FC940[]                 = "atat->tnode_Head != NULL";
const char ATAT_C_5FC95C[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char SPLINE_NEQ_NULL_5FC98C[]                         = "Spline != NULL";
const char ATAT_C_5FC9B0[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_ANIMATION_DATA_ANIM_TYPE_WALK_NEQ_NULL_5FC9E0[] = "atat->AnimationData[ANIM_TYPE_WALK] != NULL";
const char ATAT_C_5FCA20[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_ANIMATION_DATA_ANIM_TYPE_DIE_NEQ_NULL_5FCA50[] = "atat->AnimationData[ANIM_TYPE_DIE] != NULL";
const char ATAT_C_5FCA7C[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FCAAC[]   = "atat->AnimationObjectHandle != 0";
const char ATAT_C_5FCAD0[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_ANIMATION_HANDLE_NEQ_ZERO_5FCB00[]          = "atat->AnimationHandle != 0";
const char ATAT_C_5FCB1C[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_L3DPARAM_SPLINE_SPEED_NEQ_ZERO_5FCB4C[]     = "atat->l3dParam->SplineSpeed != 0.0f";
const char ATAT_C_5FCB9C[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_TRACKING_SPEED_GT_ZEO_5FCBCC[]              = "atat->TrackingSpeed > 0.0f";
const char ATAT_C_5FCBF4[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_ANIMATION_OBJECT_HANDLE_NEQ_ZERO_5FCC24[]   = "atat->AnimationObjectHandle != 0";
const char ATAT_C_5FCC48[]                                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";
const char ATAT_ANIMATION_HANDLE_NEQ_ZERO_5FCC78[]          = "atat->AnimationHandle != 0";
