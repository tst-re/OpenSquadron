/**
 * @file controller_pending_externs.c
 * @brief Placeholder for controller.lib cross-module storage (none left).
 *
 * Every other symbol controller.lib reaches outside its own module is
 * defined by its owning library (game, loadsave, mission, craft, pcCifr,
 * message, input) and resolves at the final application link.
 */

#include <stdint.h>

#include "internal/controller_internal.h"

/*
 * world_CraftSlots_704D40 (per-player craft slot array, one player, 0x2A0
 * bytes) is defined by world.lib (world_globals.c). This module touches only
 * cv.field_294 and cv.field_298 through its own layout declaration.
 */
