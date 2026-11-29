/**
 * @file gsys_input.c
 * @brief GSYS Input Manager -- stub.
 *
 * Original source file: gsys.c (input bootstrap, 0x586050).
 *
 * The real implementation chains into @c di_* (DirectInput) and
 * @c input_* (mid-level polling) which live in rogue.lib. Those modules
 * are not ported yet (milestone 9), so this translation unit currently
 * exposes just the function symbol with a safe no-op body. Boot code
 * can call it; it will log an informational line and return success so
 * the startup chain proceeds without input devices.
 */

#include "gsys/log.h"

/** @brief Initialise the input subsystem. */
char gsys_InitializeInputManager_586050(void) {
    /* STUB */
    gsys_log_588F60("[gsys] input manager init deferred (HAL not ready)\n");
    return 1;
}
