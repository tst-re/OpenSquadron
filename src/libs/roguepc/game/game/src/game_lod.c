/**
 * @file game_lod.c
 * @brief Framerate-driven LOD distance adjustment, the developer hotkeys
 *        (F12 screenshot, Ctrl+J joystick, Ctrl+M mouse), the CPU-speed
 *        quality auto-detection and its colour-depth probe.
 *
 * Original object file starting at 0x474DE0 (source file name unknown).
 */

#include <math.h>       /* islessgreater */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>     /* memcpy, strcat */

#include "boot/app_state.h"     /* app_CmdLineConfig_5F8870 */
#include "controller/controller.h" /* controller_DeviceConfig_5F7FC8 */
#include "hal/types.h"          /* struct hal_tex_info, hal_pixel_format_info */
#include "hal/debug_font.h"     /* hal_DrawDebugString_56F5C0 */
#include "gsys/memory.h"        /* gsys_Malloc_5846F0 */
#include "hal/material.h"       /* hal_CreateMaterial_5698B0, hal_FreeMaterial_5697E0 */
#include "hal/texture.h"        /* hal_GetTexturePixelFormat_569E30 */
#include "input/game_state.h"   /* game_KeyboardState_704980, struct input_keyboard_state */
#include "snd/snd_songpage.h"   /* snd_KeyOnPageLocked_58EE59 */
#include "game/settings.h"      /* game_Volumes_704250, GAME_VOLUME_SFX */
#include "game/game_mission_infra.h"

/* ------------------------------------------------------------------ */
/*  Cross-module edges (resolved at the final EXE link).               */
/* ------------------------------------------------------------------ */

extern char __cdecl app_SetLODLevel_4752AD(int level);
extern uint16_t app_GetXResolution_46CA7A(void);
extern uint16_t app_GetYResolution_46CA85(void);
extern char app_AllFxForced_704CD4;   /* "-a all FX" byte latch (0x704CD4) */
extern char app_OpkgSeen_704CD5;      /* "-o OPKG seen" byte latch (0x704CD5) */
extern void __cdecl world_SetLODDistancePair_4D8A8C(float dist0, float dist1);
extern void backdrop_WriteScreenshotBmp_426D20(const char *name);
extern unsigned char game_LowFxMode_64AF0C;   /* 0x64AF0C (game_thread.c) */

/* ------------------------------------------------------------------ */
/*  Data.                                                              */
/* ------------------------------------------------------------------ */

/** @brief LOD near distance. Original: 0x5F9928. */
float game_LodNearDistance_5F9928 = 16.0f;
/** @brief LOD far distance. Original: 0x5F992C. */
float game_LodFarDistance_5F992C = 24.0f;
/** @brief Keyboard state read by the screenshot poll (= &game_KeyboardState_704980). Original: 0x5F9930. */
struct input_keyboard_state *game_ScreenshotKeyboardState_5F9930 =
    (struct input_keyboard_state *)game_KeyboardState_704980;
/** @brief Keyboard state read by the dev-hotkey poll (= &game_KeyboardState_704980). Original: 0x5F9934. */
struct input_keyboard_state *game_KeyboardState_5F9934 =
    (struct input_keyboard_state *)game_KeyboardState_704980;
/** @brief Set until the dev-hotkey poll has cached the screen size. Original: 0x5F9938. */
uint8_t game_DevAspectCacheDirty_5F9938 = 1;

/** Original: SNAP (0x5F99D4) -- screenshot file name prefix. */
static const char SNAP_5F99D4[] = "snap_";
/** Original: 0x5F99DC. */
char JOYSTICK_ENABLED_5F99DC[]  = "Joystick ENABLED\n";
/** Original: 0x5F99F0. */
char JOYSTICK_DISABLED_5F99F0[] = "Joystick DISABLED\n";
/** Original: 0x5F9A24 -- texture name of the colour-depth probe. */
static const char TEMPMAT_5F9A24[] = "tempmat";
/** Original: 0x5F9A04. */
char MOUSE_ENABLED_5F9A04[]     = "Mouse ENABLED\n";
/** Original: 0x5F9A14. */
char MOUSE_DISABLED_5F9A14[]    = "Mouse DISABLED\n";

/** @brief Dev-hotkey message text (strcat, emptied only when drawn). Original: 0x64B7A0. */
char    game_DevMsgBuffer_64B7A0[256];
/** @brief Cached screen width. Original: 0x64B8A0. */
int     game_DevScreenWidth_64B8A0;
/** @brief Cached screen aspect (width / height). Original: 0x64B8A4. */
float   game_DevScreenAspect_64B8A4;
/** @brief LOD near distance before the last adjustment. Original: 0x64B8A8. */
float   game_LodNearDistancePrev_64B8A8;
/** @brief LOD far distance before the last adjustment. Original: 0x64B8AC. */
float   game_LodFarDistancePrev_64B8AC;
/** @brief Cached screen height. Original: 0x64B8B0. */
int     game_DevScreenHeight_64B8B0;
/** @brief Screenshot debounce flag. Original: 0x64B9B8. */
uint8_t game_ScreenshotDebounce_64B9B8;
/** @brief Dev-hotkey latch (set while a toggle combination is held). Original: 0x64B9BC. */
uint8_t game_DevHotkeyLatch_64B9BC;

/* ------------------------------------------------------------------ */
/*  Functions (address order).                                         */
/* ------------------------------------------------------------------ */

char __cdecl game_DrawDebugString_474DE0(const char *str)
{
    return hal_DrawDebugString_56F5C0(str);
}

bool __cdecl game_AdjustLODForFramerate_474DED(float frameTime)
{
    float fps;

    fps = 1.0f / frameTime;
    memcpy(&game_LodNearDistancePrev_64B8A8, &game_LodNearDistance_5F9928, sizeof(float));
    memcpy(&game_LodFarDistancePrev_64B8AC, &game_LodFarDistance_5F992C, sizeof(float));
    if ( fps >= 15.0f )
    {
        if ( fps > 20.0f )
        {
            if ( !(game_LodNearDistance_5F9928 >= 16.0) )
                game_LodNearDistance_5F9928 = (float)(game_LodNearDistance_5F9928 + 0.1);
            if ( !(game_LodFarDistance_5F992C >= game_LodNearDistance_5F9928) )
            {
                memcpy(&game_LodFarDistance_5F992C, &game_LodNearDistance_5F9928, sizeof(float));
            }
            else if ( !(game_LodFarDistance_5F992C >= 24.0) )
            {
                game_LodFarDistance_5F992C = game_LodFarDistance_5F992C + 0.1f;
            }
        }
    }
    else if ( game_LodFarDistance_5F992C > 16.0 )
    {
        game_LodFarDistance_5F992C = (float)(game_LodFarDistance_5F992C - 0.2);
    }
    else if ( game_LodFarDistance_5F992C > game_LodNearDistance_5F9928 )
    {
        game_LodFarDistance_5F992C = (float)(game_LodFarDistance_5F992C - 0.1);
    }
    else
    {
        memcpy(&game_LodFarDistance_5F992C, &game_LodNearDistance_5F9928, sizeof(float));
        if ( game_LodNearDistance_5F9928 > 14.8 )
        {
            game_LodNearDistance_5F9928 = (float)(game_LodNearDistance_5F9928 - 0.1);
        }
        else
        {
            const uint32_t clampBits = 0x416CCCCDu;   /* 14.8f */
            memcpy(&game_LodNearDistance_5F9928, &clampBits, sizeof(float));
        }
        if ( !(game_LodFarDistance_5F992C >= game_LodNearDistance_5F9928) )
            memcpy(&game_LodFarDistance_5F992C, &game_LodNearDistance_5F9928, sizeof(float));
    }
    world_SetLODDistancePair_4D8A8C(game_LodNearDistance_5F9928, game_LodFarDistance_5F992C);
    return islessgreater(game_LodNearDistancePrev_64B8A8, game_LodNearDistance_5F9928)
        || islessgreater(game_LodFarDistancePrev_64B8AC, game_LodFarDistance_5F992C);
}

void __cdecl game_PollScreenshotKey_475037(void)
{
    if ( game_ScreenshotKeyboardState_5F9930->active == 1
      && game_ScreenshotKeyboardState_5F9930->buttons[0x58]
      && !game_ScreenshotDebounce_64B9B8 )
    {
        backdrop_WriteScreenshotBmp_426D20(SNAP_5F99D4);
        game_ScreenshotDebounce_64B9B8 = 1;
    }
    else
    {
        game_ScreenshotDebounce_64B9B8 = 0;
    }
}

void __cdecl game_PollDevHotkeys_475082(void)
{
    if ( game_DevAspectCacheDirty_5F9938 )
    {
        game_DevScreenWidth_64B8A0 = app_GetXResolution_46CA7A();
        game_DevScreenHeight_64B8B0 = app_GetYResolution_46CA85();
        game_DevScreenAspect_64B8A4 = (float)((double)game_DevScreenWidth_64B8A0 / (double)game_DevScreenHeight_64B8B0);
        game_DevAspectCacheDirty_5F9938 = 0;
    }
    if ( game_KeyboardState_5F9934->active != 1 )
        goto latch_clear;
    if ( game_KeyboardState_5F9934->buttons[0x58] )
        game_PollScreenshotKey_475037();
    if ( !game_KeyboardState_5F9934->buttons[0x1D] && !game_KeyboardState_5F9934->buttons[0x9D] )
        goto latch_clear;
    if ( game_KeyboardState_5F9934->buttons[0x24] )
    {
        if ( !game_DevHotkeyLatch_64B9BC )
        {
            game_KeyboardState_5F9934->buttons[0x24] = 0;
            game_KeyboardState_5F9934->buttons[0x9D] = 0;
            game_KeyboardState_5F9934->buttons[0x1D] = 0;
            controller_DeviceConfig_5F7FC8.joystickEnabled = controller_DeviceConfig_5F7FC8.joystickEnabled == 0;
            game_DevHotkeyLatch_64B9BC = 1;
            if ( controller_DeviceConfig_5F7FC8.joystickEnabled )
            {
                strcat(game_DevMsgBuffer_64B7A0, JOYSTICK_ENABLED_5F99DC);
                snd_KeyOnPageLocked_58EE59(0x42, (char)game_Volumes_704250[GAME_VOLUME_SFX], 0x40u);
            }
            else
            {
                strcat(game_DevMsgBuffer_64B7A0, JOYSTICK_DISABLED_5F99F0);
                snd_KeyOnPageLocked_58EE59(0x7C, (char)game_Volumes_704250[GAME_VOLUME_SFX], 0x40u);
            }
        }
        goto latch_check;
    }
    if ( !game_KeyboardState_5F9934->buttons[0x32] )
    {
latch_clear:
        game_DevHotkeyLatch_64B9BC = 0;
        goto latch_check;
    }
    if ( !game_DevHotkeyLatch_64B9BC )
    {
        game_KeyboardState_5F9934->buttons[0x32] = 0;
        game_KeyboardState_5F9934->buttons[0x9D] = 0;
        game_KeyboardState_5F9934->buttons[0x1D] = 0;
        controller_DeviceConfig_5F7FC8.mouseEnabled = controller_DeviceConfig_5F7FC8.mouseEnabled == 0;
        game_DevHotkeyLatch_64B9BC = 1;
        if ( controller_DeviceConfig_5F7FC8.mouseEnabled )
        {
            strcat(game_DevMsgBuffer_64B7A0, MOUSE_ENABLED_5F9A04);
            snd_KeyOnPageLocked_58EE59(0x42, (char)game_Volumes_704250[GAME_VOLUME_SFX], 0x40u);
        }
        else
        {
            strcat(game_DevMsgBuffer_64B7A0, MOUSE_DISABLED_5F9A14);
            snd_KeyOnPageLocked_58EE59(0x7C, (char)game_Volumes_704250[GAME_VOLUME_SFX], 0x40u);
        }
    }
latch_check:
    if ( game_DevHotkeyLatch_64B9BC )
    {
        if ( app_CmdLineConfig_5F8870.crapEnabled )
        {
            hal_DrawDebugString_56F5C0(game_DevMsgBuffer_64B7A0);
            game_DevMsgBuffer_64B7A0[0] = 0;
        }
    }
}

void __cdecl game_AutoDetectQuality_475368(void)
{
    struct gsys_cpu_info cpuInfo;

    gsys_GetCPUInfo_584580(&cpuInfo);
    if ( app_AllFxForced_704CD4 )
        game_LowFxMode_64AF0C = 0;
    else
        game_LowFxMode_64AF0C = cpuInfo.processorFreq <= 210u;
    if ( !app_OpkgSeen_704CD5 )
        app_CmdLineConfig_5F8870.opkgType = !game_TestColorDepth_47542F();
    if ( app_CmdLineConfig_5F8870.lodSwitchLevel < 0 )
    {
        if ( cpuInfo.processorFreq >= 0xBEu )
        {
            if ( cpuInfo.processorFreq >= 0xD2u )
            {
                if ( cpuInfo.processorFreq >= 0x122u )
                    app_SetLODLevel_4752AD(3);
                else
                    app_SetLODLevel_4752AD(5);
            }
            else
            {
                app_SetLODLevel_4752AD(1);
            }
        }
        else
        {
            app_SetLODLevel_4752AD(0);
        }
    }
}

char game_TestColorDepth_47542F(void)
{
    struct hal_pixel_format_info formatInfo;
    uint8_t                     *scratchPixels;
    char                         hasTrueColor;
    uint16_t                     materialIndex;
    struct hal_material          material;
    struct hal_tex_info          texInfo;

    material.name[0] = 0;
    scratchPixels = (uint8_t *)gsys_Malloc_5846F0(0xC00u, 0);
    texInfo.data = scratchPixels;
    if ( !scratchPixels )
        return 0;
    texInfo.name                      = (char *)TEMPMAT_5F9A24;
    texInfo.height                    = 32;
    texInfo.width                     = 32;
    texInfo.texture_format.level      = 1;
    texInfo.texture_format.formatWord = 3;
    materialIndex = (uint16_t)hal_CreateMaterial_5698B0(&material, &texInfo, 1);
    if ( materialIndex == 0xFFFF )
        return 0;
    hal_GetTexturePixelFormat_569E30(materialIndex, &formatInfo);
    hasTrueColor = formatInfo.bpp >= 0x18u;
    hal_FreeMaterial_5697E0(materialIndex);
    return hasTrueColor;
}
