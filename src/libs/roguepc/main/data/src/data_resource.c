/**
 * @file data_resource.c
 * @brief @c data_LoadRawData + @c data_LoadRawDataDefault -- the
 *        binary's high-level resource-loading wrappers over the
 *        gsys resource manager.
 *
 * Both bodies are faithful ports of the binary at @c 0x469060 +
 * @c 0x469116. Cross-namespace reads on @c game_ThreadIndex_704FF0
 * + @c game_DataResourceId_7051F0 (gsys). @c data_EndForBadFile and
 * @c data_LoadRawDataOfSize are not in the original.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\main\data.c
 * (assert call sites at lines 36 and 45).
 *
 * The original checks the memory and the read with two `_assert` calls that are live in retail. A failure is logged and
 * ends the program here in every configuration, too.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "data/data.h"
#include "game/game.h"
#include "gsys/log.h"
#include "gsys/resource.h"

void data_EndForBadFile(const char *resourceName, const char *reason)
{
    char message[256];

    snprintf(message, sizeof(message), "\"%s\": %s", resourceName, reason);
    gsys_ReportFatalAssert(message, __FILE__, (unsigned)__LINE__);
}

void *__cdecl data_LoadRawData_469060(const char *resourceName, int16_t allocFlags)
{
    void *resBuf;
    enum gsys_load_file_result result;

    /* Port change: one call loads the file. The original asks for the length, allocates, loads, reads and unloads. */
    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, resourceName, (uint16_t)allocFlags,
                           &resBuf, NULL);

    if (result != GSYS_LOAD_FILE_OK)
    {
        /* Port change: the message names the file and the reason. */
        data_EndForBadFile(resourceName, gsys_GetLoadFileResultText(result));
    }

    return resBuf;
}

void *__cdecl data_LoadRawDataDefault_469116(const char *resourceName) {
    return data_LoadRawData_469060(resourceName, 0);
}

void *data_LoadRawDataOfSize(const char *resourceName, int neededSize)
{
    void *data;
    int size;
    enum gsys_load_file_result result;

    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, resourceName, 0, &data, &size);

    if (result != GSYS_LOAD_FILE_OK)
    {
        data_EndForBadFile(resourceName, gsys_GetLoadFileResultText(result));
    }

    /* Guard: the callers read a fixed number of bytes. */
    if (size < neededSize)
    {
        char reason[64];

        snprintf(reason, sizeof(reason), "has %d bytes, needs %d", size, neededSize);
        data_EndForBadFile(resourceName, reason);
    }

    return data;
}
