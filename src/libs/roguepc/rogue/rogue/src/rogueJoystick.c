/**
 * @file rogueJoystick.c
 * @brief Rogue joystick module -- the JOYSTICK=rogue service, the per-frame
 *        poll of the preferred DirectInput joystick and the axis reader.
 *
 * Faithful 1:1 port of rogueJoystick.c (Factor 5 / LucasArts). The module
 * block is 0x4E8350..0x4E8915. It registers LECMODULE=rogue_joystick and
 * JOYSTICK=rogue (GetState, three empty slots, WaitButton); the per-frame
 * rogueJoystick_Update_4E83D2 copies the preferred device's axes (raw / 8),
 * hat and button word into the module's globals, and
 * rogueJoystick_GetAxes_4E8885 hands them to the frame loop.
 *
 * The original's Shutdown unregisters "JOYSTICK=insane" and
 * "LECMODULE=insane_joystick", not the "rogue" names registered by Init, so
 * the rogue entries stay registered. Reproduced verbatim.
 */

#include "rogue/input.h"

#include <lecshare/types.h>

/* controller_DemoState_64AEC0.preferredJoystick, controller_GetPovDirectionBits_46893F */
#include "controller/controller.h"

/* ------------------------------------------------------------------ */
/*  Service-name constants (binary .rdata).                            */
/* ------------------------------------------------------------------ */

static char LECMODULE_ROGUE_JOYSTICK_609E5C[]  = "LECMODULE=rogue_joystick";
static char JOYSTICK_ROGUE_609E78[]            = "JOYSTICK=rogue";
static char JOYSTICK_INSANE_609E88[]           = "JOYSTICK=insane";
static char LECMODULE_INSANE_JOYSTICK_609E98[] = "LECMODULE=insane_joystick";

/* ------------------------------------------------------------------ */
/*  Cross-lib state (resolved at the final exe link -- input.lib is     */
/*  not on rogue.lib's include path).                                  */
/* ------------------------------------------------------------------ */

/* di_joystick_state (typelib 499) -- per-device DirectInput poll output.
 * input_JoystickStates_7048C0[4] is owned by input.lib (input_game_state.c);
 * resolved at the final exe link. */
struct di_joystick_state {
    int          buttons;
    short        axisX;
    short        axisY;
    short        axisZ;
    short        axisRx;
    short        axisRy;
    short        axisRz;
    short        axisMask;
    short        pov[4];
    short        active;
};
_Static_assert(sizeof(struct di_joystick_state) == 28, "di_joystick_state must be 28 bytes");

extern struct di_joystick_state input_JoystickStates_7048C0[4];

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct lec_share *rogueJoystick_Share_657CDC;
void             *rogueJoystick_Config_657D04;

/* Current values of the preferred joystick (axes are the raw value / 8). */
int rogueJoystick_JoystickX_657CE0;
int rogueJoystick_JoystickY_657CE4;
int rogueJoystick_JoystickZ_657CE8;
int rogueJoystick_JoystickRx_657CC8;
int rogueJoystick_JoystickRy_657CD4;
int rogueJoystick_JoystickRz_657CEC;
/* Button word of the device. */
int rogueJoystick_JoystickButtons_657D00;
/* POV hat in centidegrees (0..35999), 0xFFFF when centred. */
int rogueJoystick_JoystickPov_657CD0;

/* The axes as they were before the last Update. */
int rogueJoystick_PrevX_657CF4;
int rogueJoystick_PrevY_657CF8;
int rogueJoystick_PrevZ_657CF0;
int rogueJoystick_PrevRx_657CD8;
int rogueJoystick_PrevRy_657CCC;
int rogueJoystick_PrevRz_657D08;

struct di_joystick_state *rogueJoystick_StatePtr_657CFC;
int rogueJoystick_RefCount_657D0C;

/* ------------------------------------------------------------------ */
/*  JOYSTICK=rogue service slots.                                      */
/* ------------------------------------------------------------------ */

/** @brief Service slot 0 of JOYSTICK=rogue: the current X, Y and button word. */
static int __cdecl rogueJoystick_GetState_4E884C(int *outX, int *outY, int *outButtons)
{
    if ( outX )
        *outX = rogueJoystick_JoystickX_657CE0;
    if ( outY )
        *outY = rogueJoystick_JoystickY_657CE4;
    if ( outButtons )
        *outButtons = rogueJoystick_JoystickButtons_657D00;
    return 0;
}

/* Original: rogueJoystick_Noop1_4E8800 (rogueJoystick.c @ 0x4E8800) -- no-op
 * slot of the JOYSTICK=rogue vtable; empty in the binary. */
static void __cdecl rogueJoystick_Noop1_4E8800(void)
{
    /* no-op in the binary */
}

/* Original: rogueJoystick_Noop2_4E8805 (rogueJoystick.c @ 0x4E8805) -- vtable
 * slot reporting success without doing any work. */
static int __cdecl rogueJoystick_Noop2_4E8805(void)
{
    return 1;
}

/* Original: rogueJoystick_Noop3_4E880F (rogueJoystick.c @ 0x4E880F) -- no-op
 * slot of the JOYSTICK=rogue vtable; empty in the binary. */
static void __cdecl rogueJoystick_Noop3_4E880F(void)
{
    /* no-op in the binary */
}

/** @brief Spins on GetState until the button word is non-zero (press) or zero (release). */
static int __cdecl rogueJoystick_WaitButton_4E8814(int waitForPress)
{
    int result;
    int outY;
    int outX;
    int outButtons;

    do
    {
        do
            result = rogueJoystick_GetState_4E884C(&outX, &outY, &outButtons);
        while ( outButtons && !waitForPress );
    }
    while ( !outButtons && waitForPress );
    return result;
}

/* ------------------------------------------------------------------ */
/*  Ref-counted lifecycle leaves.                                     */
/* ------------------------------------------------------------------ */

/* Original: rogueJoystick_Init_4E87C7 (rogueJoystick.c @ 0x4E87C7) -- caches
 * the shared DirectInput joystick-state array on first init; ref-counted. */
static int rogueJoystick_Init_4E87C7(void)
{
    if ( !rogueJoystick_RefCount_657D0C )
        rogueJoystick_StatePtr_657CFC = input_JoystickStates_7048C0;
    ++rogueJoystick_RefCount_657D0C;
    return 0;
}

/* Original: rogueJoystick_Deinit_4E87EE (rogueJoystick.c @ 0x4E87EE) --
 * decrements the ref count. */
static int rogueJoystick_Deinit_4E87EE(void)
{
    return --rogueJoystick_RefCount_657D0C;
}

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable rogue_joystick_ModuleVtable_609E38 =
{
    &rogueJoystick_InitJoystickModule_4E8350,
    &rogueJoystick_Shutdown_4E8398,
    &rogueJoystick_Startup_4E83BE,
    &rogueJoystick_Cleanup_4E83C8
};

struct rogueJoystick_vtable rogue_joystick_JoystickVtable_609E48 =
{
    &rogueJoystick_GetState_4E884C,
    &rogueJoystick_Noop1_4E8800,
    &rogueJoystick_Noop2_4E8805,
    &rogueJoystick_Noop3_4E880F,
    &rogueJoystick_WaitButton_4E8814
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

/* Original: rogueJoystick_InitJoystickModule_4E8350 (rogueJoystick.c @ 0x4E8350) */
int __cdecl rogueJoystick_InitJoystickModule_4E8350(struct lec_share *share, void *param)
{
    rogueJoystick_Share_657CDC = share;
    rogueJoystick_Config_657D04 = param;
    share->RegisterService_50BB16(LECMODULE_ROGUE_JOYSTICK_609E5C, &rogue_joystick_ModuleVtable_609E38);
    rogueJoystick_Share_657CDC->RegisterService_50BB16(JOYSTICK_ROGUE_609E78, &rogue_joystick_JoystickVtable_609E48);
    return 0;
}

/* Original: rogueJoystick_Shutdown_4E8398 (rogueJoystick.c @ 0x4E8398) */
int rogueJoystick_Shutdown_4E8398(void)
{
    rogueJoystick_Share_657CDC->UnregisterService_50BBDE(JOYSTICK_INSANE_609E88);
    return rogueJoystick_Share_657CDC->UnregisterService_50BBDE(LECMODULE_INSANE_JOYSTICK_609E98);
}

/* Original: rogueJoystick_Startup_4E83BE (rogueJoystick.c @ 0x4E83BE) */
int rogueJoystick_Startup_4E83BE(void)
{
    return rogueJoystick_Init_4E87C7();
}

/* Original: rogueJoystick_Cleanup_4E83C8 (rogueJoystick.c @ 0x4E83C8) */
int rogueJoystick_Cleanup_4E83C8(void)
{
    return rogueJoystick_Deinit_4E87EE();
}

int rogueJoystick_Update_4E83D2(void)
{
    int deltaRz;
    int deltaRy;
    int deltaRx;
    int deltaZ;
    int deltaY;
    int deltaX;
    int changed;
    unsigned char pref;

    changed = 0;
    rogueJoystick_PrevX_657CF4 = rogueJoystick_JoystickX_657CE0;
    rogueJoystick_PrevY_657CF8 = rogueJoystick_JoystickY_657CE4;
    rogueJoystick_PrevZ_657CF0 = rogueJoystick_JoystickZ_657CE8;
    rogueJoystick_PrevRx_657CD8 = rogueJoystick_JoystickRx_657CC8;
    rogueJoystick_PrevRy_657CCC = rogueJoystick_JoystickRy_657CD4;
    rogueJoystick_PrevRz_657D08 = rogueJoystick_JoystickRz_657CEC;
    pref = controller_DemoState_64AEC0.preferredJoystick;
    if ( (unsigned char)rogueJoystick_StatePtr_657CFC[pref].active == 1 )
    {
        rogueJoystick_JoystickX_657CE0 = (rogueJoystick_StatePtr_657CFC[pref].axisMask & 1) != 0
                                       ? rogueJoystick_StatePtr_657CFC[pref].axisX / 8
                                       : 0;
        rogueJoystick_JoystickY_657CE4 = (rogueJoystick_StatePtr_657CFC[pref].axisMask & 2) != 0
                                       ? rogueJoystick_StatePtr_657CFC[pref].axisY / 8
                                       : 0;
        rogueJoystick_JoystickZ_657CE8 = (rogueJoystick_StatePtr_657CFC[pref].axisMask & 4) != 0
                                       ? rogueJoystick_StatePtr_657CFC[pref].axisZ / 8
                                       : 0;
        rogueJoystick_JoystickRx_657CC8 = (rogueJoystick_StatePtr_657CFC[pref].axisMask & 8) != 0
                                        ? rogueJoystick_StatePtr_657CFC[pref].axisRx / 8
                                        : 0;
        rogueJoystick_JoystickRy_657CD4 = (rogueJoystick_StatePtr_657CFC[pref].axisMask & 0x10) != 0
                                        ? rogueJoystick_StatePtr_657CFC[pref].axisRy / 8
                                        : 0;
        rogueJoystick_JoystickRz_657CEC = (rogueJoystick_StatePtr_657CFC[pref].axisMask & 0x20) != 0
                                        ? rogueJoystick_StatePtr_657CFC[pref].axisRz / 8
                                        : 0;
        rogueJoystick_JoystickPov_657CD0 = (unsigned short)rogueJoystick_StatePtr_657CFC[pref].pov[0];
        rogueJoystick_JoystickButtons_657D00 = rogueJoystick_StatePtr_657CFC[pref].buttons;
        deltaX = rogueJoystick_JoystickX_657CE0 - rogueJoystick_PrevX_657CF4 >= 0
           ? rogueJoystick_JoystickX_657CE0 - rogueJoystick_PrevX_657CF4
           : rogueJoystick_PrevX_657CF4 - rogueJoystick_JoystickX_657CE0;
        if ( deltaX > 20 )
            return 1;
        deltaY = rogueJoystick_JoystickY_657CE4 - rogueJoystick_PrevY_657CF8 >= 0
           ? rogueJoystick_JoystickY_657CE4 - rogueJoystick_PrevY_657CF8
           : rogueJoystick_PrevY_657CF8 - rogueJoystick_JoystickY_657CE4;
        if ( deltaY > 20 )
            return 1;
        deltaZ = rogueJoystick_JoystickZ_657CE8 - rogueJoystick_PrevZ_657CF0 >= 0
           ? rogueJoystick_JoystickZ_657CE8 - rogueJoystick_PrevZ_657CF0
           : rogueJoystick_PrevZ_657CF0 - rogueJoystick_JoystickZ_657CE8;
        if ( deltaZ > 20 )
            return 1;
        deltaRx = rogueJoystick_JoystickRx_657CC8 - rogueJoystick_PrevRx_657CD8 >= 0
           ? rogueJoystick_JoystickRx_657CC8 - rogueJoystick_PrevRx_657CD8
           : rogueJoystick_PrevRx_657CD8 - rogueJoystick_JoystickRx_657CC8;
        if ( deltaRx > 20 )
            return 1;
        deltaRy = rogueJoystick_JoystickRy_657CD4 - rogueJoystick_PrevRy_657CCC >= 0
           ? rogueJoystick_JoystickRy_657CD4 - rogueJoystick_PrevRy_657CCC
           : rogueJoystick_PrevRy_657CCC - rogueJoystick_JoystickRy_657CD4;
        if ( deltaRy > 20 )
            return 1;
        deltaRz = rogueJoystick_JoystickRz_657CEC - rogueJoystick_PrevRz_657D08 >= 0
           ? rogueJoystick_JoystickRz_657CEC - rogueJoystick_PrevRz_657D08
           : rogueJoystick_PrevRz_657D08 - rogueJoystick_JoystickRz_657CEC;
        if ( deltaRz > 20 || rogueJoystick_JoystickButtons_657D00 || rogueJoystick_JoystickPov_657CD0 != 0xFFFF )
            return 1;
    }
    return changed;
}

int __cdecl rogueJoystick_GetAxes_4E8885(
        int *outX,
        int *outY,
        int *outZ,
        int *outRx,
        int *outRy,
        int *outRz,
        int *outHatBits,
        int *outButtons)
{
    if ( outX )
        *outX = rogueJoystick_JoystickX_657CE0;
    if ( outY )
        *outY = rogueJoystick_JoystickY_657CE4;
    if ( outZ )
        *outZ = rogueJoystick_JoystickZ_657CE8;
    if ( outX )
        *outRx = rogueJoystick_JoystickRx_657CC8;
    if ( outY )
        *outRy = rogueJoystick_JoystickRy_657CD4;
    if ( outZ )
        *outRz = rogueJoystick_JoystickRz_657CEC;
    if ( outHatBits )
        *outHatBits = controller_GetPovDirectionBits_46893F();
    if ( outButtons )
        *outButtons = rogueJoystick_JoystickButtons_657D00;
    return 0;
}

int __cdecl rogueJoystick_sub_4E8391(void)
{
    return 0;
}
