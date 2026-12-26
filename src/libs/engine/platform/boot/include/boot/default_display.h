#pragma once

/**
 * @file default_display.h
 * @brief Display resolution used until the player's configuration sets one.
 *
 * Separate from @c boot/app_state.h, so that files that see the launch settings through @c app/app.h can use it.
 */

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Start resolution, also used when the configured display mode is unknown. */
enum app_default_resolution
{
    APP_DEFAULT_X_RESOLUTION = 640,
    APP_DEFAULT_Y_RESOLUTION = 480
};

#ifdef __cplusplus
}
#endif
