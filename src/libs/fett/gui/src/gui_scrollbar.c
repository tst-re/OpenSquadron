/**
 * @file gui_scrollbar.c
 * @brief gui scrollbar widget: create / WndProc / draw /
 *        click+drag. priority 40 = horizontal, 41 = vertical.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; before Wob_edit.c).
 *
 * Faithful-port notes:
 *  - DrawScrollbar returns nothing (the WndProc ignores EAX); the arrow
 *    glyphs draw through TEXT.DrawChar_554FFD.
 *  - The orientation is the priority; the last CreateScrollbar argument
 *    is the step-button increment.
 *  - The EBX value the original passes to Create / WndProc / Draw is
 *    never read; the port has no parameter for it.
 */

#include <stdint.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* bitmap_DrawRect3D */

//----- (0055DA60) --------------------------------------------------------
/** @brief Create a scrollbar (priority 40 = horizontal, 41 = vertical). */
int __cdecl gui_CreateScrollbar_55DA60(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                       int y, int width, int height, gui_wndproc callback, int callbackData,
                                       int flags, struct gui_color_scheme *colors, int value, int maxValue, int step,
                                       int pageSize, int stepIncrement)
{
    int v18;
    struct gui_color_scheme *v19;
    struct gui_window *v20;
    int v21;
    struct gui_scrollbar_data *extraData;

    v21 = 0;
    v21 = gui_CreateWindow_566880(
        &v20, parent, x, y, width, height, &gui_ScrollbarWndProc_55DC3A, 0,
        ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
            | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
            | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
            | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
            | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0),
        0, 116);
    if (!v21) {
        extraData = v20->extraData;
        if (outWindow)
            *outWindow = v20;
        extraData->callback = callback;
        extraData->widgetFlags = flags;
        extraData->callbackData = callbackData;
        extraData->priority = priority;
        if (colors)
            v19 = colors;
        else
            v19 = gui_DefaultColors_63A4B0;
        extraData->colors = v19;
        if (value <= maxValue)
            v18 = value < 0 ? 0 : value;
        else
            v18 = maxValue;
        extraData->value = v18;
        extraData->maxValue = maxValue;
        extraData->step = step;
        extraData->pageSize = pageSize;
        extraData->stepIncrement = stepIncrement;
        extraData->thumbPressed = 0;
        extraData->btnDecPressed = 0;
        extraData->btnIncPressed = 0;
    }
    return v21;
}

//----- (0055DC3A) --------------------------------------------------------
/** @brief Scrollbar WndProc. msg 0 = draw, 1 = click/drag, 11 = set value+max (15) / step+page (16) /
 *  increment (17). */
int __cdecl gui_ScrollbarWndProc_55DC3A(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                        int param5, int param6, int param7)
{
    int v10;
    int v11;
    struct gui_scrollbar_data *scrollData;

    (void)userData;
    scrollData = window->extraData;
    v11 = 0;
    if (scrollData->callback) {
        v10 = scrollData->callback(window, msg, submsg, scrollData->callbackData, param4, param5, param6, param7);
        if (v10 == 1)
            return 1;
        if (v10)
            v11 = v10;
    }
    if (msg) {
        if (msg == 1) {
            gui_ScrollbarClick_55E41F(window, scrollData, (int)(intptr_t)param4, param5, param6);
            return 2;
        }
        if (msg != 11)
            return v11;
        switch (submsg) {
        case 15:
            scrollData->value = (int)(intptr_t)param4;
            scrollData->maxValue = param5;
            break;
        case 16:
            scrollData->step = (int)(intptr_t)param4;
            scrollData->pageSize = param5;
            break;
        case 17:
            scrollData->stepIncrement = (int)(intptr_t)param4;
            break;
        default:
            return 1;
        }
        gui_InvalidateRect_566EE7(window, 0, 0);
        gui_RepaintRect_567119(window, 0, 0);
        return 1;
    } else {
        gui_DrawScrollbar_55DDD0(window, scrollData, (struct rect_xywh *)param4);
        if ((scrollData->widgetFlags & 0x10) != 0) {
            if (scrollData->callback)
                scrollData->callback(window, 10, submsg, scrollData->callbackData, param4, param5, param6, param7);
        }
        return 2;
    }
}

//----- (0055DDD0) --------------------------------------------------------
/** @brief Draw the scrollbar: outer frame, track, thumb, arrow buttons. */
void __cdecl gui_DrawScrollbar_55DDD0(struct gui_window *window, struct gui_scrollbar_data *scrollData,
                                      struct rect_xywh *clipRect)
{
    short btnIncHighlight;
    short darkFill;
    short btnDecShadow;
    short highlight;
    short thumbHighlight;
    short thumbShadow;
    int vThumbPos;
    int vThumbSize;
    int hThumbPos;
    int hThumbSize;
    struct insane_bitmap *bitmap;
    int thumbPressed;
    int outerY;
    int innerY;
    int outerX;
    int innerX;
    int outerH;
    int innerH;
    int height;
    int outerW;
    int innerW;
    int width;
    int vThumbClamped;
    int hThumbClamped;
    char arrowInc;
    char arrowDec;

    bitmap = window->rootBitmap;
    outerX = window->local.x;
    outerY = window->local.y;
    outerW = window->local.width;
    outerH = window->local.height;
    thumbPressed = scrollData->thumbPressed;
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, outerX++, outerY++, outerW, outerH,
                             (short)scrollData->colors->highlight, (short)scrollData->colors->shadow,
                             (short)scrollData->colors->darkFill);
    outerW -= 2;
    outerH -= 2;
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, outerX, outerY, outerW, outerH,
                             (short)scrollData->colors->darkFill, (short)scrollData->colors->shadow,
                             (short)scrollData->colors->highlight);
    innerX = outerX + 1;
    innerY = outerY + 1;
    innerW = outerW - 2;
    innerH = outerH - 2;
    if (scrollData->priority == 40) {
        width = innerW - 2 * innerH;
        if (scrollData->pageSize)
            hThumbSize = scrollData->step * width / scrollData->pageSize;
        else
            hThumbSize = width;
        hThumbClamped = hThumbSize;
        if (hThumbSize < innerH)
            hThumbClamped = innerH;
        if (scrollData->maxValue)
            hThumbPos = (width - hThumbClamped) * scrollData->value / scrollData->maxValue + innerX;
        else
            hThumbPos = innerX;
        scrollData->trackRect.x = innerX;
        scrollData->trackRect.y = innerY;
        scrollData->trackRect.width = width;
        scrollData->trackRect.height = innerH;
        scrollData->btnDecRect = scrollData->trackRect;
        scrollData->btnIncRect = scrollData->btnDecRect;
        scrollData->thumbRect = scrollData->btnIncRect;
        scrollData->thumbRect.x = hThumbPos;
        scrollData->thumbRect.width = hThumbClamped;
        scrollData->btnDecRect.x = width + innerX;
        scrollData->btnDecRect.width = innerH;
        scrollData->btnIncRect.x = innerH + width + innerX;
        scrollData->btnIncRect.width = innerH;
        arrowDec = 29;
        arrowInc = 30;
    } else {
        height = innerH - 2 * innerW;
        if (scrollData->pageSize)
            vThumbSize = scrollData->step * height / scrollData->pageSize;
        else
            vThumbSize = height;
        vThumbClamped = vThumbSize;
        if (vThumbSize < innerW)
            vThumbClamped = innerW;
        if (scrollData->maxValue)
            vThumbPos = (height - vThumbClamped) * scrollData->value / scrollData->maxValue + innerY;
        else
            vThumbPos = innerY;
        scrollData->trackRect.x = innerX;
        scrollData->trackRect.y = innerY;
        scrollData->trackRect.width = innerW;
        scrollData->trackRect.height = height;
        scrollData->btnDecRect = scrollData->trackRect;
        scrollData->btnIncRect = scrollData->btnDecRect;
        scrollData->thumbRect = scrollData->btnIncRect;
        scrollData->thumbRect.y = vThumbPos;
        scrollData->thumbRect.height = vThumbClamped;
        scrollData->btnDecRect.y = height + innerY;
        scrollData->btnDecRect.height = innerW;
        scrollData->btnIncRect.y = innerW + height + innerY;
        scrollData->btnIncRect.height = innerW;
        arrowDec = 27;
        arrowInc = 28;
    }
    if (thumbPressed)
        thumbShadow = scrollData->colors->highlight;
    else
        thumbShadow = scrollData->colors->darkFill;
    if (thumbPressed)
        thumbHighlight = scrollData->colors->darkFill;
    else
        thumbHighlight = scrollData->colors->highlight;
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, scrollData->thumbRect.x, scrollData->thumbRect.y,
                             scrollData->thumbRect.width, scrollData->thumbRect.height, thumbHighlight,
                             (short)scrollData->colors->shadow, thumbShadow);
    if (scrollData->btnDecPressed)
        highlight = scrollData->colors->highlight;
    else
        highlight = scrollData->colors->darkFill;
    if (scrollData->btnDecPressed)
        btnDecShadow = scrollData->colors->darkFill;
    else
        btnDecShadow = scrollData->colors->highlight;
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, scrollData->btnDecRect.x, scrollData->btnDecRect.y,
                             scrollData->btnDecRect.width, scrollData->btnDecRect.height, btnDecShadow,
                             (short)scrollData->colors->shadow, highlight);
    gui_TextSvc_72B554->DrawChar_554FFD((struct text_font *)gui_Font_72B520, bitmap, clipRect,
             (scrollData->btnDecRect.width - gui_CharWidth_72B524) / 2 + scrollData->btnDecRect.x,
             (scrollData->btnDecRect.height - gui_CharHeight_72B528) / 2 + scrollData->btnDecRect.y,
             *(&scrollData->colors->textColor + (scrollData->btnDecPressed != 0)), scrollData->colors->shadow, 0,
             arrowDec);
    if (scrollData->btnIncPressed)
        darkFill = scrollData->colors->highlight;
    else
        darkFill = scrollData->colors->darkFill;
    if (scrollData->btnIncPressed)
        btnIncHighlight = scrollData->colors->darkFill;
    else
        btnIncHighlight = scrollData->colors->highlight;
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, scrollData->btnIncRect.x, scrollData->btnIncRect.y,
                             scrollData->btnIncRect.width, scrollData->btnIncRect.height, btnIncHighlight,
                             (short)scrollData->colors->shadow, darkFill);
    gui_TextSvc_72B554->DrawChar_554FFD((struct text_font *)gui_Font_72B520, bitmap, clipRect,
             (scrollData->btnIncRect.width - gui_CharWidth_72B524) / 2 + scrollData->btnIncRect.x,
             (scrollData->btnIncRect.height - gui_CharHeight_72B528) / 2 + scrollData->btnIncRect.y,
             *(&scrollData->colors->textColor + (scrollData->btnIncPressed != 0)), scrollData->colors->shadow, 0,
             arrowInc);
}

//----- (0055E41F) --------------------------------------------------------
/** @brief Handle a mouse click on the scrollbar: thumb drag, page scroll, or step-button repeat. */
void __cdecl gui_ScrollbarClick_55E41F(struct gui_window *window, struct gui_scrollbar_data *scrollData, int mouseX,
                                       int mouseY, int buttons)
{
    int v6;
    int v7;
    int value;
    int maxValue;
    int v10;
    int v11;
    int v12;
    int v13;
    int v14;
    int v15;
    int v16;
    int v17;
    int v18;
    int v19;
    struct rect_xywh *p_local;
    struct rect_xywh *p_screen;
    int v22;
    int v23;
    int v24;

    p_local = &window->local;
    p_screen = &window->screen;
    v22 = scrollData->value;
    v19 = 5;
    if (buttons) {
        v24 = p_local->x + mouseX - p_screen->x;
        v23 = p_local->y + mouseY - p_screen->y;
        if (v24 < scrollData->thumbRect.x || v24 >= scrollData->thumbRect.width + scrollData->thumbRect.x
            || v23 < scrollData->thumbRect.y || v23 >= scrollData->thumbRect.height + scrollData->thumbRect.y) {
            if (v24 >= scrollData->trackRect.x && v24 < scrollData->trackRect.width + scrollData->trackRect.x
                && v23 >= scrollData->trackRect.y && v23 < scrollData->trackRect.height + scrollData->trackRect.y
                && scrollData->pageSize) {
                if (scrollData->priority == 40)
                    v14 = v24 > scrollData->thumbRect.width / 2 + scrollData->thumbRect.x;
                else
                    v14 = v23 > scrollData->thumbRect.height / 2 + scrollData->thumbRect.y;
                if (v14)
                    v7 = scrollData->maxValue * scrollData->step / scrollData->pageSize + scrollData->value;
                else
                    v7 = scrollData->value - scrollData->maxValue * scrollData->step / scrollData->pageSize;
                scrollData->value = v7;
                if (scrollData->value <= scrollData->maxValue) {
                    if (scrollData->value >= 0)
                        value = scrollData->value;
                    else
                        value = 0;
                    maxValue = value;
                } else {
                    maxValue = scrollData->maxValue;
                }
                scrollData->value = maxValue;
                v19 = 8;
            } else {
                if (v24 < scrollData->btnDecRect.x
                    || (v24 >= scrollData->btnDecRect.width + scrollData->btnDecRect.x)
                    || v23 < scrollData->btnDecRect.y
                    || (v23 >= scrollData->btnDecRect.height + scrollData->btnDecRect.y)) {
                    if (v24 >= scrollData->btnIncRect.x) {
                        if (v24 < scrollData->btnIncRect.width + scrollData->btnIncRect.x) {
                            if (v23 >= scrollData->btnIncRect.y) {
                                if (v23 < scrollData->btnIncRect.height + scrollData->btnIncRect.y) {
                                    scrollData->btnIncPressed = 1;
                                    gui_InvalidateRect_566EE7(window, 0, 0);
                                    gui_RepaintRect_567119(window, 0, 0);
                                    v12 = scrollData->value;
                                    do {
                                        scrollData->value += scrollData->stepIncrement;
                                        if (scrollData->value > scrollData->maxValue)
                                            scrollData->value = scrollData->maxValue;
                                        if (scrollData->callback)
                                            scrollData->callback(
                                                window, 5, 31, scrollData->callbackData,
                                                (char *)(intptr_t)scrollData->value, v12, scrollData->maxValue, 0);
                                        gui_InvalidateRect_566EE7(window, 0, 0);
                                        gui_RepaintRect_567119(window, 0, 0);
                                        gui_MouseSvc_72B550->GetState_4E9E6F(0, 0, &buttons, 0);
                                        if (buttons) {
                                            gui_TimerSvc_72B558->WaitTicks_552D28(298295);
                                            gui_MouseSvc_72B550->GetState_4E9E6F(0, 0, &buttons, 0);
                                        }
                                    } while (buttons);
                                    scrollData->btnIncPressed = 0;
                                    gui_InvalidateRect_566EE7(window, 0, 0);
                                    gui_RepaintRect_567119(window, 0, 0);
                                    v19 = 9;
                                }
                            }
                        }
                    }
                } else {
                    scrollData->btnDecPressed = 1;
                    gui_InvalidateRect_566EE7(window, 0, 0);
                    gui_RepaintRect_567119(window, 0, 0);
                    v13 = scrollData->value;
                    do {
                        scrollData->value -= scrollData->stepIncrement;
                        if (scrollData->value < 0)
                            scrollData->value = 0;
                        if (scrollData->callback)
                            scrollData->callback(window, 5, 32, scrollData->callbackData,
                                                                         (char *)(intptr_t)scrollData->value, v13,
                                                                         scrollData->maxValue, 0);
                        gui_InvalidateRect_566EE7(window, 0, 0);
                        gui_RepaintRect_567119(window, 0, 0);
                        gui_MouseSvc_72B550->GetState_4E9E6F(0, 0, &buttons, 0);
                        if (buttons) {
                            gui_TimerSvc_72B558->WaitTicks_552D28(298295);
                            gui_MouseSvc_72B550->GetState_4E9E6F(0, 0, &buttons, 0);
                        }
                    } while (buttons);
                    scrollData->btnDecPressed = 0;
                    gui_InvalidateRect_566EE7(window, 0, 0);
                    gui_RepaintRect_567119(window, 0, 0);
                    v19 = 10;
                }
            }
        } else {
            v16 = -1;
            v17 = scrollData->value;
            if ((scrollData->priority == 40
                 && (scrollData->trackRect.width != scrollData->thumbRect.width))
                || ((scrollData->priority == 41)
                    && (scrollData->trackRect.height != scrollData->thumbRect.height))) {
                if (scrollData->maxValue) {
                    while (buttons) {
                        gui_MouseSvc_72B550->GetState_4E9E6F(&v15, &v18, &buttons, 0);
                        if (scrollData->priority == 40)
                            v6 = scrollData->maxValue * (v15 - mouseX)
                                 / (scrollData->trackRect.width - scrollData->thumbRect.width);
                        else
                            v6 = scrollData->maxValue * (v18 - mouseY)
                                 / (scrollData->trackRect.height - scrollData->thumbRect.height);
                        scrollData->value = v6 + v17;
                        if (scrollData->value <= scrollData->maxValue) {
                            if (scrollData->value >= 0)
                                v10 = scrollData->value;
                            else
                                v10 = 0;
                            v11 = v10;
                        } else {
                            v11 = scrollData->maxValue;
                        }
                        scrollData->value = v11;
                        if (scrollData->value != v16) {
                            v16 = scrollData->value;
                            if (scrollData->callback)
                                scrollData->callback(window, 5, 7, scrollData->callbackData,
                                                                             (char *)(intptr_t)scrollData->value, v17,
                                                                             scrollData->maxValue, 0);
                            scrollData->thumbPressed = 1;
                            gui_InvalidateRect_566EE7(window, 0, 0);
                            gui_RepaintRect_567119(window, 0, 0);
                            scrollData->thumbPressed = 0;
                        }
                    }
                }
            }
            v19 = 6;
        }
    }
    if (scrollData->callback) {
        if (v19 != 5) {
            if (scrollData->value != v22)
                scrollData->callback(window, 5, v19, scrollData->callbackData, (char *)(intptr_t)scrollData->value,
                                     v22, scrollData->maxValue, 0);
        }
    }
    if (v19 != 5) {
        gui_InvalidateRect_566EE7(window, 0, 0);
        gui_RepaintRect_567119(window, 0, 0);
    }
}
