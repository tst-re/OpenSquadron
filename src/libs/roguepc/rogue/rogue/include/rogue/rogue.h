#pragma once

/**
 * @file rogue.h
 * @brief Umbrella header for the rogue.lib layer -- platform-native
 *        services that sit between the HAL and the OS-level APIs
 *        (Win32 heap, DirectInput devices, the locked HAL surface).
 *
 * The library is named after the @c crazyBastard / @c videoRogue source
 * tree in the original engine. It hosts the Rogue-prefixed LecShare
 * modules:
 *
 *   rogueMemory       -- @c MEMORY=rogue + @c MEMORY=rogue_debug
 *   rogueVideo        -- @c VIDEO=rogue + @c SPRITE=rogue
 *   rogueMouse        -- @c MOUSE=rogue
 *   rogueKeyboard     -- @c KEYBOARD=rogue
 *   rogueJoystick     -- @c JOYSTICK=rogue
 *
 * Namespace prefix: rogue<Module>_  (camelCase, matching the
 *                                    @c videoRogue / @c rogueMemory
 *                                    source-file naming).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Placeholder umbrella init: no-op, returns 0. Nothing calls it;
 *        the app layer brings the modules up through
 *        @c lec_Initialize_50B720.
 */
int rogue_Init(void);

#ifdef __cplusplus
}
#endif

#include "rogue/memory.h"
#include "rogue/video.h"
