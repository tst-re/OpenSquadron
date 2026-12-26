#pragma once

/**
 * @file gsys_test_session.h
 * @brief Runs the resource manager of gsys in a test: synthetic archives, start and stop, reading a file.
 *
 * A test builds packages with test_gsys_InitPackage and test_gsys_AddFile, puts them into an archive and writes it with
 * test_gsys_WriteArchive. test_gsys_StartSession and test_gsys_StartManager start the engine on it, and
 * test_gsys_ReadFile reads a file as the game does.
 *
 * test_gsys_StartGameSession starts the engine on an archive that exists, such as the player's. It never writes to that
 * folder.
 *
 * The engine names its semaphores after the number of the thread, so two processes that use gsys at the same time (the
 * game or another test) would share them. A session refuses to start while the names are in use.
 */

#include <stdbool.h>
#include <stdint.h>

#include "gsys/resource.h"
#include "gsys/thread.h"

#define TEST_CACHE_SIZE (64 * 1024)

/** Size of the cache in a game session, as in the game. */
#define TEST_GAME_CACHE_SIZE 5242880

#define TEST_MAX_ENTRIES 16
#define TEST_MAX_PACKAGES 16
#define TEST_MAX_PAYLOAD (24 * 1024)
#define TEST_MAX_ARCHIVE (64 * 1024)

/** Size of a package header with the zeros that follow it; the first file starts here. */
#define TEST_PACKAGE_HEADER_SIZE 16

/** A package under construction. A test may change entries and header fields to damage it. */
struct test_gsys_package
{
    int data_start;     /**< Offset of the directory; test_gsys_AddPackage sets it when it is 0. */
    int directory_size; /**< Size of the directory in bytes; test_gsys_AddPackage sets it when it is 0. */
    int entry_count;
    int payload_size;
    struct gsys_resource_entry entries[TEST_MAX_ENTRIES];
    uint8_t payload[TEST_MAX_PAYLOAD];
};

/** The two files of an archive, as they go to the disk. */
struct test_gsys_archive
{
    int package_count;
    int data_size;
    struct gsys_resource_dictionary dictionary[TEST_MAX_PACKAGES];
    uint8_t data[TEST_MAX_ARCHIVE];
};

/* Archives */

/**
 * @brief Empties a package.
 * @param package The package.
 */
void test_gsys_InitPackage(struct test_gsys_package *package);

/**
 * @brief Adds a plain file to the package.
 * @param package The package.
 * @param name Name of at most 16 characters, without a folder.
 * @param data Content, or NULL for an entry without data of its own (the test sets the offset).
 * @param size Size in bytes.
 * @return The entry, valid as long as the package.
 */
struct gsys_resource_entry *test_gsys_AddFile(struct test_gsys_package *package, const char *name, const void *data,
                                              int size);

/**
 * @brief Starts a directory: the entries added until test_gsys_CloseDirectory are in it.
 * @param package The package.
 * @param name Name of at most 16 characters, without a folder.
 * @return The entry of the directory.
 */
struct gsys_resource_entry *test_gsys_OpenDirectory(struct test_gsys_package *package, const char *name);

/**
 * @brief Ends a directory.
 * @param package The package.
 * @param directory The entry test_gsys_OpenDirectory gave.
 */
void test_gsys_CloseDirectory(struct test_gsys_package *package, struct gsys_resource_entry *directory);

/**
 * @brief Empties an archive. Its data starts with 16 bytes that belong to no package.
 * @param archive The archive.
 */
void test_gsys_InitArchive(struct test_gsys_archive *archive);

/**
 * @brief Appends a package to the archive.
 * @param archive The archive.
 * @param name Name for gsys_RegisterResource_586B90, at most 15 characters.
 * @param package The package; its data_start and directory_size are filled in when they are 0.
 */
void test_gsys_AddPackage(struct test_gsys_archive *archive, const char *name, struct test_gsys_package *package);

/**
 * @brief Writes the archive to data.hdr and data.dat in the temporary folder of the session.
 * @param archive The archive.
 * @return true on success, false also in a game session.
 */
bool test_gsys_WriteArchive(const struct test_gsys_archive *archive);

/**
 * @brief Deletes a file from the temporary folder of the session.
 * @param name data.hdr or data.dat.
 * @return true on success, false also in a game session.
 */
bool test_gsys_DeleteFile(const char *name);

/**
 * @brief Makes a part of data.dat unreadable for the engine until test_gsys_UnlockData.
 * @param offset Start of the part in the file.
 * @param size Size of the part in bytes.
 * @return true on success, false also in a game session or while a part is locked.
 */
bool test_gsys_LockData(int offset, int size);

/** @brief Ends test_gsys_LockData. Safe without a lock. */
void test_gsys_UnlockData(void);

/* Session */

/**
 * @brief Starts the services below the resource manager, and the calling thread.
 * @return false when a step failed, a session runs already or another process uses the semaphore names of gsys.
 * @details Creates a temporary folder. Ends the program with a message when it runs longer than 60 seconds: the engine
 *          waits for its worker thread without a limit.
 */
bool test_gsys_StartSession(void);

/**
 * @brief Starts the same services on a folder that holds data.hdr and data.dat, with the heap and cache of the game.
 * @param folder The folder; it is only read from.
 * @return false when a step failed, the path is too long, a session runs already or another process uses the semaphore
 *         names of gsys.
 * @details There is no temporary folder, so test_gsys_WriteArchive and test_gsys_DeleteFile fail. The limit of 60
 *          seconds applies here too.
 */
bool test_gsys_StartGameSession(const char *folder);

/** @brief Stops everything the session started and deletes its temporary folder. Safe after a failed start. */
void test_gsys_StopSession(void);

/**
 * @brief Starts the resource manager on data.hdr and data.dat of the session.
 * @return The result of gsys_SetupPCResourceManager_586A00.
 */
bool test_gsys_StartManager(void);

/**
 * @brief Starts the resource manager with another size of the cache.
 * @param cache_size Size in bytes, 0 for no cache.
 * @return The result of gsys_SetupPCResourceManager_586A00.
 */
bool test_gsys_StartManagerWithCache(unsigned int cache_size);

/** @brief Stops the resource manager when it runs. */
void test_gsys_StopManager(void);

/**
 * @brief Gives the temporary folder of the session.
 * @return The path, empty without a session and in a game session.
 */
const char *test_gsys_TempFolder(void);

/**
 * @brief Gives the thread index that loads and reads are called with.
 * @return The index, 0 without a session.
 * @details A gsys thread that is created and never started: the test itself takes the messages of its queue.
 */
int test_gsys_Thread(void);

/* Files */

/**
 * @brief Reads the start of a file through the engine: load, read, unload, as the game does.
 * @param package Package index, or -1 for all packages.
 * @param path Path of the file.
 * @param load_flags 0 = read from the archive, GSYS_LOAD_PRELOAD_INTO_CACHE = through the cache.
 * @param buffer Receives the data.
 * @param size Number of bytes, at most the length of the file.
 * @return false when the file is missing or a step failed.
 */
bool test_gsys_ReadFile(int package, const char *path, int16_t load_flags, void *buffer, int size);

/**
 * @brief Waits until replies to asynchronous requests are in the queue, and leaves them there.
 * @param count Number of replies.
 * @return false when they have not come within 5 seconds.
 */
bool test_gsys_WaitReplies(int count);

/**
 * @brief Waits for a reply and takes it from the queue.
 * @return The message of the request, or NULL when none has come within 5 seconds.
 */
struct gsys_job_message *test_gsys_TakeReply(void);
