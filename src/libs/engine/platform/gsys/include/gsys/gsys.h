#pragma once

/**
 * @file gsys.h
 * @brief Umbrella header for the GSYS platform layer.
 *
 * GSYS -- "Game Systems" -- is the lowest engine layer in the Scoundrel
 * runtime. It owns the Windows-specific primitives that every higher
 * layer builds on: memory allocation, threads and message queues, file
 * I/O, a first-fit cache, the resource package loader, and a tiny
 * DirectInput bootstrap. It also provides the engine-wide log sink.
 *
 * This header just re-exports the individual sub-system headers so that
 * application code can include a single file.
 *
 * Namespace prefix: gsys_
 * Original source file group: gsys.c
 */

#include "gsys/platform.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/thread.h"
#include "gsys/file.h"
#include "gsys/cache.h"
#include "gsys/resource.h"
/* Future milestones:
 *   #include "gsys/input.h"
 */
