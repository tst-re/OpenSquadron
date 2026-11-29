/**
 * @file insane_registry.c
 * @brief INSANE Registry module -- Win32 HKLM wrappers behind a
 *        LecShare-registered service vtable.
 *
 * Original source file: REGISTRY.C (milestone 4.1).
 *
 * Faithful port: the four path-segment globals, the dual "REGISTRY=insane"
 * + two "LECMODULE=insane_registry" string literals (MSVC 6 per-function
 * pool), and the pattern of passing `(LPSTR)&registry_byte_*` (address of
 * a NULL file-scope @c LPTSTR) as @c RegCreateKeyExA's @c lpClass are all
 * preserved verbatim.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stdarg.h>
#include <string.h>

#include "insane/registry.h"
#include "insane/timer.h"  /* timer_InitTimerModule_5528D0 (milestone 4.3) -- see registry_ModuleVtable_639A68 below */

/* advapi32.lib hosts RegCreateKeyExA / RegOpenKeyExA / RegQueryValueExA /
 * RegSetValueExA / RegCloseKey. Instruct the linker directly here so the
 * insane_tests console application (and any future app) picks it up
 * without extra .vcxproj plumbing. */
#pragma comment(lib, "advapi32.lib")

/* ------------------------------------------------------------------ */
/*  Path-segment globals (defined here, declared extern in registry.h) */
/* ------------------------------------------------------------------ */

/**
 * Original: REGISTRY_SOFTWARE (lec.c @ 0x6398C8).
 *
 * The binary reserves 0x68 bytes at this address; every @c strcpy into
 * the buffer (via @c Configure / @c Open / @c SetValue) must stay within
 * @ref REGISTRY_PATH_BUFFER_SIZE bytes including the NUL terminator.
 */
char REGISTRY_SOFTWARE_6398C8[REGISTRY_PATH_BUFFER_SIZE] = "Software";

/**
 * Original: REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY (lec.c @ 0x639930).
 */
char REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930[REGISTRY_PATH_BUFFER_SIZE]
    = "LucasArts Entertainment Company";

/**
 * Original: REGISTRY_GENERIC_PRODUCT (lec.c @ 0x639998).
 */
char REGISTRY_GENERIC_PRODUCT_639998[REGISTRY_PATH_BUFFER_SIZE] = "Generic Product";

/**
 * Original: REGISTRY_V1_0 (lec.c @ 0x639A00).
 */
char REGISTRY_V1_0_639A00[REGISTRY_PATH_BUFFER_SIZE] = "v1.0";

/* ------------------------------------------------------------------ */
/*  Module + service vtables + LecShare state.                          */
/* ------------------------------------------------------------------ */

/**
 * Original: registry_ModuleVtable (lec.c @ 0x639A68).
 *
 * Init slot points at @c timer_InitTimerModule_5528D0 -- the same
 * init function is shared between the timer and registry module
 * vtables (deliberate binary detail, see milestone-4 notes). The slot
 * is dead data in practice because LecShare only calls @c Init through
 * the module init table, not through the module vtable, but the pointer
 * is restored here for byte-level binary parity now that the timer
 * module (milestone 4.3) supplies the symbol.
 */
struct lec_module_vtable registry_ModuleVtable_639A68 = {
    /* Init     */ &timer_InitTimerModule_5528D0,
    /* Shutdown */ &registry_Shutdown_55254F,
    /* Startup  */ &registry_Startup_552575,
    /* Cleanup  */ &registry_Cleanup_55257C
};

/**
 * Original: registry_RegistryVtable (lec.c @ 0x639A78).
 */
struct registry_vtable registry_RegistryVtable_639A78 = {
    &registry_Open_552581,
    &registry_GetInt_552895,
    &registry_SetInt_552873,
    &registry_GetValue_552720,
    &registry_SetValue_5525CA,
    &registry_GetValue_552720,
    &registry_SetString_55284E
};

/**
 * @brief Cached @c lec_share pointer from the last Init call.
 *
 * Original: registry_Share (lec.c @ 0x6CF660).
 */
static struct lec_share *registry_Share_6CF660;

/**
 * @brief Opaque Init param. Never interpreted; kept for symmetry.
 *
 * Original: registry_Config (lec.c @ 0x6CF664).
 */
static void *registry_Config_6CF664;

/* ------------------------------------------------------------------ */
/*  RegCreateKeyExA class-name placeholders.                            */
/* ------------------------------------------------------------------ */

/* The four @c lpClass arguments of the @c RegCreateKeyExA calls in
 * @c registry_SetValue_5525CA. Each is a zeroed 4-byte buffer (BSS), so the
 * class name passed is an empty string. The binary reaches them as
 * @c CHAR[4] globals (the earlier @c LPTSTR reading was a mistake: nothing
 * stores through or reads a pointer here). */

static CHAR registry_byte_6CF668[4];
static CHAR registry_byte_6CF66C[4];
static CHAR registry_byte_6CF670[4];
static CHAR registry_byte_6CF674[4];

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                          */
/* ------------------------------------------------------------------ */

/* MSVC 6 emitted two copies of every service-name literal -- one per
 * function reference. The original binary has "REGISTRY=insane" at both
 * 0x639AB0 and 0x639AC0, and "LECMODULE=insane_registry" at both
 * 0x639A94 and 0x639AD0. The port folds each pair into a single file-
 * scope buffer; @c lec_RegisterService_50BB16 strips whitespace from
 * the name argument in place (so the storage must be writable, not
 * .rdata), which is why these are @c char[] rather than @c const char[]. */

static char REGISTRY_INSANE[]          = "REGISTRY=insane";
static char LECMODULE_INSANE_REGISTRY[] = "LECMODULE=insane_registry";

/* ------------------------------------------------------------------ */
/*  Public API.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl registry_InitRegistryModule_552420(struct lec_share *share, void *param) {
    registry_Share_6CF660 = share;
    registry_Config_6CF664 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_REGISTRY, &registry_ModuleVtable_639A68);
    registry_Share_6CF660->RegisterService_50BB16(REGISTRY_INSANE, &registry_RegistryVtable_639A78);
    return 0;
}

int registry_Configure_552461(int command, ...) {
    va_list args;
    const char *value;

    va_start(args, command);
    for (;;) {
        if (command == REGISTRY_CFG_END) {
            va_end(args);
            return 0;
        }
        switch (command) {
        case REGISTRY_CFG_PRODUCT:
            value = va_arg(args, const char *);
            strcpy(REGISTRY_GENERIC_PRODUCT_639998, value);
            break;
        case REGISTRY_CFG_SOFTWARE:
            value = va_arg(args, const char *);
            strcpy(REGISTRY_SOFTWARE_6398C8, value);
            break;
        case REGISTRY_CFG_COMPANY:
            value = va_arg(args, const char *);
            strcpy(REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930, value);
            break;
        case REGISTRY_CFG_VERSION:
            value = va_arg(args, const char *);
            strcpy(REGISTRY_V1_0_639A00, value);
            break;
        default:
            va_end(args);
            return -1;
        }
        command = va_arg(args, int);
    }
}

int registry_Shutdown_55254F(void) {
    registry_Share_6CF660->UnregisterService_50BBDE(REGISTRY_INSANE);
    return registry_Share_6CF660->UnregisterService_50BBDE(
        LECMODULE_INSANE_REGISTRY);
}

int registry_Startup_552575(void) {
    return 0;
}

void registry_Cleanup_55257C(void) {
    /* no-op in the binary */
}

char *__cdecl registry_Open_552581(char *software, char *company, char *product, char *version) {
    strcpy(REGISTRY_SOFTWARE_6398C8, software);
    strcpy(REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930, company);
    strcpy(REGISTRY_GENERIC_PRODUCT_639998, product);
    return strcpy(REGISTRY_V1_0_639A00, version);
}

int __cdecl registry_SetValue_5525CA(const char *valueName, unsigned char *data, unsigned long size) {
    HKEY  hSoftware  = NULL;
    HKEY  hCompany   = NULL;
    HKEY  hProduct   = NULL;
    HKEY  hVersion   = NULL;
    DWORD disposition = 0;
    LSTATUS status;

    if (!valueName) {
        return -1;
    }

    status = RegCreateKeyExA(
        HKEY_LOCAL_MACHINE, REGISTRY_SOFTWARE_6398C8,
        0, registry_byte_6CF668,
        0, 0xF003Fu, NULL,
        &hSoftware, &disposition);
    if (!status) {
        status = RegCreateKeyExA(
            hSoftware, REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930,
            0, registry_byte_6CF66C,
            0, 0xF003Fu, NULL,
            &hCompany, &disposition);
    }
    if (!status) {
        status = RegCreateKeyExA(
            hCompany, REGISTRY_GENERIC_PRODUCT_639998,
            0, registry_byte_6CF670,
            0, 0xF003Fu, NULL,
            &hProduct, &disposition);
    }
    if (!status) {
        status = RegCreateKeyExA(
            hProduct, REGISTRY_V1_0_639A00,
            0, registry_byte_6CF674,
            0, 0xF003Fu, NULL,
            &hVersion, &disposition);
    }
    if (!status) {
        status = RegSetValueExA(hVersion, valueName, 0, REG_DWORD, data, size);
    }

    if (hVersion)  RegCloseKey(hVersion);
    if (hProduct)  RegCloseKey(hProduct);
    if (hCompany)  RegCloseKey(hCompany);
    if (hSoftware) RegCloseKey(hSoftware);
    return -(status != 0);
}

int __cdecl registry_GetValue_552720(const char *valueName, unsigned char *data, int maxSize) {
    HKEY  hSoftware = NULL;
    HKEY  hCompany  = NULL;
    HKEY  hProduct  = NULL;
    HKEY  hVersion  = NULL;
    DWORD cbData    = (DWORD)maxSize;
    LSTATUS status;

    if (!valueName || !data) {
        return -1;
    }

    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, REGISTRY_SOFTWARE_6398C8, 0, 0x20019u, &hSoftware);
    if (!status) {
        status = RegOpenKeyExA(hSoftware, REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930, 0, 0x20019u, &hCompany);
    }
    if (!status) {
        status = RegOpenKeyExA(hCompany, REGISTRY_GENERIC_PRODUCT_639998, 0, 0x20019u, &hProduct);
    }
    if (!status) {
        status = RegOpenKeyExA(hProduct, REGISTRY_V1_0_639A00, 0, 0x20019u, &hVersion);
    }
    if (!status) {
        status = RegQueryValueExA(hVersion, valueName, NULL, NULL, data, &cbData);
    }

    if (hVersion)  RegCloseKey(hVersion);
    if (hProduct)  RegCloseKey(hProduct);
    if (hCompany)  RegCloseKey(hCompany);
    if (hSoftware) RegCloseKey(hSoftware);
    return -(status != 0);
}

int __cdecl registry_SetString_55284E(const char *valueName, char *value) {
    size_t len = strlen(value);
    return registry_SetValue_5525CA(valueName, (unsigned char *)value, (unsigned long)(len + 1));
}

int __cdecl registry_SetInt_552873(const char *valueName, int value) {
    if (!valueName) {
        return -1;
    }
    return registry_SetValue_5525CA(valueName, (unsigned char *)&value, 4u);
}

int __cdecl registry_GetInt_552895(const char *valueName) {
    int value = -1;
    if (valueName) {
        registry_GetValue_552720(valueName, (unsigned char *)&value, 4);
    }
    return value;
}
