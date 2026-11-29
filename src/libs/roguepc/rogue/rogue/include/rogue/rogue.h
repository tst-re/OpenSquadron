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
 *   6.1 rogueMemory       -- @c MEMORY=rogue + @c MEMORY=rogue_debug
 *                            (this sub-milestone)
 *   6.2 rogueVideo        -- @c VIDEO=rogue + @c SPRITE=rogue
 *                            (depends on the minimal HAL stub)
 *   9.x rogueMouse        -- @c MOUSE=rogue                  (deferred)
 *   9.x rogueKeyboard     -- @c KEYBOARD=rogue               (deferred)
 *   9.x rogueJoystick     -- @c JOYSTICK=rogue               (deferred)
 *
 * Namespace prefix: rogue<Module>_  (camelCase, matching the
 *                                    @c videoRogue / @c rogueMemory
 *                                    source-file naming).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Placeholder umbrella init consumed by milestone-1 wrappers.
 *        Returns 0. Will be removed once the app layer drives the
 *        engine through @c lec_Initialize_50B720 directly.
 */
int rogue_Init(void);

#ifdef __cplusplus
}
#endif

#include "rogue/memory.h"
#include "rogue/video.h"
