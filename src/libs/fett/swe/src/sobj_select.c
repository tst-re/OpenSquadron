/**
 * @file sobj_select.c
 * @brief Runtime hit testing and selection helpers of the screen objects: sobj_DeselectOthers,
 *        sobj_GetDragHandle, sobj_PointInObject (used by sobj_EditorInput, the runtime input pass).
 */
#include <stdint.h>
#include "swe/sobj.h"
#include "internal/sobj_internal.h"
#include "insane/services.h"

//----- (004EF997) --------------------------------------------------------
void __cdecl sobj_DeselectOthers_4EF997(struct sobj_instance *keep1, struct sobj_instance *keep2,
                                        int currentTime, int refresh)
{
    struct sobj_instance *instance;

    for (instance = (struct sobj_instance *)sobj_list_7085F0.first;
         instance != (struct sobj_instance *)&sobj_list_7085F0.last;
         instance = (struct sobj_instance *)instance->base.node.next) {
        if (instance != keep1 && instance != keep2
         && (instance->base.stateFlags & (SOBJ_STATE_SELECTED | SOBJ_STATE_PRESSED)) != 0) {
            instance->base.stateFlags &= ~SOBJ_STATE_SELECTED;
            instance->base.stateFlags &= ~SOBJ_STATE_PRESSED;
            if (sobj_HiliteInstance_659990 == instance)
                sobj_SetHilite_4ECA7C(0);
            sobj_Interpolate_4F03C8(instance, currentTime, refresh, refresh);
        }
    }
}

//----- (004F00A7) --------------------------------------------------------
enum sobj_drag_handle __cdecl sobj_GetDragHandle_4F00A7(struct sobj_instance *instance, int mouseX,
                                                        int mouseY)
{
    int               absDy;
    int               absDx;
    int               pass;
    int               corner;
    struct sobj_point corners[4];

    for (pass = 0; pass < ((instance->base.stateFlags & SOBJ_STATE_HITPOLY) != 0) + 1; ++pass) {
        if (pass) {
            corners[0] = instance->base.quadVerts[0];
            corners[1] = instance->base.quadVerts[1];
            corners[2] = instance->base.quadVerts[2];
            corners[3] = instance->base.quadVerts[3];
        } else {
            corners[0].x = instance->base.rect.x;
            corners[0].y = instance->base.rect.y;
            corners[1].x = instance->base.rect.width + instance->base.rect.x;
            corners[1].y = instance->base.rect.y;
            corners[2].x = instance->base.rect.width + instance->base.rect.x;
            corners[2].y = instance->base.rect.height + instance->base.rect.y;
            corners[3].x = instance->base.rect.x;
            corners[3].y = instance->base.rect.height + instance->base.rect.y;
        }
        for (corner = 0; corner < 4; ++corner) {
            if (mouseX - corners[corner].x >= 0)
                absDx = mouseX - corners[corner].x;
            else
                absDx = corners[corner].x - mouseX;
            if (absDx < 7) {
                absDy = mouseY - corners[corner].y >= 0 ? mouseY - corners[corner].y
                                                         : corners[corner].y - mouseY;
                if (absDy < 7)
                    return (enum sobj_drag_handle)(corner + 4 * pass + 1);
            }
        }
    }
    if ((instance->base.stateFlags & SOBJ_STATE_HITPOLY) != 0
     && sobj_PointInObject_4F0251(instance, mouseX, mouseY, 1, 1, 0))
        return SOBJ_HANDLE_MOVE_QUAD;
    return SOBJ_HANDLE_MOVE_RECT;
}

//----- (004F0251) --------------------------------------------------------
int __cdecl sobj_PointInObject_4F0251(struct sobj_instance *instance, int x, int y, int ignoreNoHit,
                                      int useQuad, int expand)
{
    int grow;

    if ((instance->base.stateFlags & SOBJ_STATE_INACTIVE) != 0 && !ignoreNoHit)
        return 0;
    grow = expand != 0;
    if (useQuad)
        return y >= instance->base.quadVerts[0].y
                    + (x - instance->base.quadVerts[0].x)
                    * (instance->base.quadVerts[1].y - instance->base.quadVerts[0].y)
                    / (instance->base.quadVerts[1].x - instance->base.quadVerts[0].x)
                    - grow
            && y <= grow
                    + instance->base.quadVerts[3].y
                    + (x - instance->base.quadVerts[3].x)
                    * (instance->base.quadVerts[2].y - instance->base.quadVerts[3].y)
                    / (instance->base.quadVerts[2].x - instance->base.quadVerts[3].x)
            && x >= instance->base.quadVerts[0].x
                    + (y - instance->base.quadVerts[0].y)
                    * (instance->base.quadVerts[3].x - instance->base.quadVerts[0].x)
                    / (instance->base.quadVerts[3].y - instance->base.quadVerts[0].y)
                    - grow
            && x <= grow
                    + instance->base.quadVerts[1].x
                    + (y - instance->base.quadVerts[1].y)
                    * (instance->base.quadVerts[2].x - instance->base.quadVerts[1].x)
                    / (instance->base.quadVerts[2].y - instance->base.quadVerts[1].y);
    return x >= instance->base.rect.x - grow
        && x <= grow + instance->base.rect.width + instance->base.rect.x
        && y >= instance->base.rect.y - grow
        && y <= grow + instance->base.rect.height + instance->base.rect.y;
}
