/**
 * @file dinput_shim.c
 * @brief Run-time binding of the legacy DirectInput entry point DirectInputCreateA.
 *
 * The Windows SDK ships no import library for DirectInputCreateA (only dinput8.lib),
 * but the entry point is still exported by the system's dinput.dll. This shim
 * resolves it at first use so the build needs no DirectX 7 SDK.
 */

#include <windows.h>

HRESULT __stdcall DirectInputCreateA(HINSTANCE hinst, DWORD version, void **ppDI, void *outer);

HRESULT __stdcall DirectInputCreateA(HINSTANCE hinst, DWORD version, void **ppDI, void *outer)
{
    typedef HRESULT(__stdcall * create_fn)(HINSTANCE, DWORD, void **, void *);
    static create_fn fn;

    if (fn == NULL) {
        HMODULE dll = LoadLibraryA("dinput.dll");
        if (dll != NULL) {
            fn = (create_fn)(void *)GetProcAddress(dll, "DirectInputCreateA");
        }
    }
    if (fn == NULL) {
        return E_FAIL;
    }
    return fn(hinst, version, ppDI, outer);
}
