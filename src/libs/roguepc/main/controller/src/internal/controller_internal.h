/**
 * @file controller_internal.h
 * @brief Internal declarations for controller.c: externs of globals and
 *        functions owned by other libraries, the assert hook, x87 compare
 *        helpers and the craft-slot layout this module writes.
 *
 * controller.lib sits low in the library graph. Globals and functions of
 * higher-layer libraries (game, loadsave, mission, craft, pcCifr) are
 * declared here as plain externs and resolve at the final application link.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>   /* offsetof */

#include "controller/controller.h"
#include "input/game_state.h"   /* input_JoystickStates_7048C0, game_MouseState_7041F0, game_KeyboardState_704980 */
#include "input/types.h"        /* struct input_device_info, struct di_joystick_state */
#include "gsys/log.h"           /* gsys_ReportFatalAssert */
#include "data/data.h"          /* data_LoadRawDataDefault_469116 */
#include "game/settings.h"   /* game_Volumes_704250 */
#include "craft/craft.h"         /* struct craft_state, craft_ForceFatalDestroy_4143FF */

/* ------------------------------------------------------------------ */
/*  Assert hook and x87 compare helpers                                */
/* ------------------------------------------------------------------ */

/*
 * Original _assert(msg, file, line). Every use sits inside an if of the
 * original condition, with the original message, file and line.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/*
 * x87 compares. The original compares with fcom/fcomp, fnstsw ax and
 * test ah,<mask>. An unordered result (a NaN operand) sets C3, C2 and C0, so
 * a branch on C0 (mask 01h) or on C3 (mask 40h) is also taken for NaN, while
 * the plain C relational operators are false for NaN. Operands are evaluated
 * more than once: pass plain values, never a call.
 */
/** test ah,01h branch taken: a < b or unordered. */
#define CONTROLLER_X87_LT_OR_UNORD(a, b)   (!((a) >= (b)))
/** test ah,41h branch taken: a <= b or unordered. */
#define CONTROLLER_X87_LE_OR_UNORD(a, b)   (!((a) > (b)))
/** test ah,40h branch taken: a == b or unordered. */
#define CONTROLLER_X87_EQ_OR_UNORD(a, b)   (!((a) < (b) || (a) > (b)))

/* Assert message and source-file strings of the original (.rdata). */
extern const char CONTROLLER_C_5F80DC[];
extern const char CURRENT_DEMO_DATA_NEQ_NULL_5F810C[];
extern const char CONTROLLER_C_5F8128[];
extern const char ZERO_LTEQ_PLAYER_5F8158[];
extern const char CONTROLLER_C_5F8164[];
extern const char ZERO_LTEQ_SET_5F8194[];
extern const char CONTROLLER_C_5F81A0[];
extern const char SET_LT_MAX_CONTROL_SETS_5F81D0[];
extern const char CONTROLLER_C_5F81E8[];
extern const char ZERO_LTEQ_PLAYER_5F8218[];
extern const char CONTROLLER_C_5F8224[];
extern const char PLAYER_LT_MAX_PLAYERS_5F8254[];
extern const char CONTROLLER_C_5F826C[];
extern const char BUTTON_AND_0XFFFF_NEQ_ZERO_5F829C[];
extern const char CONTROLLER_C_5F82C4[];
extern const char GUIDSTRLEN_5F82F4[];

/* ------------------------------------------------------------------ */
/*  input.lib                                                          */
/* ------------------------------------------------------------------ */

/* Unsigned byte joystick count (0..4). */
extern uint8_t                  di_JoystickCount_7ACFA9;     /* input_device.c   */
extern struct input_device_info input_DeviceInfo_704280;     /* input_device.c   */
/* Returns &di_JoystickData_7ACFAC[index].deviceInfo.guidInstance, or NULL
 * for index >= di_JoystickCount_7ACFA9. The joystick record type is private
 * to input.lib, so the address is taken through this accessor. */
extern const GUID *input_GetJoystickGuidInstance_585320(unsigned index);

/* ------------------------------------------------------------------ */
/*  game.lib / loadsave globals + helpers (resolve at app link)         */
/* ------------------------------------------------------------------ */

#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern int16_t  game_AssetVariant_704FE0; /* 0x704FE0, game_thread.c */
extern int16_t  game_opkgType_704FF4;     /* 0x704FF4 */

/* Owned by mission.lib (mission_globals.c); 4 bytes at 0x704D28. */
extern int mission_PauseFlag_704D28; /* 0x704D28 */

/* Owned by mission.lib (mission_globals.c). */
extern int32_t mission_ModeFlags_704D38; /* 0x704D38 */

void game_InitAudio_43BD11(void);

/* ------------------------------------------------------------------ */
/*  Craft slot written by this module                                  */
/* ------------------------------------------------------------------ */

/*
 * Layout of the per-player craft slot at 0x704D40 as far as this module
 * touches it: cv.field_294 / cv.field_298 (cv starts at +0x04). The total is
 * 0x2A0 bytes; game_AssetVariant_704FE0 follows at 0x704D40 + 0x2A0.
 */
struct controller_protem_viewport_state {
    unsigned char                        deviceActive;       /* +0x00 */
    unsigned char                        pad_001;            /* +0x01 */
    unsigned short                       playerCraftMsgId; /* +0x02 */
    struct craft_state                   cv;                 /* +0x04 */
};

_Static_assert(offsetof(struct controller_protem_viewport_state, cv) == 4,
               "viewport_controller_state.cv must be at +0x04 (cv_704D44 = 0x704D40 + 4)");
_Static_assert(sizeof(struct controller_protem_viewport_state) == 0x2A0,
               "viewport_controller_state must be 672 bytes (0x704D40 .. 0x704FE0)");

/* Defined by world.lib (world_globals.c); this is controller's own layout view of it. */
extern struct controller_protem_viewport_state world_CraftSlots_704D40[1];

/* pcCifr.lib (pcCifr.c): force-feedback axis ramp step. */
void __cdecl pcCifr_ApplyAxisRamp_4DE6DE(char rampFlags, int effectId);

#ifdef __cplusplus
}
#endif
