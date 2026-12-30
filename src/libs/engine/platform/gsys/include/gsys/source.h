#pragma once

/**
 * @file source.h
 * @brief Sources of files that the resource manager asks before it looks in the archive.
 *
 * Namespace prefix: gsys_
 *
 * A source gives files by the name of a package and a path. It can replace a file of the archive and add a file the
 * archive does not have. The program fills in a @ref gsys_source and installs it with @ref gsys_AddSource. Type, length
 * and load then ask the sources in the order of their priority; a file that none of them has comes from the archive.
 *
 * Contract of a source:
 *
 * - **Balance.** Every find that gives a file is followed by exactly one release: at once when only the type or the
 *   length was asked for, else when the load has failed or the handle is freed. The only exception is a stop of the
 *   manager that has to terminate its worker, see @ref gsys_ShutdownResourceManager_586B50.
 * - **Same answer.** A caller asks for the length and then loads, which are two finds. Both have to give the same file
 *   with the same size. The size holds until the release. The one exception is a file that becomes unusable or usable
 *   between the two, for example because another program locks it: another source or the archive may then answer for one
 *   of them. The manager keeps every read inside the file that was loaded.
 * - **Threads.** find runs on the thread that calls the manager, one at a time. read runs on the worker, one at a time.
 *   release runs on either. A call on the worker can overlap a call on another thread, so a source protects the data that
 *   both use.
 * - **Forbidden.** A caller can hold the lock of the manager while it waits for the worker. No function of a source may
 *   call the resource manager, send or take messages, or wait for another thread. A lock of the source is allowed when
 *   whoever holds it follows the same rule. Files, memory and the log of gsys may be used.
 * - **Names.** Package and path are given as the caller wrote them. They match exactly, case included. A path is only
 *   compared with the files the source knows, never made into the name of a file on disk.
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** Number of sources that can be installed at a time. */
#define GSYS_SOURCE_COUNT 16

/** @brief A file, as the find of a source gives it. */
struct gsys_source_file
{
    void *file;      /**< Names the file for read and release. Only the source uses it, so any value is allowed. */
    int size;        /**< Size in bytes, 0 or more. A negative size is an error (logged): the next source is asked. */
    bool wantsCache; /**< true: every load reads the whole file into the cache, whatever the caller of the load says. */
    const char *origin; /**< Where the source has the file from, for the log line of a load. NULL when the name of the
                             source says enough. The text is valid until the release. */
};

/** @brief A source of files. The program owns it. It must stay valid and unchanged while it is installed. */
struct gsys_source
{
    const char *name; /**< Name for the log. */
    void *context;    /**< Given to every function; the manager does not use it. */

    /**
     * @brief Look for a file.
     * @param context The context of the source.
     * @param package Name of a registered package. Valid during the call only.
     * @param path Path in the package, with slashes; not empty and without a slash at the start. Valid during the call
     *        only.
     * @param [out] file Receives the file. All fields are 0 before the call.
     * @return true when the source has the file. false when it has not; then the next source is asked.
     * @details A lookup in all packages asks for each registered package. A file that the source has but cannot read is
     *          reported here: the source logs it and returns false. A missing file is no error and is not logged.
     */
    bool (*find)(void *context, const char *package, const char *path, struct gsys_source_file *file);

    /**
     * @brief Read a part of a file.
     * @param context The context of the source.
     * @param file The value find gave.
     * @param offset First byte, from the start of the file.
     * @param size Number of bytes, 0 or more. The range is inside the size find gave.
     * @param buffer Receives @p size bytes.
     * @return false when not all bytes could be read. The load or read then fails; no other source is asked.
     */
    bool (*read)(void *context, void *file, int offset, int size, void *buffer);

    /**
     * @brief End the use of a file that find gave.
     * @param context The context of the source.
     * @param file The value find gave.
     */
    void (*release)(void *context, void *file);
};

/**
 * @brief Install a source.
 * @param source The source. The program owns it and keeps it until @ref gsys_RemoveSource or the stop of the manager.
 * @param priority The source with the higher number is asked first. Of two with the same number, the one installed first
 *        is asked first.
 * @return true on success. false (logged) when the manager does not run, @p source is NULL or has no name or no function,
 *         it is installed already or @ref GSYS_SOURCE_COUNT sources are.
 * @details The manager starts without sources, and its stop removes them. Files that are loaded already stay as they
 *          are.
 * @note Do not change the sources between the length and the load of a file: the length may then be that of another file.
 */
bool gsys_AddSource(const struct gsys_source *source, int priority);

/**
 * @brief Remove a source.
 * @param source The source.
 * @return true on success. false (logged) when the manager does not run, the source is not installed or the worker cannot
 *         be asked to finish; then nothing is removed.
 * @details Waits until the asynchronous requests under way are done, also those for other files. It then frees all
 *          handles to files of the source with their cache blocks. A handle from a reply not yet taken is gone, too. The
 *          manager does not call the source afterwards.
 */
bool gsys_RemoveSource(const struct gsys_source *source);

#ifdef __cplusplus
}
#endif
