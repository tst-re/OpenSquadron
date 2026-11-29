/**
 * @file title_stubs.c
 * @brief Real-named stubs for title-module functions outside the C1
 *        menu-core slice.
 *
 * Each stub keeps the binary's exact name + signature; the body is a
 * no-op (or a benign default) with a /* STUB: <slice> *\/ note naming
 * the later slice that will port it faithfully. The menu-page state
 * machine (title_menu.c) is the only ported surface in C1.
 *
 * Original source file: title.c (binary).
 */

#include <assert.h>

#include "title_internal.h"

/* ------------------------------------------------------------------ */
/*  Scene / backdrop / audio bring-up (later slice: title scene setup) */
/* ------------------------------------------------------------------ */

/* title_InitMenuScene_4500A3 ported real in title_scene.c (scene bring-up:
 * layer pools + fonts + gradient backdrop + object/speech startup). */

/* title_CleanupScreen_45032D ported real in title_scene.c. */

/* ------------------------------------------------------------------ */
/*  Pilot-bio + save-carousel helpers (later slice: bio + carousel)    */
/* ------------------------------------------------------------------ */

/* title_GetPilotBioCount_43D2E0 ported real in title_widgets.c.
 * title_RefreshSavePanelLabels_44FAAF ported real in title_widgets.c.
 * title_LineStartCallback_4548E0 ported real in title_widgets.c.
 * title_FormatControlPresetTitle_45D070 ported real in title_scene.c. */

/* text_GetString_48CD2A relocated to text.lib (text_resource.c) -- ported real. */

/* ================================================================== */
/*  C2 (title_RunMenuOrchestrator_44AEA0) callee stubs.                */
/*  Real names + exact binary signatures; bodies are benign defaults  */
/*  with a /* STUB: <later slice> *\/ note. None of these gate the     */
/*  orchestrator's structural correctness -- they are the 3D widgets,  */
/*  audio, input, text, save-game and resource-thread surfaces that    */
/*  later slices port faithfully.                                      */
/* ================================================================== */

/* ---- title 3D widgets / scene bring-up (later slice: title widgets) */

/* title_StartMenuMusic_450348 ported real in title_scene.c. */

/* title_PopulateSavePanels_44F0C8 ported real in title_widgets.c. */

/* title_HandleEraseConfirm_455A08 ported real in title_menu.c.
 * title_BuildSavePanelMenu_452CFD ported real in title_menu.c.
 * title_RefreshOptionEntryLabels_452DB8 ported real in title_menu.c.
 * title_HandleCheatEntry_455D62 ported real in title_menu.c. */

/* title_AnimateRebelLogos_4505F2 ported real in title_widgets.c. */

/* title_DrawNoControllerWarning_456EE0 ported real in title_scene.c. */

/* title_BuildLogoSceneNodes_4503E5 ported real in title_widgets.c. */

/* ---- backdrop lib --------------------------------------------------
 * backdrop_null_428A94 / backdrop_IsActive_42895A /
 * backdrop_CopyTilesFromSlice_427C52 / backdrop_SetPosition_4283A9
 * relocated to backdrop.lib (backdrop_core.c) -- ported real. The
 * title_internal.h prototypes still resolve against backdrop.lib at the
 * final exe link. */

/* ---- hal lib (later slice: hal pass completion) ------------------- */

/* hal_FlushPass_56E330 moved to hal.lib (hal_command_alloc.c). */

/* ---- object lib (later slice: object/scene-graph completion) ------- */

/* object_FindPartByName_471C50 moved to object.lib (object_query.c). */

/* ---- snd lib (later slice: sound bring-up) ------------------------ */

/* snd_KeyOnPageLocked_58EE59 is now a real port in snd.lib (snd_sequencer.c);
 * the former stub here was removed so title's menu-SFX calls route to the
 * real song-page key-on router (audible). */


/* input_GetButtonsPressed_43E4BE / input_ClearButtonsPressed_43E500 are
 * now real in game.lib (game_input.c) -- they back onto the game-layer
 * global game_ButtonsPressed_647CF8. */

/* ---- text / loadsave / glide / queue ----------------------------- */

/* audio_GetSongData_45D6C0 is now real in audio.lib (audio.c). */

/* text_Init_48CCF2 / text_Shutdown_48CE2C relocated to text.lib
 * (text_resource.c) -- ported real (load LNGM.DAT + FRONT.TXT, free tables). */

/* loadsave_InitProfile_43AD75 is now a real port in game.lib (game_loadsave.c). */

/* glide_sub_573D40 -- real in glide.lib (glide_ready.c);
 * resolved at final link. */

/* queue_Create_43E9A0 / queue_Tick_43EA9E / queue_RequestStop_43EC20 are real ports in
 * speech.lib (queue.c). */
/* ---- game options / save / high-score (later slice: game options) - */

/* loadsave_GetHighScoreTable_43B49D -- real in game.lib; resolved at final link. */

/* game_InitAudio_43BD11 is now real in game.lib (game_settings.c); declared in
 * <game/settings.h>. */

/* loadsave_LoadProfile_43AEB8 -- real in game.lib (game_loadsave.c); resolved at
 * final link. The stub that used to live here silently discarded the profile's
 * campaign progress (game_HighestLevelUnlocked_70495F stayed 0), which pinned
 * the level-select cursor to mission 0. */

/* loadsave_InitHighScoreDefaults_43B403 -- real in game.lib; resolved at final link. */

/* game_PollScreenshotKey_475037 -- real in game.lib (game_lod.c); resolved at final link. */

/* game_ResetOptions_43BBBE -- real in game.lib (game_settings.c); resolved at final link. */

/* game_ResetAudioDefaults_43BC1F -- real in game.lib (game_settings.c); resolved at final link. */

/* game_SaveSettings_43BAA8 -- real in game.lib (game_settings.c); resolved at final link. */

/* ================================================================== */
/*  C3 (title_RunBonusMenu_45B880) callee stubs.                        */
/*  The one-shot subsystem / audio-pipeline bring-up, the fly-by-craft */
/*  allocation + per-frame 3D animation, the debug hooks, and the      */
/*  music-room audio re-arm primitives. Real names + exact binary      */
/*  signatures; benign defaults with a /* STUB: <later slice> *\/ note.*/
/* ================================================================== */

/* ---- title subsystem / 3D-craft bring-up (later slice: title 3D) -- */

/* title_InitSubsystem_45C823 ported real in title_scene.c (scene camera +
 * layer pools + font slot 5 + object/speech/texAnim/craftFx/message/controller/
 * particle bring-up). */
/* title_PrimeAudioPipeline_45C786 ported real in title_scene.c. */

/* title_AllocCraft_45C9B9 + title_CraftAnimation_45CA82 ported real in
 * title_craftfly.c (fly-by-craft allocation + per-frame 3D stepper). */

/* title_DebugHookEnter_45D066 / title_DebugHookLeave_45D06B ported real
 * in title_scene.c. */

/* ---- snd lib (later slice: sound bring-up) -- music-room page probe  */

/* snd_IsPageHandleValid_59471A + snd_SongPageStopLocked_594A6A -- real in snd.lib
 * (snd_songpage.c), __fastcall; resolved at final link. Former sound-slice
 * stubs removed. */

/* audio_* (FreeSongs / SetInstrument / LoadSong / GetSongData) are now real in
 * audio.lib (src/libs/audio/src/audio.c); the title stubs were removed. */

/* ================================================================== */
/*  C5 (credits / tally / high-score) callee stubs.                    */
/*  The 2D screen surface is ported (title_credits.c / title_tally.c / */
/*  title_highscore.c / title_medals.c); these are the 3D-medal mesh    */
/*  display halves + the cross-module data/services whose owning libs   */
/*  (object / craftFx / medals / loadsave / game-frontend / config /    */
/*  snd-command) are not yet referenced by title.lib.  Real names +     */
/*  exact binary signatures; benign defaults with a /* STUB *\/ note.   */
/* ================================================================== */

/* ---- 3D medal display -------------------------------------------- */

/* title_SetupTallyMedalDisplay_457A21 / title_LoadRebelLogos_457B6F /
 * title_RenderRebelLogoTally_4576E9 / title_RenderVictoryMedal_457CFE are
 * now real ports in title_tally.c, together with
 * title_LoadMedalPalette_45807E / title_SetupMedalShadowLayers_4581AE /
 * title_StepMedalShadowLayer_4582DB. */

/* medals_GetRequirement_43E124 / medals_LoadRequirements_43E0F0 are now real
 * ports in title_medals.c (medals.c home), with their MEDAL_INFO table globals. */

/* ---- game front-end / loadsave (later slice: game options) ------- */

/* title_RecordHighScore_43B55F ported real in title_medals.c. */

/* game_FrontendSetup_43B482 + game_FrontendCleanup_43B48E are now real in
 * game.lib (game_frontend.c, Stage 4). */

/* loadsave_SaveProfile_43B062 is now a real port in game.lib (game_loadsave.c). */

/* config_FindEntry_4C8516 relocated to config.lib (config.c) -- ported real
 * (line table + bsearch). title_internal.h keeps its const-qualified prototype;
 * the symbol resolves against config.lib at the final exe link. */

/* backdrop_null_428A6D relocated to backdrop.lib (backdrop_core.c) --
 * ported real (binary no-op). */

/* ---- snd lib (later slice: sound) -- mixer command + EQ submit ---- */

/* snd_LecShareTick_593BAB / snd_Cleanup_593B8D are real in snd.lib (snd_init.c). */
/* snd_SendCommand_5933DA is now real in snd.lib (snd_vm.c, the CC-ramp cluster). */


/* ---- object lib (later slice: object) -- 3D model setup ----------- */

/* The following object_* functions moved to object.lib:
 *   object_LoadModel_46FA6C               (object_model.c)
 *   object_LookupAndAllocInstance_4706D7  (object_instance.c)
 *   object_SetFlags_471D89                (object_scene.c)
 *   object_RemapFaceMaterials_471DCC      (object_scene.c)
 *   object_LookupMeshByName_471CFC        (object_query.c) */

