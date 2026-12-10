/**
 * @file title_stubs.c
 * @brief Map of the callees the title screens use and where they are defined.
 *
 * This file defines no functions and holds no placeholders: every callee of
 * the title screens has a body elsewhere. title_* helpers live in the other title
 * sources; everything else is declared in title_internal.h (or the owning
 * library's header) and resolved at link time against its library. A few
 * callees are empty in the binary as well and stay empty here (noted below).
 *
 * Original source file: title.c (binary).
 */

#include <assert.h>

#include "title_internal.h"

/* ---- title.lib (other title sources) -------------------------------
 * title_scene.c:    title_InitMenuScene_4500A3 (layer pools, fonts, gradient
 *                   backdrop, object/speech startup), title_CleanupScreen_45032D,
 *                   title_FormatControlPresetTitle_45D070, title_StartMenuMusic_450348,
 *                   title_DrawNoControllerWarning_456EE0, title_InitSubsystem_45C823,
 *                   title_PrimeAudioPipeline_45C786, and the debug hooks
 *                   title_DebugHookEnter_45D066 / title_DebugHookLeave_45D06B
 *                   (empty bodies, as in the binary).
 * title_widgets.c:  title_GetPilotBioCount_43D2E0, title_RefreshSavePanelLabels_44FAAF,
 *                   title_LineStartCallback_4548E0, title_PopulateSavePanels_44F0C8,
 *                   title_AnimateRebelLogos_4505F2, title_BuildLogoSceneNodes_4503E5.
 * title_menu.c:     title_HandleEraseConfirm_455A08, title_BuildSavePanelMenu_452CFD,
 *                   title_RefreshOptionEntryLabels_452DB8, title_HandleCheatEntry_455D62.
 * title_craftfly.c: title_AllocCraft_45C9B9, title_CraftAnimation_45CA82 (fly-by
 *                   craft allocation and per-frame 3D stepper).
 * title_tally.c:    3D medal display: title_SetupTallyMedalDisplay_457A21,
 *                   title_LoadRebelLogos_457B6F, title_RenderRebelLogoTally_4576E9,
 *                   title_RenderVictoryMedal_457CFE, title_LoadMedalPalette_45807E,
 *                   title_SetupMedalShadowLayers_4581AE, title_StepMedalShadowLayer_4582DB.
 * title_medals.c:   medals_GetRequirement_43E124 / medals_LoadRequirements_43E0F0
 *                   (with the MEDAL_INFO table globals), title_RecordHighScore_43B55F. */

/* ---- backdrop.lib (backdrop_core.c) ---------------------------------
 * backdrop_null_428A94, backdrop_IsActive_42895A, backdrop_CopyTilesFromSlice_427C52,
 * backdrop_SetPosition_4283A9, backdrop_null_428A6D (empty in the binary). */

/* ---- engine libraries -----------------------------------------------
 * hal.lib:    hal_FlushPass_56E330 (hal_command_alloc.c).
 * glide:      glide_sub_573D40 ("renderer ready", always 1). The Glide backend is
 *             not built (D1 in docs/DEFERRED.md); the app supplies it in glide_stub.c.
 * input.lib:  input_GetButtonsPressed_43E4BE / input_ClearButtonsPressed_43E500
 *             (input_menu.c), backed by game_ButtonsPressed_647CF8.
 * config.lib: config_FindEntry_4C8516 (line table + bsearch); title_internal.h
 *             keeps its const-qualified prototype.
 * snd.lib:    snd_KeyOnPageLocked_58EE59 (menu SFX key-on), the __fastcall
 *             music-room page probe snd_IsPageHandleValid_59471A /
 *             snd_SongPageStopLocked_594A6A (snd_songpage.c), and
 *             snd_LecShareTick_593BAB / snd_Cleanup_593B8D / snd_SendCommand_5933DA
 *             (snd_api.c). */

/* ---- game-side libraries --------------------------------------------
 * text.lib:   text_Init_48CCF2 / text_Shutdown_48CE2C (load LNGM.DAT + FRONT.TXT,
 *             free tables) and text_GetString_48CD2A (text_resource.c).
 * audio.lib:  audio_FreeSongs / audio_SetInstrument / audio_LoadSong /
 *             audio_GetSongData_45D6C0 (audio.c).
 * speech.lib: queue_Create_43E9A0 / queue_Tick_43EA9E / queue_RequestStop_43EC20 (queue.c).
 * object.lib: object_FindPartByName_471C50, object_LookupMeshByName_471CFC
 *             (object_query.c), object_LoadModel_46FA6C (object_model.c),
 *             object_LookupAndAllocInstance_4706D7 (object_instance.c),
 *             object_SetFlags_471D89 / object_RemapFaceMaterials_471DCC (object_scene.c).
 * game.lib:   profile and high-score I/O in game_loadsave.c (loadsave_InitProfile_43AD75,
 *             loadsave_LoadProfile_43AEB8, loadsave_SaveProfile_43B062,
 *             loadsave_GetHighScoreTable_43B49D, loadsave_InitHighScoreDefaults_43B403);
 *             options and front-end setup in game_settings.c (game_InitAudio_43BD11,
 *             game_ResetOptions_43BBBE, game_ResetAudioDefaults_43BC1F,
 *             game_SaveSettings_43BAA8, game_FrontendSetup_43B482 /
 *             game_FrontendCleanup_43B48E); game_PollScreenshotKey_475037 (game_lod.c).
 *             loadsave_LoadProfile_43AEB8 must restore the campaign progress
 *             (game_HighestLevelUnlocked_70495F); level select places its cursor from it. */

