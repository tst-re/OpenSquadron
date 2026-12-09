#pragma once

/**
 * @file lecshare.h
 * @brief Umbrella header for the LecShare module system and service registry.
 *
 * LecShare is the flat service registry that sits on top of GSYS. Every
 * higher engine subsystem (INSANE, HAL/rogue, SWE, game) registers its
 * entry points as a named service and locates peers through a pair of
 * lookup calls (@c GetService / @c FindService). LecShare also drives
 * module lifecycle (Init -> BatchSubscribe -> Startup -> Cleanup ->
 * BatchUnsubscribe -> Shutdown).
 *
 * This header re-exports the individual sub-system headers so that
 * application code can include a single file.
 *
 * Sub-system headers:
 *   strings.h, config.h, log.h -- strings, config parser, log ring.
 *   registry.h                 -- service registry core.
 *   subscribe.h                -- GetService + BatchSubscribe / BatchUnsubscribe.
 *   lifecycle.h                -- Initialize / Shutdown / Startup / Cleanup.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary)
 */

#include "lecshare/types.h"
#include "lecshare/strings.h"
#include "lecshare/config.h"
#include "lecshare/log.h"
#include "lecshare/registry.h"
#include "lecshare/subscribe.h"
#include "lecshare/lifecycle.h"
