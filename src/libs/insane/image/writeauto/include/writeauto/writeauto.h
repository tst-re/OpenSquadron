#pragma once

/**
 * @file writeauto.h
 * @brief WRITEAUTO -- the auto-format WRITEANIM writer.
 *
 * @c Init registers the @c LECMODULE=insane_writeauto lifecycle module and
 * the @c WRITEANIM=insane_auto service (@ref writeauto_WriteanimVtable_636048).
 * WRITEAUTO owns no file format: @c Open walks every published @c WRITEANIM
 * writer (resolved through @c WRITEANIM.chainto) once, binds the first whose
 * @c CanWrite accepts the filename and wraps its handle in a
 * @ref writeauto_wrapper; the frame slots forward to that writer.
 * @c GetInfo (queries 100..119) enumerates the extensions of all other
 * writers.
 *
 * @c WRITEANIM.app has no config entry, so @c insane_WriteAnim_708650 binds
 * the first registered writer, which is this module.
 *
 * Namespace prefix: writeauto_
 * Original source file: Writauto.c (F:\\btm\\INSANE\\source\\image\\Writauto.c)
 */

#include <stddef.h>           /* offsetof */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap */
#include "insane/services.h"  /* struct insane_writeanim_vtable, hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 8-byte auto-writer handle: the bound sub-writer and its handle.
 *
 * Original: writeauto_wrapper (8 bytes).
 */
struct writeauto_wrapper {
    struct insane_writeanim_vtable *writer;    /**< +0x00 Sub-writer vtable (service reference held). */
    void                           *subHandle; /**< +0x04 Sub-writer handle. */
};
_Static_assert(sizeof(struct writeauto_wrapper) == 8, "writeauto_wrapper must be 8 bytes");
_Static_assert(offsetof(struct writeauto_wrapper, writer)    == 0x00, "writeauto_wrapper.writer @ 0x00");
_Static_assert(offsetof(struct writeauto_wrapper, subHandle) == 0x04, "writeauto_wrapper.subHandle @ 0x04");

/* ------------------------------------------------------------------ */
/*  Globals (defined in writeauto.c)                                   */
/* ------------------------------------------------------------------ */

/** @brief Lifecycle vtable registered as @c LECMODULE=insane_writeauto. Original: 0x636038. */
extern struct lec_module_vtable writeauto_ModuleVtable_636038;
/** @brief WRITEANIM vtable registered as @c WRITEANIM=insane_auto. Original: 0x636048. */
extern struct insane_writeanim_vtable writeauto_WriteanimVtable_636048;

/** @brief MEMORY.workspace service. Original: 0x6C52B4. */
extern struct memory_buffers_vtable *writeauto_MemoryService_6C52B4;
/** @brief FILE.io service (acquired, never called). Original: 0x6C52B8. */
extern struct stdfile_file_vtable   *writeauto_FileService_6C52B8;
/** @brief LecShare interface cached by Init. Original: 0x6C52BC. */
extern struct lec_share             *writeauto_Share_6C52BC;
/** @brief Module parameter cached by Init, passed to GetService. Original: 0x6C52C0. */
extern void                         *writeauto_Config_6C52C0;

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers @c LECMODULE=insane_writeauto and @c WRITEANIM=insane_auto.
 * @param share LecShare interface (cached).
 * @param param Module-table parameter (cached, passed to GetService).
 * @return Always 0.
 */
int __cdecl writeauto_Init_536830(struct lec_share *share, void *param);

/**
 * @brief Unregisters @c WRITEANIM=insane_auto and @c LECMODULE=insane_writeauto.
 * @return Result of the last UnregisterService call.
 */
int __cdecl writeauto_Shutdown_536871(void);

/**
 * @brief Acquires the MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 (with a log message) when a service is missing.
 */
int __cdecl writeauto_Startup_536897(void);

/**
 * @brief Releases the MEMORY and FILE services.
 */
void __cdecl writeauto_Cleanup_536914(void);

/* ------------------------------------------------------------------ */
/*  WRITEANIM slots                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief WRITEANIM slot 0: module strings and the sub-writer extension list.
 * @param query 0 name, 1 short description, 2 long description, 100..119 the (query-100)th extension
 *       over all other writers.
 * @return Info string, or an empty string.
 */
char *__cdecl writeauto_GetInfo_53693D(int query);

/**
 * @brief WRITEANIM slot 6: never claims a file (no arguments read).
 * @return Always 0.
 */
int __cdecl writeauto_CanWrite_536A8E(void);

/**
 * @brief WRITEANIM slot 1: opens @p filename with the first sub-writer that claims it.
 * @param outHandle Receives the wrapper on success.
 * @param filename File to create.
 * @return 0 on success, -1 if no writer matches or the wrapper allocation fails, otherwise the
 *         sub-writer's Open error.
 *
 * Original: Writauto.c
 */
int __cdecl writeauto_Open_536A95(struct writeauto_wrapper **outHandle, char *filename);

/**
 * @brief WRITEANIM slot 2: closes the sub-writer and frees the wrapper.
 * @param handlePtr Address of the wrapper pointer (*handlePtr must be non-NULL); set to NULL.
 *
 * Original: Writauto.c
 */
void __cdecl writeauto_Close_536C18(struct writeauto_wrapper **handlePtr);

/**
 * @brief WRITEANIM slot 3: forwards to the sub-writer's slot 3.
 * @param wrapper Wrapper from Open.
 * @param a2 Forwarded unchanged.
 * @param a3 Forwarded unchanged.
 * @param a4 Forwarded unchanged.
 * @return Sub-writer result.
 */
int __cdecl writeauto_PassThrough3_536C79(struct writeauto_wrapper *wrapper, int a2, int a3, int a4);

/**
 * @brief WRITEANIM slot 4: forwards WriteFrame to the sub-writer.
 * @param wrapper Wrapper from Open.
 * @param bitmap Frame to write.
 * @param palette 256-entry palette.
 * @return Sub-writer result.
 */
int __cdecl writeauto_WriteFrame_536CA5(struct writeauto_wrapper *wrapper, struct insane_bitmap *bitmap,
                                        struct hal_color_rgba *palette);

/**
 * @brief WRITEANIM slot 5: Open + WriteFrame + Close.
 * @param bitmap Frame to write.
 * @param palette 256-entry palette.
 * @param filename File to create.
 * @return 0 on success, otherwise the Open or WriteFrame error.
 */
int __cdecl writeauto_OpenWriteClose_536CCD(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                            char *filename);

/**
 * @brief WRITEANIM slot 7: forwards to the sub-writer's slot 7.
 * @param wrapper Wrapper from Open.
 * @param a2 Forwarded unchanged.
 * @param a3 Forwarded unchanged.
 * @param a4 Forwarded unchanged.
 * @param a5 Forwarded unchanged.
 * @param a6 Forwarded unchanged.
 * @return Sub-writer result (-1 for writetga).
 */
int __cdecl writeauto_PassThrough7_536D1B(struct writeauto_wrapper *wrapper, int a2, int a3, int a4,
                                          int a5, int a6);

/**
 * @brief WRITEANIM slot 8: forwards to the sub-writer's slot 8.
 * @param wrapper Wrapper from Open.
 * @param a2 Forwarded unchanged.
 * @param a3 Forwarded unchanged.
 * @param a4 Forwarded unchanged.
 * @param a5 Forwarded unchanged.
 * @param a6 Forwarded unchanged.
 * @return Sub-writer result (-1 for writetga).
 */
int __cdecl writeauto_PassThrough8_536D4F(struct writeauto_wrapper *wrapper, int a2, int a3, int a4,
                                          int a5, int a6);

#ifdef __cplusplus
}
#endif
