/**
 * @file animSystem.c
 * @brief Named-animation handle cache: init, release and find-or-load.
 *
 * Original source file: AnimSystem.c
 * (D:\Scoundrel\Code\RoguePC\src\main\AnimSystem.c).
 */

#include <stddef.h>
#include <string.h>

#include "animSystem/animSystem.h"
#include "data/data.h"        /* data_LoadRawDataDefault_469116 */
#include "gsys/memory.h"      /* gsys_free_584960 */
#include "hal/animtrack.h"    /* hal_ResetAnimTrackPool_583920, hal_RelocateAnimData_583B00 */

#include "internal/animSystem_internal.h"

char animSystem_InitAnimCache_45D0F0(void)
{
    int i;

    hal_ResetAnimTrackPool_583920();
    for (i = 0; i < 16; ++i)
        animSystem_AnimCache_64AB18[i].handle = NULL;
    return 1;
}

char animSystem_FreeAnimCache_45D129(void)
{
    int i;

    for (i = 0; i < 16; ++i)
    {
        if (animSystem_AnimCache_64AB18[i].handle)
            gsys_free_584960(animSystem_AnimCache_64AB18[i].handle);
        animSystem_AnimCache_64AB18[i].handle = NULL;
    }
    hal_ResetAnimTrackPool_583920();
    return 1;
}

void *__cdecl animSystem_FindOrLoadAnim_45D183(const char *name)
{
    int slot;
    int freeSlot;

    if (strlen(name) >= 32u)
        _assert(STRLEN_NAME_LT_32_5F4DB0, ANIM_SYSTEM_C_5F4D80, 104);
    slot = 0;
    freeSlot = -1;
    while (slot < 16)
    {
        if (animSystem_AnimCache_64AB18[slot].handle)
        {
            if (!strcmp(animSystem_AnimCache_64AB18[slot].name, name))
                return animSystem_AnimCache_64AB18[slot].handle;
        }
        else
        {
            freeSlot = slot;
        }
        ++slot;
    }
    if (freeSlot == -1)
        _assert(J_NEQ_MINUS_ONE_5F4DF4, ANIM_SYSTEM_C_5F4DC4, 115);
    if (freeSlot == -1)
        return NULL;
    strcpy(animSystem_AnimCache_64AB18[freeSlot].name, name);
    animSystem_AnimCache_64AB18[freeSlot].handle = data_LoadRawDataDefault_469116(name);
    if (!animSystem_AnimCache_64AB18[freeSlot].handle)
        _assert(ANIM_HANDLES_J_ASYS_HANDLE_NEQ_NULL_5F4E2C, ANIM_SYSTEM_C_5F4DFC, 123);
    hal_RelocateAnimData_583B00(animSystem_AnimCache_64AB18[freeSlot].handle);
    return animSystem_AnimCache_64AB18[freeSlot].handle;
}
