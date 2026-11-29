#pragma once

/**
 * @file app.h
 * @brief Public API for app.lib -- the Win32 application/WinMain bootstrap
 *        layer (window creation + message pump, command-line parsing,
 *        graphics-device selection, launch-config storage, LOD level
 *        switching, system-info detection, and thread-safe environment
 *        variable wrappers).
 *
 * app.lib owns the "launch configuration" data (command-line overrides +
 * static defaults) that the rest of the engine reads via @c app_settings_5F8898
 * / @c app_CmdLineConfig_5F8870, plus the win32 window + message pump used by
 * WinMain.
 *
 * Three closely-related globals (@c app_Instance_796620, @c app_Settings_7905C8,
 * @c app_RendererState_790830) were promoted to boot.lib in milestone M11.1
 * before this module landed; app.lib mirrors their layout privately (see
 * app_internal.h) rather than re-declaring them here, to avoid duplicate
 * struct-tag definitions if a consumer ever includes both headers. The
 * pointer/global wiring between the two libs happens at the final EXE link.
 *
 * Original source file: app.c (binary; D:\Scoundrel\Code\RoguePC\src\App\ or
 * equivalent Win32 bootstrap TU).
 */

#include <stdint.h>
#include <stddef.h>
#include <windows.h>

#include "app/lod_distances.h"

#ifdef __cplusplus
extern "C" {
#endif

/* mirrored (opaque here; full layout in app_internal.h) -- owned by hal.lib. */
struct hal_device_list;

/* ================================================================== */
/*  app_launch_config sub-structs (app-owned; typelib indices 811-813) */
/* ================================================================== */

/**
 * @brief Display-mode portion of @c app_launch_config (10 B).
 * Original: app_display_settings (typelib 811).
 */
typedef struct app_display_settings {
    int16_t modeIndex;
    int16_t xResolution;
    int16_t yResolution;
    int16_t colorDepth;
    uint8_t fullscreen;
    uint8_t vsync;
} app_display_settings;

/**
 * @brief Sound-config portion of @c app_launch_config (16 B).
 * Original: app_sound_settings (typelib 812).
 */
typedef struct app_sound_settings {
    int     frequency;
    uint8_t maxChannels;
    uint8_t maxMelodicVoices;
    uint8_t maxStreamingVoices;
    uint8_t _pad;
    int     config;
    int     levelFlags;
} app_sound_settings;

/**
 * @brief Graphics-config portion of @c app_launch_config (16 B).
 * Original: app_graphics_settings (typelib 813).
 */
typedef struct app_graphics_settings {
    uint8_t  flags;
    uint8_t  antialias;
    int16_t  _pad02;
    uint32_t forceFeedback;
    uint16_t viewportScaleX;
    uint16_t viewportScaleY;
    uint8_t  deviceIndex;
    uint8_t  _pad0D;
    int16_t  _pad0E;
} app_graphics_settings;
_Static_assert(sizeof(app_graphics_settings) == 16, "app_graphics_settings must be 16 bytes");

/**
 * @brief Runtime launch configuration: device/graphics/sound the engine
 *        acts on, static defaults + command-line overrides.
 *
 * @c findGraphicsDeviceProc is the device-selection callback invoked with
 * the enumerated device list (default: @c app_SelectGraphicsDevice_46BB80).
 *
 * Original: app_launch_config (typelib 319, align(4)). Original global:
 * app_settings_5F8898 (app.c @ 0x5F8898).
 */
typedef struct __declspec(align(4)) app_launch_config {
    void (__stdcall *findGraphicsDeviceProc)(struct hal_device_list *deviceList);
    int  (__stdcall *gameThreadProc)(LPVOID);
    void (*timerCallback)(void);
    int                    timerInterval;
    app_display_settings   display;
    int16_t                _pad1A;
    app_sound_settings     sound;
    app_graphics_settings  graphics;
    char                  *dirName;
    char                  *headerFileName;
    char                  *dataFileName;
    int                    cacheSize;
} app_launch_config;

/**
 * @brief Command-line / registry-derived launch options.
 *
 * Original: app_cmdline_config (typelib 320). Original global:
 * app_CmdLineConfig_5F8870 (app.c @ 0x5F8870).
 */
typedef struct app_cmdline_config {
    int     lodSwitchLevel;   /* +0x00 */
    uint8_t idfEnabled;       /* +0x04 */
    char    pad_5[3];
    uint8_t showFrontend;     /* +0x08 */
    char    pad_9[3];
    uint8_t crapEnabled;      /* +0x0C */
    char    pad_D[3];
    int     opkgType;         /* +0x10 */
    int     soundLevel;       /* +0x14 */
    int     frequencyLevel;   /* +0x18 */
    int     d3dDeviceIndex;   /* +0x1C */
    uint8_t d3dFirstRun;      /* +0x20 */
    uint8_t pad_21[3];        /* +0x21 */
    int     field_24;         /* +0x24 */
} app_cmdline_config;
_Static_assert(sizeof(app_cmdline_config) == 40, "app_cmdline_config must be 40 bytes");
_Static_assert(offsetof(app_cmdline_config, d3dFirstRun) == 0x20, "d3dFirstRun must be at +0x20");
_Static_assert(offsetof(app_cmdline_config, field_24) == 0x24, "field_24 must be at +0x24");

/* app_lod_distances (one row of squared LOD-switch distances) is defined in
 * app/lod_distances.h, included above. */

/* ================================================================== */
/*  app-owned globals (app_globals.c)                                  */
/* ================================================================== */

/** @brief Parsed command-line launch options. Original: 0x5F8870. */
extern app_cmdline_config app_CmdLineConfig_5F8870;

/** @brief Static launch-config defaults + command-line overrides. Original: 0x5F8898. */
extern app_launch_config app_settings_5F8898;

/** @brief Scratch buffer for @c app_GetWindowName_588170 (executable-name parse). Original: 0x6DF524. */
extern char app_CommandLineBuffer_6DF524[256];

/** @brief Shutdown-in-progress latch, set by @c app_MainWndProc_587670 on WM_DESTROY. Original: 0x6DFB98. */
extern uint8_t app_IsShuttingDown_6DFB98;

/** @brief Squared LOD-switch distance table (6 levels). Original: 0x5F9940. */
extern app_lod_distances app_LODDistanceTable_5F9940[6];

/** @brief Active LOD level (0-5); -1 before first @c app_SetLODLevel_4752AD call. Original: 0x5F99D0. */
extern int app_LODLevel_dword_5F99D0;

/** @brief Sound-enabled latch consulted by @c app_ApplySettings_588070. Original: 0x6DF510. */
extern char app_SoundEnabled_6DF510;

/* ================================================================== */
/*  Public API (14 functions)                                          */
/* ================================================================== */

/**
 * @brief Selects a graphics device from the enumerated list.
 * @param deviceList Enumerated device list (from boot_EnumerateGraphicsDevices).
 * @details Three modes based on @c app_CmdLineConfig_5F8870.d3dDeviceIndex: specific D3D device (>=0),
 *          first Glide device (==-1), or registry-saved device/driver (<-1). Writes @c
 *          app_settings_5F8898.graphics.deviceIndex.
 */
void __stdcall app_SelectGraphicsDevice_46BB80(struct hal_device_list *deviceList);

/**
 * @brief Parses command line flags and updates launch config.
 * @param commandLine Raw command line string from WinMain.
 * @return Pointer to app_settings_5F8898 (always).
 * @details Supported flags: -a (all fx), -c (no crap), -d N (D3D device), -f N (frequency), -i (no
 *          IDF), -l N (LOD level), -o N (OPKG type), -s N (sound level). Also checks the registry for a
 *          disabled sound card.
 */
app_launch_config *__stdcall app_ParseCommandLine_46BD9F(const char *commandLine);

/**
 * @brief Extracts the next whitespace-delimited token from a command line.
 * @param input Current position in command line string.
 * @param output Buffer for extracted token (null-terminated).
 * @return Updated position past the extracted token.
 *
 * Original: app.c
 */
const char *__cdecl app_GetNextCommandLineToken_46C257(const char *input, char *output);

/**
 * @brief Empty function taking one int argument (not read).
 * @param unusedArg Mode value pushed by the callers (0, 1 or 2).
 */
void __cdecl app_Noop_46C2C4(int unusedArg);

/**
 * @brief Sets the LOD detail level (0-5) and activates its distance table.
 * @param level LOD level (0-5), or -2/-3 for relative change.
 * @return 1 on success, 0 if @p level >= 6.
 * @details Special values: -2 increments, -3 decrements the current level. Result is clamped to the 0-5
 *          range.
 *
 * Original: app.c
 */
char __cdecl app_SetLODLevel_4752AD(int level);

/**
 * @brief Shows a system-modal error dialog (MB_ICONHAND | MB_SYSTEMMODAL) owned by the main window.
 * @param lpText Error description text (passed in ECX).
 */
void __fastcall app_FatalError_587640(LPCSTR lpText);

/**
 * @brief Main window message handler.
 * @param hWnd Window handle.
 * @param Msg Message ID.
 * @param wParam Message parameter 1.
 * @param lParam Message parameter 2.
 * @return 0 if handled, DefWindowProcA result otherwise.
 * @details Handles: WM_CREATE (no-op), WM_DESTROY (shutdown HAL, post quit), WM_ACTIVATEAPP
 *          (pause/resume rendering), WM_SETCURSOR (hide cursor), WM_KEY/SYSKEY DOWN/UP (dispatch to
 *          input), WM_SYSCOMMAND (swallow SC_MINIMIZE, SC_NEXTWINDOW, SC_PREVWINDOW and SC_TASKLIST).
 */
LRESULT CALLBACK app_MainWndProc_587670(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);

/**
 * @brief Creates the main application window (fullscreen, no frame).
 * @param lpWindowName Window title string.
 * @return 1 on success, 0 if RegisterClassA or CreateWindowExA failed.
 */
char __fastcall app_CreateWindow_587880(LPCSTR lpWindowName);

/**
 * @brief Shows (SW_SHOWNORMAL) and repaints the main window.
 *
 * Original: app.c
 */
void __cdecl app_ShowWindow_587950(void);

/**
 * @brief Detects OS version, CPU count, and estimates CPU frequency via RDTSC.
 * @return 1 on success, 0 if the platform ID is unrecognised.
 */
char __cdecl app_GetSystemInfo_587C20(void);

/**
 * @brief Apply new display, graphics, and sound settings.
 *
 * Shuts down sound and HAL, frees secondary memory blocks, reinitializes
 * display mode and sound with new parameters. On success, copies the
 * settings back into @c app_Settings_7905C8 (boot.lib).
 *
 * @param displaySettings   Display config.
 * @param graphicsSettings  Graphics config.
 * @param soundSettings     Sound config.
 * @return 1 on success, 0 on failure.
 *
 * Signature matches the
 * extern prototype boot.lib's app_state.h already declares for this symbol.
 */
char __fastcall app_ApplySettings_588070(app_display_settings *displaySettings,
                                         app_graphics_settings *graphicsSettings,
                                         app_sound_settings *soundSettings);

/**
 * @brief Extracts the executable name for use as the window title.
 * @return Pointer into app_CommandLineBuffer_6DF524 with the uppercase exe name, or "HAL" if
 *         GetCommandLineA returns NULL.
 * @details Parses @c GetCommandLineA() to extract the executable filename. Example: "C:\Games\Rogue
 *          Squadron.EXE -w" -> "ROGUE" (the name is cut at the first space of the whole buffer)
 */
char *__cdecl app_GetWindowName_588170(void);

/**
 * @brief Determines renderer type based on the selected graphics device.
 * @return 0 = Glide, 1 = D3D.
 * @details Auto-select (0xFF): uses the default from the launch config. Otherwise reads the device type
 *          from hal.lib's device list. Maps: Glide-capable(0) -> 0 if glide available else 1, Glide(1)
 *          -> 0, D3D(2) -> 1.
 */
uint8_t __cdecl app_GetRendererType_588710(void);

/* crt_lib_getenv_5A3C30 / crt_lib_putenv_5A3EE0 removed: callers use getenv/_putenv directly. */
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
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */
/*  */

#ifdef __cplusplus
}
#endif
