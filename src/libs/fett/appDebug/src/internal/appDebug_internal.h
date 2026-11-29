#pragma once

/**
 * @file appDebug_internal.h
 * @brief Internal state layout for the SWE/Fett debug-console subsystem.
 *
 * Original source: Scoundrel\Code\Fett\source\Debug.c
 *
 * The debug console is a set of up to 8 MDI-style Win32 windows (slots
 * 1..8; slot 0 is reserved) that mirror log output on screen. Each slot
 * owns a 256x128 character back buffer plus scroll / cursor state and the
 * cached SYSTEM_FIXED_FONT text metrics.
 *
 * Layout (checked against the machine code):
 *   - Console stride is 0x8050 (32848) bytes: the slot index is scaled by
 *     0x8050 in every helper and the handle walk of appDebug_RegisterClass
 *     and appDebug_DestroyAll steps 0x8050 bytes.
 *   - Field offsets within a console (base 0x7482C0):
 *       lines[256][128]      +0x0000  (0x8000 bytes)
 *       cursorColumn (u16)   +0x8000
 *       cursorLine   (u16)   +0x8002
 *       clientWidth  (i16)   +0x8004
 *       clientHeight (i16)   +0x8006
 *       scrollX      (u16)   +0x8008
 *       scrollY      (u16)   +0x800A
 *       textMetric (TEXTMETRICA, pack(4), 56 B) +0x800C
 *         tmHeight       +0x800C
 *         tmMaxCharWidth +0x8024
 *       maxColumns   (u16)   +0x8044  text-buffer column bound
 *       maxLines     (u16)   +0x8046  text-buffer row bound
 *       autoScroll   (u8)    +0x8048  auto-scroll flag (one byte is read and written)
 *       handle       (HWND)  +0x804C
 */
#include <stddef.h>
#include <stdint.h>

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 4)
/**
 * @brief One debug-console slot. Sizeof 0x8050 (32848).
 *
 * Original: unnamed console record backing app_DebugConsoles_7482C0[9]
 * (Debug.c).
 */
typedef struct appDebug_console {
    char        lines[256][128];  /* +0x0000  256 rows x 128 columns          */
    uint16_t    cursorColumn;     /* +0x8000  write column                     */
    uint16_t    cursorLine;       /* +0x8002  write row                        */
    int16_t     clientWidth;      /* +0x8004  WM_SIZE client width  (px)       */
    int16_t     clientHeight;     /* +0x8006  WM_SIZE client height (px)       */
    uint16_t    scrollX;          /* +0x8008  horizontal scroll (columns)      */
    uint16_t    scrollY;          /* +0x800A  vertical scroll  (rows)          */
    TEXTMETRICA textMetric;       /* +0x800C  SYSTEM_FIXED_FONT metrics (56 B) */
    uint16_t    maxColumns;       /* +0x8044  text-buffer column bound         */
    uint16_t    maxLines;         /* +0x8046  text-buffer row bound            */
    uint8_t     autoScroll;       /* +0x8048  auto-scroll flag                 */
    uint8_t     _pad8049[3];      /* +0x8049  never accessed                   */
    HWND        handle;           /* +0x804C  child window handle              */
} appDebug_console;
#pragma pack(pop)

_Static_assert(sizeof(appDebug_console) == 0x8050, "appDebug_console must be 0x8050 bytes");
_Static_assert(offsetof(appDebug_console, cursorColumn) == 0x8000, "cursorColumn @ 0x8000");
_Static_assert(offsetof(appDebug_console, textMetric)   == 0x800C, "textMetric @ 0x800C");
_Static_assert(offsetof(appDebug_console, maxColumns)   == 0x8044, "maxColumns @ 0x8044");
_Static_assert(offsetof(appDebug_console, maxLines)     == 0x8046, "maxLines @ 0x8046");
_Static_assert(offsetof(appDebug_console, autoScroll)   == 0x8048, "autoScroll @ 0x8048");
_Static_assert(offsetof(appDebug_console, handle)       == 0x804C, "handle @ 0x804C");

/* ------------------------------------------------------------------ */
/*  Module-owned globals (defined in appDebug_state.c)                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Debug-console slot pool. Original: 0x7482C0. 9 slots (0 reserved).
 */
extern appDebug_console app_DebugConsoles_7482C0[9];

/**
 * @brief Active console index for appDebug_ResetConsole. Original: 0x6E0D94.
 *        Zero at load; appDebug_CreateConsole sets it before the window exists.
 */
extern uint16_t app_DebugWindowIndex_6E0D94;

/**
 * @brief Registered window class for the debug consoles. Original: 0x7905A0.
 */
extern WNDCLASSA app_debugWndClass_7905A0;

/**
 * @brief Shared window-class name string "ShellClass". Original: 0x63EBF8.
 *        Uppercase string-constant name kept verbatim per project convention.
 */
extern CHAR SHELL_CLASS_63EBF8[];

#ifdef __cplusplus
}
#endif
