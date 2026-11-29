/**
 * @file sobj_render.c
 * @brief Script-object render pass: per-instance render dispatch with the
 *        editor overlay (sobj_RenderInstance_4F05F6) and the three-pass frame
 *        evaluate (sobj_EvaluateAll_4EED39).
 *
 * Both functions are __usercall in the binary with the render context in EBX;
 * the context is the leading @c ebxCtx parameter here, matching the insane
 * bitmap draw functions.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Object.c
 */

#include "swe/sobj.h"
#include "dirtyrect/dirtyrect.h"
#include "internal/sobj_internal.h"
#include "insane/services.h"    /* insane_Gui_708640, insane_Text_70862C */
#include "rect/rect.h"          /* rect_IntersectRect_5507E3 */
#include "game/roguepc.h"       /* game_RunEditorInputPass_4EC2B4 (game.lib) */

//----- (004F05F6) --------------------------------------------------------
void __cdecl sobj_RenderInstance_4F05F6(struct insane_bitmap *bitmap, int *renderPass,
                                        struct sobj_instance *instance, int editColor,
                                        int showMenuBar)
{
    int                   pass;
    struct rect_xywh      clipRect;
    int                   c0x, c0y, c1x, c1y, c2x, c2y, c3x, c3y;
    struct sobj_instance *self;
    struct rect_xywh     *dirtyRect;
    int                   index;
    int                   count;

    (void)renderPass;
    count = dirtyrect_GetCount_50327E();
    self = instance;
    for (index = 0; index < count; ++index) {
        dirtyRect = dirtyrect_GetRect_503288(index);
        if (dirtyRect->width > 0 && dirtyRect->height > 0) {
            self->base.vtable->Render(self, bitmap, dirtyRect, editColor, showMenuBar);
            /* overlay only where the instance meets this dirty rect (0 = overlap) */
            if (showMenuBar && !rect_IntersectRect_5507E3(&clipRect, &self->base.rect, dirtyRect)) {
                if ((self->base.stateFlags & SOBJ_STATE_SELECTED) != 0) {
                    insane_Text_70862C->DrawText_554350(
                        (struct text_font *)insane_Gui_708640->GetFont_556BF7(),
                        bitmap,
                        &clipRect,
                        self->base.rect.x + self->base.rect.width - 5,
                        self->base.rect.y + self->base.rect.height - 18,
                        (int)0xFF0000FF,
                        0,
                        0x16,
                        &clipRect,
                        self->base.name);
                    if ((self->base.stateFlags & SOBJ_STATE_HITPOLY) != 0) {
                        insane_Text_70862C->DrawTextf_5551CA(
                            (struct text_font *)insane_Gui_708640->GetFont_556BF7(),
                            bitmap,
                            &clipRect,
                            self->base.quadVerts[2].x - 5,
                            self->base.quadVerts[2].y - 18,
                            (int)0xFF0000FF,
                            0,
                            0x16,
                            &clipRect,
                            HITPOLY_S_60E8C8,
                            self->base.name);
                    }
                }
                for (pass = 0; pass < ((self->base.stateFlags & SOBJ_STATE_HITPOLY) != 0) + 1; ++pass) {
                    if (pass) {
                        c0x = self->base.quadVerts[0].x;
                        c0y = self->base.quadVerts[0].y;
                        c1x = self->base.quadVerts[1].x;
                        c1y = self->base.quadVerts[1].y;
                        c2x = self->base.quadVerts[2].x;
                        c2y = self->base.quadVerts[2].y;
                        c3x = self->base.quadVerts[3].x;
                        c3y = self->base.quadVerts[3].y;
                    } else {
                        c0x = self->base.rect.x;
                        c0y = self->base.rect.y;
                        c1x = self->base.rect.x + self->base.rect.width - 1;
                        c1y = self->base.rect.y;
                        c2x = self->base.rect.x + self->base.rect.width - 1;
                        c2y = self->base.rect.y + self->base.rect.height - 1;
                        c3x = self->base.rect.x;
                        c3y = self->base.rect.y + self->base.rect.height - 1;
                    }
                    if ((self->base.stateFlags & SOBJ_STATE_NOHANDLES) == 0
                     && (self->base.stateFlags & SOBJ_STATE_HELD) == 0) {
                        bitmap_DrawRect_531F90(bitmap, &clipRect, c0x, c0y, 5, 5, editColor);
                        bitmap_DrawRect_531F90(bitmap, &clipRect, c1x - 5, c1y, 5, 5, editColor);
                        bitmap_DrawRect_531F90(bitmap, &clipRect, c2x - 5, c2y - 5, 5, 5, editColor);
                        bitmap_DrawRect_531F90(bitmap, &clipRect, c3x, c3y - 5, 5, 5, editColor);
                    }
                    if ((self->base.stateFlags & SOBJ_STATE_HIDDEN) == 0) {
                        bitmap_DrawLine_5309E0(bitmap, 0, c0x, c0y, c1x, c1y, editColor);
                        bitmap_DrawLine_5309E0(bitmap, 0, c1x, c1y, c2x, c2y, editColor);
                        bitmap_DrawLine_5309E0(bitmap, 0, c2x, c2y, c3x, c3y, editColor);
                        bitmap_DrawLine_5309E0(bitmap, 0, c3x, c3y, c0x, c0y, editColor);
                    }
                }
            }
        }
    }
}

//----- (004EED39) --------------------------------------------------------
void __cdecl sobj_EvaluateAll_4EED39(struct insane_bitmap *bitmap, int *renderPass,
                                     int currentTime, int showMenuBar)
{
    int                   unselectedColor;
    int                   editColor;
    struct rect_xywh     *dirtyRect;
    struct rect_xywh      screenRect;
    int                   index;
    struct rect_xywh      clipped;
    int                   count;
    struct sobj_instance *instance;

    if (!sobj_InputStateValid_65999C)
        game_RunEditorInputPass_4EC2B4();
    for (instance = (struct sobj_instance *)sobj_list_7085F0.last;
         instance != (struct sobj_instance *)&sobj_list_7085F0;
         instance = (struct sobj_instance *)instance->base.node.prev) {
        /* skip only HIDDEN instances that were already evaluated */
        if ((instance->base.stateFlags & SOBJ_STATE_HIDDEN) == 0 || !instance->base.renderCache) {
            sobj_Interpolate_4F03C8(instance, currentTime, instance->base.renderCache == 0, showMenuBar);
            instance->base.renderCache = 1;
        }
    }
    count = dirtyrect_GetCount_50327E();
    screenRect.x = 0;
    screenRect.y = 0;
    screenRect.width = bitmap->width;
    screenRect.height = bitmap->height;
    for (index = 0; index < count; ++index) {
        dirtyRect = dirtyrect_GetRect_503288(index);
        if (rect_IntersectRect_5507E3(&clipped, dirtyRect, &screenRect)) {
            /* fully off-screen: collapse it */
            dirtyRect->height = 0;
            dirtyRect->width = 0;
        } else {
            *dirtyRect = clipped;
            if (showMenuBar)
                bitmap_FillRect_530830(bitmap, dirtyRect, dirtyRect->x, dirtyRect->y,
                                       dirtyRect->width, dirtyRect->height, 0);
        }
    }
    for (instance = (struct sobj_instance *)sobj_list_7085F0.last;
         instance != (struct sobj_instance *)&sobj_list_7085F0;
         instance = (struct sobj_instance *)instance->base.node.prev) {
        if ((instance->base.stateFlags & SOBJ_STATE_HIDDEN) == 0) {
            if ((instance->base.stateFlags & SOBJ_STATE_SELECTED) != 0) {
                editColor = (instance->base.stateFlags & SOBJ_STATE_HELD) != 0 ? 0x00FF0080 : 0x000000FF;
            } else {
                if ((instance->base.stateFlags & SOBJ_STATE_OVERLAY) != 0)
                    unselectedColor = 0x00640000;
                else
                    unselectedColor = (instance->base.stateFlags & SOBJ_STATE_INACTIVE) != 0 ? 0x00646400 : 0x0000C832;
                editColor = unselectedColor;
            }
            sobj_RenderInstance_4F05F6(bitmap, renderPass, instance, editColor, showMenuBar);
        }
    }
}
