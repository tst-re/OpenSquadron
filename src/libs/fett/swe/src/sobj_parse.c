/**
 * @file sobj_parse.c
 * @brief OBJLIST parser: turns the object section of an SLB layout into
 *        sobj_instance records.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include <stdio.h>      /* sscanf */
#include <string.h>     /* strcmp */

#include "swe/sobj.h"
#include "internal/sobj_internal.h"
#include "str/str.h"
#include "insane/stdfile.h"     /* insane_File_708644 */
#include "insane/services.h"    /* insane_Script_70865C */
#include "script/service.h"     /* struct insane_script_vtable */
#include "lecshare/log.h"       /* lec_LogMessage_550950 */

struct sobj_instance *__cdecl sobj_ParseObjList_4ED304(void *file, int scriptScope, int isOverlay)
{
    char                     lineBuffer[80];
    struct sobj_instance    *obj;
    char                     objName[80];
    int                      j;
    int                      i;
    int                      typeIndex;
    struct sobj_instance    *instance;
    char                     typeName[80];
    int                      objCount;
    struct scrobject_vtable *vtable;

    instance = 0;
    vtable = 0;     /* cleared once per call, not per object */
    sobj_BatchMode_659994 = 1;
    /* Guard: no count, an empty line or a missing line reads no objects. */
    lineBuffer[0] = 0;
    objCount = 0;
    insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
    sscanf(str_SkipTokens_505307(lineBuffer, 1), "%d", &objCount);
    for (i = 0; i < objCount; ++i) {
        /* Guard: the end of the file ends the list, whatever the count says. */
        if (!insane_File_708644->ReadLine_51D467(file, lineBuffer, 79))
        {
            lec_LogMessage_550950("Unexpected end of file in OBJLIST.");
            break;
        }
        str_TrimString_505220(objName, str_SkipTokens_505307(lineBuffer, 1));
        insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
        typeName[0] = 0;
        typeIndex = -1;
        sscanf(lineBuffer, "%79s %d", typeName, &typeIndex);
        /* Guard: a type index outside the registry is looked up by name. */
        if (typeIndex < 0 || typeIndex >= sobj_ObjectCount_659988 ||
            strcmp(typeName, sobj_ObjectEntries_6596F0[typeIndex].type))
        {
            for (j = 0; j < sobj_ObjectCount_659988; ++j) {
                if (!strcmp(typeName, sobj_ObjectEntries_6596F0[j].type)) {
                    typeIndex = j;
                    vtable = sobj_ObjectEntries_6596F0[j].vtable;
                    break;
                }
            }
        }
        else
        {
            vtable = sobj_ObjectEntries_6596F0[typeIndex].vtable;
        }
        if (!vtable) {
            /* returns with sobj_BatchMode_659994 still set */
            lec_LogMessage_550950("%s line %d: Unknown screen object.", OBJECT_C_60E58C, 638);
            return 0;
        }
        instance = sobj_CreateInstance_4ECAC2(objName, typeIndex);
        if (instance) {
            obj = instance;
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            sscanf(lineBuffer, "%d %d %d %d",
                   &obj->base.rect.x, &obj->base.rect.y,
                   &obj->base.rect.width, &obj->base.rect.height);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            sscanf(lineBuffer, "%d %d %d %d %d %d %d %d",
                   &obj->base.quadVerts[0].x, &obj->base.quadVerts[0].y,
                   &obj->base.quadVerts[1].x, &obj->base.quadVerts[1].y,
                   &obj->base.quadVerts[2].x, &obj->base.quadVerts[2].y,
                   &obj->base.quadVerts[3].x, &obj->base.quadVerts[3].y);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            sscanf(lineBuffer, "%d %ld %d %d %d",
                   &obj->base.cursorFrame,
                   (long *)&obj->base.stateFlags,
                   &obj->base.activateSound,
                   &obj->base.rolloverSound,
                   &obj->base.unrolloverSound);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            sscanf(lineBuffer, "%d %d %lx",
                   &obj->base.borderThickness,
                   &obj->base.borderSpacing,
                   (unsigned long *)&obj->base.borderColor);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            sscanf(lineBuffer, "%lx %lx",
                   (unsigned long *)&obj->base.foreColor,
                   (unsigned long *)&obj->base.backColor);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            sscanf(lineBuffer, "%ld %ld %ld %ld",
                   (long *)&obj->base.startTime,
                   (long *)&obj->base.duration,
                   (long *)&obj->base.easeIn,
                   (long *)&obj->base.easeOut);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            /* Guard: the trimmed line is cut to slaveName[44]. */
            str_TrimStringTo(obj->base.slaveName, sizeof(obj->base.slaveName), lineBuffer);
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            str_TrimString_505220(obj->base.gotoBasePath, str_SkipTokens_505307(lineBuffer, 0));
            insane_File_708644->ReadLine_51D467(file, lineBuffer, 79);
            /* Guard: the trimmed line is cut to gotoFileName[64]. */
            str_TrimStringTo(obj->base.gotoFileName, sizeof(obj->base.gotoFileName),
                             str_SkipTokens_505307(lineBuffer, 0));
            obj->base.scriptScope = scriptScope;
            obj->base.scriptHandle = insane_Script_70865C->LoadFromText_50E0B5(file, scriptScope);
            obj->base.vtable->Load(file, obj);
            if (isOverlay)
                obj->base.stateFlags |= SOBJ_STATE_OVERLAY;
        } else {
            /* the rest of this record is not consumed: the next iteration reads mid-record */
            lec_LogMessage_550950("%s line %d: Error allocating object block", OBJECT_C_60E630, 699);
        }
    }
    sobj_BatchMode_659994 = 0;
    return instance;
}
