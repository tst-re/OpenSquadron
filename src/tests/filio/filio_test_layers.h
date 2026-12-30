#pragma once

/**
 * @file filio_test_layers.h
 * @brief A FILIO layer that keeps its files in memory, and the start of the bundle, ZFilio and cache layers, stdfile
 *        and the streamer above it.
 *
 * The layers of the engine get the next layer and their memory from the service table of the test, so no file system
 * and no lecshare is used. A test adds files with test_filio_AddFile, starts the layers it needs with
 * test_filio_StartBundle, test_filio_StartZfilio, test_filio_StartCache, test_filio_StartStdfile and
 * test_filio_StartStreamer, and ends with test_filio_StopLayers.
 */

#include "insane/filio.h"

/** The limits of the cache in the game. */
#define TEST_CACHE_TOTAL_LIMIT 5000000
#define TEST_CACHE_FILE_LIMIT 2000000

struct lec_share;
struct virtherc_vtable;

/** A file in memory. */
struct test_filio_file
{
    char name[300];
    unsigned char *data;
    int size;
};

/** The layer in memory. Names are compared without case, as on the disk. */
extern struct insane_filio_vtable test_filio_Memory;

/** Handles of the layer in memory that are open. */
extern int test_filio_OpenHandles;

/** Memory blocks the layers of the engine hold. */
extern int test_filio_Allocations;

/** The request for memory that gets none, counted from 1; 0 after test_filio_Reset: all get it. */
extern int test_filio_FailingAllocation;

/** Messages the layers of the engine printed. */
extern int test_filio_Messages;

/** Services the layers of the engine looked up and did not release. */
extern int test_filio_Services;

/** The service table of the test, for a layer that this file does not start. */
extern struct lec_share test_filio_Share;

/** The service VIRTHERC.debug; NULL after test_filio_Reset: there is none. */
extern struct virtherc_vtable *test_filio_DebugService;

/** @brief Removes all files from memory and sets the counters to 0. */
void test_filio_Reset(void);

/**
 * @brief Adds a file to the layer in memory, or replaces it.
 * @param name Path of the file.
 * @param data Its content; copied.
 * @param size Its length in bytes.
 */
void test_filio_AddFile(const char *name, const void *data, int size);

/**
 * @brief Looks up a file of the layer in memory.
 * @param name Path of the file, in any case.
 * @return The file, or NULL.
 */
struct test_filio_file *test_filio_FindFile(const char *name);

/**
 * @brief Starts the bundle layer, with an empty data path and no extra path.
 * @param lower The next layer.
 */
void test_filio_StartBundle(struct insane_filio_vtable *lower);

/**
 * @brief Starts the ZFilio layer, with the extensions .gz and .znm.
 * @param lower The next layer.
 */
void test_filio_StartZfilio(struct insane_filio_vtable *lower);

/**
 * @brief Starts the cache layer.
 * @param lower The next layer.
 * @param total_limit Bytes the cache may hold in all.
 * @param file_limit A file of this size or more is not kept.
 */
void test_filio_StartCache(struct insane_filio_vtable *lower, int total_limit, int file_limit);

/**
 * @brief Starts stdfile, the FILE service.
 * @param lower The next layer.
 */
void test_filio_StartStdfile(struct insane_filio_vtable *lower);

/**
 * @brief Starts the streamer.
 * @param lower The next layer.
 */
void test_filio_StartStreamer(struct insane_filio_vtable *lower);

/** @brief Stops the layers that run. */
void test_filio_StopLayers(void);
