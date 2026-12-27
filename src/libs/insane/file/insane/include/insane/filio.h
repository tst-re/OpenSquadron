#pragma once

/**
 * @file filio.h
 * @brief The table of a FILIO layer: one part of the file I/O chain.
 *
 * The layers stdio, bundle, ZFilio and cache each publish one table under the service name
 * @c FILIO=insane_<layer>. A layer calls the next one through @c FILIO.chainto. The service
 * @c FILE=insane_stdfile has a longer table of its own, @c stdfile_file_vtable (stdfile.h).
 *
 * Original source files: STDIO.C, CACHE.C, BUNDLE.C, ZFILIO.C
 */

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

/**
 * @brief The seven functions of a FILIO layer.
 */
struct insane_filio_vtable {
    void  *(__cdecl *Open)   (const char *path, const char *mode);
    int    (__cdecl *Close)  (void *handle);
    int    (__cdecl *Read)   (void *handle, void *buffer, int size);
    int    (__cdecl *Write)  (void *handle, void *data, unsigned int size);
    int    (__cdecl *Tell)   (void *handle);
    int    (__cdecl *Seek)   (void *handle, int offset, int origin);
    int(__cdecl *Flush)(void *handle);
};

#ifdef __cplusplus
}
#endif
