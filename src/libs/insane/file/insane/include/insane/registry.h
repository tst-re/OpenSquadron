#pragma once

/**
 * @file registry.h
 * @brief INSANE Registry module -- thin wrapper over the Win32 registry
 *        under a configurable four-segment @c HKLM path.
 *
 * The registry module exposes a 7-slot service vtable that other engine
 * layers consume to persist user settings, high scores, and profile data.
 * Internally every call opens / creates the same four-key path:
 *
 *   HKLM\<software>\<company>\<product>\<version>
 *
 * Default values are @c "Software", @c "LucasArts Entertainment Company",
 * @c "Generic Product" and @c "v1.0" respectively. The application is
 * expected to override all four via @ref registry_Open_552581 or via
 * repeated calls to @ref registry_Configure_552461.
 *
 * Module registration: on Init the module registers two services --
 * @c LECMODULE=insane_registry (lifecycle hooks) and @c REGISTRY=insane
 * (the @ref registry_vtable). Startup / Cleanup are no-ops; Shutdown
 * unregisters both services.
 *
 * Namespace prefix: registry_
 * Original source file: REGISTRY.C (inside the insane library)
 */

#include <stddef.h>

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 7-slot vtable exposed via the @c REGISTRY=insane service.
 *
 * Slot order is binary-significant: every consumer reads
 * @c share->GetService("REGISTRY", ...) and indexes the returned pointer
 * as this struct. Slot #5 (GetValue2) is a duplicate of slot #3 --
 * historical, kept verbatim.
 */
struct registry_vtable {
    char *(__cdecl *Open_552581)(char *software, char *company, char *product, char *version);
    int   (__cdecl *GetInt_552895)(const char *valueName);
    int   (__cdecl *SetInt_552873)(const char *valueName, int value);
    int   (__cdecl *GetValue_552720)(const char *valueName, unsigned char *data, int maxSize);
    int   (__cdecl *SetValue_5525CA)(const char *valueName, unsigned char *data, unsigned long size);
    int   (__cdecl *GetValue2_552720)(const char *valueName, unsigned char *data, int maxSize);
    int   (__cdecl *SetString_55284E)(const char *valueName, char *str);
};
_Static_assert(sizeof(struct registry_vtable) == 28, "registry_vtable must be 28 bytes");
_Static_assert(offsetof(struct registry_vtable, SetInt_552873) == 8, "registry_vtable.SetInt_552873 must be at +8");

/**
 * @brief Selector IDs accepted by @ref registry_Configure_552461.
 *
 * @c REGISTRY_CFG_END terminates the argument list. Unknown IDs cause
 * the function to return @c -1.
 */
enum registry_config_id {
    REGISTRY_CFG_END     = 0,
    REGISTRY_CFG_PRODUCT  = 1,  /**< 3rd path segment (default "Generic Product") */
    REGISTRY_CFG_SOFTWARE = 2,  /**< 1st path segment, the root (default "Software") */
    REGISTRY_CFG_COMPANY  = 3,  /**< 2nd path segment (default "LucasArts Entertainment Company") */
    REGISTRY_CFG_VERSION  = 4   /**< 4th path segment (default "v1.0") */
};

/* ------------------------------------------------------------------ */
/*  Public array bounds                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Storage size of every registry path-segment buffer.
 *
 * 0x68 = 104 bytes. The four path globals (COMPANY / PRODUCT / APPNAME /
 * VERSION) are laid out back-to-back at 0x68-byte stride in the original
 * binary; exceeding this bound would corrupt the next buffer.
 */
#define REGISTRY_PATH_BUFFER_SIZE  0x68

/* ------------------------------------------------------------------ */
/*  Globals (declared extern; defined in insane_registry.c)            */
/* ------------------------------------------------------------------ */

/**
 * @brief First path segment. Default: "Software".
 *
 * Original: REGISTRY_SOFTWARE (lec.c @ 0x6398C8)
 */
extern char REGISTRY_SOFTWARE_6398C8[REGISTRY_PATH_BUFFER_SIZE];

/**
 * @brief Second path segment. Default: "LucasArts Entertainment Company".
 *
 * Original: REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY (lec.c @ 0x639930)
 */
extern char REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930[REGISTRY_PATH_BUFFER_SIZE];

/**
 * @brief Third path segment. Default: "Generic Product".
 *
 * Original: REGISTRY_GENERIC_PRODUCT (lec.c @ 0x639998)
 */
extern char REGISTRY_GENERIC_PRODUCT_639998[REGISTRY_PATH_BUFFER_SIZE];

/**
 * @brief Fourth path segment (version). Default: "v1.0".
 *
 * Original: REGISTRY_V1_0 (lec.c @ 0x639A00)
 */
extern char REGISTRY_V1_0_639A00[REGISTRY_PATH_BUFFER_SIZE];

/**
 * @brief Module vtable registered under @c LECMODULE=insane_registry.
 *
 * Init slot points at @c timer_InitTimerModule_5528D0 in the original
 * binary -- that is a shared registration helper and not a bug.
 *
 * Original: registry_ModuleVtable (lec.c @ 0x639A68)
 */
extern struct lec_module_vtable registry_ModuleVtable_639A68;

/**
 * @brief Service vtable registered under @c REGISTRY=insane.
 *
 * Original: registry_RegistryVtable (lec.c @ 0x639A78)
 */
extern struct registry_vtable registry_RegistryVtable_639A78;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare Init callback -- registers the module with two services.
 * @param share LecShare API singleton (passed through to callers).
 * @param param Module parameter (opaque; kept for consistency with the other INSANE modules).
 * @return Always 0.
 * @details Stashes the share pointer and param, then registers @c LECMODULE=insane_registry (the module
 *          lifecycle vtable) and @c REGISTRY=insane (the 7-slot service vtable).
 */
int __cdecl registry_InitRegistryModule_552420(struct lec_share *share, void *param);

/**
 * @brief Write one or more path-segment overrides (variadic).
 * @param command First command ID; 0 terminates.
 * @param ... Alternating values + follow-up IDs.
 * @return 0 on success; -1 on an unknown command ID (pairs before it have already been applied).
 * @details Walks @c (command, const char *value) pairs until @c command == @c REGISTRY_CFG_END. For
 *          each recognised command the corresponding path buffer is @c strcpy'd, without a length check
 *          (the buffers are @ref REGISTRY_PATH_BUFFER_SIZE bytes and adjacent, so a long string spills
 *          into the next segment).
 */
int registry_Configure_552461(int command, ...);

/**
 * @brief LecShare Shutdown slot -- unregisters both services.
 * @return Undefined (forwards the return code of the last @c UnregisterService call).
 */
int registry_Shutdown_55254F(void);

/**
 * @brief LecShare Startup slot -- no-op.
 * @return Always 0.
 */
int registry_Startup_552575(void);

/**
 * @brief LecShare Cleanup slot -- no-op.
 */
void registry_Cleanup_55257C(void);

/**
 * @brief Set all four registry path segments at once.
 * @param software First path segment, the root (strcpy into @c REGISTRY_SOFTWARE_6398C8).
 * @param company Second path segment (strcpy into @c REGISTRY_LUCASARTS_ENTERTAINMENT_COMPANY_639930).
 * @param product Third path segment (strcpy into @c REGISTRY_GENERIC_PRODUCT_639998).
 * @param version Fourth path segment (strcpy into @c REGISTRY_V1_0_639A00).
 * @return strcpy result for the version segment, i.e. the address of @c REGISTRY_V1_0_639A00 (not an
 *         opened key).
 * @details Equivalent to four strcpy calls into the four path globals. The returned pointer is @c
 *          strcpy's own return (last segment's buffer address); callers typically ignore it.
 */
char *__cdecl registry_Open_552581(char *software, char *company, char *product, char *version);

/**
 * @brief Write an arbitrary byte blob to the configured registry path.
 * @param valueName Value name inside the version key.
 * @param data Bytes to write.
 * @param size Byte count.
 * @return 0 on success, -1 on failure.
 * @details Creates the four nested keys via @c RegCreateKeyExA, writes @p data with @c REG_DWORD type,
 *          closes all handles. Returns 0 on success, -1 on any failure.
 */
int __cdecl registry_SetValue_5525CA(const char *valueName, unsigned char *data, unsigned long size);

/**
 * @brief Read bytes from the configured registry path.
 * @param valueName Value name inside the version key.
 * @param data Output buffer.
 * @param maxSize Capacity of @p data in bytes.
 * @return 0 on success, -1 on failure.
 * @details Opens the four nested keys via @c RegOpenKeyExA, queries @p valueName and copies at most @p
 *          maxSize bytes into @p data. Returns 0 on success, -1 on any failure (missing key, value not
 *          found, etc.).
 */
int __cdecl registry_GetValue_552720(const char *valueName, unsigned char *data, int maxSize);

/**
 * @brief Write a NUL-terminated string to the registry.
 * @param valueName Value name.
 * @param str NUL-terminated string.
 * @return Return value of @ref registry_SetValue_5525CA.
 * @details Thin wrapper around @ref registry_SetValue_5525CA that passes @c strlen(str)+1 as the byte
 *          count.
 */
int __cdecl registry_SetString_55284E(const char *valueName, char *str);

/**
 * @brief Write a four-byte integer.
 * @param valueName Value name.
 * @param value Integer to store.
 * @return 0 on success, -1 on failure (or when @p valueName is NULL).
 * @details Forwards the address of @p value to @ref registry_SetValue_5525CA with size @c 4. The value
 *          is stored with type @c REG_DWORD.
 */
int __cdecl registry_SetInt_552873(const char *valueName, int value);

/**
 * @brief Read a four-byte integer.
 * @param valueName Value name.
 * @return Integer, or -1 on failure.
 * @details Returns -1 on failure. Thin wrapper around @ref registry_GetValue_552720. Note that a stored
 *          value of @c -1 is indistinguishable from a read failure.
 */
int __cdecl registry_GetInt_552895(const char *valueName);

#ifdef __cplusplus
}
#endif
