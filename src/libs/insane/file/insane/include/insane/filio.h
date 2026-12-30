#pragma once

/**
 * @file filio.h
 * @brief The table of a FILIO layer: one part of the file I/O chain.
 *
 * The layers stdio, bundle, ZFilio and cache each publish one table under the service name
 * @c FILIO=insane_<layer>, and the layer for files of mods under @c FILIO=modfilio (modfilio.h). A layer calls the
 * next one through @c FILIO.chainto. The service @c FILE=insane_stdfile has a longer table of its own,
 * @c stdfile_file_vtable (stdfile.h).
 *
 * Original source files: STDIO.C, CACHE.C, BUNDLE.C, ZFILIO.C
 */

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

/**
 * @brief The seven functions of a FILIO layer, with the contract a layer has to keep.
 *
 * A file can be open several times, and each handle has a position of its own. All calls come from one thread.
 * docs/architecture/insane/filio.md describes the contract with the layers.
 */
struct insane_filio_vtable
{
    /**
     * @brief Opens a file.
     * @param path Path as the game gives it, or a command such as "$PRE_DISK_SWAP$".
     * @param mode Mode string of @c fopen, in lower case.
     * @return A handle of this layer, or NULL; then nothing stays open.
     * @details A layer passes a path, a mode or a command it does not serve on to the next layer, unchanged. A command
     *          opens nothing.
     */
    void *(__cdecl *Open)(const char *path, const char *mode);

    /**
     * @brief Closes a file, once for each handle.
     * @param handle Handle from @c Open.
     * @return Without meaning: some layers return none.
     */
    int(__cdecl *Close)(void *handle);

    /**
     * @brief Reads bytes and moves the position by their number.
     * @param handle Handle from @c Open.
     * @param buffer Destination of @p size bytes.
     * @param size Number of bytes; 0 or less reads nothing.
     * @return 0 to @p size, less than @p size only at the end of the file or on an error; never negative.
     */
    int(__cdecl *Read)(void *handle, void *buffer, int size);

    /**
     * @brief Writes bytes and moves the position by their number.
     * @param handle Handle from @c Open.
     * @param data The bytes to write.
     * @param size Number of bytes; more than @c INT_MAX writes nothing.
     * @return Number of bytes written; 0 for a file that is read only.
     */
    int(__cdecl *Write)(void *handle, void *data, unsigned int size);

    /**
     * @brief Gives the position.
     * @param handle Handle from @c Open.
     * @return Position in bytes from the start of the file.
     */
    int(__cdecl *Tell)(void *handle);

    /**
     * @brief Moves the position.
     * @param handle Handle from @c Open.
     * @param offset Offset in bytes from @p origin.
     * @param origin 0 = start, 1 = current position, 2 = end.
     * @return 0, or a negative number on an error.
     * @details Callers may rely on positions from 0 to the size of the file only. Outside of it some layers clamp.
     */
    int(__cdecl *Seek)(void *handle, int offset, int origin);

    /**
     * @brief Writes buffered data to the file.
     * @param handle Handle from @c Open.
     * @return 0, also when there is nothing to write.
     */
    int(__cdecl *Flush)(void *handle);
};

#ifdef __cplusplus
}
#endif
