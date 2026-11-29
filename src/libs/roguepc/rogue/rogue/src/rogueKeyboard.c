/**
 * @file rogueKeyboard.c
 * @brief Rogue keyboard module -- registrar + LECMODULE lifecycle, the
 *        KEYBOARD=rogue service vtable, and the real keyboard input path.
 *
 * Input model: rogueKeyboard does NOT own a DirectInput device. input.lib
 * owns the single DI keyboard device; its per-frame poll
 * (@c input_PollKeyboard_585DB0) fills the @c input_keyboard_state buffer
 * (registered via @c input_RegisterDevice_5860F0(3, game_KeyboardState_704980)):
 *   - @c buttons[256]  -- per-DIK scan-code pressed bit, from GetDeviceState.
 *   - @c eventCount + @c events[] -- the WndProc key-event queue (WM_KEYDOWN/UP
 *     -> input_HandleKeyEvent_585F10) drained once per frame.
 * @c rogueKeyboard_Init caches @c &game_KeyboardState_704980 into
 * @c rogueKeyboard_StatePtr_658618; @c rogueKeyboard_Update translates the
 * drained Win32 VK events into the game's internal key ring buffer (ToAscii
 * for printables + a VK switch for the rest) and maintains the per-DIK
 * down-state array. The two modules share input.lib's one device through
 * the registered state buffer.
 *
 * rogue.lib sits below input.lib, so the state buffer is read through the
 * byte offsets of @c input_keyboard_state (see KBD_STATE_* below).
 *
 * Original source files: rogueKeyboard.c / Pckeyi.c
 *
 * rogueKeyboard_ScanToString_4E933B walks input_ScanCodeTable_609ED8, which
 * input.lib owns; the table row is mirrored here as rogueKeyboard_scan_row.
 *
 * One deliberate difference from the binary: see rogueKeyboard_IsKeyDown.
 */

#include "rogue/input.h"

#include <lecshare/types.h>

#include <stdarg.h>
#include <string.h>    /* strcpy */
#include <windows.h>   /* ToAscii (user32) */

/* ------------------------------------------------------------------ */
/*  input_keyboard_state layout (input.lib).                           */
/* ------------------------------------------------------------------ */

#define KBD_STATE_EVENT_COUNT   257   /* uint8_t eventCount                          */
#define KBD_STATE_EVENTS        260   /* di_event[32], 8 bytes each                  */
#define KBD_EVENT_SIZE            8
#define KBD_EVENT_DATA            0   /* int: Windows virtual key                    */
#define KBD_EVENT_CODE            4   /* uint16: scan code | 0x100 extended | 0x200 press */

/* ------------------------------------------------------------------ */
/*  Service-name constants (binary .rdata).                            */
/* ------------------------------------------------------------------ */

static char LECMODULE_ROGUE_KEYBOARD_60AA74[] = "LECMODULE=rogue_keyboard";
static char KEYBOARD_ROGUE_60AA90[]           = "KEYBOARD=rogue";
static char KEYBOARD_ROGUE_60AAA0[]           = "KEYBOARD=rogue";
static char LECMODULE_ROGUE_KEYBOARD_60AAB0[] = "LECMODULE=rogue_keyboard";

/* ------------------------------------------------------------------ */
/*  Shared keyboard-state buffer (owned by input.lib, resolved at the  */
/*  EXE link). The DI keyboard poll writes through it; rogueKeyboard    */
/*  reads it. game.c registers it via input_RegisterDevice_5860F0(3, ...).     */
/* ------------------------------------------------------------------ */

extern unsigned char game_KeyboardState_704980[];

/* One row of input_ScanCodeTable_609ED8 (struct input_scancode_entry in
 * input/types.h): scan code + key name, terminated by scanCode == -1. */
struct rogueKeyboard_scan_row {
    int   scanCode;
    char *name;
};
_Static_assert(sizeof(struct rogueKeyboard_scan_row) == 8, "scan row is 8 bytes");
extern const struct rogueKeyboard_scan_row input_ScanCodeTable_609ED8[];

/* ------------------------------------------------------------------ */
/*  Module-private globals.                                            */
/* ------------------------------------------------------------------ */

struct lec_share *rogueKeyboard_Share_657D10;
void             *rogueKeyboard_Config_65861C;

/**
 * @brief One slot of the internal key ring buffer. 8 bytes.
 *
 * keyCode is the game key code; modifiers holds the scan code of the key
 * (with 0x80 added for extended keys), not a modifier mask.
 */
struct rogueKeyboard_ring_entry {
    int keyCode;
    int modifiers;
};

/* 256-entry ring buffer at 0x657D18 (read/write indices wrap mod 256). */
static struct rogueKeyboard_ring_entry rogueKeyboard_KeyRing_657D18[256];

/* ToAscii key-state scratch (256 VK down-bits, only [16]=VK_SHIFT primed). */
static unsigned char rogueKeyboard_VkKeyState_658518[256];

/* Cached base of the shared input_keyboard_state buffer. */
static unsigned char *rogueKeyboard_StatePtr_658618;

/* Per-DIK-scan-code down-state (0xFF = down, 0 = up). */
static unsigned char rogueKeyboard_KeyState_658620[256];

static int rogueKeyboard_WriteIndex_658720;
static int rogueKeyboard_ReadIndex_658724;
static int rogueKeyboard_RefCount_658728;

/**
 * @brief tolower of the game's statically linked CRT (crt_lib_tolower_5A17D0)
 *        as it behaves in the "C" locale the game runs in: only A..Z change,
 *        every other value (including codes above 255) is returned as is.
 */
static int rogueKeyboard_ToLower(int c)
{
    if (c >= 'A' && c <= 'Z') {
        c += 32;
    }
    return c;
}

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable rogue_keyboard_ModuleVtable_609EB8 =
{
    &rogueKeyboard_InitKeyboardModule_4E8920,
    &rogueKeyboard_Shutdown_4E898B,
    &rogueKeyboard_Startup_4E89B1,
    &rogueKeyboard_Cleanup_4E89BB
};

struct rogueKeyboard_vtable rogue_keyboard_KeyboardVtable_609EC8 =
{
    &rogueKeyboard_GetKey_4E8CFA,
    &rogueKeyboard_IsKeyDown_4E8DA6,
    &rogueKeyboard_FlushBuffer_4E8CEB
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl rogueKeyboard_InitKeyboardModule_4E8920(struct lec_share *share, void *param)
{
    rogueKeyboard_Share_657D10 = share;
    rogueKeyboard_Config_65861C = param;
    share->RegisterService_50BB16(LECMODULE_ROGUE_KEYBOARD_60AA74, &rogue_keyboard_ModuleVtable_609EB8);
    rogueKeyboard_Share_657D10->RegisterService_50BB16(KEYBOARD_ROGUE_60AA90, &rogue_keyboard_KeyboardVtable_609EC8);
    return 0;
}

int __cdecl rogueKeyboard_sub_4E8961(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    if (fmt) {
        va_end(args);
        return -1;
    }
    va_end(args);
    return 0;
}

int rogueKeyboard_Shutdown_4E898B(void)
{
    rogueKeyboard_Share_657D10->UnregisterService_50BBDE(KEYBOARD_ROGUE_60AAA0);
    return rogueKeyboard_Share_657D10->UnregisterService_50BBDE(LECMODULE_ROGUE_KEYBOARD_60AAB0);
}

int rogueKeyboard_Startup_4E89B1(void)
{
    return rogueKeyboard_Init_4E8C84();
}

int rogueKeyboard_Cleanup_4E89BB(void)
{
    return rogueKeyboard_Deinit_4E8CD9();
}

/* ------------------------------------------------------------------ */
/*  Per-frame update -- VK event queue -> internal key ring buffer.     */
/* ------------------------------------------------------------------ */

int rogueKeyboard_Update_4E89C5(void)
{
    int altCode;
    int ctrlCode;
    int i;
    int sawKeyDown;
    UINT uVirtKey;
    const unsigned char *state;
    int gameCode;
    int slot;
    int slotF10;
    unsigned short scanCode;

    sawKeyDown = 0;
    state = rogueKeyboard_StatePtr_658618;
    for ( i = 0; i < state[KBD_STATE_EVENT_COUNT]; ++i )
    {
        const unsigned char *event = state + KBD_STATE_EVENTS + KBD_EVENT_SIZE * i;
        unsigned short eventCode = *(const unsigned short *)(event + KBD_EVENT_CODE);

        uVirtKey = *(const int *)(event + KBD_EVENT_DATA);
        scanCode = (unsigned char)eventCode;
        if ( (eventCode & 0x100) != 0 )
            scanCode |= 0x80u;
        if ( (eventCode & 0x200) != 0 )
        {
            sawKeyDown = 1;
            if ( rogueKeyboard_WriteIndex_658720 + 1 != rogueKeyboard_ReadIndex_658724
              && rogueKeyboard_WriteIndex_658720 - 255 != rogueKeyboard_ReadIndex_658724 )
            {
                gameCode = rogueKeyboard_VirtKeyToGameCode_4E8EDB(uVirtKey, scanCode);
                if ( gameCode )
                {
                    if ( gameCode != 359 && gameCode != 357 && gameCode != 20 )
                    {
                        if ( rogueKeyboard_KeyState_658620[56] )
                        {
                            altCode = rogueKeyboard_ToLower(gameCode);
                            *((unsigned char *)&altCode + 1) |= 0x40u;
                            gameCode = altCode;
                        }
                        if ( rogueKeyboard_KeyState_658620[29] )
                        {
                            ctrlCode = rogueKeyboard_ToLower(gameCode);
                            *((unsigned char *)&ctrlCode + 1) |= 0x20u;
                            gameCode = ctrlCode;
                        }
                        slot = rogueKeyboard_WriteIndex_658720++;
                        if ( rogueKeyboard_WriteIndex_658720 >= 256 )
                            rogueKeyboard_WriteIndex_658720 = 0;
                        rogueKeyboard_KeyRing_657D18[rogueKeyboard_WriteIndex_658720].keyCode = 0;
                        rogueKeyboard_KeyRing_657D18[rogueKeyboard_WriteIndex_658720].modifiers = 0;
                        rogueKeyboard_KeyRing_657D18[slot].keyCode = gameCode;
                        rogueKeyboard_KeyRing_657D18[slot].modifiers = scanCode;
                    }
                }
            }
            if ( scanCode < 0x100u )
                rogueKeyboard_KeyState_658620[scanCode] = (unsigned char)-1;
        }
        else
        {
            if ( uVirtKey == 121 )
            {
                slotF10 = rogueKeyboard_WriteIndex_658720++;
                if ( rogueKeyboard_WriteIndex_658720 >= 256 )
                    rogueKeyboard_WriteIndex_658720 = 0;
                rogueKeyboard_KeyRing_657D18[rogueKeyboard_WriteIndex_658720].keyCode = 0;
                rogueKeyboard_KeyRing_657D18[rogueKeyboard_WriteIndex_658720].modifiers = 0;
                rogueKeyboard_KeyRing_657D18[slotF10].keyCode = rogueKeyboard_VirtKeyToGameCode_4E8EDB(0x79u, scanCode);
                rogueKeyboard_KeyRing_657D18[slotF10].modifiers = scanCode;
            }
            if ( scanCode < 0x100u )
                rogueKeyboard_KeyState_658620[scanCode] = 0;
        }
    }
    return sawKeyDown;
}

/* ------------------------------------------------------------------ */
/*  Ref-counted init / deinit.                                         */
/* ------------------------------------------------------------------ */

int rogueKeyboard_Init_4E8C84(void)
{
    if ( !rogueKeyboard_RefCount_658728++ )
    {
        rogueKeyboard_StatePtr_658618 = (unsigned char *)&game_KeyboardState_704980;
        rogueKeyboard_WriteIndex_658720 = 0;
        rogueKeyboard_ReadIndex_658724 = 0;
        rogueKeyboard_KeyRing_657D18[0].keyCode = 0;
        rogueKeyboard_KeyRing_657D18[0].modifiers = 0;
    }
    return 0;
}

int rogueKeyboard_Deinit_4E8CD9(void)
{
    return --rogueKeyboard_RefCount_658728;
}

/* ------------------------------------------------------------------ */
/*  Ring-buffer accessors.                                             */
/* ------------------------------------------------------------------ */

int rogueKeyboard_FlushBuffer_4E8CEB(void)
{
    int result;

    result = rogueKeyboard_WriteIndex_658720;
    rogueKeyboard_ReadIndex_658724 = rogueKeyboard_WriteIndex_658720;
    return result;
}

int __cdecl rogueKeyboard_GetKey_4E8CFA(int consume)
{
    int key;

    key = rogueKeyboard_KeyRing_657D18[rogueKeyboard_ReadIndex_658724].keyCode;
    if ( key && consume )
    {
        if ( rogueKeyboard_ReadIndex_658724 == 255 )
            rogueKeyboard_ReadIndex_658724 = 0;
        else
            ++rogueKeyboard_ReadIndex_658724;
    }
    return key;
}

int __cdecl rogueKeyboard_GetModifierKey_4E8D47(int consume)
{
    int modifiers;

    modifiers = rogueKeyboard_KeyRing_657D18[rogueKeyboard_ReadIndex_658724].modifiers;
    if ( modifiers && consume )
    {
        if ( rogueKeyboard_ReadIndex_658724 == 255 )
            rogueKeyboard_ReadIndex_658724 = 0;
        else
            ++rogueKeyboard_ReadIndex_658724;
    }
    return modifiers;
}

/* ------------------------------------------------------------------ */
/*  Per-DIK down-state query.                                          */
/* ------------------------------------------------------------------ */

int rogueKeyboard_GetKeyState_4E8D94(int index)
{
    return game_KeyboardState_704980[index + 1];
}

int __cdecl rogueKeyboard_IsKeyDown_4E8DA6(short keyCode)
{
    int state;
    int code;

    if ( (keyCode & 0x4000) != 0 && !rogueKeyboard_KeyState_658620[56] )
        return 0;
    if ( (keyCode & 0x2000) != 0 && !rogueKeyboard_KeyState_658620[29] )
        return 0;
    code = keyCode & 0xFFF;
    if ( code <= 356 )
    {
        if ( code == 356 )
            return rogueKeyboard_KeyState_658620[42];
        if ( code == 325 )
            return rogueKeyboard_KeyState_658620[69];
LABEL_24:
        if ( code <= 0 || code >= 349 )
            return 0;
        if ( code >= 256 )
            return 0; /* not a scan code: see the note above */
        return rogueKeyboard_KeyState_658620[code];
    }
    if ( code > 4138 )
    {
        if ( code == 4141 )
            return rogueKeyboard_KeyState_658620[74];
        goto LABEL_24;
    }
    if ( code == 4138 )
        return rogueKeyboard_KeyState_658620[55];
    switch ( code )
    {
        case 357:
            state = rogueKeyboard_KeyState_658620[54];
            break;
        case 358:
            state = rogueKeyboard_KeyState_658620[56];
            break;
        case 359:
            state = rogueKeyboard_KeyState_658620[56];
            break;
        case 360:
            state = rogueKeyboard_KeyState_658620[29];
            break;
        default:
            goto LABEL_24;
    }
    return state;
}

/* ------------------------------------------------------------------ */
/*  Win32 VK -> game internal key code translation.                    */
/* ------------------------------------------------------------------ */

int __cdecl rogueKeyboard_VirtKeyToGameCode_4E8EDB(UINT uVirtKey, UINT uScanCode)
{
    int f12Delta;
    int shiftHeld;
    /* ToAscii (ANSI) writes exactly ONE byte for a single-character result,
     * leaving this WORD's high byte untouched. The binary reads it back with
     * a 16-bit movsx ((short)asciiChar) and shipped working only because its
     * stack happened to hold a zero high byte; an uninitialised local here
     * (e.g. the 0xCC Debug fill) corrupts every printable key code. The
     * explicit zero makes that implicit zero high byte certain. */
    WORD asciiChar = 0;
    int gameCode;
    int toAsciiResult;

    gameCode = 0;
    shiftHeld = rogueKeyboard_KeyState_658620[54] | rogueKeyboard_KeyState_658620[42];
    rogueKeyboard_VkKeyState_658518[16] = (unsigned char)shiftHeld;
    toAsciiResult = ToAscii(uVirtKey, uScanCode, rogueKeyboard_VkKeyState_658518, &asciiChar, 0);
    if ( toAsciiResult == 1 )
        return (short)asciiChar;
    if ( toAsciiResult == 2 )
        return 0;
    switch ( uVirtKey )
    {
        case 8u:   gameCode = 8;   break;
        case 9u:   gameCode = 9;   break;
        case 0xDu: gameCode = 13;  break;
        case 0x11u: gameCode = 360; break;
        case 0x1Bu: gameCode = 27;  break;
        case 0x20u: gameCode = 32;  break;
        case 0x21u: gameCode = 329; break;
        case 0x22u: gameCode = 337; break;
        case 0x23u: gameCode = 335; break;
        case 0x24u: gameCode = 327; break;
        case 0x25u: gameCode = 331; break;
        case 0x26u: gameCode = 328; break;
        case 0x27u: gameCode = 333; break;
        case 0x28u: gameCode = 336; break;
        case 0x2Du: gameCode = 338; break;
        case 0x2Eu: gameCode = 339; break;
        case 0x60u: gameCode = 4144; break;
        case 0x61u: gameCode = 4145; break;
        case 0x62u: gameCode = 4146; break;
        case 0x63u: gameCode = 4147; break;
        case 0x64u: gameCode = 4148; break;
        case 0x65u: gameCode = 4149; break;
        case 0x66u: gameCode = 4150; break;
        case 0x67u: gameCode = 4151; break;
        case 0x68u: gameCode = 4152; break;
        case 0x69u: gameCode = 4153; break;
        case 0x6Au: gameCode = 4138; break;
        case 0x6Bu: gameCode = 4139; break;
        case 0x6Du: gameCode = 4141; break;
        case 0x6Eu: gameCode = 4142; break;
        case 0x6Fu: gameCode = 4143; break;
        case 0x70u: gameCode = shiftHeld != 0 ? 340 : 315; break;
        case 0x71u: gameCode = shiftHeld != 0 ? 341 : 316; break;
        case 0x72u: gameCode = shiftHeld != 0 ? 342 : 317; break;
        case 0x73u: gameCode = shiftHeld != 0 ? 343 : 318; break;
        case 0x74u: gameCode = shiftHeld != 0 ? 344 : 319; break;
        case 0x75u: gameCode = shiftHeld != 0 ? 345 : 320; break;
        case 0x76u: gameCode = shiftHeld != 0 ? 346 : 321; break;
        case 0x77u: gameCode = shiftHeld != 0 ? 347 : 322; break;
        case 0x78u: gameCode = shiftHeld != 0 ? 348 : 323; break;
        case 0x79u: gameCode = shiftHeld != 0 ? 349 : 324; break;
        case 0x7Au: gameCode = shiftHeld != 0 ? 350 : 352; break;
        case 0x7Bu:
            f12Delta = -(shiftHeld != 0);
            f12Delta = (f12Delta & ~0xFF) | (f12Delta & 0xFE);
            gameCode = f12Delta + 353;
            break;
        case 0x90u: gameCode = 325; break;
        default:    gameCode = (int)uVirtKey; break;
    }
    return gameCode;
}

int __cdecl rogueKeyboard_ScanToString_4E933B(int scanCode, char *outName)
{
    int found;
    int row;

    row = 0;
    found = 0;
    while ( input_ScanCodeTable_609ED8[row].scanCode != -1 )
    {
        if ( input_ScanCodeTable_609ED8[row].scanCode == scanCode )
        {
            found = 1;
            strcpy(outName, input_ScanCodeTable_609ED8[row].name);
            return found != 0;
        }
        ++row;
    }
    return found != 0;
}
