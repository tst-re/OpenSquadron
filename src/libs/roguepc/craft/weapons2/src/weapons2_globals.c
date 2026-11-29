/**
 * @file weapons2_globals.c
 * @brief weapons2.lib-owned data: the two secondary-weapon slots, the
 *        tuning / HUD tables, the overlay resource names, the anchor-name
 *        literals and the assertion strings.
 *
 * Values transcribed from the executable's .rdata island 0x5EA350..0x5EA538
 * and the .bss slot array at 0x707AE0.
 *
 * Original source file: weapons2.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/weapons2_internal.h"

/* ================================================================== */
/*  HUD tables                                                        */
/* ================================================================== */

/** @brief Pixel pivots of the five lock-on bracket sprites (centre, left, right, top, bottom). */
struct weapons2_hud_corner_anchor weapons2_HudCornerAnchors_5EA350[5] =
    { { 20u, 20u }, { 10u, 14u }, { 22u, 14u }, { 16u, 11u }, { 16u, 11u } };

/** @brief Spread directions of the five lock-on bracket sprites (pixels at spread 1). */
struct weapons2_hud_corner_offset weapons2_HudCornerOffsets_5EA360[5] =
    { { 0.0f, 0.0f }, { -11.0f, 0.0f }, { 11.0f, 0.0f }, { 0.0f, -11.0f }, { 0.0f, 11.0f } };

/* Overlay material resource names (one per slot hudMaterialIds entry). */
char OV_OV_TARGET_PATH_5EA444[]  = "ov/ov_target";
char OV_OV_TRACK_PATH_5EA454[]   = "ov/ov_track";
char OV_OV_BOMB_PATH_5EA460[]    = "ov/ov_bomb";
char OV_OV_LOCKC_PATH_5EA46C[]   = "ov/ov_lockc";
char OV_OV_LOCKL_PATH_5EA478[]   = "ov/ov_lockl";
char OV_OV_LOCKR_PATH_5EA484[]   = "ov/ov_lockr";
char OV_OV_LOCKT_PATH_5EA490[]   = "ov/ov_lockt";
char OV_OV_LOCKB_PATH_5EA49C[]   = "ov/ov_lockb";
char OV_OV_MTARGET_PATH_5EA4A8[] = "ov/ov_mtarget";
char OV_OV_MTRACK_PATH_5EA4B8[]  = "ov/ov_mtrack";

/** @brief Overlay material names loaded into hudMaterialIds[0..9]. */
char *weapons2_OvResources_5EA388[10] = {
    OV_OV_TARGET_PATH_5EA444, OV_OV_TRACK_PATH_5EA454, OV_OV_BOMB_PATH_5EA460,
    OV_OV_LOCKC_PATH_5EA46C, OV_OV_LOCKL_PATH_5EA478, OV_OV_LOCKR_PATH_5EA484,
    OV_OV_LOCKT_PATH_5EA490, OV_OV_LOCKB_PATH_5EA49C, OV_OV_MTARGET_PATH_5EA4A8,
    OV_OV_MTRACK_PATH_5EA4B8
};

/* ================================================================== */
/*  Launch tuning                                                     */
/* ================================================================== */

/** @brief Unguided launch speed / power: [0] missile (type 10), [1] proton torpedo (type 13). */
struct weapons2_secondary_tuning weapons2_ArmedTuning_5EA3B0[2] = {
    { { 9.0f, 11.0f }, { 1.0f, 1.7f } },
    { { 9.0f, 11.0f }, { 1.0f, 1.7f } }
};

/** @brief Guided launch tuning: [0] seeking missile, [1] seeking torpedo. */
struct weapons2_secondary_seeker_tuning weapons2_SeekerTuning_5EA3D0[2] = {
    { { 9.0f, 11.0f }, { 10.0f, 11.0f }, { 1.0f, 1.7f } },
    { { 7.5f, 9.5f },  { 9.0f, 10.0f },  { 1.5f, 2.2f } }
};

/** @brief Cluster missile launch speed / power. */
struct weapons2_secondary_tuning weapons2_ClusterTuning_5EA400 =
    { { 9.0f, 11.0f }, { 1.0f, 1.7f } };

/** @brief Bomb power per upgrade tier. */
float weapons2_BombPower_5EA410[2] = { 1.0f, 1.7f };

/**
 * @brief Message categories scanned by the lock-on cone (0xFFFF terminated).
 *        Unsigned: the scan zero-extends each entry before the terminator
 *        test and before indexing message_GroupIds_7071A0.
 */
uint16_t weapons2_TargetCategoryList_5EA418[8] = { 31u, 5u, 6u, 7u, 65535u, 0u, 0u, 0u };

/** @brief Model scale (1,1,1) of the missile / torpedo / cluster projectiles. */
math_vec3 weapons2_UnitScaleVec3_5EA428 = { 1.0f, 1.0f, 1.0f };

/** @brief Craft-frame muzzle offset of the ion shot with camera subtype 3 and craftType 1. */
math_vec3 weapons2_ChaseShotOffset_5EA438 = { 0.0f, -0.1f, -1.2f };

/* ================================================================== */
/*  Strings                                                           */
/* ================================================================== */

char WEAPONS2_C_5EA4C8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\weapons2.c";
char L_MID_I_NEQ_HAL_MATERR_5EA4F8[] = "l->mid[i]!=HAL_MATERR";

/* Model anchor names (raw bytes 0x5EA510..0x5EA535). */
char aA_0[]        = "a";
char SCND_5EA514[] = "scnd";
char ZB_5EA51C[]   = "zb";
char SCND_5EA520[] = "scnd";
char SCND_5EA528[] = "scnd";
char SCND_5EA530[] = "scnd";

/* ================================================================== */
/*  Slots (.bss)                                                      */
/* ================================================================== */

/** @brief The two secondary-weapon slots (0 = player craft, 1 = second secondary weapon of the Y-wing). */
struct weapons2_secondary_weapon_slot weapons2_SecondaryWeaponSlots_707AE0[2] = { 0 };
