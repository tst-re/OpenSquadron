/**
 * @file game_input.c
 * @brief Platform check @c app_IsN64Platform.
 *
 * game_CalcDeltaTime_43D4FB lives in game_main_frontend.c and
 * game_PollFrontendInput_43E424 in game_frontend_input.c.
 *
 * input_GetButtonsPressed_43E4BE / input_ClearButtonsPressed_43E500 are in
 * input.lib (input_menu.c).
 *
 * Original source file: app.c.
 */

#include "game/game.h"
#include "gsys/platform.h" /* gsys_GetPlatformId_584570 */

/* ------------------------------------------------------------------ */
/*  app_IsN64Platform_43C1C2 -- 1-line wrapper                         */
/* ------------------------------------------------------------------ */

BOOL app_IsN64Platform_43C1C2(void) {
    return gsys_GetPlatformId_584570() == 1;
}
