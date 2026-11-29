/**
 * @file attackCraft_globals.c
 * @brief attackCraft.lib-owned data: instance render-params blobs, the local
 *        forward-axis sentinel, per-subtype AI-behaviour params, per-subtype
 *        anchor + turret-geometry blocks, the (runtime-populated) per-subtype
 *        shadow-parameter table, the HOB anchor name literals, model names,
 *        and the assertion source-file + condition-message strings.
 *
 * Faithful 1:1 port of AttackCraft.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\AttackCraft.c). Numeric tables are
 * byte-exact from the shipped EXE .rdata. Empty-in-export condition-message
 * texts are reconstructed from the symbol names.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/attackCraft_internal.h"

/* ================================================================== */
/*  Instance render params + tuning tables (byte-exact from .rdata)   */
/* ================================================================== */

/** @brief Static-model instance render params. Original: acraft_RenderParamsStatic_5FD838. */
struct acraft_render_params acraft_RenderParamsStatic_5FD838 = { 8.0f, 0.0f };

/** @brief Animated-model instance render params. Original: acraft_RenderParamsAnim_5FD840. */
struct acraft_render_params acraft_RenderParamsAnim_5FD840 = { 8.0f, 16.0f };

/** @brief Local forward axis sentinel. Original: attackCraft_AxisZSentinel_5FD848. */
math_vec3 attackCraft_AxisZSentinel_5FD848 = { 0.0f, 0.0f, 1.0f };

/** @brief Per-subtype AI fire behaviour params. Original: acraft_SubtypeAiBehaviorParams_5FD858. */
struct acraft_subtype_aibehavior_params acraft_SubtypeAiBehaviorParams_5FD858[2] =
{
    { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, 10.0f, 10.0f },
    { { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, 10.0f, 10.0f }
};

/** @brief Per-subtype anchor names + turret geometry. Original: acraft_SubtypeBlocks_5FD898. */
struct acraft_subtype_block acraft_SubtypeBlocks_5FD898[2] =
{
    {
        { NULL, "top_trn" },
        { "brrl_trn", "rohr_trn" },
        { NULL, NULL },
        {
            { { 0.0f, 5.304289817810059f, -8.105520248413086f }, { 0.0f, 5.029240131378174f, 8.632129669189453f } },
            { 0.0f, 180.0f },
            { 0.0f, 135.0f },
            { 0.0f, -135.0f },
            { 45.0f, 60.0f },
            { 0.0f, 0.0f },
            { 0.5f, -1.0f }
        }
    },
    {
        { NULL, NULL },
        { "gun_2", "gun_1" },
        { NULL, NULL },
        {
            { { 6.770259857177734f, 27.58989906311035f, 14.870599746704102f }, { -6.770259857177734f, 27.58989906311035f, 14.870599746704102f } },
            { 0.0f, 0.0f },
            { 0.0f, 0.0f },
            { 0.0f, 0.0f },
            { 20.0f, 20.0f },
            { -70.0f, -70.0f },
            { 2.0f, 2.0f }
        }
    }
};

/**
 * @brief Per-subtype shadow parameters. Original: acraft_ShadowParams_64C3B8
 *  (.bss: not loaded from the file, so zero at start). Nothing in the binary
 *  writes it; attackCraft_HandleMessage_495570 only reads it, so assault boats
 *  and skimmers get a zero-size shadow (dims 0, fade height 0). The 0xFFFFFFFF
 *  in the data export is the artefact for data past the on-disk .data size.
 */
struct acraft_shadow_params acraft_ShadowParams_64C3B8[2];

/* ================================================================== */
/*  HOB anchor name literals + model names                            */
/* ================================================================== */

char attackCraft_AnchorWk1A_5FDA6C[4]    = "wk1";
char attackCraft_AnchorWk1B_5FDA70[4]    = "wk1";
char attackCraft_AnchorHullA_5FDB18[4]   = "b_c";
char attackCraft_AnchorHullB_5FDB1C[4]   = "b_c";
char attackCraft_AnchorAftGun_5FDB20[4]  = "a";
char attackCraft_AnchorSkimmerA_5FDB24[4] = "a";
char attackCraft_AnchorSkimmerB_5FDB28[4] = "b";

const char ASSAULT_BOAT_5FD9C0[] = "assault_boat";
const char WAVESKIMMER_5FD9D0[]  = "waveskimmer";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

const char ATTAC_CRAFT_C_5FD988[]  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";
const char a_5FD9BC[]              = "0";
const char ATTAC_CRAFT_C_5FD9DC[]  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";
const char ACRAFT_INST_NEQ_NULL_5FDA10[] = "acraft->inst != NULL";
const char ATTAC_CRAFT_C_5FDA28[]  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";
const char SPLINE_NEQ_NULL_5FDA5C[] = "Spline != NULL";
const char ATTAC_CRAFT_C_5FDA74[]  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";
const char ACRAFT_MOVE_SPEED_GT_ZERO_5FDAA8[] = "acraft->MoveSpeed > 0.0f";
const char ATTAC_CRAFT_C_5FDAC4[]  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";
const char ACRAFT_TRACKING_SPEED_GT_ZERO_5FDAF8[] = "acraft->TrackingSpeed > 0.0f";
