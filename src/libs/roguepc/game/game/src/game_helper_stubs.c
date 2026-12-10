/**
 * @file game_helper_stubs.c
 * @brief Index of the cross-namespace helper functions the script-builtin
 *        wrappers call (dirtyrect, blocky16_Configure, snd_*, database_*,
 *        game.c helpers, the rogueMouse / rogueKeyboard edge-detect
 *        helpers), with the library that defines each one.
 *
 * The translation unit defines no symbols: every helper declared in
 * internal/game_helper_decls.h has a real body elsewhere and is
 * resolved at link time. Do not add local stubs for them; a second
 * definition fails the link (LNK2005).
 *
 * Original source files: swe.c, blocky16.c, snd.c, database.c,
 *                        game.c (cheat tables),
 *                        rogueMouse.c, rogueKeyboard.c.
 */

/* Suppress /W4 unused-parameter warnings for the (void)param pattern. */
#ifdef _MSC_VER
#pragma warning(disable: 4100)
#endif

#include "internal/game_helper_decls.h"
#include "game/m12_5c_state.h"   /* swe_SoundSlots_6A62C0, swe_ClearSoundSlot_503456 */

/* ------------------------------------------------------------------ */
/*  swe.c                                                              */
/* ------------------------------------------------------------------ */

/* dirtyrect_AddRect_50306E is in dirtyrect.lib (dirtyrect.c). */

/* swe_SetCursorFrame_507178 (the ANIMRES cursor-frame render path) is in
 * game_cursor.c. */

/* ------------------------------------------------------------------ */
/*  blocky16.c -- blocky16_Configure_52C5E1 is in blocky16.lib         */
/*  (declared in blocky16/blocky16.h, included via                     */
/*  game_helper_decls.h).                                              */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  game.c helpers.                                                    */
/* ------------------------------------------------------------------ */

/* game_QueueFileOpen_4EBDCA and game_ForceFrameUpdate_4EAF35 are in game_roguepc.c. */

/* game_GetCheatIndex_4294EB + game_ActivateCheat_4291E0 live in game_cheats.c
 * (frontend\cheats.c, alongside game_IsPersistentCheat + the persistent-slot
 * table). */

/* game_AnimBlockyCallback_503A34 / game_AnimFrameCallback_5039A9 live in
 * game_script_builtins.c next to game_AnimPlay_50389A. */

/* database.c -- database_CloseAll_50404F + database_WriteRecord_5055C0
 * are in database.lib (src/libs/fett/database). */

/* ------------------------------------------------------------------ */
/*  snd.c                                                              */
/* ------------------------------------------------------------------ */

/* snd_SetVolume_593414 is in snd.lib (snd_api.c). The speech-volume
 * setter is the speech module's speech_SetUserVolume_48B3CC (in
 * speech.lib). */

/* ------------------------------------------------------------------ */
/*  rogueMouse.c / rogueKeyboard.c                                     */
/* ------------------------------------------------------------------ */

/* rogueMouse_HasMoved_4EA013 is in rogue.lib (rogueMouse.c); it reads
 * rogueMouse_State_658784.moved. */

/* rogueKeyboard_GetKeyState_4E8D94 is in rogue.lib (rogueKeyboard.c). */

/* ------------------------------------------------------------------ */
/*  swe / sobj / app / video helpers.                                  */
/* ------------------------------------------------------------------ */

/* swe_ClearSoundSlot_503456 is in game_swe.c with the rest of the sound-slot
 * compilation unit (0x503320..0x503606). */

/* swe_LoadFonts_5080B6 is in game_swe.c (font-page loader -- populates
 * text_DefaultFontList so the menu's ^fNN glyph runs resolve). */

/* swe_UpdateDatabasePath_5085A3 and swe_LoadLinkIndex_50818E are in game_swe_database.c /
 * game_swe_files.c (declared in game/menu_app.h). */

/* sobj_DeselectOthers_4EF997 / sobj_SetHilite_4ECA7C / sobj_Interpolate_4F03C8
 * are in swe.lib (sobj_select.c / sobj_objects.c / sobj_anim.c). */

/* @c app_WriteLogToFile_5879D0 is in boot.lib (@c boot_log.c). */

/* rogueVideo_Lock_4E7867 / rogueVideo_Unlock_4E78AC are in rogue.lib
 * (rogueVideo.c). */

/* hal_SetGammaCorrection_56EAD0 is in hal.lib (hal_state.c), declared
 * `char __stdcall` in hal/state.h (the binary ends it with `retn 4`).
 * Any local declaration must keep that ABI; an `int __cdecl` copy would be
 * a different decorated symbol. */

/* pcCifr_LoadEffectSet_4DE0E0 is in pcCifr.lib (pcCifr.c). */

/* game_PollScreenshotKey_475037 and its data live in game_lod.c. */

/* snd_IsPageHandleValid_59471A is in snd.lib (snd_songpage.c), __fastcall. */
