/**
 * @file gui_textinput.c
 * @brief gui single-line text-input widget: create /
 *        WndProc / draw / key handling / click.
 *
 * Original: source file not recorded in the binary (an INSANE WINDOW
 * translation unit; following Wob_edit.c).
 *
 * Faithful-port notes:
 *  - The editable text buffer @c text is appended after the 36-byte
 *    gui_textinput_data header (sized maxLength+4).
 *  - The text draws through TEXT.DrawText_554350.
 *  - The EBX value the original passes to Create / WndProc / Draw is
 *    never read; the port has no parameter for it.
 *  - widgetFlags input filters: 0x10000 = alnum, 0x20000 = signed int,
 *    0x40000 = upper, 0x80000 = lower, 0x100000 = unsigned,
 *    0x200000 = float.
 */

#include <stdint.h>
#include <string.h>

#include "gui_internal.h"

#include "insane/bitmap.h" /* bitmap_DrawRect3D / bitmap_XorRect */

//----- (005614D0) --------------------------------------------------------
/** @brief Create a single-line text-input field. */
int __cdecl gui_CreateTextInput_5614D0(struct gui_window **outWindow, char priority, struct gui_window *parent, int x,
                                       int y, int width, int height, gui_wndproc callback, int callbackData,
                                       int flags, struct gui_color_scheme *colors, char *initialText, int maxLength)
{
    struct gui_color_scheme *v15;
    struct gui_window *window;
    int v17;
    struct gui_textinput_data *extraData;

    v17 = 0;
    v17 = gui_CreateWindow_566880(
        &window, parent, x, y, width, height, &gui_TextInputWndProc_5616B6, 0,
        ((flags & 0x2000) != 0 ? 0x8000 : 0) | ((flags & 0x1000) != 0 ? 0x4000 : 0)
            | ((flags & 0x800) != 0 ? 0x2000 : 0) | ((flags & 0x400) != 0 ? 0x1000 : 0)
            | ((flags & 0x200) != 0 ? 0x800 : 0) | ((flags & 0x100) != 0 ? 0x400 : 0)
            | ((flags & 0x80) != 0 ? 0x200 : 0) | ((flags & 0x40) != 0 ? 0x100 : 0)
            | ((flags & 0x4000) != 0 ? 0x10000 : 0) | (parent != 0 ? 2 : 0),
        0, maxLength + 40);
    if (!v17) {
        extraData = window->extraData;
        if (outWindow)
            *outWindow = window;
        extraData->callback = callback;
        extraData->widgetFlags = flags;
        extraData->callbackData = callbackData;
        extraData->priority = priority;
        if (colors)
            v15 = colors;
        else
            v15 = gui_DefaultColors_63A4B0;
        extraData->colors = v15;
        extraData->drawX = window->local.x + 5;
        extraData->maxLength = maxLength;
        extraData->cursorPos = -1;
        if (initialText)
            strcpy(extraData->text, initialText);
        if ((flags & 1) != 0) {
            if (extraData->text[0])
                extraData->cursorPos = -1;
            else
                extraData->cursorPos = 0;
            gui_SetFocus_5675FD(window);
        }
    }
    return v17;
}

//----- (005616B6) --------------------------------------------------------
/** @brief TextInput WndProc. msg 0 = draw, 1 = click, 3 = key, 11(submsg 23) = set text, 12 = get text,
 *  14 = focus. */
int __cdecl gui_TextInputWndProc_5616B6(struct gui_window *window, int msg, int submsg, int userData, char *param4,
                                        int param5, int param6, int param7)
{
    int result;
    size_t v10;
    size_t v11;
    int v12;
    int v13;
    struct gui_textinput_data *extraData;
    char *text;

    (void)userData;
    extraData = window->extraData;
    text = extraData->text;
    v13 = 0;
    if (extraData->callback) {
        v12 = extraData->callback(window, msg, submsg, extraData->callbackData, param4, param5, param6, param7);
        if (v12 == 1)
            return 1;
        if (v12)
            v13 = v12;
    }
    switch (msg) {
    case 0:
        gui_DrawTextInput_561912(window, extraData, (struct rect_xywh *)param4, (char)param5);
        if ((extraData->widgetFlags & 0x10) != 0) {
            if (extraData->callback)
                extraData->callback(window, 10, submsg, extraData->callbackData, param4, param5, param6, param7);
        }
        return 2;
    case 1:
        gui_TextInputClick_56206A(window, extraData, (int)(intptr_t)param4, param5, param6);
        return 1;
    case 3:
        if (!extraData->hasFocus || gui_TextInputKeyHandler_561C0D(window, extraData, (int)(intptr_t)param4))
            goto LABEL_27;
        return 1;
    case 11:
        if (submsg == 23) {
            strcpy(text, param4);
            /* Unsigned compare (56184F jbe): a cursor of -1 is above any length -> strlen. */
            if ((size_t)extraData->cursorPos <= strlen(text)) {
                if (extraData->cursorPos >= 0)
                    v10 = (size_t)extraData->cursorPos;
                else
                    v10 = 0;
                v11 = v10;
            } else {
                v11 = strlen(text);
            }
            extraData->cursorPos = (int)v11;
            gui_InvalidateRect_566EE7(window, 0, 0);
            gui_RepaintRect_567119(window, 0, 0);
            extraData->drawX = window->local.x + 5;
            extraData->cursorPos = -1;
        }
        goto LABEL_27;
    case 12:
        strcpy(param4, text);
        goto LABEL_27;
    case 14:
        gui_TextInputClick_56206A(window, extraData, 0, 0, 0);
        return 1;
    default:
    LABEL_27:
        result = v13;
        break;
    }
    return result;
}

//----- (00561912) --------------------------------------------------------
/** @brief Draw the text input: frame, horizontally-scrolled text, and the XOR cursor / selection. */
void __cdecl gui_DrawTextInput_561912(struct gui_window *window, struct gui_textinput_data *inputData,
                                      struct rect_xywh *clipRect, char paintFlags)
{
    struct rect_xywh innerRect;
    struct insane_bitmap *bitmap;
    size_t v8;
    int y;
    int x;
    int height;
    int width;
    const unsigned char *pal = (const unsigned char *)inputData->colors;
    char *text = inputData->text;

    (void)clipRect;
    bitmap = window->rootBitmap;
    x = window->local.x;
    y = window->local.y;
    width = window->local.width;
    height = window->local.height;
    v8 = strlen(text);
    innerRect.x = x + 2;
    innerRect.y = y + 2;
    innerRect.width = width - 4;
    innerRect.height = height - 4;
    bitmap_DrawRect3D_5B8D30(bitmap, &innerRect, x, y, width, height, pal[0], pal[1], pal[3]);
    bitmap_DrawRect3D_5B8D30(bitmap, &innerRect, x + 2, y + 2, width - 4, height - 4, pal[3], pal[0], pal[0]);
    if (width - 6 >= gui_CharWidth_72B524 * (int)v8) {
        inputData->drawX = (width - gui_CharWidth_72B524 * (int)v8) / 2 + x;
    } else if (inputData->cursorPos >= 0) {
        if (gui_CharWidth_72B524 * inputData->cursorPos + inputData->drawX < x + 5)
            inputData->drawX = gui_CharWidth_72B524 * -inputData->cursorPos + x + 5;
        if (gui_CharWidth_72B524 * (inputData->cursorPos + 1) + inputData->drawX > x + width - 5)
            inputData->drawX = x + gui_CharWidth_72B524 * -(inputData->cursorPos + 1) + width - 5;
    }
    gui_TextSvc_72B554->DrawText_554350((struct text_font *)gui_Font_72B520, bitmap, &innerRect, inputData->drawX,
               (height - gui_CharHeight_72B528) / 2 + y, pal[4], pal[0], 128, &innerRect, text);
    inputData->hasFocus = paintFlags & 4;
    if (inputData->hasFocus) {
        if (inputData->cursorPos < 0)
            bitmap_XorRect_5B8DF0(bitmap, &innerRect, inputData->drawX, (height - gui_CharHeight_72B528) / 2 + y,
                                  (int)v8 * gui_CharWidth_72B524, gui_CharHeight_72B528, (char)(pal[2] ^ pal[0]));
        else
            bitmap_XorRect_5B8DF0(bitmap, &innerRect, gui_CharWidth_72B524 * inputData->cursorPos + inputData->drawX,
                                  (height - gui_CharHeight_72B528) / 2 + y, gui_CharWidth_72B524, gui_CharHeight_72B528,
                                  (char)(pal[6] ^ pal[0]));
    }
}

//----- (00561C0D) --------------------------------------------------------
/** @brief TextInput key handler: cursor movement, backspace/delete, and filtered character insertion. */
int __cdecl gui_TextInputKeyHandler_561C0D(struct gui_window *window, struct gui_textinput_data *inputData, int key)
{
    int v4;
    int v5;
    int i;
    int v7;
    char *text = inputData->text;

    v7 = (int)strlen(text);
    if (key > 327) {
        switch (key) {
        case 331:
            if (inputData->cursorPos >= 0) {
                if (inputData->cursorPos > 0)
                    --inputData->cursorPos;
            } else {
                inputData->cursorPos = 0;
            }
            goto LABEL_86;
        case 333:
            if (inputData->cursorPos >= 0) {
                if (inputData->cursorPos < v7)
                    ++inputData->cursorPos;
            } else {
                inputData->cursorPos = v7;
            }
            goto LABEL_86;
        case 335:
            inputData->cursorPos = v7;
            goto LABEL_86;
        case 339:
            goto LABEL_20;
        default:
            goto LABEL_25;
        }
    }
    if (key == 327) {
        inputData->cursorPos = 0;
    } else if (key == 8) {
        if (inputData->cursorPos) {
            --inputData->cursorPos;
        LABEL_20:
            if (inputData->cursorPos >= 0) {
                if (inputData->cursorPos < v7)
                    memmove(&text[inputData->cursorPos], &text[inputData->cursorPos + 1], (size_t)(v7 - inputData->cursorPos));
            } else {
                text[0] = 0;
                inputData->cursorPos = 0;
            }
        }
    } else {
    LABEL_25:
        /* 561D65..561D7B: control keys and keys wider than a byte (extended keys >= 256, e.g.
         * Up 328, PgUp 329, Ins 338) are not taken. */
        if (key < 32 || (key & 0xFF) != key)
            return -1;
        if ((inputData->widgetFlags & 0x40000) != 0) {
            if (key < 97 || key > 122)
                v5 = key;
            else
                v5 = key - 32;
            key = v5;
        }
        if ((inputData->widgetFlags & 0x80000) != 0) {
            if (key < 65 || key > 90)
                v4 = key;
            else
                v4 = key + 32;
            key = v4;
        }
        if ((inputData->widgetFlags & 0x10000) != 0) {
            if ((inputData->cursorPos > 0 || key != 45)
                && (key < 48 || key > 57 && key < 65 || key > 90 && key < 97 || key > 122))
                return -2;
            if (!inputData->cursorPos && text[0] == 45)
                return -2;
        }
        if ((inputData->widgetFlags & 0x200000) != 0) {
            if ((inputData->cursorPos > 0 || key != 45) && (key < 48 || key > 57) && key != 46)
                return -2;
            if (!inputData->cursorPos && text[0] == 45)
                return -2;
            if (key == 46) {
                for (i = 0; i < v7; ++i) {
                    if (text[i] == 46)
                        return -2;
                }
            }
        }
        if ((inputData->widgetFlags & 0x20000) != 0) {
            if ((inputData->cursorPos > 0 || key != 45) && (key < 48 || key > 57))
                return -2;
            if (!inputData->cursorPos && text[0] == 45)
                return -2;
        }
        if ((inputData->widgetFlags & 0x100000) != 0 && key == 45)
            return -2;
        if (inputData->cursorPos < 0) {
            text[0] = 0;
            inputData->cursorPos = 0;
            v7 = 0;
        }
        if (v7 < inputData->maxLength) {
            memmove(&text[inputData->cursorPos + 1], &text[inputData->cursorPos], (size_t)(v7 - inputData->cursorPos + 1));
            text[inputData->cursorPos++] = (char)key;
        }
    }
LABEL_86:
    gui_InvalidateRect_566EE7(window, 0, 0);
    gui_RepaintRect_567119(window, 0, 0);
    if (inputData->callback)
        inputData->callback(window, 7, 12, inputData->callbackData, text, 0, 0, 0);
    return 0;
}

//----- (0056206A) --------------------------------------------------------
/** @brief TextInput click: position the cursor, or focus + select-all on the first click. */
void __cdecl gui_TextInputClick_56206A(struct gui_window *window, struct gui_textinput_data *inputData, int mouseX,
                                       int mouseY, int buttons)
{
    size_t v6;
    size_t v7;
    int v8;
    char *text = inputData->text;

    (void)mouseY;
    v8 = mouseX - (window->screen.x - window->local.x);
    if (inputData->hasFocus && buttons) {
        inputData->cursorPos = (v8 - inputData->drawX) / gui_CharWidth_72B524;
        /* Unsigned compare (5620BB jbe): a click left of the text gives a negative index, which
         * compares above strlen -> the cursor goes to the end of the text (the >= 0 branch below
         * is only reached for non-negative indices). */
        if ((size_t)inputData->cursorPos <= strlen(text)) {
            if (inputData->cursorPos >= 0)
                v6 = (size_t)inputData->cursorPos;
            else
                v6 = 0;
            v7 = v6;
        } else {
            v7 = strlen(text);
        }
        inputData->cursorPos = (int)v7;
    } else {
        if (text[0])
            inputData->cursorPos = -1;
        else
            inputData->cursorPos = 0;
        gui_SetFocus_5675FD(window);
    }
    gui_InvalidateRect_566EE7(window, 0, 0);
    gui_RepaintRect_567119(window, 0, 0);
}
