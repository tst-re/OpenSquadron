/**
 * @file gunTurret_globals.c
 * @brief gunTurret.lib-owned data: the local forward axis, projectile spawn
 *        offset, per-variant pitch lead-offsets + pitch-limit pairs, HOB
 *        model-name + part-name literals, anchor-name strings, and assertion
 *        source-file + condition constants.
 *
 * Faithful 1:1 port of GunTurret.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\GunTurret.c). Numeric tables are
 * byte-exact from the shipped EXE .rdata at the labelled virtual addresses.
 * Model / part-name literals are recovered from the .rdata; assertion-condition
 * texts (empty in the pseudocode export) are reconstructed from the symbol names.
 *
 * The anchor-name slots in .rdata store a pointer to a single "a" character
 * literal (&unk_625F61); ported here as a shared 1-char string.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/gunTurret_internal.h"

/* ================================================================== */
/*  Numeric tables (byte-exact from .rdata)                           */
/* ================================================================== */

/** @brief Model-space +Z forward reference axis. Original: gturret_forward_axis_local_5FE1D8. */
math_vec3 gturret_forward_axis_local_5FE1D8 = { 0.0f, 0.0f, 1.0f };

/** @brief Projectile model-scale / spawn offset. Original: gturret_projectile_spawn_offset_5FE1E8. */
math_vec3 gturret_projectile_spawn_offset_5FE1E8 = { 2.0f, 2.0f, 4.0f };

/** @brief Per-variant pitch lead-offset (indexed by variantId). Original: gturret_pitch_lead_offsets_5FE1F8. */
float gturret_pitch_lead_offsets_5FE1F8[5] = { 18.0f, 18.40530014038086f, 20.5f, 19.0f, 22.0f };

/** @brief Per-variant pitch-range clamp pairs (maxDownDeg / negMaxUpDeg). Original: gturret_pitch_limits_5FE210. */
struct gturret_pitch_limit_pair gturret_pitch_limits_5FE210[5] = {
    { 45.0f,  0.0f },
    { 45.0f,  0.0f },
    { 45.0f, -20.0f },
    {  5.0f,  -5.0f },
    { 45.0f, -45.0f },
};

/* ================================================================== */
/*  Anchor-name strings                                               */
/* ================================================================== */

/*
 * These are INLINE 4-byte char arrays in .data, not pointers. The decompiler renders
 * each slot's first dword as an address and prints `= &unk_625F61`, which
 * is the documented pointer-bytes-instead-of-table artefact: 0x625F61 is
 * just the little-endian reading of the bytes 61 5F 62 00 that live AT the
 * symbol's own address. Following that phantom pointer lands in the middle
 * of an unrelated binary table, on a NUL -- i.e. the empty string.
 *
 * Verified against the shipped image (.data raw at 0x5FE4F8):
 *
 *   61 5F 62 00  61 5F 62 00  61 00 00 00  61 5F 62 00  ...
 *   "a_b"        "a_b"        "a"          "a_b"
 *
 * so every anchor is "a_b" except rtur (0x5FE500), which really is "a".
 * The previous transcription made all eight point at a shared "a", so
 * object_GetAnchorTransform_471F3F never matched, left its caller's
 * math_pose untouched, and the turret fed uninitialised stack
 * (0xCCCCCCCC) into ai_TestForwardLineForFactionHit_403509 as a ray --
 * hanging world_RaycastHeightmap_4C9973's unbounded DDA marcher.
 */
char gturret_anchor_default_left_5FE4F8[4]       = "a_b";
char gturret_anchor_default_right_5FE4FC[4]      = "a_b";
char gturret_anchor_rtur_5FE500[4]               = "a";
char gturret_anchor_imtu_left_5FE504[4]          = "a_b";
char gturret_anchor_imtu_right_5FE508[4]         = "a_b";
char gturret_anchor_bttu_default_left_5FE50C[4]  = "a_b";
char gturret_anchor_bttu_default_right_5FE510[4] = "a_b";
char gturret_anchor_bttu_active_left_5FE514[4]   = "a_b";
char gturret_anchor_bttu_active_right_5FE518[4]  = "a_b";

/* ================================================================== */
/*  HOB model-name + part-name literals                               */
/* ================================================================== */

const char I_GTU_HI_5FE2A0[]     = "i_gtu_hi";
const char I_GTU_HI_DST_5FE2AC[] = "i_gtu_hi_dst";
const char I_MTU_HI_5FE2BC[]     = "i_mtu_hi";
const char I_GTU_HI_DST_5FE2C8[] = "i_gtu_hi_dst";
const char MEGATURRET_5FE2D8[]   = "megaturret";
const char MEGATURDST_5FE2E4[]   = "megaturdst";
const char R_TUR_HI_5FE2F0[]     = "r_tur_hi";
const char R_TUR_DST_5FE2FC[]    = "r_tur_dst";
const char B_TTU_HI_5FE308[]     = "b_ttu_hi";
const char B_TTU_DST_5FE314[]    = "b_ttu_dst";
const char TOP_TRAN_5FE36C[]     = "top_tran";
const char BARREL_T_5FE378[]     = "barrel_t";
const char ROHR_TRA_5FE384[]     = "rohr_tra";
const char TOP_TRAN_5FE390[]     = "top_tran";
const char BARREL_T_5FE39C[]     = "barrel_t";
const char BARRELS_5FE3A8[]      = "barrels";
const char MEGATURDST_5FE51C[]   = "megaturdst";
const char R_TUR_DST_5FE528[]    = "r_tur_dst";
const char B_TTU_DST_5FE534[]    = "b_ttu_dst";
const char I_GTU_HI_DST_5FE540[] = "i_gtu_hi_dst";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (condition texts reconstructed from symbol names)                 */
/* ================================================================== */

const char GUN_TURRET_C_5FE238[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char SIZEOF_GTURRET_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FE26C[] =
    "sizeof(gturret_object_vars) <= OBJ_UMEM_SMALL_SIZE";
const char GUN_TURRET_C_5FE320[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char TURRET_INST_NEQ_NULL_5FE354[]          = "turret->inst != NULL";
const char GUN_TURRET_C_5FE3B0[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char TURRET_TNODE_BODY_NEQ_NULL_5FE3E4[]    = "turret->tnode_Body != NULL";
const char GUN_TURRET_C_5FE400[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char TURRET_TNODE_GUNS_NEQ_NULL_5FE434[]    = "turret->tnode_Guns != NULL";
const char GUN_TURRET_C_5FE450[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char TURRET_TNODE_BARRELS_NEQ_NULL_5FE484[] = "turret->tnode_Barrels != NULL";
const char GUN_TURRET_C_5FE4A4[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char TURRET_TRACKINGSPEED_LT_ZERO_5FE4D8[]  = "turret->TrackingSpeed > 0.0f";
const char GUN_TURRET_C_5FE550[]                  = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
const char TURRET_INST_5FE584[]                   = "turret->inst";
