/**
 * @file lecshare_lifecycle.c
 * @brief LecShare module lifecycle -- InitState / Initialize / Shutdown /
 *        Startup / Cleanup.
 *
 * Original module: lec (source file name not recorded in the binary) -- lifecycle group.
 *
 * Faithful port: the control flow of @ref lec_Startup_50B840 matches the
 * original's forward iterator + early-exit + Cleanup-rollback. The
 * decompiler gotos are collapsed into a linear loop body with @c continue,
 * per the "simplify goto/nested ifs where possible" rule.
 */

#include <string.h>

#include "lecshare/lifecycle.h"
#include "lecshare/strings.h"
#include "lecshare/subscribe.h"

#include "internal/lecshare_registry_internal.h"

/* ------------------------------------------------------------------ */
/*  LECMODULE prefix.                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Service-name prefix that marks an entry as a LECMODULE.
 *
 * The original binary stored six separate copies of this literal at
 * 0x632974 / 0x632980 / 0x63298C / 0x632998 / 0x6329D0 / 0x6329DC --
 * one pair per lifecycle function (Shutdown / Startup / Cleanup). MSVC
 * 6 did not pool string literals across functions, which is why there
 * are six. This port uses a single constant; behaviour is identical
 * because both copies were always the same bytes.
 *
 * Original: LECMODULE_632974 / _632980 / _63298C / _632998 / _6329D0 /
 *           _6329DC.
 */
static const char LECMODULE_PREFIX[] = "LECMODULE";

/* ------------------------------------------------------------------ */
/*  Helpers.                                                           */
/* ------------------------------------------------------------------ */

/** Return 1 if @p entry is a live LECMODULE slot, else 0. */
static int is_lecmodule_entry(const struct lec_service_entry *entry) {
    size_t prefix_len;
    int    name_len;

    if (!entry->name) {
        return 0;
    }
    prefix_len = strlen(LECMODULE_PREFIX);
    name_len = lec_GetNameLength_50C5C2(entry->name);
    if (prefix_len != (size_t)name_len) {
        return 0;
    }
    return !lec_CompareNamesN_50C757(LECMODULE_PREFIX, entry->name, name_len);
}

/* ------------------------------------------------------------------ */
/*  Public API.                                                        */
/* ------------------------------------------------------------------ */

void __cdecl lec_InitState_50BAEC(char *animConfig, char *moduleListString) {
    memset(&lec_StateBlock_6B2FF0, 0, sizeof(lec_StateBlock_6B2FF0));
    lec_StateBlock_6B2FF0.animConfig = animConfig;
    lec_StateBlock_6B2FF0.moduleListString = moduleListString;
}

struct lec_share *__cdecl lec_Initialize_50B720(
        int (*printfFunc)(const char *, ...),
        struct lec_module_def *moduleTable,
        char *animConfig,
        char *moduleListString) {
    struct lec_module_def *moduleDef;

    if (printfFunc) {
        lec_Share_632950.Printf_50C66C = printfFunc;
    }
    lec_InitState_50BAEC(animConfig, moduleListString);
    lec_StateBlock_6B2FF0.initDone = 0;
    lec_StateBlock_6B2FF0.findCache = 0;
    moduleDef = moduleTable;
    if (moduleTable) {
        while (moduleDef->initFunc) {
            moduleDef->initFunc(&lec_Share_632950, moduleDef->param);
            ++moduleDef;
        }
    }
    lec_StateBlock_6B2FF0.initDone = 1;
    return &lec_Share_632950;
}

int __cdecl lec_Shutdown_50B79C(void) {
    struct lec_service_entry *entry;
    unsigned int entriesLeft;

    entriesLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = &lec_StateBlock_6B2FF0.serviceTable[lec_StateBlock_6B2FF0.serviceCount];
    while (1) {
        --entry;
        if (!entriesLeft--) {
            break;
        }
        if (is_lecmodule_entry(entry)) {
            if (entry->vtable->Shutdown) {
                entry->vtable->Shutdown();
            }
        }
    }
    return 0;
}

int __cdecl lec_Startup_50B840(void) {
    struct lec_service_entry *entry;
    unsigned int entriesLeft;
    int startupResult;

    entriesLeft = lec_StateBlock_6B2FF0.serviceCount;
    entry = lec_StateBlock_6B2FF0.serviceTable;
    lec_StateBlock_6B2FF0.lastStartedModule = 0;
    while (1) {
        if (!entriesLeft--) {
            return 0;
        }
        if (!is_lecmodule_entry(entry)) {
            ++entry;
            continue;
        }
        if (!entry->vtable->Startup) {
            lec_StateBlock_6B2FF0.lastStartedModule = entry;
            ++entry;
            continue;
        }
        startupResult = entry->vtable->Startup();
        if (!startupResult) {
            lec_StateBlock_6B2FF0.lastStartedModule = entry;
            ++entry;
            continue;
        }
        /* Startup failed: log + rollback. */
        if (lec_Share_632950.Printf_50C66C) {
            lec_Share_632950.Printf_50C66C(
                "LecShare_Startup: Failed with module %s.", entry->name);
        }
        lec_Cleanup_50B93D();
        return startupResult;
    }
}

int __cdecl lec_Cleanup_50B93D(void) {
    struct lec_service_entry *entry;
    int entriesLeft;

    if (!lec_StateBlock_6B2FF0.lastStartedModule) {
        return 1;
    }
    entry = ++lec_StateBlock_6B2FF0.lastStartedModule;
    entriesLeft = (int)(lec_StateBlock_6B2FF0.lastStartedModule - lec_StateBlock_6B2FF0.serviceTable);
    while (1) {
        --entry;
        if (!entriesLeft--) {
            break;
        }
        if (is_lecmodule_entry(entry)) {
            if (entry->vtable->Cleanup) {
                entry->vtable->Cleanup();
            }
        }
    }
    return 0;
}
