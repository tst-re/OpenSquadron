/**
 * @file gui_listbox.c
 * @brief gui list-box widget: create / WndProc / draw /
 *        click.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; between Wob_edit.c and Winobj.c).
 *
 * Faithful-port notes:
 *  - Item + header text draw through TEXT.DrawText_554350.
 *  - Colour-scheme bytes come from @c ((unsigned char*)listData->colors)[index].
 *  - The EBX value the original passes to Create / WndProc / Draw is
 *    never read; the port has no parameter for it.
 */

#include <stdint.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* bitmap_DrawRect3D */

//----- (00563C10) --------------------------------------------------------
/** @brief Create a list box (a vertical list of selectable item strings). */
int __cdecl gui_CreateListBox_563C10(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                     int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                     struct gui_color_scheme *colors, char *headerText, int headerHotkey,
                                     char **itemStrings, int itemCount, int columns, int selectedIndex)
{
    int v18;
    int v20;
    int v21;
    int v22;
    int v23;
    struct gui_color_scheme *v24;
    struct gui_window *v25;
    int v26;
    struct gui_listbox_data *extraData;
    int widtha;
    int heighta;

    v26 = 0;
    v26 = gui_CreateWindow_566880(
        &v25, parent, x, y, width, height, &gui_ListBoxWndProc_563F3B, 0,
        ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
            | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
            | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
            | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
            | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0),
        0, 88);
    if (!v26) {
        extraData = v25->extraData;
        if (outWindow)
            *outWindow = v25;
        extraData->callback = callback;
        extraData->widgetFlags = flags;
        extraData->callbackData = callbackData;
        extraData->priority = priority;
        if (colors)
            v24 = colors;
        else
            v24 = gui_DefaultColors_63A4B0;
        extraData->colors = v24;
        extraData->headerText = headerText;
        extraData->columns = columns;
        extraData->headerHotkey = headerHotkey;
        extraData->itemStrings = itemStrings;
        if (selectedIndex <= itemCount - 1)
            v23 = selectedIndex < 0 ? 0 : selectedIndex;
        else
            v23 = itemCount - 1;
        extraData->selectedIndex = v23;
        extraData->itemCount = itemCount;
        widtha = v25->local.width;
        heighta = v25->local.height;
        extraData->headerHeight = 0;
        if (headerText) {
            v18 = gui_TextSvc_72B554->MeasureHeightFull_553EEA((struct text_font *)gui_Font_72B520, (unsigned char *)extraData->headerText);
            extraData->headerHeight = v18;
        }
        if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
            v22 = 8 * gui_RootWindow_72B52C->screen.width / 320;
        else
            v22 = 16;
        if (extraData->headerHeight <= v22) {
            if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
                v20 = 8 * gui_RootWindow_72B52C->screen.width / 320;
            else
                v20 = 16;
            v21 = v20;
        } else {
            v21 = extraData->headerHeight;
        }
        extraData->listTop = v21;
        extraData->itemStride = (heighta - extraData->listTop - 10) / extraData->itemCount;
        extraData->itemX = 5;
        extraData->itemY = extraData->listTop + 5;
        extraData->itemH = extraData->itemStride - 1;
        extraData->itemW = extraData->itemH;
        extraData->listAreaX = 2;
        extraData->listAreaY = extraData->listTop + 3;
        extraData->listAreaH = extraData->itemCount * extraData->itemStride + 3;
        extraData->listAreaW = widtha - 4;
    }
    return v26;
}

//----- (00563F3B) --------------------------------------------------------
/** @brief ListBox WndProc. msg 0 = draw, 1 = click, 4 = layout, 11 (submsg 21) = set selection + item
 *  count. */
int __cdecl gui_ListBoxWndProc_563F3B(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                      int param5, int param6, int param7)
{
    int result;
    int v10;
    int v11;
    int v12;
    struct gui_listbox_data *extraData;

    (void)userData;
    extraData = window->extraData;
    v12 = 0;
    if (extraData->callback) {
        v11 = extraData->callback(window, msg, submsg, extraData->callbackData, param4, param5, param6, param7);
        if (v11 == 1)
            return 1;
        if (v11)
            v12 = v11;
    }
    switch (msg) {
    case 0:
        gui_DrawListBox_56416D(window, extraData, (struct rect_xywh *)param4);
        if ((extraData->widgetFlags & 0x10) != 0) {
            if (extraData->callback)
                extraData->callback(window, 10, submsg, extraData->callbackData, param4, param5, param6, param7);
        }
        result = 2;
        break;
    case 1:
        gui_ListBoxClick_5644BE(window, extraData, (int)(intptr_t)param4, param5);
        result = 2;
        break;
    case 4:
        v10 = ((int *)(intptr_t)param5)[2];
        extraData->itemStride = (((int *)(intptr_t)param5)[3] - extraData->listTop - 10) / extraData->itemCount;
        extraData->itemX = 5;
        extraData->itemY = extraData->listTop + 5;
        extraData->itemH = extraData->itemStride - 1;
        extraData->itemW = extraData->itemH;
        extraData->listAreaX = 2;
        extraData->listAreaY = extraData->listTop + 3;
        extraData->listAreaH = extraData->itemCount * extraData->itemStride + 3;
        extraData->listAreaW = v10 - 4;
        goto LABEL_17;
    case 11:
        if (submsg == 21) {
            extraData->selectedIndex = (int)(intptr_t)param4;
            extraData->itemCount = param5;
            gui_InvalidateRect_566EE7(window, 0, 0);
            gui_RepaintRect_567119(window, 0, 0);
        }
        result = 1;
        break;
    default:
    LABEL_17:
        result = v12;
        break;
    }
    return result;
}

//----- (0056416D) --------------------------------------------------------
/** @brief Draw the list box: outer frame, list area, per-item bevels + text, and the header. */
void __cdecl gui_DrawListBox_56416D(struct gui_window *window, struct gui_listbox_data *listData, struct rect_xywh *clipRect)
{
    int v5;
    int v6;
    struct insane_bitmap *bitmap;
    int y;
    int i;
    int x;
    const unsigned char *pal = (const unsigned char *)listData->colors;

    bitmap = window->rootBitmap;
    x = window->local.x;
    y = window->local.y;
    if (listData->itemW <= 12 || listData->itemH <= 12) {
        v5 = listData->itemW > 8 && listData->itemH > 8;
        v6 = v5;
    } else {
        v6 = 2;
    }
    if ((listData->widgetFlags & 2) == 0) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, window->local.width, window->local.height, pal[0], pal[1],
                                 pal[3]);
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, listData->listAreaX + x, listData->listAreaY + y, listData->listAreaW,
                                 listData->listAreaH, pal[3], pal[2], pal[0]);
    }
    for (i = 0; i < listData->itemCount; ++i) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, v6 + listData->itemX + x, i * listData->itemStride + v6 + listData->itemY + y,
                                 listData->itemW - v6 - v6, listData->itemH - v6 - v6, pal[0], pal[1], pal[3]);
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, v6 + v6 + listData->itemX + x,
                                 i * listData->itemStride + v6 + v6 + listData->itemY + y, listData->itemW - v6 - v6 - v6 - v6,
                                 listData->itemH - v6 - v6 - v6 - v6, pal[3], pal[i != listData->selectedIndex ? 1 : 3], pal[0]);
        gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, clipRect, listData->itemX + x + listData->itemW + 4,
                   i * listData->itemStride + listData->itemH / 2 + listData->itemY + y - gui_CharHeight_72B528 / 2, pal[4],
                   pal[2 - ((listData->widgetFlags & 2) != 0)], 0, 0, listData->itemStrings[i]);
    }
    gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, clipRect, x + 5, y + (listData->listTop - listData->headerHeight) / 2 + 2,
               pal[4], pal[1], 0, 0, listData->headerText);
}

//----- (005644BE) --------------------------------------------------------
/** @brief Handle a click: select the item whose rect contains the cursor. */
void __cdecl gui_ListBoxClick_5644BE(struct gui_window *window, struct gui_listbox_data *listData, int mouseX, int mouseY)
{
    int i;
    int v6;
    int v7;

    v6 = mouseX - window->screen.x;
    v7 = mouseY - window->screen.y;
    for (i = 0; i < listData->itemCount; ++i) {
        if (v6 >= listData->itemX && v6 < listData->itemW + listData->itemX && v7 - listData->itemStride * i >= listData->itemY
            && v7 - listData->itemStride * i < listData->itemH + listData->itemY) {
            listData->selectedIndex = i;
            gui_InvalidateRect_566EE7(window, 0, 0);
            gui_RepaintRect_567119(window, 0, 0);
            if (listData->callback)
                listData->callback(window, 5, 4, listData->callbackData, (char *)(intptr_t)listData->selectedIndex, 0, 0, 0);
            return;
        }
    }
}
