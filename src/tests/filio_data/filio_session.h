#pragma once

/**
 * @file filio_session.h
 * @brief Starts the FILIO chain of the engine on folders with BUNDLE files, for a test.
 *
 * The session runs the modules stdio, bundle, modfilio, ZFilio, cache and streamer through lecshare, with the wiring
 * of the game:
 *
 *     cache  ->  modfilio  ->  bundle  ->  folders of the test  ->  stdio
 *     streamer  ->  ZFilio  ->  modfilio
 *
 * The mods are up to the test: it starts them before the session. Without a start there are none.
 *
 * The layer of the test finds the BUNDLE files in the folders, so the working directory and the registry are not used.
 * It opens nothing but BUNDLE files, and only for reading: the session cannot change a file.
 */

#include <stdbool.h>

/** What happened in a session. */
struct test_filio_events
{
    int disk_requests;   /**< Times the bundle layer asked for the disk; the session answers that there is none. */
    int refused_opens;   /**< Opens for anything but reading a BUNDLE file. */
    int invalid_bundles; /**< Messages of the bundle layer about a file that is no bundle. */
    int reads;           /**< Reads from a BUNDLE file. */
    int open_files;      /**< BUNDLE files that are open. */
    int blocks;          /**< Memory blocks in use. */
};

/** The events since the start of the last session. */
extern struct test_filio_events test_filio_Events;

/**
 * @brief Starts the chain.
 * @param folders Folders to look for each BUNDLE file in, the first one that has it counts. The text is not copied.
 * @param folder_count Number of folders.
 * @return false when a module does not start.
 */
bool test_filio_StartSession(const char *const *folders, int folder_count);

/**
 * @brief Closes the archives and stops the chain. Does nothing without a session.
 *
 * Afterwards test_filio_Events.open_files and test_filio_Events.blocks are what the chain did not give back.
 */
void test_filio_StopSession(void);
