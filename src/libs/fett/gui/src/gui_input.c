/**
 * @file gui_input.c
 * @brief gui input pump + focus management.
 *
 * The mouse/keyboard poll, the recursive hit-test + hotkey dispatch that
 * drive widget WndProcs, and the 50-entry focus history ring.
 *
 * Original: Window.c (input pump) / Winobj.c (SetFocus)
 * (F:\\btm\\INSANE\\source\\WINDOW).
 *
 * Faithful-port notes:
 *  - The @c gui_window.callback 5th argument is @c char*; the input
 *    messages pass raw coordinates / key codes through it, so those
 *    integers are cast to @c char*.
 */

#include <stdint.h>

#include "gui_internal.h"

//----- (00556C0D) --------------------------------------------------------
/** @brief Poll mouse/keyboard and dispatch input to the window tree. */
int __cdecl gui_Poll_556C0D(void)
{
    int v0;
    int mouseY;
    int mouseX;
    int buttons;

    gui_MouseSvc_72B550->GetState_4E9E6F(&mouseX, &mouseY, &buttons, 0);
    v0 = gui_KeyboardSvc_72B548->GetKey_4E8CFA(1);
    return gui_DispatchInput_556C6F(mouseX, mouseY, buttons, v0);
}

//----- (00556C52) --------------------------------------------------------
/** @brief Process input with explicit coordinates and key state. */
int __cdecl gui_ProcessInput_556C52(int mouseX, int mouseY, int buttons, int keys)
{
    return gui_DispatchInput_556C6F(mouseX, mouseY, buttons, keys);
}

//----- (00556C6F) --------------------------------------------------------
/** @brief Dispatch mouse/keyboard input to the window tree.
 *  Original: Window.c */
int __cdecl gui_DispatchInput_556C6F(int mouseX, int mouseY, int buttons, int keys)
{
    int v7;
    int v8;

    v7 = 0;
    v8 = gui_HitTest_556D4F(gui_InputWindow_72B534, mouseX, mouseY, buttons, gui_LastMouseX_6CFC7C,
                            gui_LastMouseY_6CFC78, gui_LastButtons_6CFC74)
         != 0;
    gui_LastButtons_6CFC74 = buttons;
    gui_LastMouseX_6CFC7C = mouseX;
    gui_LastMouseY_6CFC78 = mouseY;
    if (keys && gui_FocusWindow_72B530)
        v7 = gui_DispatchHotkey_556F5D(gui_FocusWindow_72B530, keys) != 0;
    gui_FlushDestroy_566B25();
    if (keys && !v7)
        return keys;
    if (v8 || v7)
        return 0;
    else
        return -1;
}

//----- (00556D4F) --------------------------------------------------------
/** @brief Recursive mouse hit-test on the window tree.
 *  Quirk: with no root window it returns 1 (556D70).
 *  Original: Window.c */
int __cdecl gui_HitTest_556D4F(struct gui_window *window, int mouseX, int mouseY, int buttons, int prevX, int prevY,
                               int prevButtons)
{
    int v8;
    int v9;
    int v10;
    int v11;
    int v12;
    struct gui_window *i;

    v12 = 0;
    if (!window)
        window = gui_RootWindow_72B52C;
    if (!window)
        return 1;
    if ((window->flags & 0x10) != 0)
        return 0;
    for (i = (struct gui_window *)window->children.first; i != (struct gui_window *)&window->children.last; i = (struct gui_window *)i->node.next) {
        if (mouseX >= i->screen.x && mouseX < i->screen.width + i->screen.x && mouseY >= i->screen.y
            && mouseY < i->screen.height + i->screen.y) {
            v11 = gui_HitTest_556D4F(i, mouseX, mouseY, buttons, prevX, prevY, prevButtons);
            if (v11 == 1)
                return 1;
            if (v11)
                v12 = v11;
        }
    }
    if (buttons && !prevButtons) {
        v10 = window->callback
                  ? window->callback(window, 1, 0, window->userData, (char *)(intptr_t)mouseX, mouseY, buttons, 0)
                  : 0;
        if (v10)
            v12 = v10;
    }
    if (!buttons && prevButtons) {
        v9 = window->callback
                 ? window->callback(window, 15, 0, window->userData, (char *)(intptr_t)mouseX, mouseY, 0, prevButtons)
                 : 0;
        if (v9)
            v12 = v9;
    }
    if (mouseX != prevX || mouseY != prevY) {
        if (window->callback)
            v8 = window->callback(window, 2, 0, window->userData, (char *)(intptr_t)mouseX, mouseY, prevX, prevY);
        else
            v8 = 0;
        if (v8)
            return v8;
    }
    return v12;
}

//----- (00556F5D) --------------------------------------------------------
/** @brief Dispatch a hotkey (msg 3) to the window tree recursively.
 *  Original: Window.c */
int __cdecl gui_DispatchHotkey_556F5D(struct gui_window *window, int keyCode)
{
    int v3;
    int v4;
    int v5;
    struct gui_window *i;

    v5 = 0;
    if ((window->flags & 0x10) != 0)
        return 0;
    for (i = (struct gui_window *)window->children.first; i != (struct gui_window *)&window->children.last; i = (struct gui_window *)i->node.next) {
        v4 = gui_DispatchHotkey_556F5D(i, keyCode);
        if (v4 == 1)
            return 1;
        if (v4)
            v5 = v4;
    }
    if (window->callback)
        v3 = window->callback(window, 3, 0, window->userData, (char *)(intptr_t)keyCode, 0, 0, 0);
    else
        v3 = 0;
    if (v3)
        return v3;
    return v5;
}

//----- (005675FD) --------------------------------------------------------
/** @brief Set focus, maintaining a 50-entry history ring. */
int __cdecl gui_SetFocus_5675FD(struct gui_window *window)
{
    struct gui_window *v2;
    int v3;
    int i;
    struct rect_xywh outRect;
    struct gui_window *entry;

    if (window) {
        gui_FocusHistory_6D0100[gui_FocusHistoryIdx_6D01C8++] = window;
        if (gui_FocusHistoryIdx_6D01C8 > 49)
            gui_FocusHistoryIdx_6D01C8 = 0;
    } else {
        v3 = gui_FocusHistoryIdx_6D01C8;
        for (i = 1; i < 50; ++i) {
            if (--v3 < 0)
                v3 = 49;
            if (gui_FocusHistory_6D0100[v3] && gui_FocusHistory_6D0100[v3] != gui_FocusWindow_72B530) {
                window = gui_FocusHistory_6D0100[v3];
                gui_FocusHistory_6D0100[gui_FocusHistoryIdx_6D01C8++] = window;
                if (gui_FocusHistoryIdx_6D01C8 > 49)
                    gui_FocusHistoryIdx_6D01C8 = 0;
                break;
            }
        }
    }
    if (!window)
        return -1;
    entry = window;
    if ((window->flags & 4) != 0)
        gui_InputWindow_72B534 = entry;
    if (entry == gui_FocusWindow_72B530)
        return 0;
    /* Move to the front (head) of the parent's child list. */
    if (entry->parent && (entry->flags & 0x20000) == 0) {
        list_Unlink_550B29(&entry->node);
        list_Insert_550ABD(&entry->node,
                                         (struct list_node *)&entry->parent->children, 0);
    }
    v2 = entry;
    entry = gui_FocusWindow_72B530;
    gui_FocusWindow_72B530 = v2;
    if (entry)
        gui_InvalidateRect_566EE7(entry, 0, 0);
    if (gui_FocusWindow_72B530)
        gui_InvalidateRect_566EE7(gui_FocusWindow_72B530, 0, 0);
    if (entry && gui_FocusWindow_72B530) {
        rect_UnionRect_5506F0(&outRect, &gui_FocusWindow_72B530->screen, &entry->screen);
        gui_RepaintRect_567119(0, &outRect, 0);
    } else if (gui_FocusWindow_72B530) {
        gui_RepaintRect_567119(0, &gui_FocusWindow_72B530->screen, 0);
    } else if (entry) {
        gui_RepaintRect_567119(0, &entry->screen, 0);
    }
    return 0;
}
