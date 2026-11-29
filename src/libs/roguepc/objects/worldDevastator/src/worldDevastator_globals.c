/**
 * @file worldDevastator_globals.c
 * @brief worldDevastator.lib-owned data: the 5-entry per-turret tuning-constant
 *        table, the one-time texture-anim latch, the turret muzzle-anchor name
 *        literals, the model / asset / material keys, and the assertion source-
 *        file + condition-message constants.
 *
 * Faithful 1:1 port of WorldDevastator.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\WorldDevastator.c). The
 * worldDevastator_turretParams table is byte-exact from the shipped EXE .rdata
 * at 0x6004A8. Short model / anchor / material keys and empty-in-export
 * condition texts are reconstructed from the symbol names + the byte gaps
 * between adjacent data items in the export.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/worldDevastator_internal.h"

/* ================================================================== */
/*  Per-turret tuning constants (byte-exact from .rdata 0x6004A8)     */
/* ================================================================== */

/** @brief 5-entry turret parameter table. Original: worldDevastator_turretParams_6004A8. */
struct worldDevastator_turretParams worldDevastator_turretParams_6004A8[5] =
{
    { "top_tran", "barrel_t", "rohr_tra", { 0.06456699967384338f, 7.998050212860107f, -0.19370000064373016f },
      { 1.0f, 1.0f, 1.0f }, 10.0f, -181.0f, 181.0f, 0.0f, 60.0f, -2.0f },
    { "top_tran", "barrel_t", "rohr_tra", { 1.7456300258636475f, 6.633769989013672f, 0.0f },
      { 1.0f, 1.0f, 1.0f }, 10.0f, -181.0f, 181.0f, -10.0f, 181.0f, -2.0f },
    { "top_tran", "barrel_t", "rohr_tra", { 0.0f, 0.0f, 0.8025090098381042f },
      { 1.0f, 1.0f, 1.0f }, 10.0f, -25.0f, 25.0f, -7.0f, 7.0f, -2.0f },
    { "top_tran", "barrel_t", "rohr_tra", { -3.3082900047302246f, 13.687299728393555f, 0.0f },
      { 1.0f, 1.0f, 1.0f }, 10.0f, -181.0f, 181.0f, -20.0f, 70.0f, -2.0f },
    { "top_tran", "larm_tra", "rarm_tra", { -3.273789882659912f, 5.400090217590332f, 0.0f },
      { 1.0f, 1.0f, 1.0f }, 5.0f, -181.0f, 181.0f, 0.0f, 70.0f, 0.0f }
};

/** @brief One-time texture-anim install latch. Original: worldDevastator_LoadOnceLatch_64C400. */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
uint8_t worldDevastator_LoadOnceLatch_64C400 = 0;

/* ================================================================== */
/*  Turret muzzle-anchor name literals                                */
/* ================================================================== */

char worldDevastator_anchorTptPrimary_600B28[]   = "a_b";
char worldDevastator_anchorTptSecondary_600B2C[] = "a_b";
char worldDevastator_anchorSdhPrimary_600B30[]   = "a_b";
char worldDevastator_anchorSdhSecondary_600B34[] = "a_b";
char worldDevastator_anchorSptPrimary_600B38[]   = "a_b_c";
char worldDevastator_anchorSptSecondary_600B40[] = "a_b_c";
char worldDevastator_anchorBtg_600B48[]          = "a_b";
char worldDevastator_anchorBtmA_600B4C[4]        = "a_b";
char worldDevastator_anchorBtmB_600B50[4]        = "c_d";

/* ================================================================== */
/*  Model / asset / material keys (short names reconstructed)         */
/* ================================================================== */

const char WRLD_DVSTR_600774[] = "wrld_dvstr";
const char VACUUM_6007CC[]     = "vacuum";
const char VACUUM_6007D4[]     = "vacuum";
const char VACUUM_6007DC[]     = "vacuum";
const char VACUUM_6007E4[]     = "vacuum";
const char VACU0_600834[]      = "vacu0";
const char SHLD_600948[]       = "shld";
const char VACU0_6009A8[]      = "vacu0";
const char DEBRIS1_6009B0[]    = "debris1";
const char TPT_600A74[]        = "tpt";
const char BTG_600A78[]        = "btg";
const char SDH_600A7C[]        = "sdh";
const char SPT_600A80[]        = "spt";
const char BTM_600A84[]        = "btm";
const char SHLDGEN_600BC8[]    = "shldgen";
const char VORTEX_600C68[]     = "vortex";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/*  (empty-in-export condition texts reconstructed from symbol names) */
/* ================================================================== */

const char WORLD_DEVASTATOR_C_600688[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WDEV_VORTEXIDS_I_NEQ_NODE_NIL_6006C0[] = "wdev->VortexIDs[i] != NODE_NIL";
const char WORLD_DEVASTATOR_C_6006E0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char TMP_NEQ_NODE_NIL_600718[] = "tmp != NODE_NIL";
const char WORLD_DEVASTATOR_C_600730[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char OBJ_COMMON_NEQ_NULL_600768[] = "obj->data";
const char WORLD_DEVASTATOR_C_600780[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WDEV_INST_NEQ_NULL_6007B8[] = "wdev->inst != NULL";
const char WORLD_DEVASTATOR_C_6007EC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char SPLINE_NEQ_NULL_600824[] = "Spline != NULL";
const char WORLD_DEVASTATOR_C_60083C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WHICH_GTEQ_ZERO_AND_WHICH_LTEQ_3_600874[] = "which >= 0 && which <= 3";
const char WORLD_DEVASTATOR_C_600890[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char PARAM_DAMAGETILTTIME_GT_ZERO_6008C8[] = "param->DamageTiltTime > 0.0f";
const char WORLD_DEVASTATOR_C_6008E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WDEV_NUMCHILDREN_LT_MAX_CHILD_OBJECTS_600920[] = "wdev->NumChildren < MAX_CHILD_OBJECTS";
const char WORLD_DEVASTATOR_C_600950[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WDEV_GENERATORID_NEQ_NODE_NIL_600988[] = "wdev->GeneratorID != NODE_NIL";
const char WORLD_DEVASTATOR_C_6009B8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char DEBRIS_INST_NEQ_NULL_6009F0[] = "debris->inst != NULL";
const char WORLD_DEVASTATOR_C_600A08[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char SIZEOF_WDEV_GUN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600A40[] =
    "sizeof(WDEV_GUN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
const char WORLD_DEVASTATOR_C_600A88[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WGUN_INST_NEQ_NULL_600AC0[] = "wgun->inst != NULL";
const char WORLD_DEVASTATOR_C_600AD4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WGUN_TRACKINGSPEED_GT_ZERO_600B0C[] = "wgun->TrackingSpeed > 0.0f";
const char WORLD_DEVASTATOR_C_600B54[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char SIZEOF_WDEV_SHLD_GEN_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_600B8C[] =
    "sizeof(WDEV_SHLD_GEN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE";
const char WORLD_DEVASTATOR_C_600BD0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char WGEN_INST_NEQ_NULL_600C08[] = "wgen->inst != NULL";
const char WORLD_DEVASTATOR_C_600C1C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char OBJ_DATA_NEQ_NULL_600C54[] = "obj->data != NULL";
const char WORLD_DEVASTATOR_C_600C70[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
const char VORTEX_INST_NEQ_NULL_600CA8[] = "vortex->inst != NULL";


/* The sfxObj helpers (0x486C70 / 0x486CFE / 0x487627 / 0x4876B9) are defined
 * in soundBoxes/src/sfxObj.c, next to the handler they spawn. A duplicate
 * definition in this module would be able to win the link under /FORCE and
 * leave the real module inert. */
