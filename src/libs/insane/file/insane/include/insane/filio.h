#pragma once

/**
 * @file filio.h
 * @brief Shared @c insane_filio_vtable -- the 7-slot FILIO service
 *        ABI used across every lower FILIO layer (@c FILIO=insane_cache,
 *        @c FILIO=insane_bundle, @c FILIO=insane_zfilio) and consumed
 *        by @c Streamer, @c StdFile, and any module that stores a
 *        @c filio_vtable* obtained via @c GetService.
 *
 * Slot order and signatures mirror the canonical @c filio_vtable type
 * recovered from the binary (typelib index 215):
 *
 *   0. Open(path, mode)        -> handle*  (mode: fopen-style string)
 *   1. Close(handle)            -> int
 *   2. Read(handle, buf, n)     -> bytes read
 *   3. Write(handle, buf, n)    -> bytes written
 *   4. Tell(handle)             -> current pos
 *   5. Seek(handle, off, whence)-> int
 *   6. GetSize(handle)          -> size in bytes (seek-to-end helper)
 *
 * ASYMMETRY WITH @c FILIO=insane_stdio: the stdio layer's typed
 * @ref stdio_filio_vtable stores @c Flush (@c fflush) at slot 6
 * instead of @c GetSize. Stdio sits at the bottom of the stack and
 * consumers that dispatch through the generic @c filio_vtable* must
 * not resolve to @c FILIO=insane_stdio if they plan to call
 * @c GetSize. In shipped game code the asymmetry is latent because a
 * higher FILIO (cache / bundle / zfilio / stdfile) always wraps stdio.
 *
 * The top-level @c FILE=insane (StdFile) service has its own richer
 * 11-slot vtable with @c ReadLine / @c Printf / @c GetChar / @c PutChar
 * in addition to the above -- declared separately once milestone 5.6
 * lands.
 *
 * Namespace prefix: filio_ (shared)
 * Original source file group: STDIO.C / CACHE.C / BUNDLE.C / ZFILIO.C
 */

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

/**
 * @brief 7-slot FILIO service vtable (28 bytes on Win32).
 *
 * Every FILIO implementation (cache / bundle / zfilio) produces a
 * byte-compatible vtable with this shape; stdio's typed vtable shares
 * the size but differs at slot 6 (see file header).
 *
 * Original type: @c filio_vtable (@c Rogue Squadron.EXE typelib index 215).
 */
struct insane_filio_vtable {
    void  *(__cdecl *Open)   (const char *path, const char *mode);
    int    (__cdecl *Close)  (void *handle);
    int    (__cdecl *Read)   (void *handle, void *buffer, int size);
    int    (__cdecl *Write)  (void *handle, void *data, unsigned int size);
    int    (__cdecl *Tell)   (void *handle);
    int    (__cdecl *Seek)   (void *handle, int offset, int origin);
    int    (__cdecl *GetSize)(void *handle);
};

#ifdef __cplusplus
}
#endif
