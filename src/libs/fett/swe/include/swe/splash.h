#pragma once

/**
 * @file splash.h
 * @brief SWE centered splash / "loading" message panel API.
 *
 * Ported from swe.c (swe_ShowSplashMessage_507878 / swe_HideSplashMessage_5079EE
 * / swe_DrawSplashText_50777C). Consumed by the bundle disk-swap retry loop
 * (game_ShowDiskSwapPrompt_5036F0).
 *
 * Namespace prefix: swe_
 * Original source file: D:\Scoundrel\Code\Fett\source\swe.c
 */

struct gui_window;

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Formatted splash message scratch (binary char[200] @ 0x6AE438). */
extern char swe_SplashTextBuffer_6AE438[200];

/**
 * @brief Panel paint callback of the splash: black fill, gray border and the message centred on the
 *        root bitmap (paint message 0 only).
 * @param window Splash panel.
 * @param msg Window message (0 = paint).
 * @param submsg Unused.
 * @param callbackData Splash text (swe_SplashTextBuffer_6AE438).
 * @param clipRect Unused.
 * @param flags Unused.
 * @param param1 Unused.
 * @param param2 Unused.
 * @return 0.
 */
int __cdecl swe_DrawSplashText_50777C(struct gui_window *window, int msg, int submsg, int callbackData,
                                      char *clipRect, int flags, int param1, int param2);

/**
 * @brief Format + show a centered splash message panel.
 * @param format printf-style format string.
 * @return GUI panel window, or NULL on failure.
 */
struct gui_window *swe_ShowSplashMessage_507878(char *format, ...);

/**
 * @brief Destroy a splash panel + free its bitmap.
 * @param panel GUI panel returned by swe_ShowSplashMessage (NULL == no-op).
 * @return 0.
 */
int __cdecl swe_HideSplashMessage_5079EE(struct gui_window *panel);

#ifdef __cplusplus
}
#endif
