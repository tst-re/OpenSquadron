/**
 * @file atst_globals.c
 * @brief atst.lib-owned data: the module-wide AT-ST tuning constants
 *        (atst_ModuleProps), the chin-blaster muzzle anchor names, the HOB
 *        model / bone name literals, the animation resource paths, and the
 *        assertion source-file + condition-message constants.
 *
 * Faithful 1:1 port of ATST.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\ATST.c). The atst_ModuleProps blob is
 * byte-exact from the shipped EXE .rdata at 0x5FD248; the strings match the
 * shipped .rdata text.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/atst_internal.h"

/* ================================================================== */
/*  Module-wide tuning constants (byte-exact from .rdata 0x5FD248)    */
/* ================================================================== */

/** @brief AT-ST module constants. Original: atst_ModuleProps_5FD248. */
struct atst_module_props atst_ModuleProps_5FD248 =
{
    { 8.0f, 22.0f, 22.0f },
    { 0, 0, 0, 0 },
    { 0.0f, 0.0f, 1.0f },
    { 0, 0, 0, 0 },
    { 0.5f, 0.5f, 0.8999999761581421f },
    { 0, 0, 0, 0 },
    { 0.01759999990463257f, 0.1599999964237213f, 0.5450000166893005f, 0.625f, 2.0f },
    { 0u, 1u, 0u, 1u },
    { 0.01600000075995922f, 2.0f },
    { 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u },
    { 0.020999999716877937f, 0.07000000029802322f, 0.25f, 2.0f },
    { 0u, 1u, 0u, 0u }
};

/* ================================================================== */
/*  Chin-blaster muzzle anchor names                                  */
/* ================================================================== */

/** @brief First muzzle anchor bone name. Original: atst_AnchorMuzzleA_5FD744. */
const char atst_AnchorMuzzleA_5FD744[2] = "a";
/** @brief Second muzzle anchor bone name. Original: atst_AnchorMuzzleB_5FD748. */
const char atst_AnchorMuzzleB_5FD748[2] = "b";

/* ================================================================== */
/*  HOB model / bone name literals                                    */
/* ================================================================== */

char       ATST_5FD318[5]     = "atst";
const char ATSTDEST_5FD320[]  = "atstdest";
const char asc_5FD314[]       = "-";
char       ATST_HED_5FD370[]  = "atst_hed";
char       ATST_CHN_5FD3C8[]  = "atst_chn";
char       ATSTDEST_5FD74C[]  = "atstdest";

/* ================================================================== */
/*  Animation resource path literals                                  */
/* ================================================================== */

char IMP_STUFF_ATST_WALK_PATH_5FD460[]  = "imp_stuff/atst_walk";
char IMP_STUFF_ATST_START_PATH_5FD4D0[] = "imp_stuff/atst_start";
char IMP_STUFF_ATST_STOP_PATH_5FD548[]  = "imp_stuff/atst_stop";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (texts as in the shipped .rdata)                                  */
/* ================================================================== */

const char ATST_C_5FD2B4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char SIZEOF_ATST_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FD2E4[] =
    "sizeof(ATST_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
const char ATST_C_5FD32C[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_INST_NEQ_NULL_5FD35C[]                        = "atst->inst != NULL";
const char ATST_C_5FD37C[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_TNODE_BODY_NEQ_NULL_5FD3AC[]                  = "atst->tnode_Body != NULL";
const char ATST_C_5FD3D4[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_TNODE_GUNS_NEQ_NULL_5FD404[]                  = "atst->tnode_Guns != NULL";
const char ATST_C_5FD420[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char SPLINE_NEQ_NULL_5FD450[]                           = "Spline != NULL";
const char ATST_C_5FD474[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONDATA_ANIM_TYPE_WALK_NEQ_NULL_5FD4A4[]  = "atst->AnimationData[ANIM_TYPE_WALK] != NULL";
const char ATST_C_5FD4E8[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONDATA_ANIM_TYPE_START__NEQ_NULL_5FD518[] = "atst->AnimationData[ANIM_TYPE_START] != NULL";
const char ATST_C_5FD55C[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONDATA_ANIM_TYPE_STOP_NEQ_NULL_5FD58C[]  = "atst->AnimationData[ANIM_TYPE_STOP] != NULL";
const char ATST_C_5FD5B8[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONOBJECTHANDLE_NEQ_ZERO_5FD5E8[]       = "atst->AnimationObjectHandle != 0";
const char ATST_C_5FD60C[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONHANDLE_NEQ_ZERO_5FD63C[]             = "atst->AnimationHandle != 0";
const char ATST_C_5FD658[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_L3DPARAM_SPLINESPEED_NEQ_ZERO_5FD688[]        = "atst->l3dParam->SplineSpeed != 0.0f";
const char ATST_C_5FD6AC[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char EV_KIND_SPEED_NOW_NEQ_ZERO_5FD6DC[]                = "ev->Kind.Speed.Now != 0.0f";
const char ATST_C_5FD6F8[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_TRACKINGSPEED_GT_ZERO_5FD728[]                = "atst->TrackingSpeed > 0.0f";
const char ATST_C_5FD758[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_INST_5FD788[]                                 = "atst->inst";
const char ATST_C_5FD794[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONOBJECTHANDLE_NEQ_ZERO_5FD7C4[]       = "atst->AnimationObjectHandle != 0";
const char ATST_C_5FD7E8[]                                    = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";
const char ATST_ANIMATIONHANDLE_NEQ_ZERO_5FD818[]             = "atst->AnimationHandle != 0";
