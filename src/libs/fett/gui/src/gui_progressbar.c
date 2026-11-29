/**
 * @file gui_progressbar.c
 * @brief gui non-modal progress bar: create / update /
 *        destroy. Built on a panel + optional cancel button.
 *
 * Original: getbar.c (F:\\btm\\INSANE\\source\\WINDOW).
 *
 * Faithful-port notes:
 *  - The handle is a 16-byte block (@ref gui_progressbar): panel window,
 *    colour scheme, reserved, cancel flag (set by the panel/button dialog
 *    callbacks). UpdateProgressBar returns the cancel flag.
 *  - The EBX value the original passes to Create / Update is never read;
 *    the port has no parameter for it.
 *  - The progress text draws through TEXT.DrawText_554350; the bar
 *    itself is two DrawRect3D rectangles.
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* bitmap_DrawRect3D */

static const char GETBAR_C_63A764[] = "F:\\btm\\INSANE\\source\\WINDOW\\getbar.c";
static const char GETBAR_C_63A78C[] = "F:\\btm\\INSANE\\source\\WINDOW\\getbar.c";
static const char GETBAR_C_63A7B4[] = "F:\\btm\\INSANE\\source\\WINDOW\\getbar.c";

//----- (00557020) --------------------------------------------------------
/** @brief Create a non-modal progress bar (centred panel + cancel button).
 *  Original: getbar.c */
struct gui_window **__cdecl gui_CreateProgressBar_557020(struct gui_color_scheme *colors, char *title,
                                                         char *cancelLabel, int cancelHotkey)
{
    int v6;
    int v7;
    struct gui_progressbar *outWindow;
    int minWidth;
    int minHeight;

    if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
        v7 = 8 * gui_RootWindow_72B52C->screen.width / 320;
    else
        v7 = 16;
    if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
        v6 = 8 * gui_RootWindow_72B52C->screen.width / 320;
    else
        v6 = 16;
    if (!colors)
        colors = gui_DefaultColors_63A4B0;
    minHeight = gui_CalcButtonHeight_567F40(v7, cancelLabel) + 8;
    minWidth = gui_CalcButtonWidth_567F78(2 * v6, cancelLabel) + 8;
    outWindow = gui_MemorySvc_72B54C->Alloc_55032D(16, GETBAR_C_63A764, 55);
    if (outWindow == 0)
        return 0;
    outWindow->colors = colors;
    outWindow->cancelPressed = 0;
    if (gui_CreatePanel_565C70(
            &outWindow->panel, 1, 0,
            gui_RootWindow_72B52C->local.width / 2 - 3 * gui_RootWindow_72B52C->local.width / 5 / 2,
            gui_RootWindow_72B52C->local.height / 2 - gui_RootWindow_72B52C->local.height / 4 / 2,
            3 * gui_RootWindow_72B52C->local.width / 5, gui_RootWindow_72B52C->local.height / 4,
            (gui_wndproc)&gui_DialogPanelCallback_568002, (int)(intptr_t)&outWindow->cancelPressed, 720899,
            colors, 0, title)) {
        return 0;
    }
    if (!outWindow->panel) {
        if (outWindow)
            gui_MemorySvc_72B54C->Free_550477(outWindow, GETBAR_C_63A78C, 82);
        return 0;
    }
    if (cancelLabel)
        gui_CreateButton_564CA0(0, 20, outWindow->panel, -2, -2, minWidth, minHeight,
                                (gui_wndproc)&gui_DialogButtonCallback_567FEC,
                                (int)(intptr_t)&outWindow->cancelPressed, 28674, colors, cancelLabel, cancelHotkey);
    gui_InvalidateRect_566EE7(outWindow->panel, 0, 0);
    gui_RepaintRect_567119(outWindow->panel, 0, 0);
    return &outWindow->panel;
}

//----- (00557263) --------------------------------------------------------
/** @brief Update the progress value + message text and pump input. */
int __cdecl gui_UpdateProgressBar_557263(struct gui_window **barHandle, int current, int total, char *format, ...)
{
    int v6;
    int height;
    int v8;
    int v9;
    struct insane_bitmap *bitmap;
    int v11;
    int v12;
    int v13;
    char Buffer[516];
    int v15;
    struct rect_xywh *v16;
    va_list args;
    struct gui_progressbar *h = (struct gui_progressbar *)barHandle;
    struct gui_window *panel = h->panel;
    struct gui_color_scheme *colors = h->colors;

    va_start(args, format);
    vsprintf(Buffer, format, args);
    va_end(args);
    v16 = &panel->local;
    bitmap = panel->rootBitmap;
    v12 = panel->local.x;
    v11 = panel->local.y;
    v15 = panel->local.width;
    v13 = panel->local.height;
    if (current < 0)
        current = 0;
    if (current > total)
        current = total;
    gui_InvalidateRect_566EE7(panel, 0, 0);
    gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, v16, v15 / 2 + v12, v11 + 30, colors->textColor, colors->background, 1, v16, Buffer);
    if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
        v9 = 8 * gui_RootWindow_72B52C->screen.width / 320;
    else
        v9 = 16;
    if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
        v8 = 8 * gui_RootWindow_72B52C->screen.width / 320;
    else
        v8 = 16;
    bitmap_DrawRect3D_5B8D30(bitmap, 0, v15 / 8 + v12, v13 / 2 + v11 - v8 / 2, 3 * v15 / 4, v9 + 4, colors->darkFill,
                             colors->shadow, colors->highlight);
    if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
        height = 8 * gui_RootWindow_72B52C->screen.width / 320;
    else
        height = 16;
    if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
        v6 = 8 * gui_RootWindow_72B52C->screen.width / 320;
    else
        v6 = 16;
    bitmap_DrawRect3D_5B8D30(bitmap, 0, v12 + v15 / 8 + 2, v13 / 2 + v11 - v6 / 2 + 2,
                             current * (3 * v15 / 4 - 4) / total, height, colors->highlight, colors->shadow,
                             colors->darkFill);
    gui_RepaintRect_567119(panel, 0, 0);
    gui_Poll_556C0D();
    return h->cancelPressed;
}

//----- (005575D6) --------------------------------------------------------
/** @brief Destroy a progress bar and free its handle.
 *  Original: getbar.c */
int __cdecl gui_DestroyProgressBar_5575D6(struct gui_window **barHandle)
{
    int result;

    result = gui_DestroyWindow_566ABD(barHandle);
    if (barHandle) {
        gui_MemorySvc_72B54C->Free_550477(barHandle, GETBAR_C_63A7B4, 148);
        return 0;
    }
    return result;
}
