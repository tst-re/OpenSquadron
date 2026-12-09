/**
 * @file types.h
 * @brief Public struct layouts used by the input library.
 *
 * Layouts match the binary verbatim. Field offsets + sizes are
 * whatever the binary's @c input_DetectDevices_5861B0 / @c input_RegisterDevice_5860F0
 * / @c input_InitKeyState_5852C0 / device bodies actually reach into.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/* ================================================================== */
/*  Per-device info records (filled by input_DetectDevices_5861B0)             */
/* ================================================================== */

/**
 * @brief Mouse detection record. Size: 259 bytes.
 *
 * Written by @c input_DetectMouse_585C60: @c subtype from the
 * @c DIDEVTYPEMOUSE_* code, @c buttonCount from
 * @c DIDEVCAPS.dwButtons, @c name from the product name (strncpy of
 * 255 chars, @c name[255] forced to 0), then @c present.
 */
struct input_mouse_info {
    char present;       /* +0x00 */
    char subtype;       /* +0x01 */
    char buttonCount;   /* +0x02 DIDEVCAPS.dwButtons (low byte) */
    char name[256];     /* +0x03 */
};
_Static_assert(sizeof(struct input_mouse_info) == 259, "input_mouse_info must be 259 bytes");
_Static_assert(offsetof(struct input_mouse_info, name) == 3, "input_mouse_info.name offset");

/**
 * @brief Joystick detection record. Size: 264 bytes.
 *
 * Written by @c input_DetectJoysticks_585990. @c axisMask is the
 * per-device @c DIJOYSTATE axis mask (bits 1/2 X/Y, 4 Z, 8 Rx,
 * 0x10 Ry, 0x20 Rz; @c controller_UpdateJoystickAxisMask_468E90 adds
 * 0x40 when @c povCount != 0). @c buttonCount is
 * @c DIDEVCAPS.dwButtons, @c povCount is @c min(dwPOVs, 4) and
 * @c hasForceFeedback is bit 8 of @c DIDEVCAPS.dwFlags
 * (@c DIDC_FORCEFEEDBACK).
 */
struct input_joystick_info {
    char    present;            /* +0x000 */
    char    subtype;            /* +0x001 */
    int16_t axisMask;           /* +0x002 */
    char    buttonCount;        /* +0x004 */
    char    povCount;           /* +0x005 */
    char    hasForceFeedback;   /* +0x006 */
    char    name[256];          /* +0x007 */
    char    _pad107;            /* +0x107 */
};
_Static_assert(sizeof(struct input_joystick_info) == 264, "input_joystick_info must be 264 bytes");
_Static_assert(offsetof(struct input_joystick_info, buttonCount) == 4, "input_joystick_info.buttonCount offset");
_Static_assert(offsetof(struct input_joystick_info, povCount) == 5, "input_joystick_info.povCount offset");
_Static_assert(offsetof(struct input_joystick_info, hasForceFeedback) == 6, "input_joystick_info.hasForceFeedback offset");
_Static_assert(offsetof(struct input_joystick_info, name) == 7, "input_joystick_info.name offset");

/**
 * @brief Keyboard detection record. Size: 258 bytes.
 *
 * Written by @c input_DetectKeyboard_585F80: @c subtype from the
 * @c DIDEVTYPEKEYBOARD_* code, @c name from the product name
 * (strncpy of 255 chars, @c name[255] forced to 0), then
 * @c present. Keyboards carry no button count.
 */
struct input_keyboard_info {
    char present;       /* +0x00 */
    char subtype;       /* +0x01 */
    char name[256];     /* +0x02 */
};
_Static_assert(sizeof(struct input_keyboard_info) == 258, "input_keyboard_info must be 258 bytes");
_Static_assert(offsetof(struct input_keyboard_info, name) == 2, "input_keyboard_info.name offset");

/**
 * @brief Aggregate detection struct. Size: 1574 bytes.
 *
 * A single instance lives at the original @c 0x704280 address
 * (@c input_DeviceInfo_704280). Filled once per
 * @c input_DetectDevices_5861B0 call, which detects the mouse into
 * +0x000, the joysticks into +0x104 and the keyboard into +0x524.
 */
struct input_device_info {
    struct input_mouse_info    mouse;          /* +0x000 */
    char                       _pad103;        /* +0x103 */
    struct input_joystick_info joystick[4];    /* +0x104 */
    struct input_keyboard_info keyboard;       /* +0x524 */
};
_Static_assert(offsetof(struct input_device_info, joystick) == 0x104, "input_device_info.joystick offset");
_Static_assert(offsetof(struct input_device_info, keyboard) == 0x524, "input_device_info.keyboard offset");
_Static_assert(sizeof(struct input_device_info) == 1574, "input_device_info must be 1574 bytes");

/* ================================================================== */
/*  Per-device poll state (filled by input_Poll{Keyboard,Mouse})        */
/* ================================================================== */

/**
 * @brief 3-axis integer delta (mouse movement). 12 bytes.
 *
 * Units are raw DirectInput mouse counts (pixels on most drivers,
 * but the protocol is driver-dependent; PollMouse copies the values
 * without scaling).
 */
struct input_mouse_delta {
    int32_t x;
    int32_t y;
    int32_t z;
};
_Static_assert(sizeof(struct input_mouse_delta) == 12, "input_mouse_delta must be 12 bytes");

/**
 * @brief Mouse poll output. 16 bytes.
 *
 * Filled by @c input_PollMouse_585B80 once per frame. Caller
 * registers a buffer of this layout via @c input_RegisterDevice_5860F0
 * type 4; the binary's pointer global @c di_MouseStatePtr_6DEDDC
 * holds the registered pointer.
 *
 * @c buttons packs the high bit of each of the first 4 DIMOUSESTATE
 * button bytes into bits 0..3. @c dataReady is set by PollMouse on
 * a successful read and cleared on entry; consumers read this to
 * distinguish "no new data" from a genuine all-zeros state.
 */
struct input_mouse_state {
    struct input_mouse_delta delta;
    uint8_t buttons;
    uint8_t dataReady;
    uint8_t _pad[2];
};
_Static_assert(sizeof(struct input_mouse_state) == 16, "input_mouse_state must be 16 bytes");

/**
 * @brief One queued key / button event. 8 bytes.
 *
 * Producer: @c input_HandleKeyEvent_585F10 (called from the WndProc) stores
 * @c data = virtual-key code (wParam), @c code = scan code plus the
 * extended-key bit ((lParam >> 16) & 0x1FF) and @c flags = 1 for a
 * key-down, 0 for a key-up; @c _pad is never written.
 * Consumer: @c input_PollKeyboard_585DB0 drains the queue into
 * the per-device state on every frame, writing only @c data and
 * @c code (with 0x200 ORed in for a key-down event).
 */
struct di_event {
    int32_t data;
    int16_t code;
    int8_t  flags;
    int8_t  _pad;
};
_Static_assert(sizeof(struct di_event) == 8, "di_event must be 8 bytes");

/**
 * @brief Per-joystick poll-output / game-state record.
 *
 * 28 bytes. Filled by @c input_PollJoysticks_585770 into
 * the buffer registered via @c input_RegisterDevice_5860F0 type 2.
 *
 * @c active is a byte: 1 while polling succeeds, 0 when the device is
 * lost or unregistered (both writers store a single byte at +0x1A;
 * @c _pad1B is never written). @c axisMask mirrors the per-device mask
 * @c di_JoystickData[i].axisMask so consumers can tell which optional
 * axes (Z/Rx/Ry/Rz) carry valid data.
 */
struct di_joystick_state {
    int32_t buttons;
    int16_t axisX;
    int16_t axisY;
    int16_t axisZ;
    int16_t axisRx;
    int16_t axisRy;
    int16_t axisRz;
    int16_t axisMask;
    int16_t pov[4];   /* tenths of a degree (rgdwPOV / 10, 0..3599); -1 == centered. */
    uint8_t active;   /* +0x1A */
    uint8_t _pad1B;
};
_Static_assert(sizeof(struct di_joystick_state) == 28, "di_joystick_state must be 28 bytes");
_Static_assert(offsetof(struct di_joystick_state, active) == 0x1A, "di_joystick_state.active offset");

/**
 * @brief Keyboard poll output. 772 bytes (0x304).
 *
 * Filled by @c input_PollKeyboard_585DB0 once per frame. Caller
 * registers a buffer of this layout via @c input_RegisterDevice_5860F0
 * type 3; the binary's pointer global @c di_KeyboardStatePtr_6DEDE4
 * holds the registered pointer.
 *
 * @c active is the "read OK" flag (same semantics as
 * @c input_mouse_state.dataReady). @c buttons is the per-DIK
 * scan-code pressed state (1 = down). @c eventCount + @c events[]
 * hold the drained queue produced by the WndProc key handler
 * (at most 64 events; @c events starts at +0x104).
 */
struct input_keyboard_state {
    uint8_t active;
    uint8_t buttons[256];
    uint8_t eventCount;
    uint8_t _pad[2];
    struct di_event events[64];
};
_Static_assert(offsetof(struct input_keyboard_state, eventCount) == 0x101, "input_keyboard_state.eventCount offset");
_Static_assert(offsetof(struct input_keyboard_state, events) == 0x104, "input_keyboard_state.events offset");
_Static_assert(sizeof(struct input_keyboard_state) == 0x304, "input_keyboard_state must be 772 bytes");

/* ================================================================== */
/*  FF key-slot array                                                  */
/* ================================================================== */

/**
 * @brief Opaque forward decl for the FF binding object (layout in
 *        the private input_internal.h).
 */
struct di_ff_binding;

/**
 * @brief Per-slot key record. 8 bytes.
 *
 * Stored inside @c di_key_slot at offset +4. When
 * @c keyCode == -1 the slot is empty.
 */
struct di_key_entry {
    int                   keyCode;
    struct di_ff_binding *ffBinding;
};
_Static_assert(sizeof(struct di_key_entry) == 8, "di_key_entry must be 8 bytes");

/**
 * @brief Active FF slot. 12 bytes.
 *
 * @c di_ActiveKeySlots_7ACEE0 is a 16-slot array of this struct.
 * @c active is tested by the stop / poll loops (non-zero skips the
 * slot) but is only ever written with 0 (by
 * @c input_StartFFEffect_584C50), so the skip branch is never taken.
 */
struct di_key_slot {
    char                 active;
    char                 _pad[3];
    struct di_key_entry  key;
};
_Static_assert(sizeof(struct di_key_slot) == 12, "di_key_slot must be 12 bytes");

/* ================================================================== */
/*  DIK scan-code display table (rodata @ 0x609ED8)                     */
/* ================================================================== */

/**
 * @brief One row of @c input_ScanCodeTable_609ED8. 8 bytes.
 *
 * The table is 118 entries: 117 real rows terminated by a
 * sentinel @c { -1, <padding> } pair. Consumers walk the array
 * stopping on @c scanCode == -1 and must NOT dereference the
 * sentinel's @c name pointer.
 */
struct input_scancode_entry {
    int   scanCode;
    char *name;
};
_Static_assert(sizeof(struct input_scancode_entry) == 8, "input_scancode_entry must be 8 bytes");

/* ================================================================== */
/*  Device-type enumeration (input_RegisterDevice_5860F0 argument)             */
/* ================================================================== */

/**
 * @brief Device types accepted by @c input_RegisterDevice_5860F0.
 *
 * Caller bindings ground-truth (from @c game_ThreadProc_46CC00):
 *   - Type 3: keyboard scan buffer (written by @c input_PollKeyboard)
 *   - Type 4: @c input_mouse_state (written by @c input_PollMouse)
 */
#define INPUT_DEVICE_TYPE_VESTIGIAL   1  /* Unused / dead -- preserved. */
#define INPUT_DEVICE_TYPE_JOYSTICK    2
#define INPUT_DEVICE_TYPE_KEYBOARD    3
#define INPUT_DEVICE_TYPE_MOUSE       4

#ifdef __cplusplus
}
#endif
