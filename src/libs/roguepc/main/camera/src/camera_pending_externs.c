/**
 * @file camera_pending_externs.c
 * @brief Placeholder definitions camera.lib must supply so it links in
 *        isolation while the modules that will own these symbols are
 *        still unported.
 *
 *  - Assertion / log message string constants (owned by camera.c in the
 *    binary; the real text is kept for parity).
 *  - Cross-module game/viewport/l3d-state globals camera reads but whose
 *    owning module has not landed. camera.lib provides the storage for
 *    now (matching the binary's initial values where known).
 *  - Downward callees from unported modules (world / craft / cockpit /
 *    l3d / app / trails / snd / rsmath). Each is a STUB: no-op when it
 *    never gates control flow, fatal-assert when its return decides
 *    downstream behaviour.
 *
 * Remove each stub / placeholder as its owning module lands.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include "internal/camera_internal.h"
#include "boot/app_state.h"     /* struct app_launch_config */

/* ================================================================== */
/*  Assertion / log message string constants (camera.c rdata)         */
/* ================================================================== */

char ZERO_LTEQ_V_AND_V_LT_MAX_VIEWPORTS_AND_SRC_NEQ_NULL_AND_DST_NEQ_NULL_5F7874[] =
    "0 <= v && v < MAX_VIEWPORTS && src != NULL && dst != NULL";
char SRC_TYPE_NEQ_CAM_HAND_OFF_AND_DST_TYPE_NEQ_CAM_HAND_OFF_5F78E0[] =
    "src->type != CAM_HAND_OFF && dst->type != CAM_HAND_OFF";
char CAM_NEQ_NULL_5F7948[]                                  = "cam != NULL";
char CAM_NEQ_NULL_AND_POS_NEQ_NULL_AND_HPR_NEQ_NULL_5F7980[] =
    "cam != NULL && pos != NULL && hpr != NULL";
char EYE_NEQ_NULL_5F79D8[]                                  = "eye != NULL";
char TARGET_NULL_5F7A10[]                                   = "target != NULL";
char HPR_NEQ_NULL_5F7A4C[]                                  = "hpr != NULL";
char RS_ABSLE_ROLL_180_5F7A84[]                             = "RS_ABSLE(roll,180)";
char CAM_NEQ_NULL_5F7BB0[]                                  = "cam != NULL";
char MV_NEQ_NULL_AND_CAM_NEQ_NULL_5F7BE8[]                  = "mv != NULL && cam != NULL";
char CAM_TERAGET_MATRIX_NEQ_NULL_5F7C30[]                   = "cam->target_matrix != NULL";
char CV_NEQ_NULL_5F7C78[]                                   = "cv != NULL";
char TABLE_NULL_5F7CD4[]                                    = "table != NULL";
char ZERO_LTEQ_V_5F7D10[]                                   = "0 <= v";
char V_LT_MAX_VIEWPORTS_5F7D44[]                            = "v < MAX_VIEWPORTS";
char ZERO_LTEQ_NUM_5F7D84[]                                 = "0 <= num";
char NUM_LT_MAX_CAMERAS_5F7DBC[]                            = "num < MAX_CAMERAS";
char ZERO_LTEQ_V_AND_V_LT_MAX_VIEWPORTS_5F7DFC[]            = "(0 <= v) && (v < MAX_VIEWPORTS)";
char TYPE_LT_MAX_PLAYER_CRAFTS_5F7E48[]                     = "type < MAX_PLAYER_CRAFTS";
char TARGET_ID_NODE_NIL_5F7E90[]                            = "target_id != NODE_NIL";
char OBJ_NOT_NULL_5F7ED4[]                                  = "obj != NULL";
char CP_NEQ_NULL_5F7F0C[]                                   = "cp != NULL";
char V_GTEQ_ZERO_5F7F44[]                                   = "v >= 0";
char V_LT_MAX_VIEWPORTS_5F7F78[]                            = "v < MAX_VIEWPORTS";
char GP_NEQ_NULL_5F7FB8[]                                   = "gp != NULL";
char IMP_STUFF_ATST_HI_PATH_5F7C84[]                        = "imp_stuff/atst_hi";
char PL_CRAFTS_C_XWG_PATH_5F7C98[]                          = "pl_crafts/c_xwg";

char CAMERA_C_5F7848[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F78B4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F791C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7954[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F79AC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F79E4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7A20[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7A58[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7B84[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7BBC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7C04[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7C4C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7CA8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7CE4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7D18[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7D58[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7D90[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7DD0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7E1C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7E64[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7EA8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7EE0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7F18[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7F4C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";
char CAMERA_C_5F7F8C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";

char CAMERA_POSITION_01_609244[] = "CameraPosition_01";
char CAMERA_01_609274[]          = "Camera_01";
char CAMERA_02_609280[]          = "Camera_02";
char CAMERA_03_60928C[]          = "Camera_03";
char CAMERA_04_6092B0[]          = "Camera_04";
char CAMERA_05_6092BC[]          = "Camera_05";
char CAMERA_06_6092C8[]          = "Camera_06";
char CAMERA_GVT_BLDG_609304[]    = "Camera_Gvt_Bldg";
char CAMERA_SOLO_NEW_609320[]    = "Camera_Solo_New";
char CAMERA_HL_SHUTTLE_609330[]  = "Camera_HL_Shuttle";
char CAMERA_SHUTTLE_01_609478[]  = "Camera_Shuttle_01";
char CAMERA_GEN_60958C[]         = "Camera_Gen";
char CAMERA_AT_ST_6096A0[]       = "Camera_AT_ST";
char CAMERA_01_60972C[]          = "Camera_01";
char CAMERA_WIN_609844[]         = "Camera_Win";
char CAMERA_WIN_609850[]         = "Camera_Win";
char CAMERA_WIN_60985C[]         = "Camera_Win";
char CAMERA_LOSE_609868[]        = "Camera_Lose";
char CAMERA_LOSE_609874[]        = "Camera_Lose";
char CAMERA_LOSE_609880[]        = "Camera_Lose";
char CAMERA_LOSE_60988C[]        = "Camera_Lose";
char CAMERA_LOSE_609898[]        = "Camera_Lose";
char CAMERA_FAIL_6098EC[]        = "camera_fail";
char CAMERA_FAIL_6098F8[]        = "camera_fail";
char CAMERA_WIN_CUT_1_609904[]   = "camera_win_cut_1";
char CAMERA_ON_ATAT_609918[]     = "Camera_on_ATAT";
char CAMERA_ON_ROGUE_6099B0[]    = "Camera_on_Rogue";

/* ================================================================== */
/*  Cross-module game / viewport / l3d state (owning module unported) */
/* ================================================================== */

/** Viewport render/view state array. Owned by the (unported) viewport
 *  module; camera.lib provides storage until it lands. */
viewport_state viewport_States_705000[1];

/* 0x704EC4 is NOT a global of its own: it is world_CraftSlots_704D40[0].cv.stateFlags
 * (0x704D40 + 0x04 cv + 0x180 stateFlags), inside the single 672-byte
 * viewport_controller_state whose storage lives in controller.lib
 * (controller_pending_externs.c). Defining a separate word here gave sfxHolger's
 * bit-0x100 test a private, permanently-zero shadow of the shared flags; the
 * consumer now reads the real field through a macro alias (sfxHolger_internal.h). */

/* game_levelId_704264 -- real in game.lib (game_shared_globals.c); resolved at final link. */

/* l3d_VisibilityFlags_704D24: real definition in l3d.lib (l3d_state.c). */

/* ================================================================== */
/*  Downward-layer callees (unported modules)                         */
/* ================================================================== */

/* snd_AddListener_58B021 / snd_RemoveListener_58B143 / snd_UpdateListener_58AEB7
 * are now owned + defined by snd.lib (src/libs/snd/src/snd_3d.c). camera only
 * calls them (camera_audio.c); resolved at the final exe link. Their former
 * no-op stubs here left snd_ListenerList_7DF120 empty, which made every 3D
 * source solve to volume 0 (silent engines / lasers / explosions). */

/* world_RaycastHeightmap_4C9973 / world_QueryHeightAndNormal_4C8BA0 are now
 * owned + defined by world.lib (src/libs/world/src/world_query.c). camera only
 * declares + calls them; resolved via the camera -> world ProjectReference. */

/* weapons2_GetSecondaryWeaponAmmo_4243FA /
 * weapons2_IsBombSightActive_4243C7 / weapons2_TeardownSecondaryWeapons_42171B
 * / craft_PlaceAtSpawnPoint_40E765 are now owned + defined by craft.lib. cockpit_
 * GetClipPlanes_40E371 / cockpit_HandleMessage_40D762 are owned + defined by
 * cockpit.lib, as is cockpit_GetDamageShakeTimer_40E438. camera only
 * declares + calls (or address-takes) them; resolved via
 * the camera -> craft and camera -> cockpit ProjectReferences. */

/* l3d_FindBoxByName_4CBA48: real definition in l3d.lib (l3d_lookup.c). */

/* Static launch-config defaults + command-line overrides. Defined by the
 * app executable (main.c); resolved at the final EXE link. */
extern struct app_launch_config app_settings_5F8898;

/** @brief Horizontal display resolution of the launch config.
 *  Original: app.c */
uint16_t __cdecl app_GetXResolution_46CA7A(void)
{
    return (uint16_t)app_settings_5F8898.display.xResolution;
}

/** @brief Vertical display resolution of the launch config.
 *  Original: app.c */
uint16_t __cdecl app_GetYResolution_46CA85(void)
{
    return (uint16_t)app_settings_5F8898.display.yResolution;
}

/* trails_FlushSpawnedFx_41E640 is now owned + defined by trails.lib. camera only
 * calls it; resolved via the camera -> trails ProjectReference. */

