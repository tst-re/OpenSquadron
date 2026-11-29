/**
 * @file appDebug_state.c
 * @brief Definitions of the appDebug module-owned globals.
 *
 * Original source: Scoundrel\Code\Fett\source\Debug.c (.data / .bss)
 */

#include "internal/appDebug_internal.h"

/*
 * Load-image note: the console pool and the window index lie past the raw end
 * of the .data section (0x645C00), so the loader zero-fills them; the decompiler
 * data export shows such bytes as phantom 0xFF. Both are zero-initialised
 * here. appDebug_RegisterClass clears every handle and gives slot 0 text
 * metrics of 1 before the first window exists.
 */

/**
 * @brief Debug-console slot pool. Original: 0x7482C0. 9 slots (0 is a dummy).
 */
appDebug_console app_DebugConsoles_7482C0[9];

/**
 * @brief Active console index for appDebug_ResetConsole. Original: 0x6E0D94.
 */
uint16_t app_DebugWindowIndex_6E0D94 = 0;

/**
 * @brief Registered window class for the debug consoles. Original: 0x7905A0.
 */
WNDCLASSA app_debugWndClass_7905A0;

/**
 * @brief Shared window-class name string. Original: 0x63EBF8 = "ShellClass".
 *
 * Not an empty literal -- the data exporter renders byte arrays as C
 * strings, and this one begins past a 0x00 in its neighbourhood, so it
 * exported as "". Used as lpszClassName when registering the debug window;
 * an empty class name fails registration. Verified against the EXE:
 * 53 68 65 6c 6c 43 6c 61 73 73 00 00.
 */
CHAR SHELL_CLASS_63EBF8[] = "ShellClass";
