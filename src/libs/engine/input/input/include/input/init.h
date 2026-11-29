/**
 * @file init.h
 * @brief Top-level input lifecycle entry.
 *
 * Corresponds to @c input_Init_586050 in the binary (previously
 * labelled @c gsys_InitializeInputManager_586050).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <windows.h>

/**
 * @brief Create the DirectInput factory and bring up the keyboard, joystick and mouse (in that order).
 * @return true on success, false if DirectInputCreateA fails (the joystick count and keyboard flag are
 *         cleared).
 *
 * Quirk: always requests DIRECTINPUT_VERSION 0x0500 (the binary requests 0x0300 on NT, platformType 2);
 *        di_Interface_7ACFA0 is reset to NULL on failure.
 */
bool input_Init_586050(void);

/**
 * @brief Stop pending FF effects and release the DirectInput devices and factory; safe to call
 *        repeatedly.
 *
 * Quirk: the binary skips the whole teardown on NT (platformType 2) and leaks the devices; here it
 *        always runs, with NULL guards.
 */
void input_Shutdown_5860C0(void);

/**
 * @brief Set the HINSTANCE used by @c input_Init_586050 for
 *        @c DirectInputCreateA.
 *
 * Parallel to the M7.1 HAL app-instance stub. Real production
 * wiring lands in M11 when @c boot.lib ports @c app_Instance_796620.
 * Call this once from @c WinMain before @c input_Init_586050.
 *
 * @param hInstance Module handle (pass the WinMain one).
 */
void input_SetAppInstance(HINSTANCE hInstance);

/**
 * @brief Read back the HINSTANCE previously pinned.
 *
 * @return The value last passed to @c input_SetAppInstance, or
 *         NULL if never set.
 */
HINSTANCE input_GetAppInstance(void);

/**
 * @brief Set the top-level HWND used by later
 *        @c SetCooperativeLevel calls (9.2 / 9.3).
 *
 * 9.1 stores + returns but does not consume. The wrapper pins
 * this from the WinForms demo's form handle.
 */
void input_SetAppWindow(HWND hwnd);

/**
 * @brief Read back the HWND previously pinned.
 */
HWND input_GetAppWindow(void);

#ifdef __cplusplus
}
#endif
