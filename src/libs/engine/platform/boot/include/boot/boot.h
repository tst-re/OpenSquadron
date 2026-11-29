#pragma once

/**
 * @file boot.h
 * @brief Umbrella header for the boot layer.
 *
 * The boot library sits at the bottom of the engine stack (peer to
 * gsys.lib) and holds:
 *   - the RDTSC helpers used by HAL frame timing (tsc.h),
 *   - CPU frequency calibration and the game-thread x87 setup
 *     (calibration.h),
 *   - the game-thread lifecycle: startup, periodic timer, quit / done
 *     handshake, shutdown (lifecycle.h),
 *   - storage for the app-layer state globals (app_state.h) and the log
 *     entry points (log.h).
 *
 * Namespace prefix: boot_
 * Original source file: boot.c
 */

#include "boot/app_state.h"
#include "boot/calibration.h"
#include "boot/lifecycle.h"
#include "boot/log.h"
#include "boot/tsc.h"
