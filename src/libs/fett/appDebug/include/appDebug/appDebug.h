#pragma once

/**
 * @file appDebug.h
 * @brief Public API for the SWE/Fett on-screen debug-console subsystem.
 *
 * Original source: Scoundrel\Code\Fett\source\Debug.c
 *
 * Up to 8 resizable Win32 windows (slots 1..8) mirror engine log output
 * on screen. appDebug_RegisterClass performs one-time init; CreateConsole
 * allocates a slot + window; Print/WriteString push text; DestroyAll tears
 * everything down at shutdown. The remaining entry points are internal
 * helpers driven by the window procedure appDebug_WndProc.
 */

#include <stdint.h>
#include <stdbool.h>

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * appDebug_ResetConsole is __thiscall(HDC) in the binary (HDC in ECX). That
 * ABI is identical to single-argument __fastcall, which MSVC accepts on a C
 * free function; __thiscall is C++-only, so __fastcall is used here.
 */
/**
 * @brief Resets the active debug console: loads the fixed system font into the window DC, reads its
 *        text metrics and blanks the text buffer and the cursor.
 * @param hdc Device context of the console window.
 */
void __fastcall appDebug_ResetConsole_589A40(HDC hdc);
/**
 * @brief Number of text columns that fit into the client area (horizontal page size), limited to what
 *        is left of the text buffer.
 * @param index Console slot (0..8).
 * @return Visible column count.
 * @details visible = ceil(clientWidth / tmMaxCharWidth) with an unsigned 16-bit clientWidth and a
 *          signed divide; if visible + scrollX exceeds maxColumns the result is maxColumns - scrollX.
 *          Only 16 bits of the result are defined.
 */
unsigned short __fastcall appDebug_GetVisibleColumns_589AD0(unsigned short index);
/**
 * @brief Number of text lines that fit into the client area (vertical page size), limited to what is
 *        left of the text buffer.
 * @param index Console slot (0..8).
 * @return Visible line count.
 * @details Same calculation as appDebug_GetVisibleColumns_589AD0 on clientHeight, tmHeight, scrollY and
 *          maxLines.
 */
unsigned short __fastcall appDebug_GetVisibleLines_589B30(unsigned short index);
/**
 * @brief Repaints one console synchronously.
 * @param index Console slot (1..8).
 * @return Result of SendMessageA.
 * @details Sends WM_USER (0x400); the window procedure paints with a GetDC device context before
 *          SendMessageA returns. The handle is not checked.
 */
LRESULT __fastcall appDebug_Refresh_589B90(unsigned short index);
/**
 * @brief Draws the visible part of one console into a device context.
 * @param hdc Target device context.
 * @param index Console slot (1..8).
 */
void __fastcall appDebug_PaintConsole_589BC0(HDC hdc, unsigned short index);
/**
 * @brief Moves the write position to the start of the next line and scrolls the text buffer when it was
 *        the last line.
 * @param index Console slot (1..8).
 * @details Pads the current line with spaces up to maxColumns, then cursorColumn := 0 and cursorLine++.
 *          When cursorLine reaches maxLines, lines[i - 1] := lines[i] for i = 1 .. maxLines - 1
 *          (forwards, 128 bytes each), cursorLine := maxLines - 1 and the new last line is filled with
 *          spaces.
 */
void __fastcall appDebug_NewLine_589C60(unsigned short index);
/**
 * @brief Appends a zero-terminated string to a console text buffer.
 * @param index Console slot (1..8).
 * @param text Zero-terminated string.
 */
void __fastcall appDebug_WriteString_589D50(unsigned short index, char *text);
/**
 * @brief Scrolls the console so that the write position is visible, if the slot has auto-scroll
 *        enabled.
 * @param index Console slot (1..8).
 * @return 1 if the scroll message was sent, 0 otherwise.
 * @details Returns 0 when the auto-scroll byte is 0 or cursorLine - scrollY is still below the visible
 *          line count. Otherwise sends WM_USER+1 (0x401) with lParam = (cursorLine - visibleLines + 1)
 *          << 16, which sets scrollX := 0 and scrollY := the high word, and returns 1.
 */
char __fastcall appDebug_AutoScroll_589DD0(unsigned short index);
/**
 * @brief Prints text to a debug console and brings the window up to date.
 * @param index Console slot (1..8).
 * @param text Zero-terminated string; a newline starts a new line.
 * @details Does nothing when the slot has no window. Otherwise writes the text, then auto-scrolls; only
 *          when nothing scrolled (so nothing was repainted) it refreshes the window.
 */
void __fastcall appDebug_Print_589E50(unsigned short index, char *text);
/**
 * @brief Window procedure of the debug console windows (class "ShellClass").
 * @param hWnd Console window.
 * @param uMsg Message.
 * @param wParam First message parameter.
 * @param lParam Second message parameter.
 * @return 0 for handled messages, otherwise the DefMDIChildProcA result.
 * @details The slot is read with GetWindowWord(hWnd, 0); the window is created before that word is set,
 *          so messages sent during CreateWindowExA see slot 0.
 */
LRESULT __stdcall appDebug_WndProc_589E90(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
/**
 * @brief Creates a debug console window in the first free slot.
 * @param lpWindowName Window title.
 * @param x Window left edge.
 * @param y Window top edge.
 * @param charPerLine Client width in characters.
 * @param lines Client height in text lines.
 * @param maxColumns Columns of the text buffer.
 * @param maxLines Lines of the text buffer.
 * @param autoScroll Auto-scroll flag, stored as one byte.
 * @return Slot 1..8, or 0 on failure.
 */
WORD __fastcall appDebug_CreateConsole_58A3E0(LPCSTR lpWindowName,
                                              short x,
                                              short y,
                                              short charPerLine,
                                              short lines,
                                              short maxColumns,
                                              short maxLines,
                                              char autoScroll);
/**
 * @brief One-time setup of the debug console subsystem: clears the slot handles and registers the
 *        window class.
 * @return 1 if the class was registered, 0 otherwise.
 * @details Sets the handle of all 9 slots to 0 and tmMaxCharWidth and tmHeight of slot 0 to 1, then
 *          fills app_debugWndClass_7905A0 (style 0, appDebug_WndProc, 2 window extra bytes, the
 *          application instance, the application icon, the arrow cursor, the white stock brush, no
 *          menu, class "ShellClass") and calls RegisterClassA.
 */
bool appDebug_RegisterClass_58A540(void);
/**
 * @brief Sends WM_DESTROY to every console window.
 * @details Walks slots 0..8 and sends WM_DESTROY to each non-zero handle. The handles are not cleared
 *          afterwards.
 */
void __stdcall appDebug_DestroyAll_58A5F0(void);

#ifdef __cplusplus
}
#endif
