/**
 * @file game_frontend_input.c
 * @brief Frontend controller edge tracking: reset, the controller-present
 *        query and the per-frame menu-button poll of the 4 frontend
 *        controllers (game_ButtonsPressed_647CF8 / game_ButtonsHeld_647D08).
 *
 * Original source file: the frontend input object file at 0x43E3D0 (source
 * file name unknown).
 */

#include <stdbool.h>
#include <stdint.h>

#include "game/frontend.h"
#include "game/game.h"      /* game_ButtonsPressed_647CF8 / game_ButtonsHeld_647D08 */
#include "input/menu.h"     /* input_GetMenuButtons_43E4D2 */

void game_ResetFrontendInput_43E3D0(void)
{
    uint8_t controller;

    for (controller = 0; controller < 4u; ++controller) {
        game_ButtonsPressed_647CF8[controller] = 0;
        game_ButtonsHeld_647D08[controller] = 0;
    }
}

bool __cdecl game_AlwaysTrue_43E41D(uint8_t controllerIndex)
{
    (void)controllerIndex;
    return 1;
}

void game_PollFrontendInput_43E424(void)
{
    unsigned int controller;
    int          buttons;

    for (controller = 0; controller < 4; ++controller) {
        game_ButtonsPressed_647CF8[controller] = input_GetMenuButtons_43E4D2((uint8_t)controller);
        buttons = game_ButtonsPressed_647CF8[controller];
        game_ButtonsPressed_647CF8[controller] = ~game_ButtonsHeld_647D08[controller] & buttons;
        game_ButtonsHeld_647D08[controller] |= buttons;
        game_ButtonsHeld_647D08[controller] &= buttons;   /* held ends up equal to the current buttons */
    }
}
