/**
 * @file cockpit_globals.c
 * @brief cockpit.lib owned data: the .rdata constants read by the bodies, the
 *        per-craft position / scale / clip tables, the blink phase durations,
 *        the per-craft dashboard lamp lists, the lamp colours, the cockpit-pass
 *        clip planes, the active state and the damage-shake timer mirror.
 *
 * The nine per-craft lamp lists (cockpit_MeshEntries*) are NULL-name-terminated
 * cockpit_mesh_entry arrays; cockpit_MeshNameDispatch_5E9080 indexes them by
 * selected craft index (0..8).
 *
 * Original source file: cockpit.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/cockpit_internal.h"

/* ---- .rdata constants ------------------------------------------- */

/** @brief 0.0f, compare operand of every x87 sign test. Original: 0x5BF420. */
const float cockpit_FloatZero_5BF420 = 0.0f;

/** @brief Sway step 0.005f (0x3BA3D70A): collision kick and stickY gain. Original: 0x5BF424. */
const float cockpit_SwayStep_5BF424 = 0.005f;

/** @brief Lateral sway gain factor 1.3f (0x3FA66666) with controller event 16 held. Original: 0x5BF428. */
const float cockpit_SwayXGainBoost_5BF428 = 1.3f;

/** @brief Stick dead zone, double of 0.1f (0x3FB99999A0000000). Original: 0x5BF430. */
const double cockpit_StickDeadzone_5BF430 = (double)0.1f;

/**
 * @brief Lateral sway limit compared against fabs(swayOffset.x).
 *        Bit pattern 0x3F99999990000000 = 0x1.999999p-6 (0.024999999441206455):
 *        exactly half-way between the floats 0x3CCCCCCC (0.024999998f, the
 *        clamp value) and 0x3CCCCCCD (0.025f), so it is not a float value.
 *        Original: 0x5BF438.
 */
const double cockpit_SwayXLimit_5BF438 = 0x1.999999p-6;

/** @brief Vertical sway limit, double of 0.015f (0x3F8EB851E0000000). Original: 0x5BF440. */
const double cockpit_SwayYLimit_5BF440 = (double)0.015f;

/** @brief Return-to-centre step 0.00125f (0x3AA3D70A) per tick. Original: 0x5BF448. */
const float cockpit_SwayReturnStep_5BF448 = 0.00125f;

/** @brief 1.0f, fade-in alpha operand. Original: 0x5BF44C. */
const float cockpit_FloatOne_5BF44C = 1.0f;

/** @brief 255.0f, alpha scale. Original: 0x5BF450. */
const float cockpit_Float255_5BF450 = 255.0f;

/* ---- Per-craft geometry / clip tables --------------------------- */

/** @brief Per-craft eye offset before scaling (craft space; the Falcon has x != 0). Original: 0x5E8CD8. */
math_vec3 cockpit_PerCraftPositionBase_5E8CD8[9] =
{
    { 0.0f, 6.2399998f, 7.9000001f },
    { 0.0f, 1.2f, 3.9000001f },
    { 0.0f, 1.3f, 3.8f },
    { 0.0f, 1.5f, 3.0f },
    { 0.0f, 1.98f, 2.47f },
    { 13.25f, 0.5f, -1.36f },
    { 0.0f, 0.0f, 1.0f },
    { 0.0f, 3.5f, 0.69999999f },
    { 0.0f, 6.5100002f, 8.8000002f }
};

/** @brief Per-craft cockpit model resource key. Original: 0x5E8D48. */
char *cockpit_PerCraftAssetKey_5E8D48[9] =
{
    "c_xwg",
    "c_ywg",
    "c_awg",
    "c_vwg",
    "c_spdr",
    "c_fal",
    "c_tie",
    "c_t16",
    "c_kolsch"
};

/**
 * @brief Per-craft cockpit model uniform scale (also scales the eye offset).
 *        The zero dword at 0x5E8D94 after the table is alignment.
 *        Original: 0x5E8D70.
 */
float cockpit_PerCraftScale_5E8D70[9] =
{
    0.050000001f,
    0.1f,
    0.1388889f,
    0.13157895f,
    0.05882353f,
    0.07692308f,
    0.055555556f,
    0.071428575f,
    0.05882353f
};

/**
 * @brief Per-craft cockpit-pass near clip. The zero dword at 0x5E8E2C after the
 *        table is alignment. Original: 0x5E8E08.
 */
float cockpit_PerCraftNearClipBase_5E8E08[9] =
{
    0.1171875f, 0.1171875f, 0.1171875f, 0.1171875f, 0.1171875f,
    0.1171875f, 0.1171875f, 0.1171875f, 0.1171875f
};

/** @brief Per-craft cockpit-pass far clip. Original: 0x5E8E30. */
float cockpit_PerCraftFarClipBase_5E8E30[9] =
{
    39.0625f, 27.34375f, 27.34375f, 27.34375f, 31.25f,
    31.25f, 35.15625f, 27.34375f, 35.15625f
};

/** @brief Cockpit-pass near clip (written on RENDER, read by cockpit_GetClipPlanes_40E371). Original: 0x5E8E54. */
float cockpit_NearClip_5E8E54 = 0.1171875f;

/** @brief Cockpit-pass far clip (written on RENDER, read by cockpit_GetClipPlanes_40E371). Original: 0x5E8E58. */
float cockpit_FarClip_5E8E58 = 93.75f;

/**
 * @brief Lamp blink phase durations in seconds, [blinkPattern][phase]
 *        (phase 0 off, 1 fade-in, 2 on, 3 fade-out). Original: 0x5E8E60.
 */
float cockpit_SlotPhaseDurations_5E8E60[3][4] =
{
    { 1.0f, 0.1f, 0.5f, 0.2f },
    { 0.5f, 0.1f, 1.5f, 0.60000002f },
    { 1.5f, 0.1f, 0.2f, 0.2f }
};

/* ---- Per-craft dashboard lamp lists ----------------------------- */
/* name[5] picks the colour (r red, g yellow, w white); blinkPattern picks
 * the row of cockpit_SlotPhaseDurations_5E8E60. */

/** @brief X-wing lamp list. Original: 0x5E8E90. */
cockpit_mesh_entry cockpit_MeshEntriesXwing_5E8E90[7] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 1 }, { "ckpg2g", 2 }, { "ckpg2w", 1 }, { NULL, 0 }
};

/** @brief Y-wing lamp list. Original: 0x5E8EC8. */
cockpit_mesh_entry cockpit_MeshEntriesYwing_5E8EC8[7] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 1 }, { "ckpg3r", 2 }, { "ckpg2w", 1 }, { NULL, 0 }
};

/** @brief A-wing lamp list. Original: 0x5E8F00. */
cockpit_mesh_entry cockpit_MeshEntriesAwing_5E8F00[7] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 1 }, { "ckpg2g", 2 }, { "ckpg2w", 1 }, { NULL, 0 }
};

/** @brief V-wing lamp list. Original: 0x5E8F38. */
cockpit_mesh_entry cockpit_MeshEntriesVwing_5E8F38[7] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 1 }, { "ckpg2g", 1 }, { "ckpg3g", 0 }, { NULL, 0 }
};

/** @brief Snowspeeder lamp list. Original: 0x5E8F70. */
cockpit_mesh_entry cockpit_MeshEntriesSpeeder_5E8F70[6] =
{
    { "ckpg1r", 2 }, { "ckpg1w", 1 }, { "ckpg2r", 1 },
    { "ckpg2g", 2 }, { "ckpg2w", 1 }, { NULL, 0 }
};

/** @brief Millennium Falcon lamp list. Original: 0x5E8FA0. */
cockpit_mesh_entry cockpit_MeshEntriesFalcon_5E8FA0[6] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg2r", 1 },
    { "ckpg2g", 2 }, { "ckpg3g", 1 }, { NULL, 0 }
};

/** @brief TIE lamp list. Original: 0x5E8FD0. */
cockpit_mesh_entry cockpit_MeshEntriesTie_5E8FD0[6] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 1 }, { "ckpg2w", 1 }, { NULL, 0 }
};

/** @brief T-16 lamp list. Original: 0x5E9000. */
cockpit_mesh_entry cockpit_MeshEntriesT16_5E9000[7] =
{
    { "ckpg1r", 2 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 1 }, { "ckpg2g", 2 }, { "ckpg2w", 1 }, { NULL, 0 }
};

/** @brief Kolsch lamp list. Original: 0x5E9038. */
cockpit_mesh_entry cockpit_MeshEntriesKolsch_5E9038[7] =
{
    { "ckpg1r", 1 }, { "ckpg1g", 0 }, { "ckpg1w", 1 },
    { "ckpg2r", 2 }, { "ckpg2g", 2 }, { "ckpg2w", 0 }, { NULL, 0 }
};

/* ---- Lamp colours (A is rewritten per slot every tick) ---------- */

/** @brief White lamp colour ('w'). Original: 0x5E9070. */
struct score_hud_element_color cockpit_LampColorWhite_5E9070 = { 255u, 255u, 255u, 255u };

/** @brief Yellow lamp colour ('g'). Original: 0x5E9074. */
struct score_hud_element_color cockpit_LampColorYellow_5E9074 = { 255u, 255u, 0u, 255u };

/** @brief Red lamp colour ('r'). Original: 0x5E9078. */
struct score_hud_element_color cockpit_LampColorRed_5E9078 = { 255u, 0u, 0u, 255u };

/** @brief Lamp list per selected craft index (0..8). Original: 0x5E9080. */
cockpit_mesh_entry *cockpit_MeshNameDispatch_5E9080[9] =
{
    cockpit_MeshEntriesXwing_5E8E90,
    cockpit_MeshEntriesYwing_5E8EC8,
    cockpit_MeshEntriesAwing_5E8F00,
    cockpit_MeshEntriesVwing_5E8F38,
    cockpit_MeshEntriesSpeeder_5E8F70,
    cockpit_MeshEntriesFalcon_5E8FA0,
    cockpit_MeshEntriesTie_5E8FD0,
    cockpit_MeshEntriesT16_5E9000,
    cockpit_MeshEntriesKolsch_5E9038
};

/* ---- .bss singletons -------------------------------------------- */

/** @brief Cockpit state of the last INIT (read by LookupMesh / CopyMeshTransform). Original: 0x645A3C. */
struct cockpit_state *cockpit_ActiveState_645A3C = NULL;

/** @brief Mirror of cockpit_state.damageShakeTimer (INIT and every TICK). Original: 0x645A40. */
float cockpit_DamageShakeTimer_645A40 = 0.0f;

/* ---- Assertion expression + source-path constants --------------- */

char COCKPIT_C_5E9288[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\cockpit.c";
char CKPT_NEQ_NULL_5E92B8[] = "ckpt != NULL";
char COCKPIT_C_5E92C8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\cockpit.c";
char CV_NEQ_NULL_5E92F8[] = "cv != NULL";
char COCKPIT_C_5E9304[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\cockpit.c";
char CV_COCKPIT_INST_NEQ_NULL_5E9334[] = "cv->cockpit_inst != NULL";
