#pragma once

/**
 * @file pcCifr_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        pcCifr.lib translation unit.
 *
 * pcCifr.lib is the PC force-feedback / cinematic-effect (CIFR) system. It
 * drives the joystick force-feedback device over DirectInput (the I-Force /
 * Immersion effect-project API `IF*`) and mirrors the per-effect ramp back
 * into the joystick axis output. It uses:
 *
 *   - DirectInput (dinput.h, DIRECTINPUT_VERSION 0x0500 -- 52-byte DIEFFECT,
 *     20-byte DIENVELOPE, matching the shipping binary) for the effect
 *     descriptor + device / effect COM interfaces.
 *   - gsys.lib (strictly-lower foundation) for the type-specific param buffer
 *     allocator; pulled in via a ProjectReference + gsys/memory.h.
 *
 * Every other callee -- the I-Force project entry points (IFLoadProjectFile,
 * IFCreateEffects, IFReleaseEffects, IFReleaseProject; DLL imports of the
 * Immersion runtime, satisfied by the no-op placeholders in iforce.lib),
 * the CRT helpers (CRT helpers == real libc), and the state
 * globals owned by input.lib / controller.lib / game.lib / app.lib -- is
 * declared @c extern here (or as an inline shim) and resolves at the final
 * EXE link. No ProjectReference is taken toward those same/higher-layer libs
 * (avoids graph cycles).
 *
 * None of this is part of the public API; keep it out of include/pcCifr/.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\PC_force\PC_cifr.c.
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>

#include "pcCifr/pcCifr.h"

#include "gsys/memory.h"    /* gsys_Malloc_5846F0, gsys_free_584960 */
#include "controller/controller.h" /* controller_DeviceRampState_7068C0, controller_DemoState_64AEC0 */

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Truncating double-to-int32 (matches the binary __ftol helper). */

/* ================================================================== */
/*  Assertion string constants (empty log-message tokens)             */
/* ================================================================== */

extern char PC_CIFR_C_608ED4[];
extern char SIZE_GT_ZERO_608F08[];
extern char PC_CIFR_C_608F14[];
extern char DWSIZE_GT_0_608F48[];

/** @brief gsys.lib: report a failed assertion (the original _assert continues). */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/* ================================================================== */
/*  Cross-module data globals (owned by other modules; resolved       */
/*  at the final EXE link -- declared extern, never defined here)     */
/* ================================================================== */

/* input.lib force-feedback global lock byte (0x7ACFA8). */
extern char input_FFLocked_7ACFA8;

/* game.lib option / FF-gating flag word (0x704240). */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/* ------------------------------------------------------------------ */
/*  Cross-module struct mirrors (layout-faithful; not owned here)      */
/* ------------------------------------------------------------------ */

/**
 * @brief DirectInput joystick poll output (subset touched here: axisX/axisY).
 *        Original: di_joystick_state (struct 499's poll target, 0x7048C0).
 *        Owned by input.lib.
 */
struct di_joystick_state
{
    int     buttons;
    int16_t axisX;
    int16_t axisY;
    int16_t axisZ;
    int16_t axisRx;
    int16_t axisRy;
    int16_t axisRz;
    int16_t axisMask;
    int16_t pov[4];
    int16_t active;
};
_Static_assert(sizeof(struct di_joystick_state) == 28, "di_joystick_state must be 28 bytes");

extern struct di_joystick_state input_JoystickStates_7048C0[4];

/**
 * @brief Per-device force-feedback binding (only inputDevice / forceDevice
 *        touched here). Original: di_joystick_data. Owned by
 *        input.lib (0x7ACFAC). The remaining fields are opaque padding to
 *        preserve the 0x4774-byte stride so [0] indexing is layout-correct.
 */
struct di_joystick_data
{
    IDirectInputDeviceA  *inputDevice;   /* +0x00 */
    IDirectInputDevice2A *forceDevice;   /* +0x04 */
    uint8_t               _opaque[0x476C]; /* deviceInfo + caps + ffState + tail */
};
_Static_assert(sizeof(struct di_joystick_data) == 18292, "di_joystick_data must be 18292 bytes");

extern struct di_joystick_data di_JoystickData_7ACFAC[4];

/* controller_DeviceRampState_7068C0 and controller_DemoState_64AEC0:
 * controller/controller.h. */

/**
 * @brief Command-line / config state (only idfEnabled touched here).
 *        Original: app_cmdline_config. Owned by app.lib
 *        (0x5F8870).
 */
struct app_cmdline_config
{
    int     lodSwitchLevel;          /* +0x00 */
    uint8_t idfEnabled;              /* +0x04 */
    char    pad_5[3];                /* +0x05 */
    uint8_t showFrontend;            /* +0x08 */
    char    pad_9[3];                /* +0x09 */
    uint8_t crapEnabled;             /* +0x0C */
    char    pad_D[3];                /* +0x0D */
    int     opkgType;                /* +0x10 */
    int     soundLevel;              /* +0x14 */
    int     frequencyLevel;          /* +0x18 */
    int     d3dDeviceIndex;          /* +0x1C */
    uint8_t d3dFirstRun;             /* +0x20 */
    uint8_t pad_21[3];               /* +0x21 */
    int     field_24;                /* +0x24 */
};
_Static_assert(sizeof(struct app_cmdline_config) == 40, "app_cmdline_config must be 40 bytes");
_Static_assert(offsetof(struct app_cmdline_config, d3dFirstRun) == 0x20, "d3dFirstRun must be at +0x20");

extern struct app_cmdline_config app_CmdLineConfig_5F8870;

/* ================================================================== */
/*  I-Force effect-project entry points (Immersion DLL imports;       */
/*  no-op placeholders in iforce.lib, resolved at final EXE link).    */
/* ================================================================== */

int __stdcall IFLoadProjectFile(const char *path, IDirectInputDevice2A *device);
int __stdcall IFCreateEffects(void *projectHandle, const char *effectName, void *slot);
int __stdcall IFReleaseEffects(int projectHandle, IDirectInputEffect **effects);
int __stdcall IFReleaseProject(void *projectHandle);

/* ================================================================== */
/*  Resource-path constant (BUNDLE.003 project file; defined in       */
/*  pcCifr_globals.c).                                                */
/* ================================================================== */

extern char BUNDLE_003_PATH_609210[];

#ifdef __cplusplus
}
#endif
