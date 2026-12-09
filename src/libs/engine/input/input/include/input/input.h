/**
 * @file input.h
 * @brief Umbrella header for the input library.
 *
 * Pulls in every public declaration the library exposes, so
 * downstream consumers (app, wrappers) need a single
 * @c \#include "input/input.h".
 *
 * Contents:
 *   - init.h     -- input_Init_586050 / input_Shutdown_5860C0 + app-instance accessors
 *   - device.h   -- input_RegisterDevice_5860F0 / DetectDevices / PollAll
 *   - types.h    -- struct layouts + device-type enum
 *   - keyboard.h -- keyboard device public surface
 *   - mouse.h    -- mouse device public surface
 *   - wndproc.h  -- WndProc event queue
 *
 * joystick.h, menu.h and game_state.h are not pulled in; include them directly.
 */

#pragma once

#include "input/types.h"
#include "input/init.h"
#include "input/device.h"
#include "input/keyboard.h"
#include "input/mouse.h"
#include "input/wndproc.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Clear the FF key-slot array (16 slots) and the key map (128 entries) to key code -1.
 */
void input_InitKeyState_5852C0(void);

/**
 * @brief Read access to the 118-entry scan-code display table.
 *
 * @return Pointer to the file-scope table. Never NULL.
 */
const struct input_scancode_entry *input_GetScanCodeTable(void);

/**
 * @brief Length of the table returned by
 *        @c input_GetScanCodeTable (== 118, incl. sentinel).
 */
int input_GetScanCodeTableSize(void);

#ifdef __cplusplus
}
#endif
