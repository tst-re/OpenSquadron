/**
 * @file game_thread.c
 * @brief Globals of the game-thread bring-up and the frontend/boot state
 *        (low-FX mode, first-boot and profile-loaded latches, asset variant,
 *        OPKG type) and the cross-module declarations kept with them.
 *
 * The game-thread entry game_ThreadProc_46CC00 and the top-level loop
 * game_MainLoop_46CC75 are in game_main.c (main.c); game_AutoDetectQuality_475368
 * is in game_lod.c.
 */

#include <stdint.h>
#include <stdlib.h>     /* srand */
#include <string.h>     /* memset */

#include <windows.h>    /* LPVOID */

#include "boot/app_state.h"     /* app_CmdLineConfig_5F8870 + app_Instance_796620 */
#include "boot/lifecycle.h"     /* boot_CheckQuitEvent / boot_SignalDone */
#include "boot/log.h"           /* app_LogMessage / app_LogPrintf */
#include "gsys/resource.h"      /* gsys_RegisterResource_586B90 */
#include "hal/frame.h"
#include "hal/scene.h"
#include "hal/state.h"
#include "hal/types.h"
#include "hal/view.h"           /* hal_scene_view */
#include "fonts/fonts.h"
#include "game/game.h"          /* game_DataResourceId_7051F0 + game_ThreadProc decl */
#include "game/settings.h"      /* game_SavedSettings_6477F0 + game_RestoreSettings */
#include "game/init_app.h"      /* game_MainLoop_46CC75 */
#include "game/menu.h"          /* FettMain_Initialize_4DBF00, game_MenuEntryState_704944 */
#include "game/state.h"         /* game_PauseState_653004 (title vs login screen) */
#include "title/title_splash.h" /* title_ShowIntroSplash_45B1F2 (copyright splash) */
#include "cutscene/cutscene.h"   /* cutscene_Play_429778, enum cutscene_type */
#include "selectLevel/selectLevel.h" /* selectLevel_Init / Tick / Shutdown */
#include "selectCraft/selectCraft.h" /* selectCraft_Init / Tick / Shutdown */
#include "game/game_mission_infra.h" /* game_RunMissionLoop / game_ShutdownMission (mission-smoke seam) */
#include "game/level_state.h"    /* game_LevelState_704220 (mission-smoke seam) */
#include "game/frontend.h"       /* game_ScreenConfigTable_5F0F40 + game_FrontendSetup (credits-smoke seam) */
#include "controller/controller.h" /* controller_SaveOptionsForDemo / RestoreOptionsAfterDemo */

/* ------------------------------------------------------------------ */
/*  Cross-module edges (resolved at the consuming exe / sibling libs).  */
/* ------------------------------------------------------------------ */

/* app exe (app_cmdline.c) -- reverse edge, resolved at exe link. */
extern char app_SetLODLevel_4752AD(int level);
extern char app_AllFxForced_704CD4;   /* "-a all FX" byte latch (0x704CD4) */
extern char app_OpkgSeen_704CD5;      /* "-o OPKG seen" byte latch (0x704CD5) */

/* input.lib */
#include "input/device.h"   /* input_RegisterDevice_5860F0, input_PollAll_586180 */

/* hal.lib: GetCPUInfo / SetClearColor / BeginFrame / PresentFrame come from the
 * hal headers above. The command-builder pair is not in a public header (same
 * as main.c) -- declare with the real __fastcall char signatures. */
extern char __fastcall hal_BuildViewportCommands_56D110(struct hal_scene_view *view);
extern char            hal_EndCommandList_56E780(void);

/* math.lib */
extern void __fastcall math_SetIdentity_568550(struct math_matrix4x3 *m);

/* audio.lib: load the sound bank (resolved at the final exe link). */
extern void __cdecl audio_Init_45D2B0(void);

/* text.lib: load the localized front-end strings (resolved at the exe link). */
extern void __cdecl text_Init_48CCF2(char *resourceName);

/* game.lib siblings */
extern int  game_ThreadIndex_704FF0;            /* thread index (data_resource.c-shared) */
extern void fonts_InitDefinitions_432D40(void);

/* [WINDOWED-DEV] mission-smoke seam edges (resolved at exe link): the level
 * loader (gameLoop.lib) + the per-level base-craft table (game_frontend.c) +
 * the player-craft-kind global (game_shared_globals.c). */
extern void          gameLoop_InitLevel_469FA0(void);

/* [WINDOWED-DEV] high-scores smoke seam edges (resolved at exe link): the
 * native title menu orchestrator (title.lib) + the high-score default
 * seeding helper (game.lib, game_batch1_stubs.c). title.lib's include dir is
 * not on game.lib's include path, so the orchestrator is declared here with
 * its faithful binary signature. */
extern void title_RunMenuOrchestrator_44AEA0(unsigned char controllerIndex, char entryFlags);
extern void loadsave_InitHighScoreDefaults_43B403(void);

/* Pilot-biographies smoke seam (orchestrator entryFlags 0x12). title_CurrentPilot
 * defaults to 0xFF and is only reset by the in-orchestrator menu action, so a
 * direct entry would index title_PilotBios_5F29E8[-1]; the seam seeds pilot 0. */
extern char title_CurrentPilot_649804;
extern char title_BioDirection_64A470;

/* The menu orchestrator's shared main backdrop (backdrop_Active) is a persistent
 * global promoted by backdrop_Init when a prior main-menu screen faded it in. The
 * bios path (entryFlags 0x10 clears bit 2) unconditionally derefs it each frame,
 * so a cold direct entry -- with no prior menu screen -- must seed it. */
extern struct backdrop *backdrop_Active_646224;
extern struct backdrop *backdrop_TheLayer_64622C;

/* Credits-screen smoke seam. title_RunCreditsScreen owns its own per-frame
 * while(1) loop; the seam reproduces game_RunFrontend's per-screen prologue for
 * screen index 9 (credits) so the 640x300 letterbox band + audio are live before
 * it runs. Declared here with faithful binary signatures -- title.lib/backdrop.lib
 * include dirs are not on game.lib's include path. app_settings_5F8898 is the
 * static launch-config the app exe (main.c) owns. */
extern void title_RunCreditsScreen_459483(unsigned char controllerIndex);
extern void title_RunBonusMenu_45B880(unsigned char controllerIndex);
extern void backdrop_CreateDefault_428840(void);
extern struct app_launch_config app_settings_5F8898;

/* Highest-unlocked-mission gate the frontend passes to selectLevel. */
/* game_HighestLevelUnlocked_70495F, game_FirstBootPass_704960, game_ProfileLoaded_704961: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */

/* Enabled-craft-mask helper the frontend passes to selectCraft. */
extern int  game_GetEnabledCraftMask_43CEC8(int level);

/* ------------------------------------------------------------------ */
/*  Globals (faithful types from the binary .data).                    */
/* ------------------------------------------------------------------ */

/* game_SavedSettings_6477F0 is the typed game_saved_settings block, owned by
 * game_settings.c (declared in game/settings.h). game_InitDisplay memsets it. */

unsigned char game_LowFxMode_64AF0C;            /* 0x64AF0C */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
/* 0x7041CF / 0x704200 / 0x70426C are the cutscene-playback latches. They are
 * canonically defined in object_pending_externs.c (0x7041CF),
 * l3d_state.c (0x704200), and game_shared_globals.c (0x70426C); referenced here
 * via extern so the writer (game) and readers (l3d/object/world/sky/...) share
 * one storage. (Formerly duplicated here under the "Arcade*" misnomer, which
 * split the storage and left the readers seeing a stale zero.) */
extern uint8_t game_CutsceneActive_7041CF;        /* 0x7041CF */
extern uint8_t l3d_CutsceneExtrpFlag_704200;      /* 0x704200 */
extern uint8_t game_CorelliaMedalCutscene_70426C[20]; /* 0x70426C */
int16_t       game_AssetVariant_704FE0;         /* 0x704FE0 */
int16_t       game_opkgType_704FF4;             /* 0x704FF4 */

/* Joystick / keyboard / mouse state buffers are owned by input.lib
 * (input_game_state.c); the decompiler attributes 0x7048C0 / 0x704980 / 0x7041F0 to
 * the input module. game_ThreadProc only hands their addresses to
 * input_RegisterDevice_5860F0, so they are declared here as opaque externs
 * (input.lib owns the typed layouts). */
extern unsigned char input_JoystickStates_7048C0[]; /* di_joystick_state[4] @ 0x7048C0 */
extern unsigned char game_KeyboardState_704980[];
extern int           game_MouseState_7041F0;

