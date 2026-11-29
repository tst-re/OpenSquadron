/**
 * @file lecshare_subscribe.c
 * @brief GetService + BatchSubscribe / BatchUnsubscribe + the global
 *        @c lec_Share_632950 singleton.
 *
 * Original module: lec (source file name not recorded in the binary) -- subscribe group @ 0x50BC78 / 0x50BE26 /
 * 0x50BF15, plus the static @c lec_Share_632950 initialiser).
 *
 * Faithful port: control flow, iteration direction, and the deliberate
 * fallback chain (moduleListString -> fallbackConfig -> animConfig)
 * preserved verbatim.
 */

#include <string.h>

#include "lecshare/config.h"
#include "lecshare/log.h"
#include "lecshare/registry.h"
#include "lecshare/strings.h"
#include "lecshare/subscribe.h"

#include "internal/lecshare_registry_internal.h"

/* ------------------------------------------------------------------ */
/*  Module-private constants.                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Concatenation separator used by @ref lec_GetService_50BC78
 *        when building a full service name ("VIDEO" + "=" + "rogue").
 *
 * Declared as a mutable global in the original binary so that the
 * address is stable in cross-references; this port makes it
 * file-scope-static because no external call site takes its address.
 *
 * Original: lec_Source (@ 0x6329E8)
 */
static char lec_Source_6329E8[] = "=";

/* ------------------------------------------------------------------ */
/*  LecShare API singleton.                                            */
/* ------------------------------------------------------------------ */

/**
 * Original: lec_Share (@ 0x632950).
 */
struct lec_share lec_Share_632950 = {
    &lec_RegisterService_50BB16,
    &lec_UnregisterService_50BBDE,
    &lec_GetService_50BC78,
    &lec_ReleaseService_50BDBD,
    &lec_BatchSubscribe_50BE26,
    &lec_BatchUnsubscribe_50BF15,
    &lec_FindService_50BFB8,
    &lec_GetObjectsOfTypeCount_50C1B2,
    &lec_DefaultPrintf_50C66C
};

/* ------------------------------------------------------------------ */
/*  Public API.                                                        */
/* ------------------------------------------------------------------ */

void *__cdecl lec_GetService_50BC78(const char *serviceName, const char *fallbackConfig) {
    char *firstOfType;
    char fullName[100];
    char *implName;
    size_t typeLen;
    struct lec_service_entry *serviceEntry;

    implName = 0;
    if (!lec_StateBlock_6B2FF0.initDone) {
        return 0;
    }
    lec_StateBlock_6B2FF0.findCache = 0;
    if (lec_StateBlock_6B2FF0.moduleListString) {
        implName = lec_FindModuleInConfig_50C2AF(serviceName, lec_StateBlock_6B2FF0.moduleListString);
    }
    if (!implName && fallbackConfig) {
        implName = lec_FindModuleInConfig_50C2AF(serviceName, (char *)fallbackConfig);
    }
    if (!implName && lec_StateBlock_6B2FF0.animConfig) {
        implName = lec_FindModuleInConfig_50C2AF(serviceName, lec_StateBlock_6B2FF0.animConfig);
    }
    typeLen = (size_t)lec_GetNameLength_50C5C2(serviceName);
    strncpy(fullName, serviceName, typeLen);
    fullName[typeLen] = 0;
    if (implName) {
        strcat(fullName, lec_Source_6329E8);
        strcat(fullName, implName);
    } else {
        if (!lec_GetObjectsOfTypeCount_50C1B2(fullName)) {
            return 0;
        }
        firstOfType = lec_FindService_50BFB8(fullName, 0);
        strncpy(fullName, firstOfType, 0x63u);
    }
    serviceEntry = lec_FindServiceEntry_50C256(fullName);
    if (!serviceEntry) {
        return 0;
    }
    ++serviceEntry->refCount;
    return serviceEntry->vtable;
}

int __cdecl lec_BatchSubscribe_50BE26(struct lec_interface_entry *interfaces, char *globalFallback) {
    while (1) {
        if (!interfaces->funcPtr) {
            return 0;
        }
        if (interfaces->fallbackConfig && *interfaces->fallbackConfig) {
            *interfaces->funcPtr = lec_GetService_50BC78(interfaces->name, interfaces->fallbackConfig);
        } else {
            *interfaces->funcPtr = 0;
        }
        if (!*interfaces->funcPtr && globalFallback && *globalFallback) {
            *interfaces->funcPtr = lec_GetService_50BC78(interfaces->name, globalFallback);
        }
        if (!*interfaces->funcPtr) {
            *interfaces->funcPtr = lec_GetService_50BC78(interfaces->name, 0);
        }
        if (!*interfaces->funcPtr) {
            break;
        }
        ++interfaces;
    }
    if (lec_Share_632950.Printf_50C66C) {
        lec_Share_632950.Printf_50C66C(
            "LecShare:BatchSubscribe Couldn't subscribe to %s interface.",
            interfaces->name);
    }
    return 1;
}

int __cdecl lec_BatchUnsubscribe_50BF15(struct lec_interface_entry *interfaces) {
    struct lec_interface_entry *entry;
    int rowsLeft;

    entry = interfaces;
    rowsLeft = 0;
    if (!interfaces->funcPtr) {
        return 1;
    }
    do {
        ++rowsLeft;
        ++entry;
    } while (entry->funcPtr);
    while (1) {
        --entry;
        if (!rowsLeft--) {
            return 0;
        }
        if (lec_ReleaseService_50BDBD(*entry->funcPtr)) {
            break;
        }
        *entry->funcPtr = 0;
    }
    if (lec_Share_632950.Printf_50C66C) {
        lec_Share_632950.Printf_50C66C(
            "LecShare:BatchUnsubscribe Couldn't unsubscribe from %s interface.",
            entry->name);
    }
    return 1;
}
