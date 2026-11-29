#pragma once

/**
 * @file game_helper_decls.h
 * @brief Forward declarations for the cross-namespace helper functions
 *        that M12.5b script-builtin wrappers call but whose owning
 *        modules (swe.c, blocky16.c, snd.c, database.c, ...) have not
 *        yet been ported.
 *
 * The bodies live in @c src/game_helper_stubs.c as no-op shims;
 * M12.5c will replace those bodies with real ports as the swe / sobj /
 * database / snd sub-libs come up. The declarations stay here so the
 * M12.5b handler TUs can call them through stable signatures.
 *
 * Internal-only header -- do not move to @c include/game/.
 */

#include "database/database.h"   /* struct database_handle + database_* API */
#include "game/menu_app.h"         /* Gui.c functions compiled into game.lib */
#include "insane/services.h"       /* hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for types referenced in some helper sigs below. */
struct sobj_instance;

/* ------------------------------------------------------------------ */
/*  Dirty.c -- dirty-rect tracker.                                     */
/* ------------------------------------------------------------------ */

#include "dirtyrect/dirtyrect.h"     /* dirtyrect_AddRect_50306E */

/* ------------------------------------------------------------------ */
/*  blocky16.c -- video decoder configuration.                         */
/*                                                                     */
/*  blocky16_Configure_52C5E1 is now provided by blocky16.lib; its     */
/*  public header carries the real declaration. The binary walks the   */
/*  raw __cdecl stack as a (command, value) pair list; the port models */
/*  that as a 0-terminated varargs list, int blocky16_Configure(int,   */
/*  ...). The existing 2-arg call form (1, &callback) stays valid.     */
/* ------------------------------------------------------------------ */

#include "blocky16/blocky16.h"   /* int blocky16_Configure_52C5E1(int, ...) */

/* ------------------------------------------------------------------ */
/*  game.c (deferred-port pieces).                                     */
/* ------------------------------------------------------------------ */

unsigned char game_GetCheatIndex_4294EB      (char *cheatStr);
char __cdecl  game_ActivateCheat_4291E0      (const char *cheatCode, char mode, char *outIsPersistent);

/* Animation callbacks of game_AnimPlay_50389A (game_script_builtins.c). */
struct animplay_handle;
struct insane_bitmap;
struct rect_xywh;

/** blocky16 blit callback (blocky16_blit_func contract). */
int __cdecl   game_AnimBlockyCallback_503A34 (struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                              int x, int y, struct insane_bitmap *frameBitmap,
                                              unsigned short *palette, int *convTable);

/** AnimPlay per-frame callback (ESC abort / SPACE pause). */
int __cdecl   game_AnimFrameCallback_5039A9  (struct animplay_handle *animHandle, struct insane_bitmap *renderBitmap,
                                              hal_color_rgba *palette, int frameFlags, int paletteFlags);

/* database.c -- database_CloseAll_50404F / database_WriteRecord_5055C0
 * now live in database.lib; their declarations come from
 * "database/database.h" (included above). */

/* ------------------------------------------------------------------ */
/*  snd.c -- volume + test-sound APIs.                                 */
/* ------------------------------------------------------------------ */

/* snd_SetVolume_593414 -> <snd/snd.h>; the speech volume is
 * speech_SetUserVolume_48B3CC in speech.lib (<speech/speech.h>); neither is
 * declared here. */

/* ------------------------------------------------------------------ */
/*  rogueMouse.c / rogueKeyboard.c -- input edge-detect helpers.       */
/* ------------------------------------------------------------------ */

int  rogueMouse_HasMoved_4EA013  (void);
int  rogueKeyboard_GetKeyState_4E8D94(int index);  /* rogue.lib (rogueKeyboard.c) */

/* Shared keyboard-state buffer (owned by input.lib, resolved at EXE link). */
extern unsigned char game_KeyboardState_704980[];

/* ------------------------------------------------------------------ */
/*  M12.5c additional cross-namespace helpers.                          */
/* ------------------------------------------------------------------ */

/* swe_SetCursorFrame_507178, swe_LoadFonts_5080B6, swe_UpdateDatabasePath_5085A3 and
 * the other Gui.c functions compiled into game.lib are declared in
 * game/menu_app.h (included above); swe_LoadCursorAnim_507FEF is in
 * swe/swe_editor.h. */

/* Object.c functions (sobj_*) are declared in swe/sobj.h. */

/* app.c internals -- M11.1's boot.lib already provides
 * @c app_WriteLogToFile_5879D0; @c appDebug_Print_589E50 was a
 * pure-@c app_LogPrintf-internal helper that the M12.5c port no
 * longer references (M12.5c forwards to boot.lib's @c app_LogPrintf
 * instead of providing its own copy). */

/* rogueVideo_Lock_4E7867 / rogueVideo_Unlock_4E78AC are internal to rogue.lib
 * (char / BOOL __cdecl (const char *callerName, ...)); game.lib does not call them. */
/* Gamma: hal_SetGammaCorrection_56EAD0 -- use hal/state.h (char __stdcall). */

#ifdef __cplusplus
}
#endif
