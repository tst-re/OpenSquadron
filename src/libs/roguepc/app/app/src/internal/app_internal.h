#pragma once

/**
 * @file app_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        app.lib translation units.
 *
 * app.lib is the Win32 application/WinMain bootstrap layer: window
 * creation + message pump, command-line parsing, graphics-device
 * selection, launch-config storage, LOD level switching, system-info
 * detection, and thread-safe environment-variable wrappers.
 *
 * Only math.lib is a real @c ProjectReference (per the project's dependency
 * layering, math sits at the bottom of the stack). Every other callee --
 * boot, hal, glide, snd, registry, input, world, gsys -- is declared
 * @c extern here and resolves at the final EXE link.
 *
 * Three globals app_ApplySettings_588070 / app_MainWndProc_587670 /
 * app_CreateWindow_587880 read directly (app_Instance_796620,
 * app_Settings_7905C8, app_RendererState_790830) are owned by boot.lib
 * (canonical layout: src/libs/boot/include/boot/app_state.h). That header
 * also defines the app_launch_config sub-struct tags that app/app.h
 * defines, so it cannot be included next to app/app.h; the layouts of
 * app_system_info / app_instance / app_renderer_state are mirrored here
 * instead and pinned with _Static_assert. hal_device_list is likewise
 * mirrored privately (owned by hal.lib, hal/include/hal/types.h).
 *
 * Original source file: app.c (binary; D:\Scoundrel\Code\RoguePC\src\App\
 * or equivalent Win32 bootstrap TU).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#pragma warning(push)
#pragma warning(disable: 4201) /* nonstandard extension: nameless struct/union (windows.h internals) */
#include <windows.h>
#pragma warning(pop)

#include "math/types.h"   /* math.lib is the pinned ProjectReference; not otherwise exercised here. */

#include "app/app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* app_CrtLock_5A9150 / app_CrtUnlock_5A91F0 removed: getenv/_putenv are called directly (the CRT locks the environment itself). */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */

/**
 * @brief Original empty subroutine (its own address was not recovered by
 *        the export pipeline; every call site resolves to the same
 *        genuinely-empty function). No-op.
 */
static __inline void nullsub_1(void) { /* STUB: no-op. */ }

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; owned elsewhere)     */
/* ================================================================== */

/**
 * @brief OS + CPU detection results populated by app_GetSystemInfo_587C20.
 * Sub-struct of app_instance @ offset +0x10. Sizeof 32.
 * Original: app_system_info (typelib 311). Owned by boot.lib.
 */
struct app_system_info {
    int      minorVersion;
    int      majorVersion;
    int      buildNumber;
    int      pageSize;
    int      allocationGranularity;
    int      numberOfProcessors;
    int      activeProcessorMask;
    char     platformType;
    char     processorType;
    uint16_t processorFreq;
};
_Static_assert(sizeof(struct app_system_info) == 32, "app_system_info must be 32 bytes");

/**
 * @brief Top-level application state record. Sizeof 51 (packed).
 * Original: app_instance (typelib 312). Owned by boot.lib
 * (extern app_Instance_796620, boot/app_state.h).
 */
#pragma pack(push, 1)
struct app_instance {
    HINSTANCE              instance;            /* +0x00 */
    LPSTR                  commandLine;         /* +0x04 */
    HWND                   handle;              /* +0x08 */
    uint16_t               debugWindow;         /* +0x0C */
    uint8_t                _pad0E[2];           /* +0x0E */
    struct app_system_info systemInfo;          /* +0x10 (32 B) */
    uint8_t                isActive;            /* +0x30 */
    char                   debugWindowEnabled;  /* +0x31 */
    uint8_t                logEnabled;          /* +0x32 */
};
_Static_assert(sizeof(struct app_instance) == 51, "app_instance must be 51 bytes");
_Static_assert(offsetof(struct app_instance, isActive) == 0x30, "isActive must be at +0x30");
_Static_assert(offsetof(struct app_instance, logEnabled) == 0x32, "logEnabled must be at +0x32");
#pragma pack(pop)

/**
 * @brief Renderer-type latch consulted by HAL on every backend dispatch.
 * Original: app_renderer_state (typelib 313). Owned by boot.lib
 * (extern app_RendererState_790830, boot/app_state.h).
 */
struct app_renderer_state {
    uint8_t rendererType;
    uint8_t dirtyFlag;
    uint8_t _pad02;
    uint8_t _pad03;
};
_Static_assert(sizeof(struct app_renderer_state) == 4, "app_renderer_state must be 4 bytes");

/**
 * @brief Enumerated-device descriptor used by the DDraw / Glide callback
 *        during device enumeration. 0x460 B.
 * Original: hal_device_list (typelib 310). Owned by hal.lib
 * (hal/include/hal/types.h).
 */
struct hal_device_list {
    uint8_t sst_count;
    uint8_t device_type[4];
    uint8_t board_index[4];       /* +0x05: device / board index per slot. */
    uint8_t resolutions_count[4]; /* +0x09: mode count per slot. */
    uint8_t _pad0D[3];
    void   *resolutions[4];
    char    driver_name[4][256];
    GUID    device_guid[4];
};
_Static_assert(sizeof(struct hal_device_list) == 1120, "hal_device_list must be 1120 bytes");
_Static_assert(offsetof(struct hal_device_list, board_index) == 0x05, "hal_device_list.board_index must be at +0x05");
_Static_assert(offsetof(struct hal_device_list, resolutions_count) == 0x09, "hal_device_list.resolutions_count must be at +0x09");
_Static_assert(offsetof(struct hal_device_list, resolutions) == 0x10, "hal_device_list.resolutions must be at +0x10");

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)        */
/* ================================================================== */

/** @brief Top-level app-state record. Original: 0x796620. Owned by boot.lib. */
extern struct app_instance app_Instance_796620;

/** @brief Pointer to the active launch-config. Original: 0x7905C8. Owned by boot.lib. */
extern app_launch_config *app_Settings_7905C8;

/** @brief Renderer-type latch. Original: 0x790830. Owned by boot.lib. */
extern struct app_renderer_state app_RendererState_790830;

/** @brief Enumerated graphics-device list. Original: 0x6DF628. Defined in main.c
 *  (WinMain's object file). */
extern struct hal_device_list boot_DeviceList_6DF628;

/** @brief HAL bring-up completion flag. Original: 0x6DF520. Defined in main.c. */
extern uint8_t boot_HalInitialized_6DF520;

/** @brief Win32 thread id of the game thread. Original: 0x6DF51C. Owned by boot.lib. */
extern int boot_GameThreadId_6DF51C;

/** @brief Empty-string constant seeding requestedDevice[0] in
 *  app_SelectGraphicsDevice_46BB80. Original: 0x64B220. Sits in the
 *  message.lib data region (between gameEvents_Slots_64AF20[] and
 *  message_NextNodeIndex_64B228); not defined by any lib -- pending extern. */
extern char app_EmptyString_64B220;

/** @brief Empty-string constant seeding requestedDriver[0] in
 *  app_SelectGraphicsDevice_46BB80. Original: 0x64B224. Same pending-extern
 *  situation as app_EmptyString_64B220. */
extern char app_EmptyString_64B224;

/* ================================================================== */
/*  app-owned data globals (app_globals.c)                             */
/* ================================================================== */

/** @brief Private WNDCLASSA populated by app_CreateWindow_587880. Original: 0x7ACEA0. */
extern WNDCLASSA app_WndClass_7ACEA0;

/** @brief "-a all FX" byte latch. Original: 0x704CD4. */
extern char app_AllFxForced_704CD4;

/** @brief "-o OPKG seen" byte latch. Original: 0x704CD5. */
extern char app_OpkgSeen_704CD5;

/* app-owned reconstructed .rdata string constants (app_globals.c). */
extern char VDEVICE_5F890C[];
extern char DRIVER_5F8914[];
extern char GLIDE_HAS_BEEN_SELECTED_GO_WITH_GLIDE_5F89D4[];
extern char SOUND_PLAYBACK_FREQUENCY_44_1_KHZ_BEST_QUALITY_MOST_COMPUTATIONS_5F8A40[];
extern char SOUND_PLAYBACK_FREQUENCY_22_05_KHZ_DEFAULT_MIDRANGE_QUALITY_COMPUTATION_5F8A88[];
extern char SOUND_PLAYBACK_FREQUENCY_11_025_KHZ_WORST_QUALITY_LEAST_COMPUTATION_5F8AD8[];
extern char FREQUENCY_USAGE_5F8B24[];
extern char FREQUENCY_USAGE_5F8B50[];
extern char IDF_TURNED_OFF_5F8CC4[];
extern char LOD_SWITCH_LEVEL_OUT_OF_RANGE_5F8CA4[];
extern char SOUND_LEVEL_3_GOOD_5F8BA8[];
extern char SOUND_LEVEL_2_FAIR_5F8BD4[];
extern char SOUND_LEVEL_1_POOR_5F8C04[];
extern char SILENCE_SOUND_TURNED_OFF_5F8C34[];
extern char DEFAULT_SOUND_BEST_4CH_INTERPOLATED_5F8B7C[];
extern char SOUND_S_USAGE_5F8C54[];
extern char NO_CRAP_SELECTED_5F8C78[];
extern char ALL_FX_ARE_ENABLED_NO_PERFORMANCE_CHECK_TAKES_PLACE_5F8CEC[];
extern char SOUND_CARD_5F8D54[];
extern char FALSE_5F8D60[];
extern char NO_SOUND_CARD_DETECTED_SOUND_TURNED_OFF_5F8D68[];
extern char FATAL_ERROR_63E2F4[];
extern char HAL_CLASS_63E300[];
extern const char HAL_63E410[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)    */
/* ================================================================== */

/* boot */
int  __cdecl boot_MeasureProcessorFrequency_587B10(void);

/* hal */
DWORD __cdecl hal_Lock_56E930(void);
BOOL  __cdecl hal_Unlock_56E940(void);
int   __cdecl hal_RestoreDisplayMode_56EF20(void);
int   __cdecl hal_ReleaseDisplayMode_56EF00(void);
char  __fastcall hal_SetDisplayMode_56EDD0(int16_t width, int16_t height, int bpp,
                                           int16_t backHeight, int16_t extraHeight,
                                           int a6, int a7, uint8_t rendererType, char flags);
void  __fastcall hal_InitDebugFont_56F650(int threadId);
void  __cdecl hal_Shutdown_56EED0(void);

/* glide */
char __cdecl glide_IsAvailable_576850(void);
char __cdecl glide_RestoreAllTextures_570FD0(void);

/* snd */
void __fastcall snd_SetTimerActive_593DBA(char active);
void __cdecl snd_ShutdownKeepDevice_593D7B(void);
int  __fastcall snd_Startup_593CC1(unsigned int frequency, int maxChannels, char maxMelodicVoices,
                                   char maxStreamingVoices, uint16_t config, char levelFlags);

/* registry */
char __cdecl registry_ReadAppValue_4D9F40(LPBYTE data, LPCSTR valueName, int maxSize);

/* input */
void __cdecl input_HandleKeyEvent(int data, int16_t code, int8_t flags);

/* world */
void __cdecl world_SetActiveLODDistances_4D8AA2(app_lod_distances *distances);

/* gsys */
char __cdecl gsys_FreeSecondaryBlocks_5846C0(void);

/* game */
int __stdcall game_ThreadProc_46CC00(LPVOID threadParam);

/** @brief Active enumerated gfx device list, latched by
 *  app_SelectGraphicsDevice_46BB80. Original: unk_704CD8 (0x704CD8).
 *  Owned by game.lib (game_state_block.c). */
extern struct hal_device_list *game_GfxDeviceList_704CD8;

/* boot (log entry point; body owned by boot.lib post-M11.1, see
 * src/libs/boot/src/boot_log.c -- app.c's ported bodies still call it). */
void __cdecl app_LogPrintf_587A50(const char *format, ...);

#ifdef __cplusplus
}
#endif
