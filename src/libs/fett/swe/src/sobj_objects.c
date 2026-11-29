/**
 * @file sobj_objects.c
 * @brief swe_object instance model: driver registry, instance create /
 *        destroy / search, the obj_Object* script builtins and the post-load
 *        finalize pass.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include <stdint.h>     /* intptr_t */
#include <string.h>     /* strcmp, strcpy */

#include "swe/sobj.h"
#include "internal/sobj_internal.h"
#include "insane/services.h"    /* insane_Script_70865C, insane_Game_708638 */
#include "script/service.h"     /* struct insane_script_vtable */
#include "lecshare/log.h"       /* lec_LogMessage_550950 */
#include "lecshare/subscribe.h" /* lec_Share_632950 */
#include "slnk/links.h"         /* slnk_FreeAllLinks_4F1A14 */

#include "game/roguepc.h"   /* game_QueueFileOpen_4EBDCA (game.lib) */

//----- (004EC7E6) --------------------------------------------------------
int __cdecl sobj_InitObjects_4EC7E6(void)
{
    int   i;
    char *serviceName;
    int   serviceCount;

    sobj_InstanceCount_659984 = 0;
    list_Init_550A90(&sobj_list_7085F0);
    sobj_ObjectCount_659988 = 0;
    serviceCount = lec_Share_632950.GetObjectsOfTypeCount_50C1B2(SCROBJECT_60E344);
    for (i = 0; i < serviceCount; ++i) {
        serviceName = lec_Share_632950.FindService_50BFB8(SCROBJECT_60E350, i);
        if (!serviceName) {
            lec_LogMessage_550950("%s line %d: GetEntry Error.", OBJECT_C_60E35C, 199);
            return -1;
        }
        /* no bound check: the entry / char / name tables hold 20 entries */
        sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].vtable =
            (struct scrobject_vtable *)lec_Share_632950.GetService_50BC78(SCROBJECT_60E3A0, serviceName);
        if (!sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].vtable) {
            lec_LogMessage_550950("%s line %d: GetEntry Error.", OBJECT_C_60E3AC, 207);
            return -2;
        }
        sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].name =
            sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].vtable->Query(0);
        sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].type =
            sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].vtable->Query(3);
        /* Query(5) returns a string; its first char is sign-extended into the int slot */
        sobj_ObjectChars_6597E8[sobj_ObjectCount_659988] =
            (signed char)*sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].vtable->Query(5);
        sobj_ObjectNames_659930[sobj_ObjectCount_659988] =
            sobj_ObjectEntries_6596F0[sobj_ObjectCount_659988].name;
        ++sobj_ObjectCount_659988;
    }
    return 0;
}

//----- (004EC973) --------------------------------------------------------
void __cdecl sobj_DestroyAllAndRelease_4EC973(void)
{
    int i;

    sobj_DestroyAllInstances_4EC9B8();
    for (i = 0; i < sobj_ObjectCount_659988; ++i)
        lec_Share_632950.ReleaseService_50BDBD(sobj_ObjectEntries_6596F0[i].vtable);
}

//----- (004EC9B8) --------------------------------------------------------
void __cdecl sobj_DestroyAllInstances_4EC9B8(void)
{
    while (sobj_list_7085F0.first != (struct list_node *)&sobj_list_7085F0.last)
        sobj_DestroyInstance_4ECC05((struct sobj_instance *)sobj_list_7085F0.first);
    sobj_InstanceCount_659984 = 0;
}

//----- (004ECA7C) --------------------------------------------------------
void __cdecl sobj_SetHilite_4ECA7C(struct sobj_instance *instance)
{
    char *name;

    sobj_HiliteInstance_659990 = instance;
    if (!sobj_BatchMode_659994) {
        if (sobj_HiliteInstance_659990)
            name = sobj_HiliteInstance_659990->base.name;
        else
            name = 0;
        insane_Game_708638->UpdateExplanationLine_4DD0D2(name);
    }
}

//----- (004ECAC2) --------------------------------------------------------
struct sobj_instance *__cdecl sobj_CreateInstance_4ECAC2(char *name, int typeIndex)
{
    struct sobj_instance *instance;

    if (typeIndex >= 0 && typeIndex < sobj_ObjectCount_659988) {
        if (sobj_ObjectEntries_6596F0[typeIndex].vtable->Create((void **)&instance))
            return 0;
        instance->base.vtable = sobj_ObjectEntries_6596F0[typeIndex].vtable;
        list_Insert_550ABD(&instance->base.node, (struct list_node *)&sobj_list_7085F0, 0);
        strcpy(instance->base.name, name);  /* unbounded copy into name[40] */
        instance->base.typeIndex = typeIndex;
        instance->base.rect.x = 0;
        instance->base.rect.y = 0;
        instance->base.rect.width = 100;
        instance->base.rect.height = 100;
        instance->base.quadVerts[0].x = 0;
        instance->base.quadVerts[0].y = 0;
        instance->base.quadVerts[1].x = 100;
        instance->base.quadVerts[1].y = 0;
        instance->base.quadVerts[2].x = 100;
        instance->base.quadVerts[2].y = 100;
        instance->base.quadVerts[3].x = 0;
        instance->base.quadVerts[3].y = 100;
        instance->base.borderColor = 0xFFFFFFFFu;
        instance->base.foreColor = 0xFFFFFFFFu;
        instance->base.backColor = 0;
        ++sobj_InstanceCount_659984;
        return instance;
    }
    lec_LogMessage_550950("%s line %d: Invalid Object Type.", OBJECT_C_60E40C, 287);
    return 0;
}

//----- (004ECC05) --------------------------------------------------------
int __cdecl sobj_DestroyInstance_4ECC05(struct sobj_instance *instance)
{
    int result;

    if (!instance)
        return lec_LogMessage_550950("%s line %d: Free Null pointer.", sobj_str_ObjectC3_60E458, 346);
    if (instance == sobj_CurrentInstance_65998C)
        sobj_CurrentInstance_65998C = 0;
    if (instance == sobj_HiliteInstance_659990)
        sobj_HiliteInstance_659990 = 0;
    if (instance->base.scriptHandle)
        insane_Script_70865C->ReleaseString_50FE7E(instance->base.scriptHandle);
    list_Unlink_550B29(&instance->base.node);
    result = instance->base.vtable->Destroy((void **)&instance);
    --sobj_InstanceCount_659984;
    return result;
}

//----- (004ECCA3) --------------------------------------------------------
int __cdecl sobj_HandleClick_4ECCA3(struct sobj_instance *instance, int mouseX, int mouseY,
                                    int mouseBtn, int prevMouseBtn, int reserved)
{
    (void)reserved;

    if (instance->base.vtable->OnClick(instance, mouseX, mouseY, prevMouseBtn + mouseBtn))
        return 0;
    if ((instance->base.stateFlags & SOBJ_STATE_LINK) != 0) {
        game_QueueFileOpen_4EBDCA(instance->base.gotoBasePath, instance->base.gotoFileName, 0);
        return -1;
    }
    if ((instance->base.stateFlags & SOBJ_STATE_CODE) == 0 || !instance->base.scriptHandle)
        return 0;
    sobj_CurrentInstance_65998C = instance;
    insane_Script_70865C->Execute_510881(instance->base.scriptHandle, 0);
    return -2;
}

//----- (004ECD46) --------------------------------------------------------
int __cdecl sobj_SetProperty_4ECD46(struct sobj_instance *instance, int propId, int arg1, int arg2,
                                    int arg3, int arg4)
{
    unsigned int oldSelectFlags;
    unsigned int oldEnableFlags;

    if (propId == -1 && arg1 == -1 && arg2 == -1 && arg3 == -1 && arg4 == -1) {
        /* the instance argument becomes the verbose-logging switch of obj_ObjectFind */
        sobj_VerboseLogging_659998 = (int)(intptr_t)instance;
        return 0;
    }
    if (!instance) {
        lec_LogMessage_550950("%s line %d: Passed Null pointer: obj_ObjectSetVal(%s,%d,%d,%d,%d,%d).",
                              OBJECT_C_60E4A0, 414, sobj_LastSearchName_659680,
                              propId, arg1, arg2, arg3, arg4);
        return 0;
    }
    switch (propId) {
    case 257:
        instance->base.renderCache = 0;
        instance->base.rect.x = arg1;
        instance->base.rect.y = arg2;
        instance->base.rect.width = arg3;
        instance->base.rect.height = arg4;
        break;
    case 258:
        oldEnableFlags = instance->base.stateFlags;
        if (arg1)
            instance->base.stateFlags = oldEnableFlags & ~SOBJ_STATE_HIDDEN;
        else
            instance->base.stateFlags = oldEnableFlags | SOBJ_STATE_HIDDEN;
        if (arg2)
            instance->base.stateFlags |= SOBJ_STATE_INACTIVE;
        else
            instance->base.stateFlags &= ~SOBJ_STATE_INACTIVE;
        if (oldEnableFlags != instance->base.stateFlags)
            instance->base.renderCache = 0;
        sobj_InputStateValid_65999C = 0;
        break;
    case 259:
        instance->base.borderColor = (unsigned int)arg1;
        instance->base.renderCache = 0;
        break;
    case 260:
        instance->base.foreColor = (unsigned int)arg1;
        instance->base.renderCache = 0;
        break;
    case 261:
        instance->base.backColor = (unsigned int)arg1;
        instance->base.renderCache = 0;
        break;
    case 262:
        instance->base.borderThickness = arg1;
        instance->base.renderCache = 0;
        break;
    case 263:
        instance->base.borderSpacing = arg1;
        instance->base.renderCache = 0;
        break;
    case 264:
        if (arg1)
            instance->base.stateFlags |= SOBJ_STATE_HELD;
        else
            instance->base.stateFlags &= ~SOBJ_STATE_HELD;
        instance->base.renderCache = 0;
        break;
    case 265:
        if ((unsigned int)arg1 < 4) {
            instance->base.quadVerts[arg1].x = arg2;
            instance->base.quadVerts[arg1].y = arg3;
        }
        break;
    case 266:
        oldSelectFlags = instance->base.stateFlags;
        if (arg1 > 1)
            sobj_DeselectOthers_4EF997(instance, 0, 0, 0);
        if (arg1)
            instance->base.stateFlags |= SOBJ_STATE_SELECTED;
        else
            instance->base.stateFlags &= ~SOBJ_STATE_SELECTED;
        if (arg2)
            instance->base.stateFlags |= SOBJ_STATE_PRESSED;
        else
            instance->base.stateFlags &= ~SOBJ_STATE_PRESSED;
        if (oldSelectFlags != instance->base.stateFlags) {
            instance->base.renderCache = 0;
            if (arg1)
                sobj_SetHilite_4ECA7C(instance);
        }
        break;
    default:
        break;
    }
    /* every base id also reaches the driver SetProperty (+0x44) */
    return instance->base.vtable->SetProperty(instance, propId,
                                              (char *)(intptr_t)arg1, (char *)(intptr_t)arg2,
                                              arg3, arg4);
}

//----- (004ED0A1) --------------------------------------------------------
int __cdecl sobj_GetProperty_4ED0A1(struct sobj_instance *instance, int propId, int *out1, int *out2,
                                    int *out3, int *out4)
{
    unsigned int vertex;

    if (!instance) {
        lec_LogMessage_550950("%s line %d: Passed Null pointer: obj_ObjectGetVal(%s,%d,%d,%d,%d,%d).",
                              OBJECT_C_60E510, 520, sobj_LastSearchName_659680,
                              propId, out1, out2, out3, out4);
        return 0;
    }
    switch (propId) {
    case 257:
        if (out1)
            *out1 = instance->base.rect.x;
        if (out2)
            *out2 = instance->base.rect.y;
        if (out3)
            *out3 = instance->base.rect.width;
        if (out4)
            *out4 = instance->base.rect.height;
        return 0;
    case 258:
        if (out1)
            *out1 = (instance->base.stateFlags & SOBJ_STATE_HIDDEN) == 0;
        if (out2)
            *out2 = (instance->base.stateFlags & SOBJ_STATE_INACTIVE) != 0;
        return 0;
    case 259:
        if (out1)
            *out1 = (int)instance->base.borderColor;
        return 0;
    case 260:
        if (out1)
            *out1 = (int)instance->base.foreColor;
        return 0;
    case 261:
        if (out1)
            *out1 = (int)instance->base.backColor;
        return 0;
    case 262:
        if (out1)
            *out1 = instance->base.borderThickness;
        return 0;
    case 263:
        if (out1)
            *out1 = instance->base.borderSpacing;
        return 0;
    case 264:
        if (out1)
            *out1 = (instance->base.stateFlags & SOBJ_STATE_HELD) == 0;
        return 0;
    case 265:
        /* out1 carries the vertex index as a value, not a pointer */
        vertex = (unsigned int)(uintptr_t)out1;
        if (vertex < 4) {
            if (out2)
                *out2 = instance->base.quadVerts[vertex].x;
            if (out3)
                *out3 = instance->base.quadVerts[vertex].y;
        }
        return 0;
    case 266:
        if (out1)
            *out1 = (int)(instance->base.stateFlags & SOBJ_STATE_SELECTED);
        if (out2)
            *out2 = (int)(instance->base.stateFlags & SOBJ_STATE_PRESSED);
        return 0;
    case 267:
        if (out1)
            strcpy((char *)out1, instance->base.name);  /* unbounded copy */
        return 0;
    default:
        return instance->base.vtable->GetProperty(instance, propId, out1, out2, out3, out4);
    }
}

//----- (004EEC5D) --------------------------------------------------------
void __cdecl sobj_FinalizeLoad_4EEC5D(void)
{
    int typeIndex;
    struct sobj_instance *instance;

    slnk_FreeAllLinks_4F1A14();
    for (typeIndex = 0; typeIndex < sobj_ObjectCount_659988; ++typeIndex)
        sobj_ObjectEntries_6596F0[typeIndex].vtable->Cleanup();
    for (instance = (struct sobj_instance *)sobj_list_7085F0.first;
         instance != (struct sobj_instance *)&sobj_list_7085F0.last;
         instance = (struct sobj_instance *)instance->base.node.next)
        instance->base.vtable->PostLoad(instance);
    for (typeIndex = 0; typeIndex < sobj_ObjectCount_659988; ++typeIndex)
        sobj_ObjectEntries_6596F0[typeIndex].vtable->Finalize();
    for (instance = (struct sobj_instance *)sobj_list_7085F0.first;
         instance != (struct sobj_instance *)&sobj_list_7085F0.last;
         instance = (struct sobj_instance *)instance->base.node.next)
        instance->base.vtable->Refresh(instance, 1);
}

//----- (004EF02A) --------------------------------------------------------
struct sobj_instance *__cdecl sobj_FindByName_4EF02A(char *name)
{
    struct sobj_instance *instance;

    for (instance = (struct sobj_instance *)sobj_list_7085F0.first;
         instance != (struct sobj_instance *)&sobj_list_7085F0.last;
         instance = (struct sobj_instance *)instance->base.node.next) {
        if (!strcmp(name, instance->base.name)) {
            strcpy(sobj_LastSearchName_659680, FOUND_OBJECT_60E800);
            return instance;
        }
    }
    if (sobj_VerboseLogging_659998)
        lec_LogMessage_550950("(object.c::obj_ObjectFind) -- Unfound object: %s", name);
    strcpy(sobj_LastSearchName_659680, name);
    return 0;
}

//----- (004EF0B3) --------------------------------------------------------
struct sobj_instance *__cdecl sobj_GetCurrent_4EF0B3(void)
{
    return sobj_CurrentInstance_65998C;
}

//----- (004EF0BD) --------------------------------------------------------
struct sobj_instance *__cdecl sobj_GetHilite_4EF0BD(void)
{
    return sobj_HiliteInstance_659990;
}

//----- (004EDB86) --------------------------------------------------------
int __cdecl sobj_CountInstances_4EDB86(void)
{
    int count;
    struct sobj_instance *instance;

    count = 0;
    for (instance = (struct sobj_instance *)sobj_list_7085F0.first;
         instance != (struct sobj_instance *)&sobj_list_7085F0.last;
         instance = (struct sobj_instance *)instance->base.node.next)
        ++count;
    return count;
}
