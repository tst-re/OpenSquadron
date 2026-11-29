/**
 * @file score_pending_externs.c
 * @brief Fail-fast / no-op stubs + data mirrors for score's unported
 *        cross-module dependencies, and thin real-CRT wrappers.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 *
 * Rules applied:
 *   - CRT wrappers forward to the real MSVC runtime (never stubbed).
 *   - Callees whose return value gates control flow -> assert(0).
 *   - Callees that never gate flow -> no-op STUB.
 *   - Cross-module globals score reads/writes are defined here so the lib
 *     links standalone; when a sibling lib later lands one, remove the
 *     definition here and link the real one.
 *   - Symbols owned by already-landed sibling libs (object, message,
 *     gsys, hal, math) are NOT defined here -- they link from those
 *     libs; only their declarations live in score_internal.h.
 */

#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "internal/score_internal.h"

/* ================================================================== */
/*  CRT wrappers -> real MSVC runtime                                  */
/* ================================================================== */


/* ================================================================== */
/*  Cross-module callee stubs (unported)                               */
/* ================================================================== */

/* app_GetXResolution_46CA7A / app_GetYResolution_46CA85 -- canonical pro-tem
 * stub kept in camera.lib (camera_pending_externs.c); resolved at final link. */

/* halHelper material loaders -- real in halHelper.lib (score.vcxproj
 * references halHelper.vcxproj); resolved at the final link. */

/* radar_Init/Tick/Render/HasCockpitAnchor/OnRespawn are real in radar.lib
 * (score.vcxproj references radar.vcxproj); resolved at the final link.
 * Not stubbed here to avoid duplicate-symbol + a runtime assert. */

/* cockpit_LookupMesh_40E33A -- real in cockpit.lib; resolved at final link. */

/* world / controller / input queries -- returns gate flow -> assert. */
/* weapons2_GetSecondaryWeaponAmmo_4243FA is now owned + defined by craft.lib;
 * resolved via the score -> craft ProjectReference. */
/* world_GetCraftSelectedCraftIdx_4D9D56 is now owned + defined by world.lib
 * (src/libs/world/src/world_craft.c). score only declares + calls it;
 * resolved via the score -> world ProjectReference. */
/* controller_IsEventActive_46833E -- real in controller.lib; resolved at final link. */
/* input_GetMenuButtons_43E4D2 -- real in input.lib (input_menu.c); resolved at
 * final link. The former stub returned 0 (no buttons), which -- once the exe
 * co-linked score and /FORCE:MULTIPLE masked the duplicate -- shadowed the real
 * reader and killed menu keyboard/ENTER input. */

/* fonts / text -- text pointers feed layout -> assert. */
/* fonts_LayoutText_434518 -- real in fonts.lib; resolved at final link. */
/* text_GetString_48CD2A -- real in text.lib (text_resource.c); resolved at final link. */

/* speech_PlayConditionalNext_48B5C5 / speech_GetCurrentSample_48BB10 -- real in
 * speech.lib (speech_cues.c); resolved at final link. */
/* snd_SetSongPageProgram_58EEBC -- real in snd.lib (snd_sequencer.c), __fastcall;
 * resolved at final link. The former stub was declared __cdecl(int, unsigned int)
 * while the real symbol is __fastcall(int16_t, uint8_t) -- a decoration mismatch
 * that let the no-op shadow the real setter under /FORCE:MULTIPLE. */
/* snd_SendCommand_5933DA -- real in snd.lib (snd_vm.c), __fastcall; resolved at final link. */
/* snd_KeyOnPageLocked_58EE59 -- real in snd.lib (snd_sequencer.c), __fastcall;
 * resolved at final link. Former pro-tem stub removed. */

/* game_SaveSettings_43BAA8 -- real in game.lib (game_settings.c); resolved at final link. */
/* game_InitAudio_43BD11 -- real in game.lib (game_settings.c); resolved at final link. */

/* gsys_GetResourceType_587390 -- real (__stdcall) in gsys.lib
   (gsys_resource.c); resolved at final link. The stale __cdecl assert-stub
   that used to live here decorated to a different symbol, so it silently
   shadowed the real one for this lib only. */

/* ================================================================== */
/*  Cross-module data globals (owned by not-yet-ported modules)        */
/* ================================================================== */

/* game_Options_704240 / loadsave_Flags_70423C -- real definition in game.lib (game_settings.c); resolved at final link. */
/* game_Volumes_704250 --
   real (uint8_t) in game.lib (game_settings.c); resolved at final link. */
extern int game_levelId_704264; /* real (int, 4 bytes) in game.lib (game_shared_globals.c). */
/* game_PlayerLives_704940 -- real (char[1]) in game.lib (game_loadsave.c). */
/* game_MenuEntryState_704944 -- real definition in game.lib (game_state_block.c); resolved at final link. */
/* game_DataResourceId_7051F0 -- real in gsys (gsys_resource_state.c); resolved at final link. */
/* game_ConfigData_7035E0 -- real definition in game.lib (game_state_block.c); resolved at final link. */

/* l3d_VisibilityFlags_704D24: real definition in l3d.lib (l3d_state.c). */
/* gameLoop_PauseSetsBit100_704D2C -- real (uint8_t) in gameLoop.lib (gameLoop_globals.c). */
/* mission_ModeFlags_704D38 -- real in mission.lib (mission_globals.c); resolved at final link. */
/* mission_PauseFlag_704D28 -- real (int) in mission.lib (mission_globals.c). */
/* mission_SecondaryFlagBits_704945 / mission_PrimaryFlagBits_704946 -- real definition in mission.lib (mission_globals.c); resolved at final link. */
/* render_StateFlags_704FE8 -- real in world.lib (world_globals.c). */
uint32_t viewport_StateFlags_70512C;
/* camera_PausedExceptBlend_704FED / camera_FreeLookEnableB_7064A0 -- real definition in camera.lib (camera_state.c); resolved at final link. */
/* game_AssetVariant_704FE0 -- real definition in game.lib (game_thread.c); resolved at final link. */
/* subtitles_FontSlotId_7041CC -- real (uint16_t) in subtitles.lib. */

/* craft_SecondaryWeaponType_704942 -- real in craft.lib (craft_globals.c); resolved at final link. */

/* controller_DeviceSmoothedAxes_706920 / controller_DeviceActiveState_706C68 -- real definition in controller.lib (controller.c); resolved at final link. */

/* ------------------------------------------------------------------ */
/*  In-mission pause-menu row tables (.rdata 0x5FA2C0 .. 0x5FA4B8).     */
/*                                                                      */
/*  The decompiler leaves 0x5FA2C0..0x5FA4B8 as an undefined gap, so the data       */
/*  export carries no initialiser for it; the five table symbols were    */
/*  previously defined here as zero-filled 4-byte scalars. That made     */
/*  every row of the pause menu unselectable and left the terminator     */
/*  scan walking off the end of the object, so the menu that ESC opens   */
/*  mid-mission could never reach its "abort mission" (flags & 0x80 ->   */
/*  game_MenuEntryState 0) or "quit to menu" (flags & 0x10000 ->         */
/*  game_MenuEntryState 6) rows.                                        */
/*                                                                      */
/*  Contents transcribed from the image bytes (file offsets 0x1F8AC0..   */
/*  0x1F8CB8). One row is 8 bytes: int32 flags @+0, int16 text/param     */
/*  code @+4, int16 index/sub-page @+6. A row whose flag dword reads     */
/*  0x0000FFFF terminates the table.                                    */
/*                                                                      */
/*  Flag bits used by score_TickPauseMenu_47C45D / score_RenderPauseScreen_47D455:*/
/*    0x00001    row is selectable (participates in cursor numbering)    */
/*    0x00002    toggles a bit of l3d_VisibilityFlags_704D24             */
/*    0x00004    toggles a bit of loadsave_Flags_70423C                  */
/*    0x00008    toggles a bit of game_Options_704240                    */
/*    0x00020    opens the sub-page named by the int16 @+6               */
/*    0x00080    abort mission  -> game_MenuEntryState_704944 = 0        */
/*    0x10000    quit to menu   -> game_MenuEntryState_704944 = 6        */
/* ------------------------------------------------------------------ */

/* 0x5FA2C0 -- root page. */
struct score_pause_menu_row score_PauseMenuRoot_5FA2C0[14] = {
    { 0x00002000u, 36, 0 },
    { 0x00001000u, 2, 0 },
    { 0x00002010u, 0, 0 },
    { 0x00002010u, 1, 0 },
    { 0x00002010u, 2, 0 },
    { 0x00002010u, 3, 0 },
    { 0x00008000u, 32, 0 },
    { 0x00001000u, 2, 0 },
    { 0x00004041u, 33, 0 },
    { 0x00004021u, 34, 3 },
    { 0x00004021u, 35, 5 },
    { 0x00004021u, 46, 1 },
    { 0x00004021u, 47, 2 },
    { 0x0000FFFFu, 0, 0 },
};

/* 0x5FA330 -- page 1 (game settings). */
struct score_pause_menu_row score_PauseMenuGameSettings_5FA330[11] = {
    { 0x00002000u, 46, 0 },
    { 0x00001000u, 2, 0 },
    { 0x00004005u, 37, 2 },
    { 0x00004005u, 38, 1 },
    { 0x00004105u, 40, 6 },
    { 0x00004005u, 39, 8 },
    { 0x00004005u, 43, 4 },
    { 0x00004005u, 42, 5 },
    { 0x00001000u, 1, 0 },
    { 0x00004021u, 57, 0 },
    { 0x0000FFFFu, 0, 0 },
};

/* 0x5FA388 -- page 2 (sound settings). Row 17 is the item the decompiler named
   dword_5FA410: score_RenderPauseScreen_47D455 rewrites that row's flag
   bits in place from game_Volumes_704250[GAME_VOLUME_SPEECH], so it is the
   SAME storage as this table entry and must not live in a separate object. */
struct score_pause_menu_row score_PauseMenuSoundSettings_5FA388[21] = {
    { 0x00002000u, 47, 0 },
    { 0x00001000u, 2, 0 },
    { 0x00004201u, 51, 0 },
    { 0x00004400u, 0, 0 },
    { 0x00004800u, 0, 0 },
    { 0x00004800u, 0, 1 },
    { 0x00001000u, 1, 0 },
    { 0x00004201u, 52, 1 },
    { 0x00004400u, 1, 0 },
    { 0x00004800u, 1, 0 },
    { 0x00004800u, 1, 1 },
    { 0x00001000u, 1, 0 },
    { 0x00004201u, 53, 2 },
    { 0x00004400u, 2, 0 },
    { 0x00004800u, 2, 0 },
    { 0x00004800u, 2, 1 },
    { 0x00001000u, 1, 0 },
    { 0x00004109u, 41, 4 },   /* 0x5FA410 -- SUBTITLES row */
    { 0x00001000u, 1, 0 },
    { 0x00004021u, 57, 0 },
    { 0x0000FFFFu, 0, 0 },
};

/* 0x5FA430 -- page 3 ("abort mission?" confirmation). */
struct score_pause_menu_row score_PauseMenuAbortLevel_5FA430[9] = {
    { 0x00001000u, 12, 0 },
    { 0x00008000u, 34, 0 },
    { 0x00001000u, 4, 0 },
    { 0x00002000u, 48, 0 },
    { 0x00001000u, 2, 0 },
    { 0x00004081u, 49, 0 },
    { 0x00001000u, -2, 0 },
    { 0x00004021u, 50, 0 },
    { 0x0000FFFFu, 0, 0 },
};

/* 0x5FA478 -- page 4 ("quit to menu?" confirmation). */
struct score_pause_menu_row score_PauseMenuAbortGame_5FA478[9] = {
    { 0x00001000u, 12, 0 },
    { 0x00008000u, 35, 0 },
    { 0x00001000u, 4, 0 },
    { 0x00002000u, 48, 0 },
    { 0x00001000u, 2, 0 },
    { 0x00014001u, 49, 0 },
    { 0x00001000u, -2, 0 },
    { 0x00004021u, 50, 0 },
    { 0x0000FFFFu, 0, 0 },
};

/* ------------------------------------------------------------------ */
/*  Pause-menu logo light-list preset (0x5FA4C0).                       */
/*                                                                      */
/*  The decompiler renders this as `_UNKNOWN *off_5FA4C0 = &unk_5FA518` because its */
/*  first four bytes are the chain's `next` pointer, and the port had    */
/*  transcribed the pointer instead of the table. 0x5FA4C0 + 0x58 ==     */
/*  0x5FA518, i.e. the pointer targets the second node of its own chain: */
/*  this is a two-node hal_light_node list (88 B per node, the size the  */
/*  HAL command builder memcpy's per HAL_CMD_LIGHT_NODE record), byte-   */
/*  identical in shape to the tally screen's title_NoMedalLightList_     */
/*  5F2D60. score_RenderPauseScreen_47D455 hands the head address to the rebel-  */
/*  logo window mesh so the logo is lit independently of the scene.      */
/*  Field values transcribed from the PE image at 0x5FA4C0 / 0x5FA518.   */
/* ------------------------------------------------------------------ */
struct hal_light_node score_LogoLightList_5FA4C0[2] = {
    {   /* 0x5FA4C0 -- key fill light. */
        &score_LogoLightList_5FA4C0[1], NULL,
        HAL_LIGHT_TYPE_DIRECTIONAL, { 0, 0, 0 },
        { 0.0f, 0.0f, 0.0f },        /* worldPos   0x5FA4CC */
        { 0.0f, 0.0f, 1.0f },        /* worldDir   0x5FA4D8 */
        0.25f, 0.25f, 0.25f,         /* colour     0x5FA4E4 */
        0.0f, 0.0f,
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
    },
    {   /* 0x5FA518 -- rim light. */
        NULL, &score_LogoLightList_5FA4C0[0],
        HAL_LIGHT_TYPE_DIRECTIONAL, { 0, 0, 0 },
        { 0.0f, 0.0f, 0.0f },        /* worldPos   0x5FA524 */
        { -0.5f, 0.5f, 4.0f },       /* worldDir   0x5FA530 */
        1.0f, 1.0f, 1.0f,            /* colour     0x5FA53C */
        10.0f, 0.0f,                 /* attenRange 0x5FA548 */
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
    }
};

/* world_CraftSlots_704D40 -- pro-tem storage provided by controller.lib
   (controller_pending_externs.c) at the canonical 672-byte size. */
/* viewport_States_705000 -- real definition in camera.lib (camera_pending_externs.c); resolved at final link. */

/* ================================================================== */
/*  .rdata string / path constants                                     */
/* ================================================================== */

char OV_RADAR_PATH_5FA6D8[]         = "ov/radar";
char OV_OV_PLAYER_ID_PATH_5FA6E4[]  = "ov/ov_player_id";
char OV_OV_FONT_PATH_5FA6F4[]       = "ov/ov_font";
char AA_5FA700[]                    = "o_fn";
char AA_5FA7C0[]                    = "A\nA";
char O_5FA7F4[]                     = "O\nAA";
char CKP_SY_5FA724[]                = "ckp_sy";
char CKP_KR_5FA72C[]                = "ckp_kr";
char CKP_N0_5FA734[]                = "ckp_n0";
char CKP_N1_5FA73C[]                = "ckp_n1";
char CKP_N3_5FA744[]                = "ckp_n3";
char CKP_LI_5FA74C[]                = "ckp_li";
char CKP_SH_5FA754[]                = "ckp_sh";
char GNRC_STUFF_R_LOGO_REF_PATH_5FA75C[] = "gnrc_stuff/r_logo_ref";
char R_LOGO_REF_5FA774[]            = "r_logo_ref";
char WND_A_5FA7A0[]                 = "wnd_a";
char OV_OV_WB_PATH_5FA7A8[]         = "ov/ov_wb";
char OV_OV_WP_PATH_5FA7B4[]         = "ov/ov_wp";

/* Assertion-message constants (kept as-named per project convention). */
char SNODE_FN_VERTEX_NUM_EQ_4_5FA634[]          = "snode->fn->vertex_num==4";
char SNODE_FN_LIST_FACE_FACE_NUM_EQ_ONE_5FA67C[]= "snode->fn->list.face->face_num==1";
char SV_NEQ_NULL_5FA6CC[]                        = "sv != NULL";
char SCORE_C_5FA608[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\score.c";
char SCORE_C_5FA650[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\score.c";
char SCORE_C_5FA6A0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\score.c";
