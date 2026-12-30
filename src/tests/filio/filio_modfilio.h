#pragma once

/**
 * @file filio_modfilio.h
 * @brief Starts the layer for files of mods above the layers of filio_test_layers.h.
 */

#include "insane/filio.h"

/**
 * @brief Starts the layer. The mods are up to the test.
 * @param lower The next layer.
 */
void test_filio_StartModfilio(struct insane_filio_vtable *lower);

/** @brief Stops the layer, after test_filio_StopLayers as in the game. Does nothing when it does not run. */
void test_filio_StopModfilio(void);
