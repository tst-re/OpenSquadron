/**
 * @file game_playerdata.c
 * @brief The factory control tables read by GetGameData(GET_DEFAULT, ...)
 *        and the player roster globals.
 *
 * GetGameData / SetGameData themselves (game_QueryConfig_4DCA88 /
 * game_SetConfig_4DCF42) are in game_module.c; the player roster, profile
 * files and settings functions they reach live in game_config.c.
 *
 * game_DefaultInputBindings_603490 (KEYFN_* -> DIK code / mouse / joystick
 * button bitmask, one row per device) and the default axis-map / control-misc
 * rows are the GET_DEFAULT sources of the CONTROL* categories.
 *
 * Original source file: GAME.C (binary, RoguePC tree).
 */

#include <stddef.h>   /* NULL */
#include <stdint.h>

#include "game/settings.h"      /* roster structs + globals */
#include "game/config.h"        /* factory control tables */

/* ------------------------------------------------------------------ */
/*  Owned globals.                                                      */
/* ------------------------------------------------------------------ */

/** @brief Loaded player-profile table (11 slots). Original @ 0x703970. */
struct game_player_profile game_PlayerProfiles_703970[11];
/** @brief Loaded profile count. Original @ 0x703968 (init -1). */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
int  game_PlayerCount_703968 = 0;
/** @brief Active profile index (low byte). Original @ 0x70396C (init -1). */
int  game_ActivePlayer_70396C = 0;

/* Default AXIS-MAP + CONTROL-MISC rows. Transcribed from the image bytes at
 * 0x603450 / 0x603460 / 0x603470 / 0x603480; the two pointer tables at
 * 0x6034A8 / 0x6034C0 are .data in the executable and hold row 0 = joystick,
 * row 1 = mouse, rows 2..5 = NULL.
 *
 * The axis-map values are the selectors switched on by
 * controller_ResolveAxisSource_468700: 1 = axisX, 2 = axisY, 3 = axisZ,
 * 4..6 = axisRx/Ry/Rz, 7 = POV, 0 = unmapped. Slot order is the
 * controller_DeviceSmoothedAxes_706920 column order, so the joystick row
 * { 2, 1, 3, 0, 0 } means column 0 <- axisY (pitch), column 1 <- axisX
 * (roll/yaw), column 2 <- axisZ (throttle).
 *
 * These must NOT be left NULL. game_ResetToDefaults_4DA5BB seeds every
 * profile through QueryConfig GET_DEFAULT index1 1 / 2, which returns 0 for
 * a NULL row; the zero then reaches controller_AxisMapA_706C80 via
 * controller_ApplyPlayerConfig_4668B5, and every joystick axis resolves to
 * "unmapped" -> controller_GetAxisRawInt16_46884A returns 0 -> the stick is
 * inert in flight. The menu path is unaffected because
 * rogueJoystick_Update_4E83D2 reads the raw axes directly instead of
 * going through the axis map. */

/* 0x603450: joystick axis map. */
uint16_t game_DefaultAxisMap_Joystick_603450[5] = { 2u, 1u, 3u, 0u, 0u };

/* 0x603460: mouse axis map. */
uint16_t game_DefaultAxisMap_Mouse_603460[5] = { 2u, 1u, 0u, 0u, 0u };

/* 0x603470: joystick control-misc row -- enabled, invertX, invertY, invertZ
 * (read at uint16 slots 0..3 through controller_joystick_config_src). */
uint16_t game_DefaultControlMisc_Joystick_603470[6] = { 1u, 0u, 1u, 1u, 0u, 1u };

/* 0x603480: mouse control-misc row -- enabled, invertX, invertY, invertZ,
 * sensitivity (slot 4 = 150) through controller_mouse_config_src. */
uint16_t game_DefaultControlMisc_Mouse_603480[6] = { 1u, 0u, 1u, 0u, 150u, 0u };

uint16_t *game_DefaultAxisMap_6034A8[6] = {     /* 0x6034A8 */
    game_DefaultAxisMap_Joystick_603450,
    game_DefaultAxisMap_Mouse_603460,
    NULL,
    NULL,
    NULL,
    NULL,
};

uint16_t *game_DefaultControlMisc_6034C0[6] = {  /* 0x6034C0 */
    game_DefaultControlMisc_Joystick_603470,
    game_DefaultControlMisc_Mouse_603480,
    NULL,
    NULL,
    NULL,
    NULL,
};

/* game_DefaultInputBindings_603490: array of pointers to uint16[34] binding
 * tables, one per device row (KEYFN_* slot index -> physical DIK code /
 * mouse-button bitmask / joystick-button bitmask). Transcribed from the
 * image bytes at 0x6032E0.._603400 (Rogue Squadron.EXE_data.c). Row 2
 * (0x603328) carries small power-of-two values (1, 2, 4) at the
 * FIRE_MAIN/FIRE_SECONDARY/BRAKES slots -- mouse-button bitmasks, not
 * keyboard scancodes -- so it is the MOUSE row, not a second keyboard row;
 * the master export's "KeyboardAlt" label was a mis-attribution. */
/* (input_binding_table: game/config.h.) */

/* 0x6032E0: joystick row (button bitmasks + POV bitmasks). */
input_binding_table game_DefaultBindings_Joystick_6032E0 = {
    0u, 128u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 8u, 512u, 256u, 4u, 1u, 2u, 32u, 64u,
    16u, 0u, 0u, 0u, 0u, 32768u, 8192u, 4096u, 16384u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u
};

/* 0x603328: mouse row (button bitmasks -- left=1/FIRE_MAIN, right=2/
 * FIRE_SECONDARY, middle=4/BRAKES). */
input_binding_table game_DefaultBindings_Mouse_603328 = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 1u, 2u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u
};

/* 0x603370: primary keyboard row (WASD thrust/brake, numpad yaw/pitch,
 * space/LAlt fire, ESC = KEYFN_PAUSE). */
input_binding_table game_DefaultBindings_Keyboard_603370 = {
    1u, 41u, 44u, 15u, 60u, 59u, 61u, 0u, 0u, 31u, 30u, 32u, 17u, 57u, 56u,
    45u, 18u, 33u, 75u, 77u, 80u, 72u, 0u, 0u, 0u, 0u, 211u, 209u, 199u, 207u,
    62u, 63u, 64u, 66u
};

/* 0x6033B8: secondary keyboard row (arrow-key yaw/pitch alternate). */
input_binding_table game_DefaultBindings_Keyboard2_6033B8 = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 82u, 184u, 0u, 0u, 0u,
    203u, 205u, 208u, 200u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u
};

/* 0x603400: tertiary keyboard row (IJKL yaw/pitch alternate). */
input_binding_table game_DefaultBindings_Keyboard3_603400 = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 29u, 156u, 0u, 0u, 0u,
    36u, 38u, 37u, 23u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u
};

input_binding_table *game_DefaultInputBindings_603490[6] = {   /* 0x603490 */
    &game_DefaultBindings_Joystick_6032E0,
    &game_DefaultBindings_Mouse_603328,
    &game_DefaultBindings_Keyboard_603370,
    &game_DefaultBindings_Keyboard2_6033B8,
    &game_DefaultBindings_Keyboard3_603400,
    NULL,
};
