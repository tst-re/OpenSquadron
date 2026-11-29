/**
 * @file gui_panel.c
 * @brief gui panel/dialog window: create / WndProc / frame draw /
 *        title-bar drag / edge resize / close button.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; between Wob_edit.c and Winobj.c).
 *
 * Faithful-port notes:
 *  - flags: 1 = focus on create, 8 = input window (window flag 4),
 *    0x10 = post-draw callback, 0x20 = no frame, 0x10000 = draggable,
 *    0x20000 = resizable, 0x40000 = back-most (window flag 0x20000),
 *    0x80000 = close button; 0x40..0x4000 are the layout bits.
 *  - The EBX value the original passes to the Create / WndProc / Draw
 *    functions and CloseButtonCallback is never read; the port has no
 *    parameter for it.
 *  - CloseButtonCallback's userData is the panel window; the button
 *    window supplies the rootBitmap / local rect for the X.
 */

#include <stdint.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* DrawRect3D / FillRect / DrawHLine / DrawLine */

/* 0x6D00FC: the close-button label (empty; the visible X is drawn by
 * CloseButtonCallback's msg-10 path). */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime; they are zero-initialised here to match
 * the shipped load image.
 */
char gui_CloseButtonLabel_6D00FC[4] = { 0 };

//----- (00565C70) --------------------------------------------------------
/** @brief Create a panel/dialog window with an optional title bar. */
int __cdecl gui_CreatePanel_565C70(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                   int y, int width, int height, gui_wndproc callback, int callbackData, int flags,
                                   struct gui_color_scheme *colors, struct insane_bitmap *bitmapHandle, char *title)
{
    int v14;
    int v18;
    int v22;
    struct gui_color_scheme *v19;
    struct gui_window *window;
    int v21;
    struct gui_panel_data *extraData;

    v21 = 0;
    v22 = ((flags & 0x40000) != 0 ? 0x20000 : 0) | ((flags & 0x2000) != 0 ? 0x8000 : 0)
          | ((flags & 0x1000) != 0 ? 0x4000 : 0) | ((flags & 0x800) != 0 ? 0x2000 : 0)
          | ((flags & 0x400) != 0 ? 0x1000 : 0) | ((flags & 0x200) != 0 ? 0x800 : 0)
          | ((flags & 0x100) != 0 ? 0x400 : 0) | ((flags & 0x80) != 0 ? 0x200 : 0)
          | ((flags & 0x40) != 0 ? 0x100 : 0) | ((flags & 8) != 0 ? 4 : 0) | ((flags & 0x4000) != 0 ? 0x10000 : 0)
          | (bitmapHandle != 0);
    v21 = gui_CreateWindow_566880(&window, parent, x, y, width, height, &gui_PanelWndProc_565F4F, 0,
                                  v22, bitmapHandle, 48);
    if (!v21) {
        extraData = window->extraData;
        if (outWindow)
            *outWindow = window;
        extraData->callback = callback;
        extraData->widgetFlags = flags;
        extraData->callbackData = callbackData;
        extraData->priority = priority;
        if (colors)
            v19 = colors;
        else
            v19 = gui_DefaultColors_63A4B0;
        extraData->colors = v19;
        extraData->title = title;
        extraData->titleBarHeight = gui_CharHeight_72B528 + 8;
        if (title) {
            v14 = gui_CharHeight_72B528 + 8;
            extraData->titleTextHeight = gui_TextSvc_72B554->MeasureHeightFull_553EEA((struct text_font *)gui_Font_72B520,
                                                                                   (unsigned char *)extraData->title);
            if (v14 <= extraData->titleTextHeight) {
                extraData->titleTextHeight = gui_TextSvc_72B554->MeasureHeightFull_553EEA(
                    (struct text_font *)gui_Font_72B520, (unsigned char *)extraData->title);
                v18 = extraData->titleTextHeight;
            } else {
                v18 = gui_CharHeight_72B528 + 8;
            }
            extraData->titleBarHeight = v18 + 5;
        }
        extraData->bottomPadding = 4;
        extraData->leftPadding = 4;
        extraData->rightPadding = 4;
        gui_SetMargins_566E9B(window, extraData->titleBarHeight + 2, extraData->bottomPadding + 2,
                              extraData->leftPadding + 2, extraData->rightPadding + 2);
        if ((flags & 1) != 0)
            gui_SetFocus_5675FD(window);
        if ((flags & 0x80000) != 0)
            gui_CreateButton_564CA0(&extraData->closeButton, 20, window, -6, 5,
                                    extraData->titleBarHeight - 9, extraData->titleBarHeight - 9,
                                    (gui_wndproc)&gui_CloseButtonCallback_566112, (int)(intptr_t)window, 4112, colors,
                                    gui_CloseButtonLabel_6D00FC, 0);
    }
    return v21;
}

//----- (00565F4F) --------------------------------------------------------
/** @brief Panel WndProc. msg 0 = draw frame, 1 = drag/resize/focus, 14 = focus. */
int __cdecl gui_PanelWndProc_565F4F(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                    int param5, int param6, int param7)
{
    int v10;
    int v11;
    struct gui_panel_data *extraData;

    (void)userData;
    extraData = window->extraData;
    v11 = 0;
    if (extraData->callback) {
        v10 = extraData->callback(window, msg, submsg, extraData->callbackData, param4, param5, param6, param7);
        if (v10 == 1)
            return 1;
        if (v10)
            v11 = v10;
    }
    if (msg) {
        if (msg != 1) {
            if (msg == 14)
                gui_SetFocus_5675FD(window);
            return v11;
        }
        if ((extraData->widgetFlags & 0x20000) != 0)
            gui_ResizePanel_566721(window, extraData, (int)(intptr_t)param4, param5);
        if ((extraData->widgetFlags & 0x10000) != 0)
            gui_DragPanel_566665(window, extraData, (int)(intptr_t)param4, param5);
        if (gui_SetFocus_5675FD(window))
            return v11;
        if (extraData->callback)
            extraData->callback(window, 5, 2, extraData->callbackData, 0, 0, 0, 0);
        return 1;
    } else {
        if ((extraData->widgetFlags & 0x20) == 0)
            gui_DrawPanelFrame_5662C3(window->rootBitmap, (struct rect_xywh *)param4, window->local.x,
                                      window->local.y, window->local.width, window->local.height, (char)param5,
                                      extraData);
        if ((extraData->widgetFlags & 0x10) != 0 && extraData->callback)
            extraData->callback(window, 10, submsg, extraData->callbackData, param4, param5, param6, param7);
        return 2;
    }
}

//----- (00566112) --------------------------------------------------------
/** @brief Close-button callback: msg 5 forwards CLOSE (submsg 30) to the panel callback; msg 10 draws
 *  the X cross (4 diagonal lines). */
int __cdecl gui_CloseButtonCallback_566112(struct gui_window *window, int msg, int submsg, struct gui_window *panel)
{
    struct gui_window *panelWindow;
    struct gui_panel_data *pd;

    (void)submsg;
    panelWindow = panel;
    pd = panelWindow->extraData;
    if (msg == 5) {
        if (pd->callback)
            pd->callback(panelWindow, 5, 30, pd->callbackData, 0, 0, 0, 0);
    } else if (msg == 10) {
        struct insane_bitmap *bitmap = window->rootBitmap;
        struct rect_xywh *clip = &window->local;
        int bx = window->local.x;
        int by = window->local.y;
        int bw = window->local.width;
        int bh = window->local.height;
        unsigned int color = ((unsigned char *)pd->colors)[4]; /* textColor */
        bitmap_DrawLine_5309E0(bitmap, clip, bx + 3, by + 4, bx + bw - 5, by + bh - 5, color);
        bitmap_DrawLine_5309E0(bitmap, clip, bx + 4, by + 4, bx + bw - 4, by + bh - 5, color);
        bitmap_DrawLine_5309E0(bitmap, clip, bx + bw - 5, by + 4, bx + 3, by + bh - 5, color);
        bitmap_DrawLine_5309E0(bitmap, clip, bx + bw - 4, by + 4, bx + 4, by + bh - 5, color);
    }
    return 0;
}

//----- (005662C3) --------------------------------------------------------
/** @brief Draw the panel frame: outer 3D bevel, title bar, recessed body, optional inner border, title
 *  text, optional resize grip. */
void __cdecl gui_DrawPanelFrame_5662C3(struct insane_bitmap *bitmap, struct rect_xywh *clipRect, int x, int y,
                                       int width, int height, char paintFlags, struct gui_panel_data *panelData)
{
    unsigned char focusedText;
    unsigned char background;

    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x, y, width, height, (short)panelData->colors->highlight,
                             (short)panelData->colors->shadow, (short)panelData->colors->darkFill);
    if ((paintFlags & 4) != 0) {
        focusedText = panelData->colors->focusedText;
        background = panelData->colors->background;
    } else {
        focusedText = panelData->colors->textColor;
        background = panelData->colors->shadow;
    }
    if ((panelData->widgetFlags & 0x10000) != 0)
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, panelData->leftPadding + x, y + 3,
                                 width - panelData->leftPadding - panelData->rightPadding,
                                 panelData->titleBarHeight - 5, (short)panelData->colors->darkFill, (short)background,
                                 (short)panelData->colors->highlight);
    else
        bitmap_FillRect_530830(bitmap, clipRect, panelData->leftPadding + x, y + 3,
                               width - panelData->leftPadding - panelData->rightPadding,
                               panelData->titleBarHeight - 5, background);
    bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x + panelData->leftPadding, y + panelData->titleBarHeight,
                             width - panelData->leftPadding - panelData->rightPadding,
                             height - panelData->titleBarHeight - panelData->bottomPadding,
                             (short)panelData->colors->darkFill, (short)panelData->colors->shadow,
                             (short)panelData->colors->highlight);
    if ((panelData->widgetFlags & 2) != 0)
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, panelData->leftPadding + x + 2,
                                 panelData->titleBarHeight + y + 2,
                                 -panelData->leftPadding - panelData->rightPadding + width - 4,
                                 -panelData->titleBarHeight - panelData->bottomPadding + height - 4,
                                 (short)panelData->colors->darkFill, (short)panelData->colors->background,
                                 (short)panelData->colors->highlight);
    if (panelData->title)
        gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, clipRect, panelData->titleBarHeight / 2 + x,
                   y + (panelData->titleBarHeight - panelData->titleTextHeight) / 2 + 1, focusedText, background, 0,
                   clipRect, panelData->title);
    if ((panelData->widgetFlags & 0x20000) != 0) {
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, width + x - panelData->rightPadding - 1, y + height - 21,
                                 panelData->rightPadding, 20, (short)panelData->colors->darkFill,
                                 (short)panelData->colors->shadow, (short)panelData->colors->highlight);
        bitmap_DrawRect3D_5B8D30(bitmap, clipRect, x + width - 21, height + y - panelData->bottomPadding - 1, 20,
                                 panelData->bottomPadding, (short)panelData->colors->darkFill,
                                 (short)panelData->colors->shadow, (short)panelData->colors->highlight);
        bitmap_DrawHLine_531BEE(bitmap, clipRect, width + x - panelData->rightPadding,
                                height + y - panelData->bottomPadding - 1, panelData->rightPadding - 2,
                                panelData->colors->shadow);
    }
}

//----- (00566665) --------------------------------------------------------
/** @brief Drag-move a panel by its title bar (tracks the mouse until release). */
void __cdecl gui_DragPanel_566665(struct gui_window *window, struct gui_panel_data *extraData, int mouseX, int mouseY)
{
    int newY;
    int newX;
    int buttons;

    mouseX -= window->screen.x;
    mouseY -= window->screen.y;
    if (mouseX >= 0 && mouseY >= 0 && mouseX < window->screen.width) {
        if (mouseY < extraData->titleBarHeight) {
            gui_MouseSvc_72B550->GetState_4E9E6F(&mouseX, &mouseY, 0, 0);
            do {
                gui_MouseSvc_72B550->GetState_4E9E6F(&newX, &newY, &buttons, 0);
                if (newX != mouseX || newY != mouseY) {
                    gui_MoveWindow_567827(window, newX - mouseX, newY - mouseY, 2);
                    mouseX = newX;
                    mouseY = newY;
                }
            } while (buttons);
        }
    }
}

//----- (00566721) --------------------------------------------------------
/** @brief Resize a panel from one of its two grips: a 20-pixel strip of the bottom edge (height
 *  bottomPadding) or of the right edge (width rightPadding). */
void __cdecl gui_ResizePanel_566721(struct gui_window *window, struct gui_panel_data *extraData, int mouseX,
                                    int mouseY)
{
    int newHeight;
    int newWidth;
    int curY;
    int curX;
    int buttons;

    mouseX -= window->screen.x;
    mouseY -= window->screen.y;
    if ((mouseX >= window->screen.width - 20 && mouseX < window->screen.width
         && mouseY >= window->screen.height - extraData->bottomPadding && mouseY < window->screen.height)
        || (mouseX >= window->screen.width - extraData->rightPadding && mouseX < window->screen.width
            && mouseY >= window->screen.height - 20 && mouseY < window->screen.height)) {
        gui_MouseSvc_72B550->GetState_4E9E6F(&mouseX, &mouseY, 0, 0);
        do {
            gui_MouseSvc_72B550->GetState_4E9E6F(&curX, &curY, &buttons, 0);
            if (curX == mouseX && curY == mouseY)
                continue;
            newWidth = window->screen.width + curX - mouseX;
            newHeight = window->screen.height + curY - mouseY;
            if (newWidth < 4 * extraData->titleBarHeight)
                newWidth = 4 * extraData->titleBarHeight;
            if (newHeight < extraData->titleBarHeight)
                newHeight = extraData->titleBarHeight;
            gui_ResizeWindow_5678FB(window, newWidth, newHeight);
            mouseX = curX;
            mouseY = curY;
        } while (buttons);
    }
}
