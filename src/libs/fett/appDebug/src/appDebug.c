/**
 * @file appDebug.c
 * @brief On-screen debug console windows (Fett Debug.c).
 *
 * Up to 8 windows (slots 1..8; slot 0 is a dummy) show the engine log. Each
 * slot owns a text buffer of lines[256][128] characters, a write position, a
 * scroll position and the metrics of the fixed system font.
 *
 * The window procedure and the 12 helpers follow the machine code of the EXE
 * (0x589A40..0x58A61D). Four details carry behaviour:
 *   - the visible-count helpers return only 16 significant bits;
 *   - the scroll request code is the sign-extended low word of wParam, while
 *     thumb requests carry the new position in the high word;
 *   - the new last line after a scroll is lines[maxLines - 1];
 *   - slot 0 holds metrics of 1 so that messages arriving before a window
 *     knows its slot do not divide by zero.
 */

#include "appDebug/appDebug.h"
#include "internal/appDebug_internal.h"

#include <string.h>

#include "boot/app_state.h"  /* app_Instance_796620 */

/*---------------------------------------------------------------------------*/
/* (00589A40) appDebug_ResetConsole                                          */
/*---------------------------------------------------------------------------*/
void __fastcall appDebug_ResetConsole_589A40(HDC hdc)
{
    appDebug_console *c;

    SelectObject(hdc, GetStockObject(SYSTEM_FIXED_FONT));
    c = &app_DebugConsoles_7482C0[app_DebugWindowIndex_6E0D94];
    GetTextMetricsA(hdc, &c->textMetric);
    memset(c, 0x20, sizeof(c->lines));
    c->cursorLine = 0;
    c->cursorColumn = 0;
    c->scrollX = 0;
    c->scrollY = 0;
}

/*---------------------------------------------------------------------------*/
/* (00589AD0) appDebug_GetVisibleColumns                                     */
/*---------------------------------------------------------------------------*/
unsigned short __fastcall appDebug_GetVisibleColumns_589AD0(unsigned short index)
{
    appDebug_console *c = &app_DebugConsoles_7482C0[index];
    int charWidth = c->textMetric.tmMaxCharWidth;
    int visible = ((unsigned short)c->clientWidth + charWidth - 1) / charWidth;

    if ((unsigned short)visible + c->scrollX > c->maxColumns)
        return (unsigned short)(c->maxColumns - c->scrollX);
    return (unsigned short)visible;
}

/*---------------------------------------------------------------------------*/
/* (00589B30) appDebug_GetVisibleLines                                       */
/*---------------------------------------------------------------------------*/
unsigned short __fastcall appDebug_GetVisibleLines_589B30(unsigned short index)
{
    appDebug_console *c = &app_DebugConsoles_7482C0[index];
    int lineHeight = c->textMetric.tmHeight;
    int visible = ((unsigned short)c->clientHeight + lineHeight - 1) / lineHeight;

    if ((unsigned short)visible + c->scrollY > c->maxLines)
        return (unsigned short)(c->maxLines - c->scrollY);
    return (unsigned short)visible;
}

/*---------------------------------------------------------------------------*/
/* (00589B90) appDebug_Refresh                                               */
/*---------------------------------------------------------------------------*/
LRESULT __fastcall appDebug_Refresh_589B90(unsigned short index)
{
    return SendMessageA(app_DebugConsoles_7482C0[index].handle, WM_USER, 0, 0);
}

/*---------------------------------------------------------------------------*/
/* (00589BC0) appDebug_PaintConsole                                          */
/*---------------------------------------------------------------------------*/
void __fastcall appDebug_PaintConsole_589BC0(HDC hdc, unsigned short index)
{
    int visibleColumns;
    int rowCount;
    int row;
    appDebug_console *c;

    SelectObject(hdc, GetStockObject(SYSTEM_FIXED_FONT));
    visibleColumns = appDebug_GetVisibleColumns_589AD0(index);
    rowCount = appDebug_GetVisibleLines_589B30(index);
    if (visibleColumns && rowCount > 0)
    {
        c = &app_DebugConsoles_7482C0[index];
        row = 0;
        do
        {
            TextOutA(hdc,
                     0,
                     row * c->textMetric.tmHeight,
                     &c->lines[row + c->scrollY][c->scrollX],
                     visibleColumns);
            ++row;
        } while (row < rowCount);
    }
}

/*---------------------------------------------------------------------------*/
/* (00589C60) appDebug_NewLine                                               */
/*---------------------------------------------------------------------------*/
void __fastcall appDebug_NewLine_589C60(unsigned short index)
{
    appDebug_console *c = &app_DebugConsoles_7482C0[index];

    if (c->cursorColumn < c->maxColumns)
    {
        do
            c->lines[c->cursorLine][c->cursorColumn++] = ' ';
        while (c->cursorColumn < c->maxColumns);
    }
    c->cursorColumn = 0;
    ++c->cursorLine;
    if (c->cursorLine == c->maxLines)
    {
        int row = 1;

        if (c->maxLines > 1u)
        {
            char *src = c->lines[1];

            do
            {
                ++row;
                memcpy(src - sizeof(c->lines[0]), src, sizeof(c->lines[0])); /* lines[i - 1] := lines[i] */
                src += sizeof(c->lines[0]);
            } while (row < c->maxLines);
        }
        c->cursorLine = (uint16_t)(c->maxLines - 1);
        memset(c->lines[c->maxLines - 1], ' ', sizeof(c->lines[0]));
    }
}

/*---------------------------------------------------------------------------*/
/* (00589D50) appDebug_WriteString                                           */
/*---------------------------------------------------------------------------*/
void __fastcall appDebug_WriteString_589D50(unsigned short index, char *text)
{
    appDebug_console *c = &app_DebugConsoles_7482C0[index];
    char *p = text;
    char ch;

    for (ch = *text; ch; ++p)
    {
        if (ch == '\n'
            || (c->lines[c->cursorLine][c->cursorColumn] = ch,
                ++c->cursorColumn,
                c->cursorColumn == c->maxColumns))
        {
            appDebug_NewLine_589C60(index);
        }
        ch = p[1];
    }
}

/*---------------------------------------------------------------------------*/
/* (00589DD0) appDebug_AutoScroll                                            */
/*---------------------------------------------------------------------------*/
char __fastcall appDebug_AutoScroll_589DD0(unsigned short index)
{
    appDebug_console *c = &app_DebugConsoles_7482C0[index];
    int visibleLines;

    if (!c->autoScroll
        || c->cursorLine - c->scrollY < appDebug_GetVisibleLines_589B30(index))
    {
        return 0;
    }
    visibleLines = appDebug_GetVisibleLines_589B30(index);
    SendMessageA(c->handle,
                 WM_USER + 1,
                 0,
                 (LPARAM)((c->cursorLine - visibleLines + 1) << 16));
    return 1;
}

/*---------------------------------------------------------------------------*/
/* (00589E50) appDebug_Print                                                 */
/*---------------------------------------------------------------------------*/
void __fastcall appDebug_Print_589E50(unsigned short index, char *text)
{
    if (app_DebugConsoles_7482C0[index].handle)
    {
        appDebug_WriteString_589D50(index, text);
        if (!appDebug_AutoScroll_589DD0(index))
            appDebug_Refresh_589B90(index);
    }
}

/*---------------------------------------------------------------------------*/
/* (00589E90) appDebug_WndProc                                               */
/*---------------------------------------------------------------------------*/
LRESULT __stdcall appDebug_WndProc_589E90(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    uint16_t newPos = 0;
    WORD index = GetWindowWord(hWnd, 0);
    appDebug_console *c = &app_DebugConsoles_7482C0[index];

    if (uMsg > WM_HSCROLL)
    {
        switch (uMsg)
        {
            case WM_VSCROLL:
            {
                uint16_t savedScrollY = c->scrollY;

                switch ((short)wParam)
                {
                    case SB_LINEUP:
                        if (savedScrollY)
                            c->scrollY = savedScrollY - 1;
                        break;
                    case SB_LINEDOWN:
                    {
                        uint16_t vPos = c->scrollY;

                        if (vPos < c->maxLines - appDebug_GetVisibleLines_589B30(index))
                        {
                            newPos = vPos + 1;
                            goto set_scroll_y;
                        }
                        break;
                    }
                    case SB_PAGEUP:
                        if (c->scrollY <= appDebug_GetVisibleLines_589B30(index))
set_scroll_y:
                            c->scrollY = newPos;
                        else
                            c->scrollY -= appDebug_GetVisibleLines_589B30(index);
                        break;
                    case SB_PAGEDOWN:
                        if (c->scrollY + 2 * appDebug_GetVisibleLines_589B30(index) > c->maxLines)
                            c->scrollY = c->maxLines - appDebug_GetVisibleLines_589B30(index);
                        else
                            c->scrollY += appDebug_GetVisibleLines_589B30(index);
                        break;
                    case SB_THUMBPOSITION:
                    case SB_THUMBTRACK:
                        c->scrollY = HIWORD(wParam);
                        break;
                    default:
                        break;
                }
                SetScrollPos(hWnd, SB_VERT, c->scrollY, TRUE);
                if (savedScrollY == c->scrollY)
                    return 0;
                break;
            }
            case WM_USER:
            {
                HDC dc = GetDC(hWnd);

                appDebug_PaintConsole_589BC0(dc, index);
                ReleaseDC(hWnd, dc);
                return 0;
            }
            case WM_USER + 1:
            {
                uint16_t oldScrollY = c->scrollY;
                uint16_t oldScrollX = c->scrollX;

                c->scrollY = HIWORD(lParam);
                c->scrollX = (uint16_t)lParam;
                SetScrollPos(hWnd, SB_VERT, c->scrollY, TRUE);
                SetScrollPos(hWnd, SB_HORZ, c->scrollX, TRUE);
                if (oldScrollY == c->scrollY)
                {
                    if (oldScrollX != c->scrollX)
                    {
refresh_and_return:
                        appDebug_Refresh_589B90(index);
                        return 0;
                    }
                    return 0;
                }
                break;
            }
            default:
                return DefMDIChildProcA(hWnd, uMsg, wParam, lParam);
        }
        appDebug_Refresh_589B90(index);
        return 0;
    }
    if (uMsg == WM_HSCROLL)
    {
        uint16_t savedScrollX = c->scrollX;

        switch ((short)wParam)
        {
            case SB_LINELEFT:
                if (savedScrollX)
                    c->scrollX = savedScrollX - 1;
                break;
            case SB_LINERIGHT:
            {
                uint16_t hPos = c->scrollX;

                if (hPos < c->maxColumns - appDebug_GetVisibleColumns_589AD0(index))
                {
                    newPos = hPos + 1;
                    goto set_scroll_x;
                }
                break;
            }
            case SB_PAGELEFT:
                if (c->scrollX <= appDebug_GetVisibleColumns_589AD0(index))
set_scroll_x:
                    c->scrollX = newPos;
                else
                    c->scrollX -= appDebug_GetVisibleColumns_589AD0(index);
                break;
            case SB_PAGERIGHT:
                if (c->scrollX + 2 * appDebug_GetVisibleColumns_589AD0(index) > c->maxColumns)
                    c->scrollX = c->maxColumns - appDebug_GetVisibleColumns_589AD0(index);
                else
                    c->scrollX += appDebug_GetVisibleColumns_589AD0(index);
                break;
            case SB_THUMBPOSITION:
            case SB_THUMBTRACK:
                c->scrollX = HIWORD(wParam);
                break;
            default:
                break;
        }
        SetScrollPos(hWnd, SB_HORZ, c->scrollX, TRUE);
        if (savedScrollX != c->scrollX)
            goto refresh_and_return;
        return 0;
    }
    switch (uMsg)
    {
        case WM_CREATE:
        {
            HDC hdc = GetDC(hWnd);

            appDebug_ResetConsole_589A40(hdc);
            ReleaseDC(hWnd, hdc);
            return 0;
        }
        case WM_SIZE:
        {
            SCROLLINFO scrollInfo;
            unsigned short visibleLines;
            unsigned short visibleColumns;
            unsigned short columnCount;

            c->clientWidth = (int16_t)lParam;
            c->clientHeight = HIWORD(lParam);
            visibleLines = appDebug_GetVisibleLines_589B30(index);
            if (visibleLines >= c->maxLines)
            {
                ShowScrollBar(hWnd, SB_VERT, FALSE);
            }
            else
            {
                scrollInfo.nPage = visibleLines;
                scrollInfo.cbSize = sizeof(SCROLLINFO);
                scrollInfo.fMask = SIF_RANGE | SIF_PAGE;
                scrollInfo.nMin = 0;
                scrollInfo.nMax = c->maxLines - 1;
                SetScrollInfo(hWnd, SB_VERT, &scrollInfo, TRUE);
                ShowScrollBar(hWnd, SB_VERT, TRUE);
            }
            visibleColumns = appDebug_GetVisibleColumns_589AD0(index);
            columnCount = c->maxColumns;
            if (visibleColumns >= columnCount)
            {
                ShowScrollBar(hWnd, SB_HORZ, FALSE);
            }
            else
            {
                scrollInfo.cbSize = sizeof(SCROLLINFO);
                scrollInfo.fMask = SIF_RANGE | SIF_PAGE;
                scrollInfo.nMin = 0;
                scrollInfo.nMax = columnCount - 1;
                scrollInfo.nPage = visibleColumns;
                SetScrollInfo(hWnd, SB_HORZ, &scrollInfo, TRUE);
                ShowScrollBar(hWnd, SB_HORZ, TRUE);
            }
            return 0;
        }
        case WM_PAINT:
        {
            PAINTSTRUCT paint;

            BeginPaint(hWnd, &paint);
            appDebug_PaintConsole_589BC0(paint.hdc, index);
            EndPaint(hWnd, &paint);
            return 0;
        }
        case WM_CLOSE:
            return 0;
        default:
            return DefMDIChildProcA(hWnd, uMsg, wParam, lParam);
    }
}

/*---------------------------------------------------------------------------*/
/* (0058A3E0) appDebug_CreateConsole                                         */
/*---------------------------------------------------------------------------*/
WORD __fastcall appDebug_CreateConsole_58A3E0(
        LPCSTR lpWindowName,
        short x,
        short y,
        short charPerLine,
        short lines,
        short maxColumns,
        short maxLines,
        char autoScroll)
{
    unsigned short slot;
    appDebug_console *c;
    HWND window;
    int frameAndCaptionCy;
    int windowCy;
    int framesAndBorderCx;

    slot = 1;
    while (app_DebugConsoles_7482C0[slot].handle)
    {
        if (++slot >= 9u)
            return 0;
    }
    app_DebugWindowIndex_6E0D94 = slot;
    c = &app_DebugConsoles_7482C0[slot];
    c->maxColumns = maxColumns;
    c->maxLines = maxLines;
    c->autoScroll = (unsigned char)autoScroll;
    window = CreateWindowExA(
                 WS_EX_APPWINDOW,
                 SHELL_CLASS_63EBF8,
                 lpWindowName,
                 WS_CAPTION | WS_THICKFRAME | WS_CLIPCHILDREN,
                 CW_USEDEFAULT,
                 CW_USEDEFAULT,
                 CW_USEDEFAULT,
                 CW_USEDEFAULT,
                 0,
                 0,
                 app_Instance_796620.instance,
                 0);
    c->handle = window;
    if (!window)
        return 0;
    SetWindowWord(window, 0, slot);
    frameAndCaptionCy = GetSystemMetrics(SM_CYCAPTION) + 2 * GetSystemMetrics(SM_CYFRAME);
    windowCy = lines * c->textMetric.tmHeight + GetSystemMetrics(SM_CYHSCROLL) + frameAndCaptionCy;
    framesAndBorderCx = GetSystemMetrics(SM_CXBORDER) + 2 * GetSystemMetrics(SM_CXFRAME);
    SetWindowPos(
        c->handle,
        HWND_TOP,
        x,
        y,
        charPerLine * c->textMetric.tmMaxCharWidth + GetSystemMetrics(SM_CXVSCROLL) + framesAndBorderCx,
        windowCy,
        0);
    ShowWindow(c->handle, SW_SHOWNORMAL);
    UpdateWindow(c->handle);
    return slot;
}

/*---------------------------------------------------------------------------*/
/* (0058A540) appDebug_RegisterClass                                         */
/*---------------------------------------------------------------------------*/
bool appDebug_RegisterClass_58A540(void)
{
    int i;

    for (i = 0; i < 9; ++i)
        app_DebugConsoles_7482C0[i].handle = 0;
    app_DebugConsoles_7482C0[0].textMetric.tmMaxCharWidth = 1;
    app_DebugConsoles_7482C0[0].textMetric.tmHeight = 1;
    app_debugWndClass_7905A0.style = 0;
    app_debugWndClass_7905A0.lpfnWndProc = (WNDPROC)appDebug_WndProc_589E90;
    app_debugWndClass_7905A0.cbClsExtra = 0;
    app_debugWndClass_7905A0.cbWndExtra = 2;
    app_debugWndClass_7905A0.hInstance = app_Instance_796620.instance;
    app_debugWndClass_7905A0.hIcon = LoadIconA(0, IDI_APPLICATION);
    app_debugWndClass_7905A0.hCursor = LoadCursorA(0, IDC_ARROW);
    app_debugWndClass_7905A0.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    app_debugWndClass_7905A0.lpszMenuName = 0;
    app_debugWndClass_7905A0.lpszClassName = SHELL_CLASS_63EBF8;
    return RegisterClassA(&app_debugWndClass_7905A0) != 0;
}

/*---------------------------------------------------------------------------*/
/* (0058A5F0) appDebug_DestroyAll                                            */
/*---------------------------------------------------------------------------*/
void __stdcall appDebug_DestroyAll_58A5F0(void)
{
    int i;

    for (i = 0; i < 9; ++i)
    {
        if (app_DebugConsoles_7482C0[i].handle)
            SendMessageA(app_DebugConsoles_7482C0[i].handle, WM_DESTROY, 0, 0);
    }
}
