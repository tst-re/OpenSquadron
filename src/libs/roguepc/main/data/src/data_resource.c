/**
 * @file data_resource.c
 * @brief @c data_LoadRawData + @c data_LoadRawDataDefault -- the
 *        binary's high-level resource-loading wrappers over the
 *        gsys resource manager.
 *
 * Both bodies are faithful ports of the binary at @c 0x469060 +
 * @c 0x469116. Cross-namespace reads on @c game_ThreadIndex_704FF0
 * + @c game_DataResourceId_7051F0 (gsys).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\main\data.c
 * (assert call sites at lines 36 and 45).
 *
 * The two original `_assert` calls are live in retail, so they are ported
 * as GSYS_REQUIRE (gsys/log.h), which -- unlike the CRT assert() -- is not
 * compiled out by NDEBUG: a failed check is logged and aborts in every
 * configuration instead of continuing with a NULL or half-filled buffer.
 */

#include <stddef.h>
#include <stdint.h>

#include "data/data.h"
#include "game/game.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/resource.h"

void *__cdecl data_LoadRawData_469060(const char *resourceName,
                                       int16_t     allocFlags) {
    int   v2;          /* edx -- only LOWORD set (allocFlags); HIWORD is register garbage */
    void *resBuf;
    int   handleIndex;
    int   size;

    size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0,
                                         resourceName);
    /* LOWORD(v2) = allocFlags -- preserve the binary's __int16 -> int
     * widening semantics. The high 16 bits of EDX are register garbage
     * the binary doesn't initialise; gsys_Malloc only consults the low
     * bits of `flags`, so the high bits are dead. */
    v2 = (int)(uint16_t)allocFlags;
    resBuf = gsys_Malloc_5846F0((unsigned int)size, v2);
    GSYS_REQUIRE(resBuf != NULL, "data_LoadRawData: resBuf != NULL (data.c:36)");
    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0,
                                            NULL,
                                            game_DataResourceId_7051F0,
                                            resourceName,
                                            0);
    {
        /* The side-effect call stays outside the check. */
        char getDataResult = gsys_GetData_587500(game_ThreadIndex_704FF0,
                                                  NULL,
                                                  (unsigned int)handleIndex,
                                                  0,
                                                  size,
                                                  resBuf);
        GSYS_REQUIRE(getDataResult == 0,
                     "data_LoadRawData: res == FALSE (data.c:45)");
    }
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
    return resBuf;
}

void *__cdecl data_LoadRawDataDefault_469116(const char *resourceName) {
    return data_LoadRawData_469060(resourceName, 0);
}
