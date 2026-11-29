/**
 * @file gui_widgets.c
 * @brief gui primitive widgets: container, shape, label.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; between Wob_edit.c and Winobj.c).
 *
 * Faithful-port notes:
 *  - The EBX value the original passes to the Create* factories and the
 *    Shape WndProc is never read; the port has no parameter for it.
 *  - The shape and label WndProcs take fewer arguments than gui_wndproc
 *    (5 and 7); they are installed through a gui_wndproc cast (cdecl:
 *    the extra arguments are ignored).
 *  - Widget appearance bytes come from the colour scheme as
 *    @c ((unsigned char*)data->colors)[index].
 *  - The label draws through TEXT.DrawText_554350 (font first, the clip
 *    rect doubles as the bounds rect).
 */

#include <stdint.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* bitmap_DrawRect3D / DrawHLine / DrawVLine */

//----- (00565AD0) --------------------------------------------------------
/** @brief Create a transparent container window (pure event forwarder). */
int __cdecl gui_CreateContainer_565AD0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                       int y, int width, int height, gui_wndproc callback, int callbackData,
                                       int flags)
{
    struct gui_window *v12;
    int v13;
    struct gui_container_data *extraData;
    int v15;

    v13 = 0;
    v15 = ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
          | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
          | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
          | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
          | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0);
    v13 = gui_CreateWindow_566880(&v12, parent, x, y, width, height,
                                  &gui_ContainerWndProc_565C1D, 0, v15, 0, 16);
    if (!v13) {
        extraData = v12->extraData;
        if (outWindow)
            *outWindow = v12;
        extraData->callback = callback;
        extraData->widgetFlags = flags;
        extraData->priority = priority;
        extraData->callbackData = callbackData;
    }
    return v13;
}

//----- (00565C1D) --------------------------------------------------------
/** @brief Container WndProc -- pure pass-through to the user callback. */
int __cdecl gui_ContainerWndProc_565C1D(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                        int param5, int param6, int param7)
{
    struct gui_container_data *extraData;

    (void)userData;
    extraData = window->extraData;
    if (extraData->callback)
        return extraData->callback(window, msg, submsg, extraData->callbackData, param4, param5, param6, param7);
    else
        return 0;
}

//----- (005645C0) --------------------------------------------------------
/** @brief Create a shape widget (priority 111 = 3D rect, else outline). */
int __cdecl gui_CreateShape_5645C0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                   int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                   struct gui_color_scheme *colors, int highlightIdx, int fillIdx, int shadowIdx)
{
    struct gui_color_scheme *v16;
    struct gui_window *v17;
    int v18;
    int v19;
    struct gui_shape_data *extraData;

    (void)callback;     /* shape ignores callback/callbackData */
    (void)callbackData;
    v18 = 0;
    v19 = ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
          | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
          | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
          | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
          | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0) | 0x20000;
    v18 = gui_CreateWindow_566880(&v17, parent, x, y, width, height, (gui_wndproc)&gui_ShapeWndProc_564739, 0, v19,
                                  0, 36);
    if (!v18) {
        extraData = v17->extraData;
        if (outWindow)
            *outWindow = v17;
        extraData->widgetFlags = flags;
        extraData->priority = priority;
        if (colors)
            v16 = colors;
        else
            v16 = gui_DefaultColors_63A4B0;
        extraData->colors = v16;
        extraData->highlightIdx = highlightIdx;
        extraData->fillIdx = fillIdx;
        extraData->shadowIdx = shadowIdx;
    }
    return v18;
}

//----- (00564739) --------------------------------------------------------
/** @brief Shape WndProc. msg 0 only: 3D rect (priority 111) or 4-line box. */
int __cdecl gui_ShapeWndProc_564739(struct gui_window *window, int msg, int submsg, int userData,
                                    struct rect_xywh *clipRect)
{
    struct insane_bitmap *bitmap;
    int y;
    int x;
    int height;
    int width;
    struct gui_shape_data *extraData;
    const unsigned char *pal;

    (void)submsg;
    (void)userData;
    extraData = window->extraData;
    if (msg)
        return 0;
    bitmap = window->rootBitmap;
    x = window->local.x;
    y = window->local.y;
    width = window->local.width;
    height = window->local.height;
    pal = (const unsigned char *)extraData->colors;
    if (extraData->priority == 111) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, width, height, (short)pal[extraData->highlightIdx],
                                 (short)pal[extraData->fillIdx], (short)pal[extraData->shadowIdx]);
    } else {
        bitmap_DrawHLine_531BEE(bitmap, clipRect, x, y, width, pal[extraData->highlightIdx]);
        bitmap_DrawHLine_531BEE(bitmap, clipRect, x, y + height - 1, width, pal[extraData->shadowIdx]);
        bitmap_DrawVLine_531D2C(bitmap, clipRect, x, y, height, pal[extraData->highlightIdx]);
        bitmap_DrawVLine_531D2C(bitmap, clipRect, x + width - 1, y, height, pal[extraData->shadowIdx]);
    }
    return 1;
}

//----- (005648D0) --------------------------------------------------------
/** @brief Create a static text label. */
int __cdecl gui_CreateLabel_5648D0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                   int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                   struct gui_color_scheme *colors, char *text, int textColorIdx, int bgColorIdx,
                                   int alignFlags)
{
    struct gui_color_scheme *v17;
    struct gui_window *v18;
    int v19;
    int v20;
    int v21;
    int v22;
    struct gui_label_data *extraData;

    (void)callback;
    (void)callbackData;
    v19 = 0;
    v22 = parent != 0 ? 2 : 0;
    v21 = x;
    v20 = y;
    if ((alignFlags & 4) == 0) {
        width = gui_TextSvc_72B554->MeasureWidthFull_55385E((struct text_font *)gui_Font_72B520, (unsigned char *)text);
        height = gui_TextSvc_72B554->MeasureHeightFull_553EEA((struct text_font *)gui_Font_72B520, (unsigned char *)text);
    }
    gui_AdjustCoords_566CF2(&x, &y, &width, &height, parent,
                            ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
                                | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
                                | ((flags & 0x4000) != 0 ? 0x10000 : 0));
    if ((alignFlags & 1) != 0) {
        x -= width / 2;
    } else if ((alignFlags & 2) != 0) {
        x -= width;
    }
    v19 = gui_CreateWindow_566880(&v18, parent, x, y, width, height, (gui_wndproc)&gui_LabelWndProc_564A99, 0, v22,
                                  0, 44);
    if (!v19) {
        extraData = v18->extraData;
        if (outWindow)
            *outWindow = v18;
        extraData->widgetFlags = flags;
        extraData->priority = priority;
        if (colors)
            v17 = colors;
        else
            v17 = gui_DefaultColors_63A4B0;
        extraData->colors = v17;
        extraData->text = text;
        extraData->textColorIdx = textColorIdx;
        extraData->bgColorIdx = bgColorIdx;
        extraData->alignment = alignFlags;
        extraData->origX = v21;
        extraData->origY = v20;
    }
    return v19;
}

//----- (00564A99) --------------------------------------------------------
/** @brief Label WndProc. msg 0: draw text; msg 4: layout override for alignment-relative positioning
 *  (rewrites the proposed rect). */
int __cdecl gui_LabelWndProc_564A99(struct gui_window *window, int msg, int submsg, int userData,
                                    struct rect_xywh *clipRect, int param5, struct gui_window *parent)
{
    int x;
    int width;
    struct gui_label_data *extraData;
    const unsigned char *pal;

    (void)submsg;
    (void)userData;
    (void)param5;
    extraData = window->extraData;
    if (msg) {
        if (msg == 4) {
            clipRect->x = extraData->origX;
            clipRect->y = extraData->origY;
            gui_AdjustCoords_566CF2(&clipRect->x, &clipRect->y, &clipRect->width, &clipRect->height, parent,
                                    ((extraData->widgetFlags & 0x2000) != 0 ? 0x8000 : 0)
                                        | ((extraData->widgetFlags & 0x1000) != 0 ? 0x4000 : 0)
                                        | ((extraData->widgetFlags & 0x80) != 0 ? 0x200 : 0)
                                        | ((extraData->widgetFlags & 0x40) != 0 ? 0x100 : 0)
                                        | ((extraData->widgetFlags & 0x4000) != 0 ? 0x10000 : 0));
            if ((extraData->alignment & 1) != 0) {
                clipRect->x -= clipRect->width / 2;
            } else if ((extraData->alignment & 2) != 0) {
                clipRect->x -= clipRect->width;
            }
            return 1;
        } else {
            return 0;
        }
    } else {
        x = window->local.x;
        width = window->local.width;
        if ((extraData->alignment & 1) != 0) {
            x += width / 2;
        } else if ((extraData->alignment & 2) != 0) {
            x += width;
        }
        pal = (const unsigned char *)extraData->colors;
        gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, window->rootBitmap, clipRect, x, window->local.y,
                   pal[extraData->textColorIdx], pal[extraData->bgColorIdx], extraData->alignment,
                   clipRect, extraData->text);
        return 1;
    }
}
