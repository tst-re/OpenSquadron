#pragma once

/**
 * @file app_state.h
 * @brief App-layer state structs and the global externs whose storage
 *        the boot library owns.
 *
 * Three globals:
 *   - @c app_Instance_796620    (sizeof 51, packed) -- HINSTANCE / HWND /
 *                                command line / debug-window state /
 *                                systemInfo (CPU + OS detection results) /
 *                                isActive / debugWindowEnabled / logEnabled.
 *   - @c app_Settings_7905C8    (pointer to @c app_launch_config) -- the
 *                                runtime launch-config the binary populates
 *                                via @c app_ParseCommandLine_46BD9F.
 *   - @c app_RendererState_790830 -- 4 B dirty-flag latch the HAL flushes
 *                                    when @c rendererType changes.
 *
 * Original source file: app.c
 *
 * Layout evidence:
 *   - @c app_instance is packed (#pragma pack(push, 1)) to sizeof 51;
 *     verified against d3d_init / hal_backend / input_init read sites.
 *   - @c app_renderer_state is 4 B with no compiler padding.
 *   - @c app_launch_config size depends on its sub-structs; the binary's
 *     @c app_settings_5F8898 initializer lays them out in order.
 */

#include <stdint.h>
#include <stddef.h>

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Device-enumeration record passed to app_launch_config's
 * findGraphicsDeviceProc. Full layout: hal/types.h (owned by hal.lib). */
struct hal_device_list;

/* ------------------------------------------------------------------ */
/*  Sub-structs of app_instance / app_launch_config                    */
/* ------------------------------------------------------------------ */

/**
 * @brief OS + CPU detection results populated by @c app_GetSystemInfo_587C20.
 *
 * Sub-struct of @c app_instance @ offset +0x10. Sizeof 32.
 *
 * @c platformType encodes the OS family:
 *   0 = Win95, 1 = Win98 (when minorVersion == 10), 2 = WinNT.
 * @c processorType:
 *   0 = 386, 1 = 486, 2 = Pentium, -1 = unknown.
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
    uint16_t processorFreq;     /* MHz, from boot_MeasureProcessorFrequency */
};
_Static_assert(sizeof(struct app_system_info) == 32, "app_system_info must be 32 bytes");

/**
 * @brief Display-mode portion of @c app_launch_config (10 B).
 *
 * Populated by @c app_ParseCommandLine_46BD9F + the @c app_settings_5F8898
 * defaults (640x480x16, mode 0, vsync on).
 */
struct app_display_settings {
    int16_t  modeIndex;
    int16_t  xResolution;
    int16_t  yResolution;
    int16_t  colorDepth;
    uint8_t  fullscreen;
    uint8_t  vsync;
};
_Static_assert(sizeof(struct app_display_settings) == 10, "app_display_settings must be 10 bytes");

/**
 * @brief Sound-config portion of @c app_launch_config (16 B).
 */
struct app_sound_settings {
    int      frequency;
    uint8_t  maxChannels;
    uint8_t  maxMelodicVoices;
    uint8_t  maxStreamingVoices;
    uint8_t  _pad;
    int      config;
    int      levelFlags;
};
_Static_assert(sizeof(struct app_sound_settings) == 16, "app_sound_settings must be 16 bytes");

/**
 * @brief Graphics-config portion of @c app_launch_config (16 B).
 *
 * @c forceFeedback is a 32-bit bitfield:
 *   - bit 0  : FF disabled
 *   - bit 1  : auto-center enabled
 *   - bit 31 : legacy DX5-era flag, computed-but-unused at WinMain
 *              (passed as @c dd_Initialize 2nd arg which is a __fastcall
 *              register-spill artifact that the body never reads).
 */
struct app_graphics_settings {
    uint8_t  flags;
    uint8_t  antialias;
    int16_t  _pad02;
    uint32_t forceFeedback;
    uint16_t viewportScaleX;
    uint16_t viewportScaleY;
    uint8_t  deviceIndex;
    uint8_t  _pad0D;
    int16_t  _pad0E;
};
_Static_assert(sizeof(struct app_graphics_settings) == 16, "app_graphics_settings must be 16 bytes");

/**
 * @brief Runtime launch configuration the binary populates from
 *        @c app_settings_5F8898 + command-line overrides.
 *
 * Pointed-to by @c app_Settings_7905C8.
 */
struct app_launch_config {
    void  (__stdcall *findGraphicsDeviceProc)(struct hal_device_list *deviceList);
    int   (__stdcall *gameThreadProc)(LPVOID);
    void  (*timerCallback)(void);
    int                          timerInterval;
    struct app_display_settings  display;
    int16_t                      _pad1A;
    struct app_sound_settings    sound;
    struct app_graphics_settings graphics;
    char                        *dirName;
    char                        *headerFileName;
    char                        *dataFileName;
    int                          cacheSize;
};
_Static_assert(sizeof(struct app_launch_config) == 76, "app_launch_config must be 76 bytes");

/**
 * @brief Command-line / registry-derived launch options (type ordinal 320).
 *
 * Separate from @c app_launch_config: @c app_settings_5F8898 holds the
 * device/sound/graphics config the engine acts on, while this record holds
 * the parsed command-line switches + a few persistent flags. Populated by
 * @c app_ParseCommandLine_46BD9F; the frontend loop reads @c showFrontend +
 * @c opkgType, and @c game_ThreadProc reads @c opkgType.
 *
 * Original: app_CmdLineConfig_5F8870 (app.c, .data). Static initializer
 * { -1, 1, 1, 1, 1, -1, -1, -2, 1, 0 } (pad bytes elided): lodSwitchLevel=-1,
 * idfEnabled=1, showFrontend=1, crapEnabled=1, opkgType=1, soundLevel=-1,
 * frequencyLevel=-1, d3dDeviceIndex=-2, d3dFirstRun=1, field_24=0.
 */
struct app_cmdline_config {
    int     lodSwitchLevel;      /* +0x00 */
    uint8_t idfEnabled;          /* +0x04 */
    char    pad_5[3];
    uint8_t showFrontend;        /* +0x08 */
    char    pad_9[3];
    uint8_t crapEnabled;         /* +0x0C */
    char    pad_D[3];
    int     opkgType;            /* +0x10 */
    int     soundLevel;          /* +0x14 */
    int     frequencyLevel;      /* +0x18 */
    int     d3dDeviceIndex;      /* +0x1C */
    uint8_t d3dFirstRun;         /* +0x20 */
    uint8_t pad_21[3];           /* +0x21 */
    int     field_24;            /* +0x24 */
};
_Static_assert(sizeof(struct app_cmdline_config) == 40, "app_cmdline_config must be 40 bytes");
_Static_assert(offsetof(struct app_cmdline_config, d3dFirstRun) == 0x20, "d3dFirstRun must be at +0x20");
_Static_assert(offsetof(struct app_cmdline_config, field_24) == 0x24, "field_24 must be at +0x24");

/**
 * @brief Parsed command-line launch options. Original: 0x5F8870.
 *
 * Defined in the app exe (app_cmdline.c) alongside @c app_ParseCommandLine.
 * game.lib reads @c showFrontend / @c opkgType via this extern.
 */
extern struct app_cmdline_config app_CmdLineConfig_5F8870;

/* ------------------------------------------------------------------ */
/*  Top-level structs                                                  */
/* ------------------------------------------------------------------ */

#pragma pack(push, 1)
/**
 * @brief Top-level application state record. Sizeof 51 (packed).
 *
 * Populated by:
 *   - @c WinMain               -> @c .instance, @c .commandLine
 *   - @c app_CreateWindow      -> @c .handle
 *   - @c app_GetSystemInfo     -> @c .systemInfo
 *   - @c boot_StartGameThread  -> @c .isActive
 *   - WM_ACTIVATEAPP / WM_DESTROY in @c app_MainWndProc -> @c .isActive
 */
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
 *
 * @c rendererType: 0 = Glide, 1 = D3D / DirectDraw, 0xFF = auto / none.
 * @c dirtyFlag    : set by @c hal_BindBackend, cleared by
 *                   @c hal_SetRendererType_56EBC0 after state flush.
 */
struct app_renderer_state {
    uint8_t rendererType;
    uint8_t dirtyFlag;
    uint8_t _pad02;
    uint8_t _pad03;
};
_Static_assert(sizeof(struct app_renderer_state) == 4, "app_renderer_state must be 4 bytes");

/* ------------------------------------------------------------------ */
/*  Globals (defined in boot_app_state.c)                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Top-level app-state record. Original: 0x796620.
 *
 * Zero-initialised by .bss (sizeof 51 packed). WinMain populates fields
 * incrementally during init. HAL / d3d / input read individual fields
 * via @c extern in their respective TUs.
 */
extern struct app_instance app_Instance_796620;

/**
 * @brief Pointer to the active launch-config. Original: 0x7905C8.
 *
 * NULL until @c app_ParseCommandLine_46BD9F returns; thereafter points
 * to @c app_settings_5F8898 (the parsed copy of static defaults plus
 * command-line overrides). Code that may run before parse-cmdline (e.g.
 * test harnesses without WinMain) must NULL-guard reads.
 */
extern struct app_launch_config *app_Settings_7905C8;

/**
 * @brief Renderer-type latch. Original: 0x790830.
 *
 * Zero-initialised. WinMain primes @c rendererType to 0xFF before
 * device enumeration; @c app_GetRendererType_588710 + @c hal_SetRendererType
 * write the final value (0 = Glide, 1 = D3D).
 */
extern struct app_renderer_state app_RendererState_790830;

/**
 * @brief Apply new display, graphics, and sound settings.
 * @param displaySettings Display config.
 * @param graphicsSettings Graphics config.
 * @param soundSettings Sound config.
 * @return 1 on success, 0 on failure.
 * @details Shuts down sound and HAL, frees secondary memory blocks, reinitializes display mode and
 *          sound with new parameters. On success, copies the settings back into app_Settings_7905C8.
 */
char __fastcall app_ApplySettings_588070(struct app_display_settings *displaySettings,
                                         struct app_graphics_settings *graphicsSettings,
                                         struct app_sound_settings *soundSettings);

struct hal_device_list;

/**
 * @brief HAL bring-up flag (0x6DF520). Written only by WinMain (0 in the
 *        prologue, 1 after dd_Initialize + hal_InitRenderer succeeded);
 *        app_MainWndProc gates its handlers on it. Defined in main.c.
 */
extern uint8_t boot_HalInitialized_6DF520;

/**
 * @brief Graphics device list (0x6DF628) filled by
 *        boot_EnumerateGraphicsDevices; read by dd_Initialize and
 *        hal_InitRenderer. Defined in main.c.
 */
extern struct hal_device_list boot_DeviceList_6DF628;

/**
 * @brief CPU description filled by @c gsys_GetCPUInfo_584580 (8 B).
 *
 * Original: gsys_cpu_info (align(4)).
 */
struct gsys_cpu_info {
    int      field_00;           /**< +0x00: unknown, written 0. */
    uint16_t processorFreq;      /**< +0x04: MHz. */
    char     processorType;      /**< +0x06: SYSTEM_INFO processor type. */
    char     numberOfProcessors; /**< +0x07. */
};
_Static_assert(sizeof(struct gsys_cpu_info) == 0x08, "gsys_cpu_info must be 8 bytes");
_Static_assert(offsetof(struct gsys_cpu_info, processorFreq) == 0x04, "gsys_cpu_info.processorFreq");
_Static_assert(offsetof(struct gsys_cpu_info, processorType) == 0x06, "gsys_cpu_info.processorType");
_Static_assert(offsetof(struct gsys_cpu_info, numberOfProcessors) == 0x07, "gsys_cpu_info.numberOfProcessors");

/**
 * @brief Copy the CPU description gathered at start-up into @p cpuInfo.
 * @param cpuInfo Output descriptor (8 bytes).
 * @return Always 0.
 * @details Reads @c app_Instance_796620.systemInfo: processor count (low byte), processor type and
 *          measured frequency (MHz). The first dword of the descriptor is set to 0.
 */
char __fastcall gsys_GetCPUInfo_584580(struct gsys_cpu_info *cpuInfo);

#ifdef __cplusplus
}
#endif
