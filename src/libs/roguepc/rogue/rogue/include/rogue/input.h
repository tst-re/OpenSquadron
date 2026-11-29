#pragma once

/**
 * @file input.h
 * @brief Rogue input-module registrars (mouse, keyboard, joystick) and
 *        the service vtables they publish.
 *
 * These three modules bridge INSANE's MOUSE / KEYBOARD / JOYSTICK service
 * names to the rogue (DirectInput) backend. This header exposes the
 * registrar entry points + the registered vtable globals so the boot-time
 * module-init table can take their addresses.
 *
 * Port status (Phase A1): the registrars and the LECMODULE lifecycle
 * siblings (Init/Shutdown/Startup/Cleanup) are ported faithfully. The
 * DirectInput-backed service-slot implementations (cursor sprite,
 * key-buffer, joystick poll) and the ref-counted Init/Deinit leaf helpers
 * are NOT yet ported -- they are faithful no-op stub bodies returning the
 * binary's no-op value. The 2D menu drives the modules only through the
 * lifecycle, so the stub slots are never exercised in this slice.
 *
 * Namespace prefixes: rogueMouse_, rogueKeyboard_, rogueJoystick_
 * Original source files: rogueMouse.c, rogueKeyboard.c, rogueJoystick.c
 */

#include <lecshare/types.h>          /* struct lec_share, lec_module_vtable */
#include <insane/services.h>         /* rogueMouse/Keyboard/Joystick_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Registered vtable globals (defined in the .c files).               */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable     rogue_mouse_ModuleVtable_60AED0;
extern struct rogueMouse_vtable     rogue_mouse_MouseVtable_60AEE0;

extern struct lec_module_vtable     rogue_keyboard_ModuleVtable_609EB8;
extern struct rogueKeyboard_vtable  rogue_keyboard_KeyboardVtable_609EC8;

extern struct lec_module_vtable     rogue_joystick_ModuleVtable_609E38;
extern struct rogueJoystick_vtable  rogue_joystick_JoystickVtable_609E48;

/* ------------------------------------------------------------------ */
/*  Mouse module (rogueMouse.c).                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize the rogue mouse module.
 * @param share LecShare vtable.
 * @param param Module parameter.
 * @return Always 0.
 * @details Registers @c LECMODULE=rogue_mouse + @c MOUSE=rogue and resets the last-cursor-position
 *          cache to (-1, -1).
 *
 * Original: rogueMouse.c
 */
int __cdecl rogueMouse_InitMouseModule_4E93B0(struct lec_share *share, void *param);

/**
 * @brief Unregister MOUSE=rogue + LECMODULE=rogue_mouse.
 */
int rogueMouse_Shutdown_4E9477(void);
/**
 * @brief Acquire sprite/video/bitmap services and init the cursor.
 */
int rogueMouse_Startup_4E949D(void);
/**
 * @brief Release services and free the cursor.
 */
int rogueMouse_Cleanup_4E957D(void);

/**
 * @brief Per-frame poll; forwards to the cursor update.
 * @details Returns 1 on move/press.
 *
 * Original: rogueMouse.c
 */
int rogueMouse_Poll_4E95BE(void);
/**
 * @brief Non-zero if the mouse physically moved this frame.
 */
int rogueMouse_HasMoved_4EA013(void);
/** @brief Mouse wheel (z) read with hidden-cursor and change filter. */
int __cdecl rogueMouse_GetWheel_4E9F82(int *outZ, char flags);
/** @brief Previous wheel value of rogueMouse_GetWheel. Original: rogueMouse_PrevWheel_658818. */
extern int rogueMouse_PrevWheel_658818;
/**
 * @brief Unreferenced: whether the cursor is visible.
 */
char __cdecl rogueMouse_IsVisible_4EA002(void);
/**
 * @brief Unreferenced tag-list setter: tag 2 stores two values as the last position.
 * @param tag First tag.
 * @return 0 when the list ended normally, -1 for an unknown tag.
 * @details Walks a zero-terminated list of tags passed as variadic arguments. Tag 2 reads two more ints
 *          and stores them in rogue_mouse_LastX_60AF00 and rogue_mouse_LastY_60AF04; any other tag
 *          returns -1 at once. Nothing calls it and the two cache variables are never read, so the
 *          purpose is not known.
 */
int __cdecl rogueMouse_sub_4E9405(int tag, ...);
/** @brief Last-position cache written by Init and by rogueMouse_sub_4E9405; never read. */
extern int rogue_mouse_LastX_60AF00;
extern int rogue_mouse_LastY_60AF04;

/* ------------------------------------------------------------------ */
/*  Keyboard module (rogueKeyboard.c).                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize the rogue keyboard module.
 * @param share LecShare vtable.
 * @param param Module parameter.
 * @return Always 0.
 * @details Registers @c LECMODULE=rogue_keyboard + @c KEYBOARD=rogue.
 *
 * Original: rogueKeyboard.c
 */
int __cdecl rogueKeyboard_InitKeyboardModule_4E8920(struct lec_share *share, void *param);

/**
 * @brief Unregister KEYBOARD=rogue + LECMODULE=rogue_keyboard.
 */
int rogueKeyboard_Shutdown_4E898B(void);
/**
 * @brief Ref-counted keyboard init.
 */
int rogueKeyboard_Startup_4E89B1(void);
/**
 * @brief Ref-counted keyboard deinit.
 */
int rogueKeyboard_Cleanup_4E89BB(void);

/**
 * @brief Unreferenced variadic stub: -1 for a non-NULL format, else 0.
 * @param fmt Format string (unused).
 * @return -1 when fmt is not NULL, otherwise 0.
 * @details Nothing calls it and its purpose is unknown (the body looks like a debug print whose body is
 *          gone), hence the sub_ name.
 */
int __cdecl rogueKeyboard_sub_4E8961(const char *fmt, ...);
/**
 * @brief Per-frame update: drains the key events into the key ring.
 * @details Returns 1 if a key was pressed.
 *
 * Original: rogueKeyboard.c
 */
int rogueKeyboard_Update_4E89C5(void);
/**
 * @brief Ref-counted init (first call binds the state buffer and empties the ring).
 *
 * Original: rogueKeyboard.c
 */
int rogueKeyboard_Init_4E8C84(void);
/**
 * @brief Drops one reference, returns the new count.
 *
 * Original: rogueKeyboard.c
 */
int rogueKeyboard_Deinit_4E8CD9(void);
/**
 * @brief Service slot 2: drops all pending keys.
 */
int rogueKeyboard_FlushBuffer_4E8CEB(void);
/**
 * @brief Keyboard service slot 0: next game key code of the ring.
 * @param consume Non-zero to remove the key (the read index advances, 255 wraps to 0, only when the key
 *       is non-zero).
 * @return Game key code, or 0 when the ring is empty.
 */
int __cdecl rogueKeyboard_GetKey_4E8CFA(int consume);
/**
 * @brief Scan code of the next ring entry (the "modifiers" value), optionally consumed.
 * @param consume Non-zero to remove the entry when the value is non-zero.
 * @return Scan code (0x80 added for extended keys), or 0.
 * @details Not part of the service table.
 */
int __cdecl rogueKeyboard_GetModifierKey_4E8D47(int consume);
/**
 * @brief Read the pressed byte of one DirectInput key code from the shared keyboard buffer (@c
 *        game_KeyboardState_704980[index + 1]; byte 0 is the active flag).
 * @param index DIK_* code.
 * @return The key's pressed byte.
 */
int rogueKeyboard_GetKeyState_4E8D94(int index);
/**
 * @brief Keyboard service slot 1: is a game key code held.
 * @param keyCode Game key code with optional 0x4000 / 0x2000 modifier bits.
 * @return Down-state byte (0 or 0xFF), or 0.
 */
int __cdecl rogueKeyboard_IsKeyDown_4E8DA6(short keyCode);
/**
 * @brief Translates a Windows virtual key (plus scan code) into the game's key code.
 * @param uVirtKey Windows VK_* code.
 * @param uScanCode Scan code with 0x80 for extended keys.
 * @return Game key code, or 0 for a dead key.
 * @details Copies the shift state (scan 42 or 54) into VK_SHIFT of the ToAscii key table, then ToAscii:
 *          1 -> the character is the code; 2 (dead key) -> 0; 0 -> the table below (BS 8, TAB 9, ENTER
 *          13, ESC 27, SPACE 32, Ctrl 360, navigation 327..339, numeric pad 4138..4153, F1..F10
 *          315..324 or 340..349 with Shift, F11 352 / 350, F12 353 / 351, Num Lock 325, otherwise the
 *          virtual key itself).
 *
 * Original: rogueKeyboard.c
 */
int __cdecl rogueKeyboard_VirtKeyToGameCode_4E8EDB(unsigned int uVirtKey, unsigned int uScanCode);
/**
 * @brief Look a scan code up in @c input_ScanCodeTable_609ED8 and copy its key name into @p outName.
 * @param scanCode DIK_* code.
 * @param outName Receives the key name on a match; untouched otherwise.
 * @return 1 if the scan code is in the table, 0 otherwise.
 * @details Linear scan up to the @c scanCode == -1 sentinel.
 *
 * Original: rogueKeyboard.c
 */
int __cdecl rogueKeyboard_ScanToString_4E933B(int scanCode, char *outName);

/* ------------------------------------------------------------------ */
/*  Joystick module (rogueJoystick.c).                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize the rogue joystick module.
 * @param share LecShare vtable.
 * @param param Module parameter.
 * @return Always 0.
 * @details Registers @c LECMODULE=rogue_joystick + @c JOYSTICK=rogue.
 *
 * Original: rogueJoystick.c
 */
int __cdecl rogueJoystick_InitJoystickModule_4E8350(struct lec_share *share, void *param);

/**
 * @brief Unregister JOYSTICK + LECMODULE.
 */
int rogueJoystick_Shutdown_4E8398(void);
/**
 * @brief Ref-counted joystick init.
 */
int rogueJoystick_Startup_4E83BE(void);
/**
 * @brief Ref-counted joystick deinit.
 */
int rogueJoystick_Cleanup_4E83C8(void);
/**
 * @brief Per-frame poll of the preferred joystick; 1 when it was used.
 *
 * Original: rogueJoystick.c
 */
int rogueJoystick_Update_4E83D2(void);
/** @brief All stored axes, the hat as a direction mask and the button word. */
int __cdecl rogueJoystick_GetAxes_4E8885(int *outX, int *outY, int *outZ, int *outRx, int *outRy, int *outRz, int *outHatBits, int *outButtons);
/**
 * @brief Unreferenced stub that returns 0.
 */
int __cdecl rogueJoystick_sub_4E8391(void);
/** @brief Axes (raw / 8), button word and hat of the preferred joystick, set by rogueJoystick_Update_4E83D2. */
extern int rogueJoystick_JoystickX_657CE0, rogueJoystick_JoystickY_657CE4, rogueJoystick_JoystickZ_657CE8;
extern int rogueJoystick_JoystickRx_657CC8, rogueJoystick_JoystickRy_657CD4, rogueJoystick_JoystickRz_657CEC;
extern int rogueJoystick_JoystickButtons_657D00, rogueJoystick_JoystickPov_657CD0;

#ifdef __cplusplus
}
#endif
