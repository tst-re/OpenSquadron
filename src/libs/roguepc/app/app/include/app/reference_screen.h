#pragma once

/**
 * @file reference_screen.h
 * @brief Screen size that the HUD, the subtitles and the cutscenes are laid out for.
 *
 * Positions and sizes are written for this screen and scaled to the current resolution. It does not change with the
 * size of the menu screen (@c rogue/menu_screen.h) or with the resolution of the player.
 */

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Reference screen size in pixels, and the view of the cutscenes with black bars. */
enum reference_screen_size
{
    REFERENCE_SCREEN_WIDTH = 640,
    REFERENCE_SCREEN_HEIGHT = 480,

    /** Bar above and below the view of a cutscene. */
    REFERENCE_LETTERBOX_BAR_HEIGHT = 70,
    REFERENCE_LETTERBOX_VIEW_HEIGHT = REFERENCE_SCREEN_HEIGHT - 2 * REFERENCE_LETTERBOX_BAR_HEIGHT
};

#ifdef __cplusplus
}
#endif
