/*
 * cmocka config.h for the MSVC (v143) Win32 build.
 *
 * Upstream generates this file with CMake (config.h.cmake + ConfigureChecks.cmake). OpenSquadron builds cmocka
 * with cmocka.vcxproj instead, so this is the result of those checks for MSVC and the Windows SDK, written out
 * by hand. Only the macros that src/cmocka.c and include/cmocka_private.h test are defined.
 * Check it again when the cmocka version in scripts/fetch-deps.ps1 changes.
 */

#ifndef CMOCKA_CONFIG_H
#define CMOCKA_CONFIG_H

#define PACKAGE "cmocka"
#define VERSION "2.0.5"

/* Header files (absent on MSVC: dlfcn.h, strings.h, unistd.h). */
#define HAVE_ASSERT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_IO_H 1
#define HAVE_MALLOC_H 1
#define HAVE_MEMORY_H 1
#define HAVE_SETJMP_H 1
#define HAVE_SIGNAL_H 1
#define HAVE_STDARG_H 1
#define HAVE_STDDEF_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_TIME_H 1

/* Structs and types. */
#define HAVE_STRUCT_TIMESPEC 1
#define HAVE_UINTPTR_T 1

/* Functions (absent on MSVC: siglongjmp, strsignal, clock_gettime). */
#define HAVE_CALLOC 1
#define HAVE_EXIT 1
#define HAVE_FPRINTF 1
#define HAVE_FREE 1
#define HAVE_LONGJMP 1
#define HAVE_MALLOC 1
#define HAVE_MEMCPY 1
#define HAVE_MEMSET 1
#define HAVE_PRINTF 1
#define HAVE_SETJMP 1
#define HAVE_SIGNAL 1
#define HAVE_STRCMP 1
#define HAVE_SNPRINTF 1
#define HAVE_VSNPRINTF 1
#define HAVE__SNPRINTF 1
#define HAVE__SNPRINTF_S 1
#define HAVE__VSNPRINTF 1
#define HAVE__VSNPRINTF_S 1

/* Options. */
#define HAVE_MSVC_THREAD_LOCAL_STORAGE 1

#define WORDS_SIZEOF_VOID_P 4

#endif /* CMOCKA_CONFIG_H */
