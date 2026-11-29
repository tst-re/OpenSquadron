/**
 * @file gui_button.c
 * @brief gui button widget: create / WndProc / 3D + flat
 *        draw / press handlers / label+underline computation.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; between Wob_edit.c and Winobj.c).
 *
 * Faithful-port notes:
 *  - priority 20 = 3D momentary button, 21 = flat toggle button.
 *  - The Draw* helpers' return values are EAX residue (DrawButton3D leaves
 *    the last line kernel's result in AL) that no caller consumes, so they
 *    are ported as @c void (every draw side effect is preserved).
 *  - The EBX value the original passes to the Create / WndProc / Draw
 *    functions is never read; the port has no parameter for it.
 *  - Colour-scheme bytes are read by pointer arithmetic into the 8-byte
 *    gui_color_scheme (e.g. @c *(&colors->darkFill + v5)), matching the
 *    original.
 *  - The label draws through TEXT.DrawText_554350 (font first, the clip
 *    rect doubles as the bounds rect).
 */

#include <stdint.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* DrawRect3D / FillRect / DrawHLine / DrawPatternLine */

//----- (00564CA0) --------------------------------------------------------
/** @brief Create a push button (priority 20 = 3D, 21 = flat toggle). */
int __cdecl gui_CreateButton_564CA0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                    int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                    struct gui_color_scheme *colors, char *label, int hotkey)
{
    struct gui_color_scheme *v15;
    struct gui_window *window;
    int v17;
    int v18;
    struct gui_button_data *btnData;

    v17 = 0;
    v18 = ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
          | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
          | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
          | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
          | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0);
    v17 = gui_CreateWindow_566880(&window, parent, x, y, width, height, &gui_ButtonWndProc_564E23, 0,
                                  v18, 0, 40);
    if (!v17) {
        btnData = window->extraData;
        if (outWindow)
            *outWindow = window;
        btnData->callback = callback;
        btnData->widgetFlags = flags;
        btnData->callbackData = callbackData;
        btnData->priority = priority;
        if (colors)
            v15 = colors;
        else
            v15 = gui_DefaultColors_63A4B0;
        btnData->colors = v15;
        gui_ButtonSetLabel_565849(window, btnData, label, hotkey);
    }
    return v17;
}

//----- (00564E23) --------------------------------------------------------
/** @brief Button WndProc. msg 0 = draw, 1 = click, 3 = hotkey, 4 = layout, 11 = set-label(18) /
 *  toggle(29). */
int __cdecl gui_ButtonWndProc_564E23(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                     int param5, int param6, int param7)
{
    int result;
    unsigned int v10;
    int v11;
    int v12;
    struct gui_button_data *btnData;

    (void)userData;
    btnData = window->extraData;
    v12 = 0;
    if (btnData->callback) {
        v11 = btnData->callback(window, msg, submsg, btnData->callbackData, param4, param5, param6, param7);
        if (v11 == 1)
            return 1;
        if (v11)
            v12 = v11;
    }
    switch (msg) {
    case 0:
        if (btnData->priority == 20) {
            gui_DrawButton3D_565345(window, btnData, (struct rect_xywh *)param4, (char)param5);
        } else if (btnData->priority == 21) {
            gui_DrawButtonFlat_565105(window, btnData, (struct rect_xywh *)param4, (char)param5);
        }
        if ((btnData->widgetFlags & 0x10) != 0) {
            if (btnData->callback)
                btnData->callback(window, 10, submsg, btnData->callbackData, param4, param5, param6, param7);
        }
        result = 2;
        break;
    case 1:
        if (btnData->priority == 20) {
            gui_ButtonPress3D_565729(window, btnData, (int)(intptr_t)param4, param5, param6);
        } else if (btnData->priority == 21) {
            gui_ButtonPressFlat_5657D8(window, btnData);
        }
        result = 2;
        break;
    case 3:
        if (!btnData->hotkey || (int)(intptr_t)param4 != btnData->hotkey)
            goto LABEL_38;
        if (btnData->priority == 20) {
            gui_ButtonPress3D_565729(window, btnData, 0, 0, 0);
        } else if (btnData->priority == 21) {
            gui_ButtonPressFlat_5657D8(window, btnData);
        }
        result = 1;
        break;
    case 4:
        gui_ButtonSetLabel_565849(window, btnData, btnData->label, btnData->hotkey);
        result = 2;
        break;
    case 11:
        if (submsg == 18) {
            gui_ButtonSetLabel_565849(window, btnData, param4, param5);
            gui_InvalidateRect_566EE7(window, 0, 0);
            gui_RepaintRect_567119(window, 0, 0);
        } else if (submsg == 29) {
            if (param4)
                v10 = btnData->widgetFlags | 0x10000;
            else
                v10 = btnData->widgetFlags & 0xFFFEFFFF;
            btnData->widgetFlags = v10;
            gui_InvalidateRect_566EE7(window, 0, 0);
            gui_RepaintRect_567119(window, 0, 0);
        }
        result = 1;
        break;
    default:
    LABEL_38:
        result = v12;
        break;
    }
    return result;
}

//----- (00565105) --------------------------------------------------------
/** @brief Draw a flat/toggle button (toggled state = flag 0x10000). */
void __cdecl gui_DrawButtonFlat_565105(struct gui_window *window, struct gui_button_data *btnData,
                                       struct rect_xywh *clipRect, char paintFlags)
{
    int v5;
    struct insane_bitmap *bitmap;
    int v9;
    int y;
    int x;
    int height;
    int width;
    int v7;

    bitmap = window->rootBitmap;
    x = window->local.x;
    y = window->local.y;
    width = window->local.width;
    height = window->local.height;
    v9 = (btnData->widgetFlags & 0x10000) != 0;
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, width, height, (short)btnData->colors->highlight,
                             (short)btnData->colors->shadow,
                             (short)*(&btnData->colors->highlight + ((paintFlags & 2) != 0 ? 0 : 3)));
    v5 = -((paintFlags & 2) != 0);
    v5 = (v5 & ~0xFF) | (v5 & 0xFD); /* LOBYTE(v5) = v5 & 0xFD */
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x + 2, y + 2, width - 4, height - 4,
                             (short)*(&btnData->colors->darkFill + v5), (short)btnData->colors->shadow,
                             (short)btnData->colors->highlight);
    if (v9)
        bitmap_FillRect_530830(bitmap, clipRect, x + 4, y + 4, width - 8, height - 8,
                               btnData->colors->textColor);
    if (*btnData->label) {
        v7 = (width >> 1) + x;
        if (*btnData->label == 27 || *btnData->label == 28)
            --v7;
        gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, clipRect, v7, (height >> 1) + y,
                   *(&btnData->colors->textColor + v9), *(&btnData->colors->highlight + (v9 ? 4 : 1)), 65,
                   clipRect, btnData->label);
        if (btnData->underlineX >= 0)
            bitmap_DrawHLine_531BEE(bitmap, clipRect, btnData->underlineX + x, btnData->underlineY + y,
                                    btnData->underlineW, *(&btnData->colors->textColor + v9));
    }
}

//----- (00565345) --------------------------------------------------------
/** @brief Draw a 3D/raised button (bevel + label + hotkey underline). */
void __cdecl gui_DrawButton3D_565345(struct gui_window *window, struct gui_button_data *btnData,
                                     struct rect_xywh *clipRect, char paintFlags)
{
    int v6;
    int v7;
    int v8;
    unsigned char pattern[4];
    struct insane_bitmap *bitmap;
    int v12;
    int v13;
    int y;
    int x;
    int height;
    int width;
    int v10;
    int v18;

    bitmap = window->rootBitmap;
    x = window->local.x;
    y = window->local.y;
    width = window->local.width;
    height = window->local.height;
    v13 = (paintFlags & 1) != 0;
    v12 = (paintFlags & 2) != 0;
    if (v12) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, width, height, (short)btnData->colors->highlight,
                                 (short)btnData->colors->shadow, (short)btnData->colors->highlight);
    } else if (v13) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, width, height, (short)btnData->colors->darkFill,
                                 (short)btnData->colors->shadow, (short)btnData->colors->highlight);
    } else {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, width, height, (short)btnData->colors->highlight,
                                 (short)btnData->colors->shadow, (short)btnData->colors->darkFill);
    }
    if ((btnData->widgetFlags & 2) != 0)
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x + 2, y + 2, width - 4, height - 4,
                                 (short)btnData->colors->highlight, (short)btnData->colors->shadow,
                                 (short)btnData->colors->darkFill);
    if ((btnData->widgetFlags & 4) != 0) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x + 2, y + 2, width - 4, height - 4,
                                 (short)btnData->colors->highlight, (short)btnData->colors->darkFill,
                                 (short)btnData->colors->darkFill);
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x + 4, y + 4, width - 8, height - 8,
                                 (short)btnData->colors->darkFill, (short)btnData->colors->shadow,
                                 (short)btnData->colors->highlight);
    }
    if (*btnData->label) {
        v10 = (width >> 1) + x;
        v18 = (height >> 1) + y;
        if (*btnData->label == 27 || *btnData->label == 28)
            --v10;
        if (v12)
            v8 = 0;
        else
            v8 = v13 + 4;
        gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, clipRect, v10, v18, *(&btnData->colors->highlight + v8),
                   btnData->colors->shadow, 65, clipRect, btnData->label);
        if (btnData->underlineX >= 0) {
            if ((btnData->hotkey & 0x6000) != 0) {
                pattern[1] = 0xFF;
                if (v12)
                    v7 = 0;
                else
                    v7 = v13 + 4;
                pattern[0] = *(&btnData->colors->highlight + v7);
                bitmap_DrawPatternLine_5B9190(bitmap, clipRect, btnData->underlineX + x, btnData->underlineY + y,
                                              btnData->underlineW + btnData->underlineX + x, btnData->underlineY + y, 2,
                                              pattern, (char)-1 /* 0xFF transparent-colour sentinel */);
            } else {
                if (v12)
                    v6 = 0;
                else
                    v6 = v13 + 4;
                bitmap_DrawHLine_531BEE(bitmap, clipRect, btnData->underlineX + x, btnData->underlineY + y,
                                        btnData->underlineW, *(&btnData->colors->highlight + v6));
            }
        }
    }
}

//----- (00565729) --------------------------------------------------------
/** @brief 3D button press: redraw pressed, wait for release, then CLICK. */
void __cdecl gui_ButtonPress3D_565729(struct gui_window *window, struct gui_button_data *btnData, int mouseX,
                                      int mouseY, int buttons)
{
    (void)mouseX;
    (void)mouseY;
    gui_InvalidateRect_566EE7(window, 0, 1);
    gui_RepaintRect_567119(window, 0, 0);
    if (buttons) {
        gui_MouseSvc_72B550->WaitButton_4E9E33(0);
    } else {
        while (gui_KeyboardSvc_72B548->IsKeyDown_4E8DA6((short)btnData->hotkey))
            gui_TimerSvc_72B558->WaitTicks_552D28(39772);
    }
    gui_InvalidateRect_566EE7(window, 0, 0);
    gui_RepaintRect_567119(window, 0, 0);
    if (btnData->callback)
        btnData->callback(window, 5, 0, btnData->callbackData, (char *)(intptr_t)buttons, 0, 0, 0);
}

//----- (005657D8) --------------------------------------------------------
/** @brief Flat button toggle: flip flag 0x10000, redraw, then CLICK. */
void __cdecl gui_ButtonPressFlat_5657D8(struct gui_window *window, struct gui_button_data *btnData)
{
    btnData->widgetFlags ^= 0x10000u;
    gui_InvalidateRect_566EE7(window, 0, 0);
    gui_RepaintRect_567119(window, 0, 0);
    if (btnData->callback)
        btnData->callback(window, 5, 0, btnData->callbackData,
                          (char *)(intptr_t)((btnData->widgetFlags & 0x10000) != 0), 0, 0, 0);
}

//----- (00565849) --------------------------------------------------------
/** @brief Set the button label and compute the hotkey underline span. */
void __cdecl gui_ButtonSetLabel_565849(struct gui_window *window, struct gui_button_data *btnData, char *label,
                                       int hotkey)
{
    int v4;
    int result; /* the hotkey character, then the matched label byte */
    int v6;
    int v7;
    char *i;
    int height;
    int width;

    width = window->screen.width;
    height = window->screen.height;
    btnData->label = label;
    btnData->hotkey = hotkey;
    v4 = hotkey;
    v4 = (v4 & ~0xFF00) | (((hotkey >> 8) & 0xBF) << 8); /* BYTE1(v4) = BYTE1(hotkey) & 0xBF */
    result = v4;
    result = (result & ~0xFF00) | (((hotkey >> 8) & 0x9F) << 8); /* BYTE1(result) = BYTE1(hotkey) & 0x9F */
    btnData->underlineX = -1;
    if (result && result < 256 && btnData->label) {
        for (i = btnData->label; *i; ++i) {
            if (*i == 94) {
                if (i[1] == 102 && i[2] && i[3]) {
                    i += 3;
                } else if (i[1] == 99 && i[2] && i[3] && i[4]) {
                    i += 4;
                } else if (i[1] == 108) {
                    ++i;
                } else if (i[1] == 94) {
                    ++i;
                }
            } else {
                if (*i == result)
                    break;
                v7 = result < 97 || result > 122 ? result : result - 32;
                if (*i == v7)
                    break;
            }
        }
        result = *i;
        if (*i) {
            btnData->underlineX =
                gui_TextSvc_72B554->MeasureWidth_553878((struct text_font *)gui_Font_72B520, (unsigned char *)btnData->label,
                                                           (int)(i - btnData->label));
            btnData->underlineW =
                gui_TextSvc_72B554->MeasureWidth_553878((struct text_font *)gui_Font_72B520, (unsigned char *)btnData->label,
                                                           (int)(i - btnData->label) + 1);
            btnData->underlineW -= btnData->underlineX;
            btnData->underlineX +=
                width / 2 + -gui_TextSvc_72B554->MeasureWidthFull_55385E((struct text_font *)gui_Font_72B520, (unsigned char *)btnData->label) / 2;
            v6 = gui_TextSvc_72B554->MeasureHeightFull_553EEA((struct text_font *)gui_Font_72B520, (unsigned char *)btnData->label) / 2 + height / 2;
            btnData->underlineY = v6;
            if (btnData->underlineW < 4) {
                btnData->underlineX -= (4 - btnData->underlineW) / 2;
                btnData->underlineW = 4;
            }
        }
    }
}
