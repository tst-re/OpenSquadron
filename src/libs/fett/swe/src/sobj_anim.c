/**
 * @file sobj_anim.c
 * @brief Script-object animation: eased progress per instance
 *        (sobj_Interpolate_4F03C8) and the bulk hide / re-show passes.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include <math.h>       /* sqrt */

#include "swe/sobj.h"
#include "dirtyrect/dirtyrect.h"

//----- (004F03C8) --------------------------------------------------------
void __cdecl sobj_Interpolate_4F03C8(struct sobj_instance *instance, int currentTime, int refresh,
                                     int addDirtyRect)
{
    double curvatureX;
    float  absCurvature;
    int    inEaseOut;
    float  easeOutStart;
    float  midpoint;
    float  segPos;
    float  rampLen;
    float  curvature;
    float  root;
    int    progress;

    if (instance->base.duration && currentTime <= instance->base.startTime) {
        progress = 0;
    } else if (currentTime < instance->base.startTime + instance->base.duration
            && instance->base.duration) {
        /* elapsed << 16 overflows int32 once elapsed >= 32768 */
        progress = ((currentTime - instance->base.startTime) << 16) / instance->base.duration;
        if (instance->base.easeOut || instance->base.easeIn) {
            inEaseOut = 0;
            rampLen = (float)((((instance->base.easeIn + 10) * (instance->base.easeIn + 10)) << 16)
                              / (120 * (instance->base.easeOut + instance->base.easeIn + 20)));
            easeOutStart = (float)(0x10000
                                   - (((instance->base.easeOut + 10) * (instance->base.easeOut + 10)) << 16)
                                     / (120 * (instance->base.easeOut + instance->base.easeIn + 20)));
            midpoint = (float)(((double)rampLen + (double)easeOutStart) * 0.5);
            /* progress <= midpoint (or unordered) -> ease-in half */
            if (!((double)progress > (double)midpoint)) {
                segPos = (float)progress;
            } else {
                rampLen = (float)(65536.0 - (double)easeOutStart);
                segPos = (float)(65536.0 - (double)progress);
                midpoint = (float)(65536.0 - (double)midpoint);
                inEaseOut = 1;
            }
            curvatureX = (double)midpoint - (double)rampLen * 2.0;
            curvature = (float)curvatureX;
            /* sign test on the unrounded value: negative (or unordered) -> negate */
            if (curvatureX >= 0.0)
                absCurvature = curvature;
            else
                absCurvature = -curvature;
            /* below 0.001 (or unordered) -> +0.001f, the sign is dropped */
            if (!((double)absCurvature >= 0.001))
                curvature = 0.001f;
            root = (float)((sqrt((double)segPos * (double)curvature + (double)rampLen * (double)rampLen)
                            - (double)rampLen) / (double)curvature);
            /* truncation toward zero */
            progress = (int)(32768.0 * (double)root * (double)root);
            if (inEaseOut)
                progress = 0x10000 - progress;
        }
    } else {
        progress = 0x10000;
    }
    instance->base.vtable->Interpolate(instance, progress, refresh, currentTime);
    if (addDirtyRect) {
        if (refresh)
            dirtyrect_AddRectMerge_50309C(&instance->base.rect);
    }
}

//----- (004F1214) --------------------------------------------------------
void __cdecl sobj_ShowAutoHideObjects_4F1214(int show)
{
    struct sobj_instance *instance;

    for (instance = (struct sobj_instance *)sobj_list_7085F0.first;
         instance != (struct sobj_instance *)&sobj_list_7085F0.last;
         instance = (struct sobj_instance *)instance->base.node.next) {
        if (show) {
            if ((instance->base.stateFlags & SOBJ_STATE_AUTOHIDE) != 0) {
                instance->base.stateFlags &= ~SOBJ_STATE_HIDDEN;
                instance->base.renderCache = 0;
            }
        } else if ((instance->base.stateFlags & SOBJ_STATE_AUTOHIDE) != 0) {
            instance->base.stateFlags |= SOBJ_STATE_HIDDEN;
            instance->base.stateFlags |= SOBJ_STATE_INACTIVE;
            sobj_Interpolate_4F03C8(instance, 0, 1, 1);
        } else if ((instance->base.stateFlags & SOBJ_STATE_HIDDEN) == 0
                && instance->base.rect.x > 12
                && instance->base.rect.x < 516
                && instance->base.rect.y > 65
                && instance->base.rect.y < 439) {
            instance->base.stateFlags |= SOBJ_STATE_AUTOHIDE;
            instance->base.stateFlags |= SOBJ_STATE_HIDDEN;
            instance->base.stateFlags |= SOBJ_STATE_INACTIVE;
            sobj_Interpolate_4F03C8(instance, 0, 1, 1);
        }
    }
}
