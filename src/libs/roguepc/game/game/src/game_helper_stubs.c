/**
 * @file game_helper_stubs.c
 * @brief M12.5b -- no-op stubs for the cross-namespace helper functions
 *        the M12.5b script-builtin wrappers call (swe_dirtyrect,
 *        blocky16_Configure, snd_*, sub_*, database_CloseAll, the
 *        deferred game.c helpers, the rogueMouse / rogueKeyboard
 *        edge-detect helpers).
 *
 * Each helper's owning module ports in M12.5c+ (swe / sobj / database
 * / snd) or in a later input-rework milestone (rogueMouse,
 * rogueKeyboard). The stub body returns zero (or a benign sentinel
 * for @c game_GetCheatIndex_4294EB) so M12.5b builtins exercise their
 * wrapper logic against real game-state writes without crashing on
 * the missing helpers.
 *
 * When the real ports land the corresponding stub here is deleted
 * and the call sites resolve to the real implementation.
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

/* Unit 4b de-stub: dirtyrect_AddRect_50306E is now provided by the
 * real swe.lib (dirtyrect.c). Its stub was removed to resolve
 * LNK2005. */

/* Unit 4b / slice 5b: swe_SetCursorFrame_507178 now has a real body in
 * game_menu_app.c (the ANIMRES cursor-frame render path). The no-op stub
 * was removed to avoid a duplicate-symbol link error. */

/* ------------------------------------------------------------------ */
/*  blocky16.c -- now ported in blocky16.lib; the real                 */
/*  blocky16_Configure_52C5E1 lives there (declared in                 */
/*  blocky16/blocky16.h, included via game_helper_decls.h). The stub   */
/*  was removed to avoid a duplicate-symbol link error.                */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  game.c (deferred-port helpers).                                    */
/* ------------------------------------------------------------------ */

/* game_QueueFileOpen_4EBDCA and game_ForceFrameUpdate_4EAF35 are in game_roguepc.c. */

/* game_GetCheatIndex_4294EB + game_ActivateCheat_4291E0 live in game_cheats.c
 * (frontend\cheats.c, alongside game_IsPersistentCheat + the persistent-slot
 * table). */

/* game_AnimBlockyCallback_503A34 / game_AnimFrameCallback_5039A9 live in
 * game_script_builtins.c next to game_AnimPlay_50389A. */

/* database.c -- database_CloseAll_50404F + database_WriteRecord_5055C0
 * were extracted into database.lib (src/libs/database) in the
 * SCROLL-driver prerequisite refactor. */

/* ------------------------------------------------------------------ */
/*  snd.c                                                              */
/* ------------------------------------------------------------------ */

/* snd_SetVolume_593414 is now real in snd.lib (snd_vm.c). The speech-volume
 * setter is the speech module's speech_SetUserVolume_48B3CC (real in
 * speech.lib). */

/* ------------------------------------------------------------------ */
/*  rogueMouse.c / rogueKeyboard.c                                     */
/* ------------------------------------------------------------------ */

/* rogueMouse_HasMoved_4EA013 is now a REAL port in rogue.lib (rogueMouse.c);
 * it reads rogueMouse_State_658784.moved. Removed here to avoid a
 * duplicate definition. */

/* rogueKeyboard_GetKeyState_4E8D94 is in rogue.lib (rogueKeyboard.c). */

/* ------------------------------------------------------------------ */
/*  M12.5c additional helper stubs.                                    */
/* ------------------------------------------------------------------ */

/* swe_ClearSoundSlot_503456 is in game_swe.c with the rest of the sound-slot
 * compilation unit (0x503320..0x503606). */

/* swe_LoadFonts_5080B6 is now a REAL port in game_swe.c (font-page loader --
 * populates text_DefaultFontList so the menu's ^fNN glyph runs resolve). */

/* swe_UpdateDatabasePath_5085A3 and swe_LoadLinkIndex_50818E are in game_swe_database.c /
 * game_swe_files.c (declared in game/menu_app.h). */

/* Unit 4b de-stub: sobj_DeselectOthers_4EF997 / sobj_SetHilite_4ECA7C
 * / sobj_Interpolate_4F03C8 are now provided by the real swe.lib
 * (sobj_editor.c / sobj_anim.c). Their stubs were removed to resolve
 * LNK2005. */

/* @c app_WriteLogToFile_5879D0 has a real body in boot.lib (M11.1
 * @c boot_log.c); no game.lib stub needed.
 *
 * @c appDebug_Print_589E50 is referenced from M11.1's commented-out
 * branch and from the (now-removed) M12.5c game_misc.c
 * @c app_LogPrintf body; with the M12.5c port forwarding to
 * boot.lib's @c app_LogPrintf instead of providing its own copy,
 * the @c appDebug_Print stub is no longer needed either. */

/* Unit 4b de-stub: rogueVideo_Lock_4E7867 / rogueVideo_Unlock_4E78AC are
 * now provided by the real rogue.lib (rogueVideo.c). Their stubs were
 * removed to resolve LNK2005. */

/* hal_SetGammaCorrection_56EAD0 -- real in hal.lib (hal_state.c), declared
 * `char __stdcall` in hal/state.h. The binary ends it with `retn 4`, i.e.
 * __stdcall; this stub was `int __cdecl`, so it was both a different decorated
 * symbol and a different ABI, and it returned 0 without touching the backend.
 * Nothing in game.lib called it -- rogueVideo.c reaches the real one through
 * hal/state.h -- so it is removed rather than corrected. */

/* pcCifr_LoadEffectSet_4DE0E0 -- real in pcCifr.lib (pcCifr.c); resolved at final link. */

/* game_PollScreenshotKey_475037 and its data live in game_lod.c. */

/* snd_IsPageHandleValid_59471A -- real in snd.lib (snd_songpage.c), __fastcall;
 * resolved at final link. Former pro-tem stub removed. */
