/**
 * @file gui_dropdown.c
 * @brief gui dropdown / combo-box widget: create / WndProc
 *        / the child-button callback / the recursive popup menu.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; between Wob_edit.c and Winobj.c).
 *
 * Faithful-port notes:
 *  - priority 31 = combo box (with a display area); otherwise a bare
 *    drop button.
 *  - menuItems is a char* array; an item whose char at the current depth
 *    is '>' (62) is a submenu marker, recursed into by ShowPopupMenu.
 *  - ShowPopupMenu tracks the mouse / keyboard until a selection or
 *    cancel; it returns the selected index or -1.
 *  - The EBX value the original passes to Create / WndProc / the button
 *    callback / ShowPopupMenu is never read; the port has no parameter
 *    for it.
 */

#include <stdint.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* bitmap_DrawRect3D / bitmap_FillRect */

//----- (00562160) --------------------------------------------------------
/** @brief Create a dropdown (priority 31 = combo with a display area). */
int __cdecl gui_CreateDropdown_562160(struct gui_window **outWindow, int priority, struct gui_window *parent, int x,
                                      int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                      struct gui_color_scheme *colors, char *headerText, int headerHotkey,
                                      char **menuItems, int menuCount, int *submenuHotkeys)
{
    int v18;
    int v19;
    int v20;
    struct gui_color_scheme *v21;
    int v22;
    int i;
    int v24;
    struct gui_dropdown_data *extraData;
    struct gui_window *v26;
    int v27;
    int v28;
    int widtha;
    int heighta;

    v27 = 0;
    v28 = ((flags & 8) != 0 ? 4 : 0) | ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
          | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
          | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
          | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
          | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0);
    v27 = gui_CreateWindow_566880(&v26, parent, x, y, width, height, &gui_DropdownWndProc_562486,
                                  callbackData, v28, 0, 48);
    if (!v27) {
        extraData = v26->extraData;
        if (outWindow)
            *outWindow = v26;
        extraData->callback = callback;
        extraData->widgetFlags = flags;
        extraData->callbackData = callbackData;
        extraData->priority = (char)priority;
        if (colors)
            v21 = colors;
        else
            v21 = gui_DefaultColors_63A4B0;
        extraData->colors = v21;
        extraData->selectedItem = -1;
        extraData->menuItems = menuItems;
        extraData->menuCount = menuCount;
        extraData->submenuHotkeys = submenuHotkeys;
        if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 10)
            v20 = 8 * gui_RootWindow_72B52C->screen.width / 320;
        else
            v20 = 10;
        extraData->itemHeight = v20;
        for (i = 0; i < extraData->menuCount; ++i) {
            v24 = gui_TextSvc_72B554->MeasureHeightFull_553EEA((struct text_font *)gui_Font_72B520,
                                                             (unsigned char *)extraData->menuItems[i])
                  + 4;
            if (v24 > extraData->itemHeight)
                extraData->itemHeight = v24;
        }
        widtha = v26->local.width;
        heighta = v26->local.height;
        if (priority == 31) {
            v22 = gui_TextSvc_72B554->MeasureWidthFull_55385E((struct text_font *)gui_Font_72B520, (unsigned char *)headerText) + 3;
            if (v22 <= widtha) {
                if (v22 >= heighta)
                    v18 = v22;
                else
                    v18 = heighta;
                v19 = v18;
            } else {
                v19 = widtha;
            }
            extraData->comboWidth = v19;
            gui_CreateButton_564CA0(&extraData->childButton, 20, v26, 0, 0, v19, heighta,
                                    (gui_wndproc)&gui_DropdownButtonCallback_562740, (int)(intptr_t)v26, 4098, colors,
                                    headerText, headerHotkey);
        } else {
            gui_CreateButton_564CA0(&extraData->childButton, 20, v26, 0, 0, 0, 0,
                                    (gui_wndproc)&gui_DropdownButtonCallback_562740, (int)(intptr_t)v26, 3072, colors,
                                    headerText, headerHotkey);
        }
    }
    return v27;
}

//----- (00562486) --------------------------------------------------------
/** @brief Dropdown WndProc. msg 0 = draw the combo display, msg 11 = set label(19) / value(20). */
int __cdecl gui_DropdownWndProc_562486(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                       int param5, int param6, int param7)
{
    struct insane_bitmap *bitmap;
    int y;
    int x;
    int height;
    int width;
    struct gui_dropdown_data *extraData;
    const unsigned char *pal;
    int v16;
    int v17;

    (void)userData;
    extraData = window->extraData;
    pal = (const unsigned char *)extraData->colors;
    v17 = 0;
    if (extraData->callback) {
        v16 = extraData->callback(window, msg, submsg, extraData->callbackData, param4, param5, param6, param7);
        if (v16 == 1)
            return 1;
        if (v16)
            v17 = v16;
    }
    if (msg) {
        if (msg != 11)
            return v17;
        if (submsg == 19) {
            struct gui_window *cb = extraData->childButton;
            if (cb->callback)
                cb->callback(cb, 11, 18, 0, param4, param5, param6, param7);
        } else if (submsg == 20) {
            extraData->selectedItem = (int)(intptr_t)param4;
            if (extraData->selectedItem >= extraData->menuCount)
                extraData->selectedItem = -1;
            gui_InvalidateRect_566EE7(window, 0, 0);
            gui_RepaintRect_567119(window, 0, 0);
        }
        return 1;
    } else {
        if (extraData->priority != 31) {
            if ((extraData->widgetFlags & 0x10) != 0 && extraData->callback)
                extraData->callback(window, 10, submsg, extraData->callbackData, param4, param5, param6, param7);
            return v17;
        }
        bitmap = window->rootBitmap;
        x = window->local.x;
        y = window->local.y;
        width = window->local.width - extraData->comboWidth;
        height = window->local.height;
        bitmap_DrawRect3D_5B8D30(bitmap, (struct rect_xywh *)param4, x, y, width, height, pal[0], pal[1], pal[3]);
        bitmap_DrawRect3D_5B8D30(bitmap, (struct rect_xywh *)param4, x + 2, y + 2, width - 4, height - 4, pal[3],
                                 pal[0], pal[0]);
        if (extraData->selectedItem >= 0)
            gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, (struct rect_xywh *)param4,
                       x + 5, height / 2 + y, pal[4], pal[0], 64, 0, extraData->menuItems[extraData->selectedItem]);
        return 1;
    }
}

//----- (00562740) --------------------------------------------------------
/** @brief Drop-button callback: opens the popup on MOUSE DOWN (msg 1) or a hotkey CLICK (msg 5 with
 *  param4 == 0), and handles the item hotkeys (msg 3). */
int __cdecl gui_DropdownButtonCallback_562740(struct gui_window *window, int msg, int submsg,
                                              struct gui_window *dropdownWindow, int param4)
{
    int i;
    struct gui_dropdown_data *extraData;
    int v9;
    int v10;

    (void)submsg;
    extraData = dropdownWindow->extraData;
    switch (msg) {
    case 1:
        gui_InvalidateRect_566EE7(window, 0, 1);
        gui_RepaintRect_567119(window, 0, 0);
        v9 = gui_ShowPopupMenu_5629D6(dropdownWindow, extraData, &dropdownWindow->screen, 0, 0, param4, 0);
        if (v9 >= 0 && v9 < extraData->menuCount) {
            extraData->selectedItem = v9;
            if (extraData->callback)
                extraData->callback(dropdownWindow, 5, 1, extraData->callbackData,
                                    (char *)(intptr_t)extraData->selectedItem, 0, 0, 0);
        }
        gui_InvalidateRect_566EE7(dropdownWindow, 0, 0);
        gui_RepaintRect_567119(dropdownWindow, 0, 0);
        return 2;
    case 3:
        if (param4 && extraData->submenuHotkeys) {
            for (i = 0; i < extraData->menuCount; ++i) {
                if (param4 == extraData->submenuHotkeys[i]) {
                    gui_InvalidateRect_566EE7(window, 0, 1);
                    gui_RepaintRect_567119(window, 0, 0);
                    while (gui_KeyboardSvc_72B548->IsKeyDown_4E8DA6(
                        (short)extraData->submenuHotkeys[i]))
                        gui_TimerSvc_72B558->WaitTicks_552D28(39772);
                    gui_InvalidateRect_566EE7(window, 0, 0);
                    gui_RepaintRect_567119(window, 0, 0);
                    if (extraData->callback)
                        extraData->callback(dropdownWindow, 5, 1, extraData->callbackData, (char *)(intptr_t)i, 0,
                                            0, 0);
                    return 1;
                }
            }
        }
        return 0;
    case 5:
        if (!param4) {
            v10 = gui_ShowPopupMenu_5629D6(dropdownWindow, extraData, &dropdownWindow->screen, 0, 0, 0, 0);
            if (v10 >= 0 && v10 < extraData->menuCount) {
                extraData->selectedItem = v10;
                if (extraData->callback)
                    extraData->callback(dropdownWindow, 5, 1, extraData->callbackData,
                                        (char *)(intptr_t)extraData->selectedItem, 0, 0, 0);
            }
            gui_InvalidateRect_566EE7(dropdownWindow, 0, 0);
            gui_RepaintRect_567119(dropdownWindow, 0, 0);
        }
        return 1;
    default:
        return 0;
    }
}

//----- (005629D6) --------------------------------------------------------
/** @brief Display the popup menu (recursing into '>'-marked submenus) and track the mouse / keyboard
 *  until a selection or cancel. */
int __cdecl gui_ShowPopupMenu_5629D6(struct gui_window *dropdown, struct gui_dropdown_data *dropData,
                                     struct rect_xywh *anchor, int startIndex, int depth, int mouseDriven,
                                     int buttonState)
{
    int v9;
    struct rect_xywh v10;
    int v11;
    int v12;
    int v13;
    int v14;
    struct insane_bitmap *bitmap;
    int v16;
    int i;
    int v18;
    int v19;
    int v20;
    struct gui_window *outWindow;
    int v22 = startIndex; /* always overwritten before use (guarded by v18 != 0) */
    int x;
    int y;
    int width;
    int height;
    int v27;
    int v28;
    int v29;
    const unsigned char *pal = (const unsigned char *)dropData->colors;
    char **items = dropData->menuItems;

    v29 = -1;
    v16 = -1;
    v27 = 1;
    if (!depth)
        gui_LastKey_6D00F8 = 0;
    v18 = 0;
    if (depth)
        v9 = 20;
    else
        v9 = anchor->width;
    width = v9;
    for (i = startIndex; i < dropData->menuCount && (!depth || items[i][depth - 1] == 62); ++i) {
        if (items[i][depth] != 62) {
            v13 = gui_TextSvc_72B554->MeasureWidthFull_55385E((struct text_font *)gui_Font_72B520, (unsigned char *)items[i]) + 12;
            if (v13 > width)
                width = v13;
            ++v18;
            v22 = i;
        }
    }
    if (!v18)
        return -1;
    height = dropData->itemHeight * v18 + 6;
    if (depth) {
        x = 2 * anchor->width / 3 + anchor->x;
        y = anchor->y;
        if (width + x <= gui_RootWindow_72B52C->local.width || anchor->x - width < 0) {
            v14 = 333;
        } else {
            x = anchor->x - width;
            v14 = 331;
        }
        if (height + y > gui_RootWindow_72B52C->local.height)
            y = gui_RootWindow_72B52C->local.height - height;
    } else {
        x = anchor->x;
        y = anchor->height + anchor->y;
        if (height + y <= gui_RootWindow_72B52C->local.height) {
            v14 = 336;
        } else if (anchor->y - height < 0) {
            y = gui_RootWindow_72B52C->local.height - height;
            v14 = -1;
            v29 = startIndex;
        } else {
            y = anchor->y - height;
            v14 = 328;
        }
        if (width + x > gui_RootWindow_72B52C->local.width)
            x = gui_RootWindow_72B52C->local.width - width;
    }
    if (gui_CreateWindow_566880(&outWindow, 0, x, y, width, height, 0, 0, 0, 0, 0))
        return -1;
    bitmap = outWindow->rootBitmap;
    while (1) {
        gui_MouseSvc_72B550->GetState_4E9E6F(&v20, &v19, &v27, 0);
        if (mouseDriven) {
            if ((v20 < x || v20 >= width + x || v19 < y || v19 >= height + y)
                    && (v20 < anchor->x || v20 >= anchor->width + anchor->x || v19 < anchor->y
                        || v19 >= anchor->height + anchor->y)
                    && (depth || !buttonState)
                || !v27 && buttonState == 1 || v27 && buttonState == 2) {
                goto LABEL_108;
            }
            v20 -= outWindow->screen.x - outWindow->local.x;
            v19 -= outWindow->screen.y - outWindow->local.y;
            v29 = -1;
            goto LABEL_83;
        }
        if (v27)
            goto LABEL_108;
        if (!gui_LastKey_6D00F8)
            goto LABEL_83;
        if (v29 < 0)
            break;
        switch (gui_LastKey_6D00F8) {
        case 328:
            if (v29 == startIndex && v14 == 336) {
                v29 = -1;
            } else {
                do
                    --v29;
                while (items[v29][depth] == 62 && v29 >= startIndex);
                if (v29 < startIndex) {
                    v29 = -1;
                    goto LABEL_108;
                }
            }
            break;
        case 336:
            if (v29 == v22 && v14 == 328) {
                v29 = -1;
            } else {
                do
                    ++v29;
                while (items[v29][depth] == 62 && v29 <= v22);
                if (v29 > v22) {
                    v29 = -1;
                    goto LABEL_108;
                }
            }
            break;
        case 331:
            v29 = -1;
            if (v14 != 333)
                goto LABEL_108;
            break;
        case 333:
            v29 = -1;
            if (v14 != 331)
                goto LABEL_108;
            break;
        default:
            goto LABEL_108;
        }
    LABEL_83:
        bitmap_DrawRect3D_5B8D30(bitmap, 0, 0, 0, width, height, pal[0], pal[1], pal[3]);
        i = startIndex;
        v28 = 0;
        while (i < dropData->menuCount && v28 < v18) {
            v12 = dropData->itemHeight * v28 + 1;
            if (items[i][depth] != 62) {
                if (mouseDriven && v19 >= v12 && v19 < dropData->itemHeight + v12 && v20 >= 0 && v20 <= width)
                    v29 = i;
                if (v29 == i) {
                    v16 = v12;
                    if (mouseDriven)
                        buttonState = 2 - (v27 != 0);
                    bitmap_FillRect_530830(bitmap, 0, 1, v12, width - 2, dropData->itemHeight, pal[4]);
                    gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, 0, 6, v12 + 4, pal[5], pal[4], 0, 0, &items[i][depth]);
                } else {
                    gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, 0, 6, v12 + 4, pal[4], pal[1], 0, 0, &items[i][depth]);
                }
                ++v28;
            }
            ++i;
        }
        gui_RepaintRect_567119(outWindow, 0, 0);
        if (v29 >= 0 && v29 + 1 < dropData->menuCount && items[v29 + 1][depth] == 62) {
            gui_LastKey_6D00F8 = 0;
            v10.x = x;
            v10.y = v16 + y;
            v10.width = width;
            v10.height = dropData->itemHeight;
            v11 = gui_ShowPopupMenu_5629D6(dropdown, dropData, &v10, v29 + 1, depth + 1, mouseDriven, buttonState);
            if (v11 >= 0)
                v29 = v11;
        } else {
            gui_LastKey_6D00F8 = gui_KeyboardSvc_72B548->GetKey_4E8CFA(1);
        }
        gui_TimerSvc_72B558->WaitTicks_552D28(39772);
    }
    if (gui_LastKey_6D00F8 == v14) {
        v29 = startIndex;
        goto LABEL_83;
    }
    v29 = -1;
LABEL_108:
    gui_DestroyWindow_566ABD(&outWindow);
    gui_FlushDestroy_566B25();
    return v29;
}
