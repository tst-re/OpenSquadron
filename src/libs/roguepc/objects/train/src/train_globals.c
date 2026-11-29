/**
 * @file train_globals.c
 * @brief train.lib-owned data: the instance render-params blob, the local
 *        forward-axis sentinel, per-variant shadow config, per-variant anchor
 *        spread table, per-variant anchor/aim/recoil config (with model +
 *        anchor name literals), the per-side taunt-speech timestamps, and the
 *        assertion source-file + condition-message strings.
 *
 * Faithful 1:1 port of Train.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Train.c). Numeric tables are
 * byte-exact from the shipped EXE .rdata (int fields that hold float bit
 * patterns are preserved as their exact integer values). Empty-in-export
 * strings are reconstructed from the symbol names.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/train_internal.h"

/* ================================================================== */
/*  Render params + tuning tables (byte-exact from .rdata)            */
/* ================================================================== */

/** @brief Train instance LOD depths. Original: train_LodDepths_5FF908 = {8.0, 20.0}. */
float train_LodDepths_5FF908[2] = { 8.0f, 20.0f };

/** @brief Train local forward axis. Original: train_ForwardAxisSentinel_5FF910. */
math_vec3 train_ForwardAxisSentinel_5FF910 = { 0.0f, 0.0f, 1.0f };

/** @brief Per-variant shadow config. Original: train_ShadowConfig_5FF920.
 */
struct train_shadow_config train_ShadowConfig_5FF920[5] =
{
    { 7.0f, 1.0f, 8.1999998f, 2.5f, 0.0f, 0.85000002f, 11u, 0 },
    { 7.0f, 1.0f, 8.1999998f, 2.5f, 0.0f, 0.85000002f, 11u, 0 },
    { 7.0f, 1.0f, 8.1999998f, 2.5f, 0.0f, 0.85000002f, 11u, 0 },
    { 7.0f, 1.0f, 8.1999998f, 2.5f, 0.0f, 0.85000002f, 11u, 0 },
    { 7.0f, 1.0f, 8.1999998f, 2.5f, 0.0f, 0.85000002f, 11u, 0 }
};

/** @brief Per-variant anchor spread (3 muzzle-spread vec3 + 1 aim-limit vec3).
 *  Original: train_AnchorSpread_5FF9B0. */
math_vec3 train_AnchorSpread_5FF9B0[5][4] =
{
    {
        { 1.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f },
        { 10.0f, 10.0f, 5.0f }
    },
    {
        { 1.5f, 1.5f, 1.5f },
        { 1.5f, 1.5f, 1.5f },
        { 1.0f, 1.0f, 1.0f },
        { 10.0f, 10.0f, 10.0f }
    },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }
};

/** @brief Per-variant anchor / aim / recoil config. Original: train_VariantConfig_5FFAA0. */
struct train_variant_config train_VariantConfig_5FFAA0[5] =
{
    {
        { NULL, NULL, NULL },
        { "tp_trn", "tp_trn_2", NULL },
        { "br_trn", "br_trn_2", NULL },
        { { 0.0f, 2.2f, -0.98500001f }, { 0.0f, 0.40000001f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 180.0f, 20.0f, 0.0f },
        { 0.0f, -10.0f, 0.0f },
        { 1.2f, 0.5f, 0.0f }
    },
    {
        { "tp_trn", "tp_trn_2", "tp_trn_3" },
        { "br_trn", "br_trn_2", "arm_trn" },
        { NULL, NULL, NULL },
        {
            { 0.0f, 2.8499999f, -4.5359998f },
            { 0.0f, 2.8499999f, 4.5359998f },
            { 0.0f, 3.8f, 0.0f }
        },
        { 0.0f, 180.0f, 180.0f },
        { 120.0f, 120.0f, 181.0f },
        { -120.0f, -120.0f, -181.0f },
        { 45.0f, 45.0f, 45.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.80000001f, -0.80000001f, 0.0f }
    },
    {
        { NULL, NULL, NULL },
        { NULL, NULL, NULL },
        { NULL, NULL, NULL },
        { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f }
    },
    {
        { NULL, NULL, NULL },
        { NULL, NULL, NULL },
        { NULL, NULL, NULL },
        { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f }
    },
    {
        { NULL, NULL, NULL },
        { NULL, NULL, NULL },
        { NULL, NULL, NULL },
        { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f }
    }
};

/* ================================================================== */
/*  Per-side taunt-speech timestamps (uninitialised .data)            */
/*  Reset to 0.0 by train_OnAiAttached at attach time before first    */
/*  use, so the shipped seed value is never observed.                 */
/* ================================================================== */

/** @brief Last rebel-side hit-callout timestamp. Original: train_RebelLastSpeechTime_64C3F8. */
float train_RebelLastSpeechTime_64C3F8 = 0.0f;

/** @brief Last imperial-side hit-callout timestamp. Original: train_ImpLastSpeechTime_64C3FC. */
float train_ImpLastSpeechTime_64C3FC = 0.0f;

/* ================================================================== */
/*  Model / anchor / animation name literals                          */
/* ================================================================== */

const char TR_ENGINE_5FFE6C[]    = "tr_engine";
const char TR_DEFENSE_5FFE78[]   = "tr_defense";
const char TR_CONTAINER_5FFE84[] = "tr_container";
const char R_TR_ENGINE_5FFE94[]  = "r_tr_engine";
const char R_TR_CARGO_5FFEA0[]   = "r_tr_cargo";

/* Empty-in-export; reconstructed from symbol names. */
const char R_TR_DST_600230[]     = "r_tr_dst";
const char TR_DESTRO_60023C[]    = "tr_destro";
const char IMP_STUFF_TRAINHATCH_PATH_5FFEF0[] = "imp_stuff/trainhatch";
const char TRN_ENG_TOPMAIN_5FFF08[]           = "trn_eng_topmain";

/* Anchor-name literals (empty-in-export ones reconstructed from usage). */
char aA_10[4] = "a";
char aB_11[4] = "b";
char aC_0[4]  = "c";
const char aA_11[] = "a";
const char aB_12[] = "b";
const char aA_12[] = "a";
const char aB_13[] = "b";
char aC_1[4]  = "c";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (empty in the EXE export; reconstructed from the symbol names)     */
/* ================================================================== */

const char TRAIN_C_5FFDD4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char SIZEOF_TRAIN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FFE04[] =
    "sizeof(train_object_vars) <= OBJ_UMEM_SMALL_SIZE";
const char TRAIN_C_5FFE38[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char a0_2[]           = "0";
const char TRAIN_C_5FFEAC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char TRAIN_INST_NEQ_NULL_5FFEDC[] = "train->inst != NULL";
const char TRAIN_C_5FFF18[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char TRAIN_HATCHANIMID_NEQ_TEX_ANIM_ERROR_5FFF48[] = "train->HatchAnimID != TEX_ANIM_ERROR";
const char TRAIN_C_5FFF70[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char SPLINE_NEQ_NULL_5FFFA0[] = "Spline != NULL";
const char TRAIN_C_5FFFB0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char USER_MOVESPEED_GT_ZERO_5FFFE0[] = "user->MoveSpeed > 0.0f";
const char TRAIN_C_5FFFF8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char USER_TRACKINGSPEED_GT_ZERO_600028[] = "user->TrackingSpeed > 0.0f";
const char TRAIN_C_600044[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char USER_TRACKINGSPEED_GT_ZERO_600074[] = "user->TrackingSpeed > 0.0f";
const char TRAIN_C_6000B0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char TRAIN_L3DPARAM_NUM_LNK_COACHLINKS_LTEQ_ONE_6000E0[] = "train->l3dParam->num_lnk_CoachLinks <= 1";
const char TRAIN_C_60010C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char P_NUM_LNK_COACHLINKS_LTEQ_ONE_60013C[] = "p->num_lnk_CoachLinks <= 1";
const char TRAIN_C_600158[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char LNK_CAT_EQ_L3D_CAT_TYPE_GEOMETRY_600188[] = "lnk->Cat == L3D_CAT_TYPE_GEOMETRY";
const char TRAIN_C_6001AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char TRAIN_LINKID_I_NEQ_NODE_NIL_6001DC[] = "train->LinkID[i] != NODE_NIL";
const char TRAIN_C_6001FC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char a0_3[]           = "0";
const char TRAIN_C_600248[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
const char TRAIN_INST_600278[] = "train->inst";
