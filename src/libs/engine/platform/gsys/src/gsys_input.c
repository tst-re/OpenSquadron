/**
 * @file gsys_input.c
 * @brief GSYS Input Manager -- stub.
 *
 * Original source file: gsys.c (input bootstrap, 0x586050).
 *
 * The real body at this address is @c input_Init_586050 in input.lib
 * (src/libs/engine/input). This translation unit only keeps a
 * placeholder symbol with a no-op body that logs one line and returns
 * success; nothing calls it.
 */

#include "gsys/log.h"

/** @brief Initialise the input subsystem. */
char gsys_InitializeInputManager_586050(void) {
    /* STUB */
    gsys_log_588F60("[gsys] input manager init deferred (HAL not ready)\n");
    return 1;
}
