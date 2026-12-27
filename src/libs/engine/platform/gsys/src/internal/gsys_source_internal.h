#pragma once

/**
 * @file gsys_source_internal.h
 * @brief List of the sources of files, not part of the public API.
 *
 * These functions take no lock. The caller holds the lock of the manager for the list and for a lookup.
 * @ref gsys_SourceRead and @ref gsys_SourceRelease do not use the list, so the worker calls them without the lock.
 */

#include <stdbool.h>

#include "gsys/source.h"

/** A file of a source that is in use, by a request or a handle. */
struct gsys_source_ref
{
    const struct gsys_source *source; /**< NULL: no file of a source. */
    struct gsys_source_file file;     /**< What find gave. */
};

/** @brief Empty the list. */
void gsys_SourceReset(void);

/**
 * @brief Put a source into the list. Parameters and errors as in @ref gsys_AddSource.
 * @param source The source.
 * @param priority Its priority.
 * @return false on failure (logged).
 */
bool gsys_SourceInsert(const struct gsys_source *source, int priority);

/**
 * @brief Tell whether a source is in the list.
 * @param source The source.
 * @return true when it is.
 */
bool gsys_SourceIsInstalled(const struct gsys_source *source);

/**
 * @brief Take a source off the list.
 * @param source A source that is in the list. No request and no handle uses a file of it.
 */
void gsys_SourceTakeOff(const struct gsys_source *source);

/**
 * @brief Ask the sources for a file. A source with a higher priority is asked for all packages first.
 * @param [in,out] resourceIndex Package slot, or -1 for all packages; then it receives the slot of the file. A slot that
 *        is not in use has no files.
 * @param path Path of the file.
 * @param [out] ref Receives the file, which the caller gives back with @ref gsys_SourceRelease. No file when the result
 *        is false.
 * @return true when a source has the file.
 */
bool gsys_SourceFind(int *resourceIndex, const char *path, struct gsys_source_ref *ref);

/**
 * @brief Read a part of a file.
 * @param ref A file of a source.
 * @param offset First byte. The range is inside the file.
 * @param size Number of bytes.
 * @param buffer Receives @p size bytes.
 * @return false when the source could not read it.
 */
bool gsys_SourceRead(const struct gsys_source_ref *ref, int offset, int size, void *buffer);

/**
 * @brief Give a file back to its source. Does nothing without one.
 * @param ref The file; it is empty afterwards.
 */
void gsys_SourceRelease(struct gsys_source_ref *ref);
