#pragma once

/**
 * @file menu_screen.h
 * @brief Size of the screen that the menus draw on, and the values derived from it.
 *
 * The centers and the view heights are computed from the screen size and the bar heights. The size is independent of
 * the resolution of the missions (@c boot/default_display.h).
 */

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Menu screen size in pixels, its center, and the views of the menus with black bars. */
enum menu_screen_size
{
    MENU_SCREEN_WIDTH = 640,
    MENU_SCREEN_HEIGHT = 480,
    MENU_SCREEN_CENTER_X = MENU_SCREEN_WIDTH / 2,
    MENU_SCREEN_CENTER_Y = MENU_SCREEN_HEIGHT / 2,

    /** Bar above and below the view of the level and craft selection. */
    MENU_SELECT_BAR_HEIGHT = 70,
    MENU_SELECT_VIEW_HEIGHT = MENU_SCREEN_HEIGHT - 2 * MENU_SELECT_BAR_HEIGHT,

    /** Bar above and below the view of the briefing, the credits and the bonus menu. */
    MENU_SCROLL_BAR_HEIGHT = 90,
    MENU_SCROLL_VIEW_HEIGHT = MENU_SCREEN_HEIGHT - 2 * MENU_SCROLL_BAR_HEIGHT
};

#ifdef __cplusplus
}
#endif
