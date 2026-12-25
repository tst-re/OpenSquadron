/**
 * @file osqaudio_test_imports.c
 * @brief Counts and refuses what osqaudio.dll asks Windows for (see osqaudio_test_imports.h).
 */

#include "osqaudio_test_imports.h"

#include <stdint.h>
#include <string.h>

static DWORD test_Thread; /* the thread whose calls count */
static int test_FailingAllocation;
static int test_Allocations;
static int test_Blocks;
static int test_Semaphores;

/* The functions of Windows, as the import table had them. */
static LPVOID(WINAPI *test_HeapAlloc)(HANDLE heap, DWORD flags, SIZE_T size);
static BOOL(WINAPI *test_HeapFree)(HANDLE heap, DWORD flags, LPVOID block);
static HANDLE(WINAPI *test_CreateSemaphore)(LPSECURITY_ATTRIBUTES attributes, LONG count, LONG maximum, LPCSTR name);
static BOOL(WINAPI *test_CloseHandle)(HANDLE handle);

static LPVOID WINAPI test_CountHeapAlloc(HANDLE heap, DWORD flags, SIZE_T size)
{
    LPVOID block;

    if (GetCurrentThreadId() != test_Thread)
    {
        return test_HeapAlloc(heap, flags, size);
    }

    if (++test_Allocations == test_FailingAllocation)
    {
        return NULL;
    }

    block = test_HeapAlloc(heap, flags, size);
    test_Blocks += block != NULL;

    return block;
}

static BOOL WINAPI test_CountHeapFree(HANDLE heap, DWORD flags, LPVOID block)
{
    BOOL freed = test_HeapFree(heap, flags, block);

    test_Blocks -= freed && block != NULL && GetCurrentThreadId() == test_Thread;

    return freed;
}

static HANDLE WINAPI test_CountCreateSemaphore(LPSECURITY_ATTRIBUTES attributes, LONG count, LONG maximum, LPCSTR name)
{
    HANDLE semaphore = test_CreateSemaphore(attributes, count, maximum, name);

    test_Semaphores += semaphore != NULL;

    return semaphore;
}

/* The DLL closes no other handles than its semaphores. */
static BOOL WINAPI test_CountCloseHandle(HANDLE handle)
{
    BOOL closed = test_CloseHandle(handle);

    test_Semaphores -= closed != 0;

    return closed;
}

/* Finds the entry of a function in the import table; NULL = not imported. */
static IMAGE_THUNK_DATA32 *test_FindImport(HMODULE module, const char *function)
{
    uint8_t *base = (uint8_t *)module;
    const IMAGE_NT_HEADERS32 *headers = (const IMAGE_NT_HEADERS32 *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY *imports = &headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    const IMAGE_IMPORT_DESCRIPTOR *import = (const IMAGE_IMPORT_DESCRIPTOR *)(base + imports->VirtualAddress);

    for (; import->Name != 0; ++import)
    {
        const IMAGE_THUNK_DATA32 *name = (const IMAGE_THUNK_DATA32 *)(base + import->OriginalFirstThunk);
        IMAGE_THUNK_DATA32 *address = (IMAGE_THUNK_DATA32 *)(base + import->FirstThunk);

        for (; name->u1.AddressOfData != 0; ++name, ++address)
        {
            if (!IMAGE_SNAP_BY_ORDINAL32(name->u1.Ordinal) &&
                strcmp(((const IMAGE_IMPORT_BY_NAME *)(base + name->u1.AddressOfData))->Name, function) == 0)
            {
                return address;
            }
        }
    }

    return NULL;
}

/* Puts the replacement into the import table and gives the function that was there. */
static bool test_ReplaceImport(HMODULE module, const char *function, FARPROC replacement, FARPROC *original)
{
    IMAGE_THUNK_DATA32 *entry = test_FindImport(module, function);
    DWORD protection;

    if (entry == NULL || !VirtualProtect(entry, sizeof(*entry), PAGE_READWRITE, &protection))
    {
        return false;
    }

    *original = (FARPROC)(uintptr_t)entry->u1.Function;
    entry->u1.Function = (DWORD)(uintptr_t)replacement;

    return VirtualProtect(entry, sizeof(*entry), protection, &protection) != 0;
}

bool test_osqaudio_WatchImports(HMODULE module)
{
    test_Thread = GetCurrentThreadId();
    test_FailingAllocation = 0;
    test_Allocations = 0;
    test_Blocks = 0;
    test_Semaphores = 0;

    if (!TEST_OSQAUDIO_IMPORTS)
    {
        return true;
    }

    return test_ReplaceImport(module, "HeapAlloc", (FARPROC)test_CountHeapAlloc, (FARPROC *)&test_HeapAlloc) &&
           test_ReplaceImport(module, "HeapFree", (FARPROC)test_CountHeapFree, (FARPROC *)&test_HeapFree) &&
           test_ReplaceImport(module, "CreateSemaphoreA", (FARPROC)test_CountCreateSemaphore,
                              (FARPROC *)&test_CreateSemaphore) &&
           test_ReplaceImport(module, "CloseHandle", (FARPROC)test_CountCloseHandle, (FARPROC *)&test_CloseHandle);
}

void test_osqaudio_FailAllocation(int number)
{
    test_FailingAllocation = number;
    test_Allocations = 0;
}

int test_osqaudio_AllocationCount(void)
{
    return test_Allocations;
}

int test_osqaudio_LiveBlocks(void)
{
    return test_Blocks;
}

int test_osqaudio_LiveSemaphores(void)
{
    return test_Semaphores;
}
