#pragma once

/**
 * @file script_builtins.h
 * @brief FCode builtin handlers of the two game.c object files at
 *        0x503610 (GAME vtable forwarders, game_vtable_builtins.c) and
 *        0x5036F0 (disk swap, script timing, animation, keyboard, registry,
 *        drawing and text builtins, game_script_builtins.c).
 *
 * The handlers are reached through the rows of game_BuiltinFuncs_60B470.
 * A row with flags 1 makes the dispatcher pass &thread->tickContext
 * (script_thread + 0x5480) as an extra leading argument: the timing
 * builtins read it as the thread tail (int *), the drawing builtins as a
 * script_gfx_context **.
 *
 * game_ShowDiskSwapPrompt_5036F0 (the bundle disk-swap callback of the same
 * object file) is declared in game/module_table.h.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\game.c
 */

#include "game/config.h"    /* enum game_config_category */
#include "script/types.h"   /* struct script_gfx_context */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  GAME vtable forwarders (0x503610..0x5036EF).                       */
/* ------------------------------------------------------------------ */

/**
 * @brief FCode builtin GetSavedGames: forwards its script argument to the GAME vtable slot
 *        GetSavedGames (game_GetSavedGames_4DCA6C).
 * @param scriptArg Script argument, passed through unchanged.
 * @return Result of the vtable slot (0).
 * @details Table row game_BuiltinFuncs_60B470: "GetSavedGames", 1 argument, flags 0. The slot
 *          implementation ignores the argument and returns 0, so the builtin always yields 0.
 */
int __cdecl game_GetSavedGames_503610(int scriptArg);

/**
 * @brief FCode builtin SetSavedGame: forwards three script arguments to the GAME vtable slot
 *        SetSavedGame (game_SetSavedGame_4DCA73).
 * @param scriptArg0 Script argument 1, passed through.
 * @param scriptArg1 Script argument 2, passed through.
 * @param scriptArg2 Script argument 3, passed through.
 * @return Result of the vtable slot (0).
 * @details Table row: "SetSavedGame", 3 arguments, flags 0. The slot ignores its arguments and returns
 *          0.
 */
int __cdecl game_SetSavedGame_503625(int scriptArg0, int scriptArg1, int scriptArg2);

/**
 * @brief FCode builtin GetHighScores: forwards its script argument to the GAME vtable slot
 *        GetHighScores (game_GetHighScores_4DCA7A).
 * @param scriptArg Script argument, passed through.
 * @return Result of the vtable slot (0).
 * @details Table row: "GetHighScores", 1 argument, flags 0. The slot ignores the argument and returns
 *          0.
 */
int __cdecl game_GetHighScores_503641(int scriptArg);

/**
 * @brief FCode builtin SetHighScore: forwards four script arguments to the GAME vtable slot
 *        SetHighScore (game_SetHighScore_4DCA81).
 * @param scriptArg0 Script argument 1, passed through.
 * @param scriptArg1 Script argument 2, passed through.
 * @param scriptArg2 Script argument 3, passed through.
 * @param scriptArg3 Script argument 4, passed through.
 * @return Result of the vtable slot (0).
 * @details Table row: "SetHighScore", 4 arguments, flags 4 (the dispatcher sign-extends the low 16 bits
 *          of the result). The slot ignores its arguments and returns 0.
 */
int __cdecl game_SetHighScore_503656(int scriptArg0, int scriptArg1, int scriptArg2, int scriptArg3);

/**
 * @brief FCode builtin StartGame: calls the GAME vtable slot StartGame (game_StartGame_4DCA08: leave
 *        the menu and load the active player's profile) and returns 1.
 * @return 1.
 * @details Table row: "StartGame", 1 argument, flags 0. The handler reads no argument; the script value
 *          is ignored. The slot's result is discarded.
 */
int __cdecl game_StartGame_503677(void);

/**
 * @brief FCode builtin PauseGame: calls the GAME vtable slot TogglePause (game_TogglePause_4DCA3A) and
 *        returns 1.
 * @return 1.
 * @details Table row: "PauseGame", 1 argument, flags 0. The handler reads no argument; the script value
 *          is ignored, so the call always toggles.
 */
int __cdecl game_PauseGame_503688(void);

/**
 * @brief FCode builtin GetGameData: forwards five script arguments to the GAME vtable slot QueryConfig
 *        (game_QueryConfig_4DCA88).
 * @param category Configuration category (game_config_category).
 * @param index1 First index inside the category.
 * @param index2 Second index.
 * @param index3 Third index.
 * @param outValue Receives the queried value (script passes an address).
 * @return Result of QueryConfig.
 * @details Table row: "GetGameData", 5 arguments, flags 0. The arguments keep their order from the
 *          script stack.
 */
int __cdecl game_GetGameData_50369A(enum game_config_category category, int index1, int index2,
                                    int index3, int *outValue);

/**
 * @brief FCode builtin SetGameData: forwards five script arguments to the GAME vtable slot SetConfig
 *        (game_SetConfig_4DCF42).
 * @param category Configuration category (game_config_category).
 * @param index1 First index inside the category.
 * @param index2 Second index.
 * @param index3 Third index.
 * @param value New value; the script passes a 32-bit word that SetConfig reads as a pointer or a value
 *       depending on the category.
 * @return Result of SetConfig.
 * @details Table row: "SetGameData", 5 arguments, flags 0. The arguments keep their order from the
 *          script stack.
 */
int __cdecl game_SetGameData_5036BF(enum game_config_category category, int index1, int index2,
                                    int index3, void *value);

/* ------------------------------------------------------------------ */
/*  Script builtins (0x5036F0..0x503E73).                              */
/* ------------------------------------------------------------------ */

/**
 * @brief FCode builtin wor_SetDiskMessage: replaces the disk-swap prompt text.
 * @param message New prompt text, or NULL. A /KEY/fallback text is looked up in language.tab when the
 *        prompt is shown. %d = disk number, %% = a percent sign; every other % is shown as it is.
 * @return 0.
 * @details Copies @p message into game_DiskSwapMessage_619860 (200 bytes) when @p message is non-NULL
 *          and strlen(message) < 200 (unsigned compare); otherwise the current text stays. Also called
 *          by game_PostInit_4EC466 with the "reinsert CD" text. Table row: "wor_SetDiskMessage", 1
 *          argument, flags 0.
 */
int __cdecl game_SetDiskSwapMessage_50376F(char *message);

/**
 * @brief FCode builtin Sleep: yields the calling script thread until the next tick.
 * @param threadTail Address of script_thread.tickContext of the caller.
 * @return 0.
 * @details Table row: "Sleep", 0 arguments, flags 1, so the dispatcher passes &thread->tickContext
 *          (script_thread + 0x5480) as the leading argument. threadTail[2] is script_thread.yieldFlag
 *          (+0x5488); setting it to 1 ends the thread's step after this call.
 */
int __cdecl game_ScriptSleep_5037A0(int *threadTail);

/**
 * @brief FCode builtin Delay: waits delayHundredths * 1/100 s, either by re-running the call every tick
 *        (delay >= 0) or by blocking (delay < 0).
 * @param threadTail Address of script_thread.tickContext of the caller.
 * @param delayHundredths Delay in 1/100 s; negative = blocking wait of -delay.
 * @return 0.
 */
int __cdecl game_ScriptDelay_5037B1(int *threadTail, int delayHundredths);

/**
 * @brief FCode builtin GetTicks: returns the timer counter in 1/100 s.
 * @return Elapsed time in hundredths of a second.
 * @details timer_GetTicks_552D58 / 11931 (signed division; the counter runs at 1193180 counts per
 *          second). Table row: "GetTicks", 0 arguments, flags 0.
 */
int __cdecl game_ScriptGetTicks_50386A(void);

/**
 * @brief FCode builtin Priority: moves the calling script thread to another tick group.
 * @param threadTail Address of script_thread.tickContext of the caller.
 * @param tickGroup New tick group id (16 bits).
 * @return 0.
 * @details Table row: "Priority", 1 argument, flags 1 (leading &thread->tickContext). Stores the low 16
 *          bits of the argument at threadTail + 0xC = script_thread.tickGroupId (+0x548C); the script
 *          tick pass only runs the threads whose tickGroupId equals the requested group.
 */
int __cdecl game_ScriptPriority_503888(int *threadTail, short tickGroup);

/**
 * @brief FCode builtin anm_AnimPlay: plays an animation file into the screen with ESC = abort and SPACE
 *        = pause.
 * @param basePath Directory prefix.
 * @param fileName Animation file name.
 * @param fps Playback rate; 0 selects 15 inside Play.
 * @param x Destination left edge.
 * @param y Destination top edge.
 * @param width Render bitmap width.
 * @param height Render bitmap height.
 * @param loopCount Number of plays (0 = endless inside Play); negative = -loopCount plays without the
 *       final full-screen dirty rect.
 * @return Play result (0 on success, the open status otherwise).
 */
int __cdecl game_AnimPlay_50389A(const char *basePath, const char *fileName, int fps,
                                 int x, int y, int width, int height, int loopCount);

/**
 * @brief FCode builtin anm_AnimSetRate: empty handler.
 * @return 0.
 * @details Table row: "anm_AnimSetRate", 1 argument, flags 0; the argument is not read.
 */
int __cdecl game_AnimSetRate_503A5D(void);

/**
 * @brief FCode builtin ctl_KeyboardQuery: returns whether a key is held.
 * @param scanCode Game key code.
 * @return Key state from IsKeyDown.
 * @details Forwards to Keyboard IsKeyDown (rogueKeyboard_IsKeyDown_4E8DA6), which reads the low 16 bits
 *          of the code (bit 0x4000 = Alt, 0x2000 = Ctrl required). Table row: "ctl_KeyboardQuery", 1
 *          argument, flags 0.
 */
int __cdecl game_KeyboardQuery_503A64(int scanCode);

/**
 * @brief FCode builtin reg_RegistrySetEntry: sets the four key names used by all later registry reads
 *        and writes.
 * @param software First key below HKEY_LOCAL_MACHINE.
 * @param company Company key.
 * @param product Product key.
 * @param version Version key.
 * @return Open's char * result (address of the version buffer) as int.
 * @details Forwards to Registry Open (registry_Open_552581), which strcpy's the four strings into the
 *          key-name buffers (HKLM -> software -> company -> product -> version). Table row:
 *          "reg_RegistrySetEntry", 4 arguments, flags 0.
 */
int __cdecl game_RegistrySetEntry_503A79(char *software, char *company, char *product, char *version);

/**
 * @brief FCode builtin reg_RegistryWriteValue: writes a 4-byte integer value.
 * @param name Value name.
 * @param value 32-bit value.
 * @return 0 on success, -1 on failure.
 * @details Registry SetInt -> SetValue(name, &value, 4): RegSetValueExA with type REG_DWORD. Table row:
 *          "reg_RegistryWriteValue", 2 arguments, flags 0.
 */
int __cdecl game_RegistryWriteValue_503A99(const char *name, int value);

/**
 * @brief FCode builtin reg_RegistryReadValue: reads a 4-byte integer value.
 * @param name Value name.
 * @return The value, or -1.
 * @details Registry GetInt -> GetValue(name, &value, 4); value starts at -1 and stays -1 when the read
 *          fails. Table row: "reg_RegistryReadValue", 1 argument, flags 0.
 */
int __cdecl game_RegistryReadValue_503AB2(const char *name);

/**
 * @brief FCode builtin reg_RegistryWriteData: writes size raw bytes.
 * @param name Value name.
 * @param data Bytes to store.
 * @param size Byte count.
 * @return 0 on success, -1 on failure.
 * @details Registry SetValue: RegSetValueExA with type REG_DWORD (4) whatever the size. Table row:
 *          "reg_RegistryWriteData", 3 arguments, flags 0.
 */
int __cdecl game_RegistryWriteData_503AC7(const char *name, unsigned char *data, unsigned long size);

/**
 * @brief FCode builtins reg_RegistryReadData and reg_RegistryReadString: read up to maxSize raw bytes
 *        of a value.
 * @param name Value name.
 * @param buffer Destination.
 * @param maxSize Buffer size in bytes.
 * @return 0 on success, -1 on failure (or NULL name / buffer).
 * @details Registry GetValue: RegQueryValueExA with the value type ignored and the returned length
 *          discarded; a string read gets no extra terminator. Both table rows ("reg_RegistryReadData",
 *          "reg_RegistryReadString") point at this handler with 3 arguments, flags 0.
 */
int __cdecl game_RegistryReadData_503AE3(const char *name, unsigned char *buffer, int maxSize);

/**
 * @brief FCode builtin reg_RegistryWriteString: writes a string including its terminating NUL.
 * @param name Value name.
 * @param value NUL-terminated text.
 * @return 0 on success, -1 on failure.
 * @details Registry SetString -> SetValue(name, value, strlen(value) + 1) (type REG_DWORD, see
 *          game_RegistryWriteData_503AC7). Table row: "reg_RegistryWriteString", 2 arguments, flags 0.
 */
int __cdecl game_RegistryWriteString_503AFF(const char *name, char *value);

/**
 * @brief FCode builtins gra_DrawRect and gra_DrawRectAlpha: draws a one-pixel rectangle outline.
 * @param scriptCtx &thread->tickContext (points at the gfx context).
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param color Colour word (see bitmap_DrawHLine_531BEE).
 * @return 0.
 */
int __cdecl game_DrawRect_503B18(struct script_gfx_context **scriptCtx,
                                 int x, int y, int width, int height, int color);

/**
 * @brief Alpha rectangle outline: blends the four one-pixel edges with alpha, then draws the same
 *        outline opaque.
 * @param scriptCtx &thread->tickContext (points at the gfx context).
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param color Colour (red, green, blue bytes, low byte first).
 * @param alpha Blend factor 0..255.
 * @return 0.
 */
int __cdecl game_DrawRectAlpha_503B64(struct script_gfx_context **scriptCtx,
                                      int x, int y, int width, int height, int color, int alpha);

/**
 * @brief FCode builtin gra_DrawBox: fills a rectangle with one colour.
 * @param scriptCtx &thread->tickContext (points at the gfx context).
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param color 32-bit fill colour.
 * @return 0.
 * @details Table row "gra_DrawBox", 5 arguments, flags 1. Adds (x, y, width, height) to the dirty-rect
 *          list, then bitmap_FillRect_530830 with the full 32-bit colour argument (low byte = palette
 *          index for an indexed bitmap, otherwise converted with bitmap_ConvertFromARGB32_53000E). The
 *          wrapper does no clipping: the dirty rectangle is unclipped, the bitmap routine clips to
 *          clipRect (or to the bitmap when clipRect is NULL).
 */
int __cdecl game_DrawBox_503C86(struct script_gfx_context **scriptCtx,
                                int x, int y, int width, int height, int color);

/**
 * @brief FCode builtin gra_DrawBoxAlpha: blends a filled rectangle over the existing pixels.
 * @param scriptCtx &thread->tickContext (points at the gfx context).
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param color Colour (red, green, blue bytes, low byte first) or palette index.
 * @param alpha Blend factor 0 (transparent) .. 255 (opaque).
 * @return 0.
 * @details Table row "gra_DrawBoxAlpha", 6 arguments, flags 1. Adds (x, y, width, height) to the
 *          dirty-rect list, then bitmap_AlphaFillRect_532030 (indexed bitmaps: solid fill with the low
 *          byte of color; others: per channel dst = LUT[255 - alpha][dst] + LUT[alpha][src]). The
 *          wrapper does no clipping.
 */
int __cdecl game_DrawBoxAlpha_503CD2(struct script_gfx_context **scriptCtx,
                                     int x, int y, int width, int height, int color, int alpha);

/**
 * @brief FCode builtin gra_DrawLine: draws a line and marks its bounding box dirty.
 * @param scriptCtx &thread->tickContext (points at the gfx context).
 * @param x1 Start x.
 * @param y1 Start y.
 * @param x2 End x.
 * @param y2 End y.
 * @param color Line colour.
 * @return 0.
 * @details Table row "gra_DrawLine", 5 arguments, flags 1. dy = |y1 - y2|, dx = |x1 - x2| (signed int),
 *          yMin = min(y1, y2), xMin = min(x1, x2); adds (xMin, yMin, dx + 1, dy + 1) to the dirty-rect
 *          list, then bitmap_DrawLine_5309E0(x1, y1, x2, y2, color). The wrapper does no clipping.
 */
int __cdecl game_DrawLine_503D22(struct script_gfx_context **scriptCtx,
                                 int x1, int y1, int x2, int y2, int color);

/**
 * @brief FCode builtin gra_XYPrintTres: empty handler that returns -1.
 * @return -1.
 * @details Table row "gra_XYPrintTres", 6 arguments, flags 1; neither the leading context nor the
 *          script arguments are read.
 */
int __cdecl game_XYPrintTres_503DE5(void);

/**
 * @brief FCode builtin gra_XYPrintf: formats and draws text with the default font and marks the covered
 *        rows dirty.
 * @param scriptCtx &thread->tickContext (points at the gfx context).
 * @param x Text left edge.
 * @param y Text top edge.
 * @param color Text colour.
 * @param blitMode Text blit mode (text_DrawText_554350).
 * @param flags Text layout flags.
 * @param format printf format.
 * @param arg1 Format argument 1.
 * @param arg2 Format argument 2.
 * @param arg3 Format argument 3.
 * @param arg4 Format argument 4.
 * @param arg5 Format argument 5.
 * @param arg6 Format argument 6.
 * @return 0.
 */
int __cdecl game_XYPrintf_503DED(struct script_gfx_context **scriptCtx, int x, int y,
                                 int color, int blitMode, int flags, char *format,
                                 int arg1, int arg2, int arg3, int arg4, int arg5, int arg6);

#ifdef __cplusplus
}
#endif
