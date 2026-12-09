/**
 * @file input_keystate.c
 * @brief Force-feedback key-slot storage + key-map + DIK scan-code
 *        display table.
 *
 * Ports one function body verbatim from @c input.c:
 *   - @c input_InitKeyState_5852C0 -- clears the 16-slot FF array
 *     + the 128-entry key map. Self-contained; no DirectInput
 *     device needed.
 *
 * Also hosts three rodata / bss globals:
 *   - @c di_ActiveKeySlots_7ACEE0[16] -- FF active-effect slots.
 *   - @c di_KeyMap_6DE5D0[128 * 3]    -- 128-entry / 12-byte-stride
 *                                       key map (only word 0 of an
 *                                       entry is written here).
 *   - @c input_ScanCodeTable_609ED8[118] -- DIK display names.
 *
 * Original source file: input.c (binary).
 */

#include "input/input.h"
#include "internal/input_internal.h"

/* ------------------------------------------------------------------ */
/*  FF slot array + key map                                            */
/* ------------------------------------------------------------------ */

struct di_key_slot di_ActiveKeySlots_7ACEE0[16];
int                di_NextFFKeyCode_6DE5C8;
int                di_KeyMap_6DE5D0[128 * 3];
int                di_KeyMapCount_6DEBD4;

/* ------------------------------------------------------------------ */
/*  Scan-code display table (118 entries: 117 real + 1 sentinel)        */
/* ------------------------------------------------------------------ */

/* The binary's sentinel points at 8 bytes of 0xFF padding (rodata).
 * The name field of the @c scanCode == -1 entry is never
 * dereferenced by walkers; we use an empty string here so the C
 * array is a valid initializer without pulling in the padding
 * symbol. */
static const char s_scancode_sentinel_name[1] = { 0 };

const struct input_scancode_entry input_ScanCodeTable_609ED8[118] = {
    {   1, "/DIK_ESCAPE/ESC"         },
    {   2, "/DIK_1/1"                },
    {   3, "/DIK_2/2"                },
    {   4, "/DIK_3/3"                },
    {   5, "/DIK_4/4"                },
    {   6, "/DIK_5/5"                },
    {   7, "/DIK_6/6"                },
    {   8, "/DIK_7/7"                },
    {   9, "/DIK_8/8"                },
    {  10, "/DIK_9/9"                },
    {  11, "/DIK_0/0"                },
    {  12, "/DIK_MINUS/-"            },
    {  13, "/DIK_EQUALS/="           },
    {  14, "/DIK_BACK/BACKSPACE"     },
    {  15, "/DIK_TAB/TAB"            },
    {  16, "/DIK_Q/Q"                },
    {  17, "/DIK_W/W"                },
    {  18, "/DIK_E/E"                },
    {  19, "/DIK_R/R"                },
    {  20, "/DIK_T/T"                },
    {  21, "/DIK_Y/Y"                },
    {  22, "/DIK_U/U"                },
    {  23, "/DIK_I/I"                },
    {  24, "/DIK_O/O"                },
    {  25, "/DIK_P/P"                },
    {  26, "/DIK_LBRACKET/["         },
    {  27, "/DIK_RBRACKET/]"         },
    {  28, "/DIK_RETURN/ENTER"       },
    {  29, "/DIK_LCONTROL/LEFT-CTRL" },
    {  30, "/DIK_A/A"                },
    {  31, "/DIK_S/S"                },
    {  32, "/DIK_D/D"                },
    {  33, "/DIK_F/F"                },
    {  34, "/DIK_G/G"                },
    {  35, "/DIK_H/H"                },
    {  36, "/DIK_J/J"                },
    {  37, "/DIK_K/K"                },
    {  38, "/DIK_L/L"                },
    {  39, "/DIK_SEMICOLON/;"        },
    {  40, "/DIK_APOSTROPHE/'"       },
    {  42, "/DIK_LSHIFT/LEFT-SHIFT"  },
    {  43, "/DIK_BACKSLASH/\\"       },
    {  44, "/DIK_Z/Z"                },
    {  45, "/DIK_X/X"                },
    {  46, "/DIK_C/C"                },
    {  47, "/DIK_V/V"                },
    {  48, "/DIK_B/B"                },
    {  49, "/DIK_N/N"                },
    {  50, "/DIK_M/M"                },
    {  51, "/DIK_COMMA/,"            },
    {  52, "/DIK_PERIOD/."           },
    {  53, "/DIK_SLASH//"            },
    {  54, "/DIK_RSHIFT/RIGHT-SHIFT" },
    {  55, "/DIK_MULTIPLY/*"         },
    {  56, "/DIK_LMENU/LEFT-ALT"     },
    {  57, "/DIK_SPACE/SPACE"        },
    {  58, "/DIK_CAPITAL/CAPS LOCK"  },
    {  59, "/DIK_F1/F1"              },
    {  60, "/DIK_F2/F2"              },
    {  61, "/DIK_F3/F3"              },
    {  62, "/DIK_F4/F4"              },
    {  63, "/DIK_F5/F5"              },
    {  64, "/DIK_F6/F6"              },
    {  65, "/DIK_F7/F7"              },
    {  66, "/DIK_F8/F8"              },
    {  67, "/DIK_F9/F9"              },
    {  68, "/DIK_F10/F10"            },
    {  69, "/DIK_NUMLOCK/NUMLOCK"    },
    {  70, "/DIK_SCROLL/SCROLL LOCK" },
    {  71, "/DIK_NUMPAD7/NUMPAD 7"   },
    {  72, "/DIK_NUMPAD8/NUMPAD 8"   },
    {  73, "/DIK_NUMPAD9/NUMPAD 9"   },
    {  74, "/DIK_SUBTRACT/NUMPAD -"  },
    {  75, "/DIK_NUMPAD4/NUMPAD 4"   },
    {  76, "/DIK_NUMPAD5/NUMPAD 5"   },
    {  77, "/DIK_NUMPAD6/NUMPAD 6"   },
    {  78, "/DIK_ADD/NUMPAD +"       },
    {  79, "/DIK_NUMPAD1/NUMPAD 1"   },
    {  80, "/DIK_NUMPAD2/NUMPAD 2"   },
    {  81, "/DIK_NUMPAD3/NUMPAD 3"   },
    {  82, "/DIK_NUMPAD0/NUMPAD 0"   },
    {  83, "/DIK_DECIMAL/NUMPAD ."   },
    {  87, "/DIK_F11/F11"            },
    {  88, "/DIK_F12/F12"            },
    { 100, "/DIK_F13/F13"            },
    { 101, "/DIK_F14/F14"            },
    { 102, "/DIK_F15/F15"            },
    { 112, "/DIK_KANA/KANA"          },
    { 121, "/DIK_CONVERT/CONVERT"    },
    { 123, "/DIK_NOCONVERT/NO CONVERT" },
    { 125, "/DIK_YEN/YEN"            },
    { 141, "/DIK_NUMPADEQUALS/NUMPAD =" },
    { 144, "/DIK_CIRCUMFLEX/CIRCUMFLEX" },
    { 145, "/DIK_AT/@"               },
    { 146, "/DIK_COLON/:"            },
    { 147, "/DIK_UNDERLINE/_"        },
    { 148, "/DIK_KANJI/KANJI"        },
    { 149, "/DIK_STOP/STOP"          },
    { 150, "/DIK_AX/AX"              },
    { 151, "/DIK_UNLABELED/UNLABELED" },
    { 156, "/DIK_NUMPADENTER/NUMPAD ENTER" },
    { 157, "/DIK_RCONTROL/RIGHT-CTRL" },
    { 179, "/DIK_NUMPADCOMMA/NUMPAD ," },
    { 181, "/DIK_DIVIDE/NUMPAD /"    },
    { 183, "/DIK_SYSRQ/SYS RQ"       },
    { 184, "/DIK_RMENU/RIGHT-ALT"    },
    { 199, "/DIK_HOME/HOME"          },
    { 200, "/DIK_UP/UP-ARROW"        },
    { 201, "/DIK_PRIOR/PAGE UP"      },
    { 203, "/DIK_LEFT/LEFT-ARROW"    },
    { 205, "/DIK_RIGHT/RIGHT-ARROW"  },
    { 207, "/DIK_END/END"            },
    { 208, "/DIK_DOWN/DOWN-ARROW"    },
    { 209, "/DIK_NEXT/PAGE DOWN"     },
    { 210, "/DIK_INSERT/INSERT"      },
    { 211, "/DIK_DELETE/DELETE"      },
    {  41, "/DIK_GRAVE/~"            },
    {  -1, (char *)s_scancode_sentinel_name } /* sentinel */
};

/* ------------------------------------------------------------------ */
/*  Public accessors                                                   */
/* ------------------------------------------------------------------ */

const struct input_scancode_entry *input_GetScanCodeTable(void) {
    return input_ScanCodeTable_609ED8;
}

int input_GetScanCodeTableSize(void) {
    return (int)(sizeof input_ScanCodeTable_609ED8
               / sizeof input_ScanCodeTable_609ED8[0]);
}

/* ------------------------------------------------------------------ */
/*  input_InitKeyState_5852C0                                                  */
/* ------------------------------------------------------------------ */

void input_InitKeyState_5852C0(void) {
    int i;

    di_NextFFKeyCode_6DE5C8 = 0;

    for (i = 0; i < 16; ++i) {
        di_ActiveKeySlots_7ACEE0[i].key.keyCode = -1;
    }

    for (i = 0; i < 128; ++i) {
        di_KeyMap_6DE5D0[i * 3] = -1;
    }

    di_KeyMapCount_6DEBD4 = 0;
}
