/**
 * @file osqaudio_test_dll.c
 * @brief Loads osqaudio.dll for the tests (see osqaudio_test_dll.h).
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <string.h>

#include "osqaudio_test_dll.h"

/* The test programs are in the folder "tests" next to the DLL. */
static HMODULE test_osqaudio_LoadModule(void)
{
    char path[1024];
    DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
    char *name;

    if (length == 0 || length >= sizeof(path))
    {
        return NULL;
    }

    name = strrchr(path, '\\') + 1;

    if (strcpy_s(name, sizeof(path) - (size_t)(name - path), "..\\osqaudio.dll") != 0)
    {
        return NULL;
    }

    return LoadLibraryA(path);
}

bool test_osqaudio_Load(struct test_osqaudio_dll *dll)
{
    dll->module = test_osqaudio_LoadModule();

    if (dll->module == NULL)
    {
        print_error("osqaudio.dll does not load: error %lu\n", GetLastError());
        return false;
    }

    *(FARPROC *)&dll->getAbiVersion = GetProcAddress(dll->module, "osqaudio_GetAbiVersion");
    *(FARPROC *)&dll->open = GetProcAddress(dll->module, "osqaudio_Open");
    *(FARPROC *)&dll->loadGroups = GetProcAddress(dll->module, "osqaudio_LoadGroups");
    *(FARPROC *)&dll->loadSpeech = GetProcAddress(dll->module, "osqaudio_LoadSpeech");
    *(FARPROC *)&dll->startSong = GetProcAddress(dll->module, "osqaudio_StartSong");
    *(FARPROC *)&dll->startEffect = GetProcAddress(dll->module, "osqaudio_StartEffect");
    *(FARPROC *)&dll->startSpeech = GetProcAddress(dll->module, "osqaudio_StartSpeech");
    *(FARPROC *)&dll->stopSound = GetProcAddress(dll->module, "osqaudio_Stop");
    *(FARPROC *)&dll->getStatus = GetProcAddress(dll->module, "osqaudio_GetStatus");
    *(FARPROC *)&dll->render = GetProcAddress(dll->module, "osqaudio_Render");
    *(FARPROC *)&dll->close = GetProcAddress(dll->module, "osqaudio_Close");

    return dll->getAbiVersion && dll->open && dll->loadGroups && dll->loadSpeech && dll->startSong &&
           dll->startEffect && dll->startSpeech && dll->stopSound && dll->getStatus && dll->render && dll->close;
}

bool test_osqaudio_Free(struct test_osqaudio_dll *dll)
{
    HMODULE module = dll->module;

    dll->module = NULL;

    return FreeLibrary(module) != 0;
}
