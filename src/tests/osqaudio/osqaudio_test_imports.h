#pragma once

/**
 * @file osqaudio_test_imports.h
 * @brief Stands between osqaudio.dll and Windows: counts its memory and handles, and refuses it memory.
 *
 * The functions replace entries in the import table of the loaded DLL, so they see its calls and no others. The DLL has
 * a C library of its own, whose malloc and free end in HeapAlloc and HeapFree.
 *
 * Only calls on the thread that called test_osqaudio_WatchImports count. The C library also allocates memory for every
 * thread that starts in the process, at a time no test controls.
 *
 * In a build with AddressSanitizer malloc belongs to the sanitizer. The functions then do nothing, and
 * TEST_OSQAUDIO_IMPORTS is 0: tests that need them are skipped.
 */

#include <stdbool.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifdef __SANITIZE_ADDRESS__
#define TEST_OSQAUDIO_IMPORTS 0
#else
#define TEST_OSQAUDIO_IMPORTS 1
#endif

/**
 * @brief Replaces the imports of the DLL and sets all counts to 0.
 * @param module The DLL, after each time it was loaded.
 * @return true on success.
 */
bool test_osqaudio_WatchImports(HMODULE module);

/**
 * @brief Starts a new count of allocations and chooses the one that fails.
 * @param number The allocation from now on that gets no memory, 1 = the next one; 0 = none.
 */
void test_osqaudio_FailAllocation(int number);

/**
 * @brief Gives the number of allocations since the last test_osqaudio_FailAllocation.
 * @return The number, with the one that failed.
 */
int test_osqaudio_AllocationCount(void);

/**
 * @brief Gives the number of memory blocks the DLL has allocated since test_osqaudio_WatchImports and not freed.
 * @return The number.
 */
int test_osqaudio_LiveBlocks(void);

/**
 * @brief Gives the number of semaphores the DLL has created since test_osqaudio_WatchImports and not closed.
 * @return The number.
 */
int test_osqaudio_LiveSemaphores(void);
