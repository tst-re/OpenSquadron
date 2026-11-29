/**
 * @file main.c
 * @brief OpenSquadron entry point -- WinMain + window/boot bring-up.
 *
 * Real Win32 application skeleton:
 *   - @c app_GetWindowName parses the command line into a window title.
 *   - @c app_CreateWindow registers the window class + creates the window.
 *   - @c app_MainWndProc dispatches WM_KEY* / WM_DESTROY / WM_ACTIVATEAPP / ...
 *   - @c app_GetSystemInfo populates @c app_Instance.systemInfo (OS +
 *     CPU detection via @c boot_MeasureProcessorFrequency).
 *   - @c app_ParseCommandLine_46BD9F folds the command line + the registry
 *     "SoundCard" flag into the launch config.
 *   - @c snd_Initialize_593C34 brings up DirectSound + the MMX mixer.
 *   - @c boot_StartGameThread spawns the real game thread
 *     (@c game_ThreadProc_46CC00), which runs the faithful boot chain
 *     (@c FettMain_Initialize_4DBF00 -> ... -> @c game_MainLoop_46CC75).
 *   - The main thread runs a @c GetMessage / @c TranslateMessage /
 *     @c DispatchMessage loop until @c WM_QUIT.
 *   - @c boot_Shutdown signals the game thread and waits for it.
 *
 * Reimplementation-only option (not in the binary): the @c OPENSQUADRON_WINDOWED
 * environment variable forces windowed mode; the default is fullscreen.
 *
 * Original sources: app.c (WinMain @ 0x588200, WndProc @ 0x587670,
 *                   CreateWindow @ 0x587880, ShowWindow @ 0x587950,
 *                   GetWindowName @ 0x588170, GetSystemInfo @ 0x587C20,
 *                   FatalError @ 0x587640).
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>   /* assert() -- overridden in Debug (see _wassert below) */

#include <windows.h>

#include "boot/app_state.h"
#include "boot/calibration.h"
#include "boot/lifecycle.h"
#include "boot/log.h"

#include "appDebug/appDebug.h"

#include "gsys/file.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "gsys/thread.h"

#include "d3d/backend.h"
#include "d3d/init.h"

#include "hal/lifecycle.h"
#include "hal/state.h"
#include "hal/surface.h"      /* hal_Lock_56E930 / hal_Unlock_56E940 */
#include "hal/types.h"
#include "hal/debug_font.h"

#include "input/input.h"
#include "input/wndproc.h"

/* The real game thread proc -- WinMain installs this as the gameThreadProc.
 * It runs the faithful boot chain (FettMain_Initialize_4DBF00 -> ... ->
 * game_MainLoop_46CC75). */
#include "game/game.h"

#include <ddraw.h>

#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

/** @brief gsys log sink: forwards already-formatted gsys text to the app log.
 *
 *  Writes straight to the file rather than through app_LogPrintf_587A50.
 *  That path would re-run the text through app_LogBuffer_6DF40C, a 256 B
 *  static with an unchecked vsprintf (faithful to the binary, whose own
 *  callers stay short). gsys formats into a 2 KB buffer of its own, so a
 *  long gsys message -- the allocator's damaged-prologue report is exactly
 *  that -- would overflow the smaller one and corrupt whatever follows it.
 *  The text arrives already formatted, so there is nothing to gain by
 *  passing it through a second formatter. */
static void osq_GsysLogSink(const char *text)
{
    app_WriteLogToFile_5879D0(text);
}


/* ------------------------------------------------------------------ */
/*  String literals from the binary                                    */
/* ------------------------------------------------------------------ */

static const char HAL_CLASS_63E300[]  = "HALClass";
static const char FATAL_ERROR_63E2F4[] = "Fatal Error";
static const char HAL_63E410[]        = "HAL";

/* Platform / CPU names substituted into WinMain's "System information:" line. */
static const char WIN_NT_63E67C[]  = "NT";
static const char WIN_98_63E680[]  = "98";
static const char WIN_95_63E684[]  = "95";
static const char UNKNOWN_63E688[] = "unknown";
static const char PENTIUM_63E690[] = "Pentium";
static const char X486_63E698[]    = "486";
static const char X386_63E69C[]    = "386";

/* ------------------------------------------------------------------ */
/*  Static launch-config + cmdline buffer                              */
/* ------------------------------------------------------------------ */

/** Original: app_settings_5F8898 (app.c).
 *
 *  Ships the binary's static defaults verbatim; @c app_ParseCommandLine_46BD9F
 *  folds command-line flags on top.
 *
 *  External linkage (NOT static) -- the faithful FettMain_Initialize_4DBF00 port
 *  (game.lib, game_init_app.c) references it extern to latch the screen dims on
 *  first run, exactly as game.c references app.c's instance. */
struct app_launch_config app_settings_5F8898 = {
    NULL,                    /* findGraphicsDeviceProc -- original: &app_SelectGraphicsDevice_46BB80 (see WinMain) */
    NULL,                    /* gameThreadProc         -- set below    */
    NULL,                    /* timerCallback                          */
    0,                       /* timerInterval                          */
    { 0, 640, 480, 16, 1, 0 }, /* display                              */
    0,                       /* _pad1A                                 */
    { 22050, 20, 16, 7, 0, 0, 0 }, /* sound                            */
    { 1, 0, 0, 2, 0, 0, 255, 0, 0 }, /* graphics                       */
    "data\\out",
    "data.hdr",
    "data.dat",
    5242880
};

/** Original: app_CommandLineBuffer_6DF524 (app.c, 256 B static). */
static char app_CommandLineBuffer_6DF524[256];

/* Command-line parser (app_cmdline.c): parses lpCmdLine into the launch config +
 * app_CmdLineConfig, runs the registry sound-card check, returns &app_settings. */
extern struct app_launch_config *__stdcall app_ParseCommandLine_46BD9F(const char *commandLine);

/* Sound subsystem (snd.lib). snd_Initialize brings up DirectSound + the MMX mixer;
 * snd_ShutdownFull tears it down. */
extern int  __fastcall snd_Initialize_593C34(int frequency, uint8_t maxChannels, char maxMelodicVoices,
                                             char maxStreamingVoices, char flags, uint16_t config,
                                             char levelFlags, int hwnd);
extern void snd_ShutdownFull_593D46(void);

/* DirectDraw teardown (d3d.lib, d3d_dd.c). */
extern void dd_ShutdownDirectDraw_5814E0(void);

/* Per-screen sound reconfig (snd.lib), used by app_ApplySettings_588070.
 * snd_ShutdownKeepDevice_593D7B is the light teardown (distinct from the exit-path
 * snd_ShutdownFull_593D46); snd_Startup_593CC1 rebuilds the mixer. */
extern void snd_ShutdownKeepDevice_593D7B(void);
extern int  __fastcall snd_Startup_593CC1(unsigned int frequency, int maxChannels,
                                          char maxMelodicVoices, char maxStreamingVoices,
                                          uint16_t config, char levelFlags);

/** Original: app_SoundEnabled_6DF510 (app.c). Set in WinMain: 0 when the launch
 *  config requests no channels, else 1 after a successful snd_Initialize. */
char app_SoundEnabled_6DF510;

/* ------------------------------------------------------------------ */
/*  app_FatalError_587640                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Shows a system-modal error dialog owned by the main window.
 * @param lpText Error description text (passed in ECX).
 *
 * Original: app_FatalError (app.c @ 0x587640).
 */
void __fastcall app_FatalError_587640(LPCSTR lpText) {
    MessageBoxA(app_Instance_796620.handle, lpText, FATAL_ERROR_63E2F4,
                MB_ICONHAND | MB_SYSTEMMODAL);
}

/* ------------------------------------------------------------------ */
/*  app_MainWndProc_587670                                             */
/* ------------------------------------------------------------------ */

/* WinMain's object-file globals (declared in boot/app_state.h). The WndProc
 * gates WM_KEY* / WM_ACTIVATEAPP against boot_HalInitialized_6DF520 so
 * HAL-disabled paths fall through to DefWindowProc. WinMain is its only
 * writer: 0 in the prologue, 1 after boot_StartGameThread when dd_Initialize
 * + hal_InitRenderer succeeded. boot_DeviceList_6DF628 is the device-list pool
 * that boot_EnumerateGraphicsDevices populates and dd_Initialize /
 * hal_InitRenderer read. */
uint8_t                boot_HalInitialized_6DF520;
struct hal_device_list boot_DeviceList_6DF628;

/* d3d.lib's DirectDraw device count (0x6D26E8). */
extern struct hal_dd_state d3d_DDState_6D26E8;

/* game.lib's active-device-list pointer (0x704CD8). The binary sets it inside
 * app_SelectGraphicsDevice_46BB80 (`unk_704CD8 = deviceList`); that selector is
 * not fully ported, so WinMain points it at the enumerated pool directly after
 * app_EnumerateGraphicsDevices. Read by game_InitFettDefaults' mode probe. */
extern struct hal_device_list *game_GfxDeviceList_704CD8;

/* app_IsShuttingDown_6DFB98: byte latch set on WM_DESTROY; WM_ACTIVATEAPP
 * falls through to DefWindowProc once it is set. */
static uint8_t app_IsShuttingDown_6DFB98 = 0;

/* Alt-Tab restore of the Glide texture cache. The Glide backend is not linked
 * into the executable (glide.lib's texture unit depends on unported hal
 * converters), and the call site runs only when the renderer type is Glide. */
static char glide_RestoreAllTextures_570FD0(void)
{
    return 0; /* STUB: Glide backend deferred. */
}

/* Sound-timer gate (snd.lib): 1 while the application is deactivated. */
extern void __fastcall snd_SetTimerActive_593DBA(char active);

void __cdecl app_ShowWindow_587950(void);

/**
 * @brief Main window message handler.
 *
 * WM_CREATE -> 0. WM_DESTROY: once HAL is up, clears isActive and sets the
 * shutdown latch under the HAL lock, then posts WM_QUIT. WM_ACTIVATEAPP:
 * activation re-shows the window, restores the display mode (and the Glide
 * textures under Glide) under the HAL lock and resumes the sound timer;
 * deactivation pauses the sound timer and releases the display mode (and
 * minimises the window under Glide). WM_SETCURSOR hides the cursor once HAL
 * is up. Key messages go to input_HandleKeyEvent with scan code
 * HIWORD(lParam) & 0x1FF. WM_SYSCOMMAND swallows SC_MINIMIZE,
 * SC_NEXTWINDOW, SC_PREVWINDOW and SC_TASKLIST (unmasked wParam).
 *
 * @param hWnd   Window handle.
 * @param Msg    Message id.
 * @param wParam Message parameter 1.
 * @param lParam Message parameter 2.
 * @return Message result (DefWindowProcA for unhandled messages).
 *
 * Original: app_MainWndProc (app.c @ 0x587670).
 */
LRESULT CALLBACK app_MainWndProc_587670(HWND hWnd, UINT Msg,
                                        WPARAM wParam, LPARAM lParam) {
    switch (Msg) {
        case WM_CREATE:
            return 0;

        case WM_DESTROY:
            if (!boot_HalInitialized_6DF520) {
                return 0;
            }
            hal_Lock_56E930();
            app_IsShuttingDown_6DFB98 = 1;
            app_Instance_796620.isActive = 0;
            hal_Unlock_56E940();
            PostQuitMessage(0);
            return 0;

        case WM_ACTIVATEAPP:
            if (!boot_HalInitialized_6DF520 || app_IsShuttingDown_6DFB98) {
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            if (wParam) {
                hal_Lock_56E930();
                app_Instance_796620.isActive = 1;
                app_ShowWindow_587950();
                hal_RestoreDisplayMode_56EF20();
                if (!app_RendererState_790830.rendererType) {
                    glide_RestoreAllTextures_570FD0();
                }
                hal_Unlock_56E940();
                snd_SetTimerActive_593DBA(0);
                /* [WINDOWED-DEV] Re-assert keyboard focus whenever the app
                 * regains activation (alt-tab back, click after losing
                 * focus). See the ShowWindow-time seam in WinMain for why
                 * this matters for text entry. */
                if (d3d_WindowedMode_dev) {
                    SetFocus(hWnd);
                }
            } else {
                snd_SetTimerActive_593DBA(1);
                hal_Lock_56E930();
                app_Instance_796620.isActive = 0;
                if (!app_RendererState_790830.rendererType) {
                    ShowWindow(app_Instance_796620.handle, SW_MINIMIZE);
                }
                hal_ReleaseDisplayMode_56EF00();
                hal_Unlock_56E940();
            }
            return 1;

        case WM_SETCURSOR:
            if (boot_HalInitialized_6DF520) {
                SetCursor(NULL);
            }
            return 1;

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (!boot_HalInitialized_6DF520) {
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            /* flags=1 for key-DOWN (binary app_MainWndProc: WM_KEYDOWN/0x100 +
             * WM_SYSKEYDOWN/0x104 pass 1). input_PollKeyboard ORs 0x200 into the
             * drained .code when flags != 0, and rogueKeyboard_Update enqueues a
             * keypress + marks KeyState pressed for 0x200-set events. Passing 0
             * here (as an earlier port did) inverted down/up -- keys only
             * registered on release. See app.c:514/590. */
            input_HandleKeyEvent(
                (int)wParam, (int16_t)(HIWORD(lParam) & 0x1FF), 1);
            return 0;

        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (!boot_HalInitialized_6DF520) {
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            input_HandleKeyEvent(
                (int)wParam, (int16_t)(HIWORD(lParam) & 0x1FF), 0);
            return 0;

        case WM_SYSCOMMAND:
            switch (wParam) {
                case SC_MINIMIZE:
                case SC_NEXTWINDOW:
                case SC_PREVWINDOW:
                case SC_TASKLIST:
                    return 0;
                default:
                    return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }

        default:
            return DefWindowProcA(hWnd, Msg, wParam, lParam);
    }
}

/* ------------------------------------------------------------------ */
/*  app_CreateWindow_587880                                            */
/* ------------------------------------------------------------------ */

/** Original: app_WndClass_7ACEA0 (app.c .bss). Main-window class
 *  descriptor filled and registered by app_CreateWindow_587880. */
static WNDCLASSA app_WndClass_7ACEA0;

/**
 * @brief Registers the main window class and creates the main window.
 * @param lpWindowName Window title (passed in ECX).
 * @return 1 on success, 0 if RegisterClassA or CreateWindowExA failed.
 *
 * Original: app_CreateWindow (app.c @ 0x587880).
 */
char __fastcall app_CreateWindow_587880(LPCSTR lpWindowName) {
    int sysMetricsY, sysMetricsX;
    HINSTANCE instance = app_Instance_796620.instance;

    app_WndClass_7ACEA0.style         = 0;
    app_WndClass_7ACEA0.lpfnWndProc   = app_MainWndProc_587670;
    app_WndClass_7ACEA0.cbClsExtra    = 0;
    app_WndClass_7ACEA0.cbWndExtra    = 0;
    app_WndClass_7ACEA0.hInstance     = instance;
    app_WndClass_7ACEA0.hIcon         = LoadIconA(NULL, (LPCSTR)IDI_APPLICATION);
    app_WndClass_7ACEA0.hCursor       = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    app_WndClass_7ACEA0.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    app_WndClass_7ACEA0.lpszMenuName  = NULL;
    app_WndClass_7ACEA0.lpszClassName = HAL_CLASS_63E300;

    if (!RegisterClassA(&app_WndClass_7ACEA0)) {
        return 0;
    }

    sysMetricsY = GetSystemMetrics(SM_CYSCREEN);
    sysMetricsX = GetSystemMetrics(SM_CXSCREEN);
    /* Reimpl dev display: WS_OVERLAPPEDWINDOW (caption + system menu +
     * close) instead of the binary's WS_POPUP fullscreen, so the window
     * can be closed with the X button on a dev box. (Forced with
     * OPENSQUADRON_WINDOWED=1; the default is the faithful fullscreen path.)
     *
     * Use AdjustWindowRect so the *client* area matches the configured
     * x/yResolution (and the back-buffer size), not the outer window
     * size -- otherwise the title bar + borders eat into the rendered
     * viewport. Resolution is taken from app_settings_5F8898 which
     * WinMain may have overridden via CLI flags before this call. */
    if ( d3d_WindowedMode_dev )
    {
        /* Windowed dev: WS_OVERLAPPEDWINDOW (caption + system menu + close) so
         * the window can be closed with the X button on a dev box. Use
         * AdjustWindowRect so the *client* area matches x/yResolution. */
        RECT rc;
        rc.left   = 0;
        rc.top    = 0;
        rc.right  = (LONG)app_settings_5F8898.display.xResolution;
        rc.bottom = (LONG)app_settings_5F8898.display.yResolution;
        AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
        app_Instance_796620.handle = CreateWindowExA(
            0,
            HAL_CLASS_63E300,
            lpWindowName,
            WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT,
            rc.right - rc.left, rc.bottom - rc.top,
            NULL, NULL, instance, NULL);
    }
    else
    {
        /* Faithful fullscreen (OPENSQUADRON_WINDOWED=0): borderless WS_POPUP
         * covering the screen, matching the binary's fullscreen window. No
         * caption/border -- the DDSCL_EXCLUSIVE|FULLSCREEN primary owns the
         * display. */
        app_Instance_796620.handle = CreateWindowExA(
            WS_EX_APPWINDOW,
            HAL_CLASS_63E300,
            lpWindowName,
            WS_POPUP,
            0, 0,
            sysMetricsX, sysMetricsY,
            NULL, NULL, instance, NULL);
    }

    if (app_Instance_796620.handle == NULL) {
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  app_ShowWindow_587950                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Shows (SW_SHOWNORMAL) and repaints the main window.
 *
 * Original: app_ShowWindow (app.c @ 0x587950).
 */
void __cdecl app_ShowWindow_587950(void) {
    ShowWindow(app_Instance_796620.handle, SW_SHOWNORMAL);
    UpdateWindow(app_Instance_796620.handle);
}

/* ------------------------------------------------------------------ */
/*  app_GetWindowName_588170                                           */
/* ------------------------------------------------------------------ */

/** Original: app_GetWindowName (app.c @ 0x588170).
 *
 *  Parses GetCommandLineA(): drops the path prefix, strips the
 *  extension and any trailing args, uppercases. Returns into the
 *  static buffer (or "HAL" if GetCommandLineA returns NULL). */
char *app_GetWindowName_588170(void) {
    const char *cmdLine;
    char       *lastBackslash;
    char       *exeName;
    char       *dotPos;
    char       *spacePos;

    cmdLine = GetCommandLineA();
    if (cmdLine == NULL) {
        return (char *)HAL_63E410;
    }

    strncpy(app_CommandLineBuffer_6DF524, cmdLine,
            sizeof(app_CommandLineBuffer_6DF524) - 1);
    app_CommandLineBuffer_6DF524[sizeof(app_CommandLineBuffer_6DF524) - 1] = '\0';

    lastBackslash = strrchr(app_CommandLineBuffer_6DF524, '\\');
    if (lastBackslash != NULL) {
        exeName = lastBackslash + 1;
    } else {
        exeName = app_CommandLineBuffer_6DF524;
    }

    dotPos = strrchr(app_CommandLineBuffer_6DF524, '.');
    if (dotPos != NULL) {
        *dotPos = '\0';
    }

    spacePos = strchr(app_CommandLineBuffer_6DF524, ' ');
    if (spacePos != NULL) {
        *spacePos = '\0';
    }

    _strupr(exeName);
    return exeName;
}

/* ------------------------------------------------------------------ */
/*  app_ApplySettings_588070                                           */
/* ------------------------------------------------------------------ */

/* boot_GameThreadId_6DF51C lives in boot.lib (boot_lifecycle.c); the debug
 * font is (re)initialised against the game thread after every mode change. */
extern int boot_GameThreadId_6DF51C;

/**
 * @brief Tear down + rebuild the display (and sound) for a new screen config.
 *
 * Shuts the sound subsystem and HAL down, frees the secondary heap blocks,
 * then re-establishes the display mode at the requested resolution / viewport
 * and (if sound is enabled and channels are requested) restarts the mixer.
 * On full success the active launch-config (@c app_Settings_7905C8) is updated
 * with the new display / graphics / sound records. Called per frontend screen
 * by @c game_RunFrontend_43C230.
 *
 * @param displaySettings  Resolution / colour-depth / vsync to apply.
 * @param graphicsSettings Viewport scale + renderer flags.
 * @param soundSettings    Mixer frequency / channels / quality.
 * @return 1 if the display mode was (re)established, 0 on failure.
 *
 * Original: app_ApplySettings (app.c @ 0x588070).
 */
char __fastcall app_ApplySettings_588070(struct app_display_settings *displaySettings,
                                         struct app_graphics_settings *graphicsSettings,
                                         struct app_sound_settings *soundSettings) {
    snd_ShutdownKeepDevice_593D7B();
    hal_Shutdown_56EED0();
    if (gsys_FreeSecondaryBlocks_5846C0()) {
        if (hal_SetDisplayMode_56EDD0(displaySettings->xResolution,
                                      displaySettings->yResolution,
                                      displaySettings->colorDepth,
                                      graphicsSettings->viewportScaleX,
                                      graphicsSettings->viewportScaleY,
                                      0,
                                      displaySettings->vsync,
                                      app_RendererState_790830.rendererType,
                                      graphicsSettings->flags)) {
            hal_InitDebugFont_56F650(boot_GameThreadId_6DF51C);
            if (!app_SoundEnabled_6DF510) {
                return 1;
            }
            if (!soundSettings->maxChannels) {
                return 1;
            }
            if (!snd_Startup_593CC1(soundSettings->frequency,
                                    soundSettings->maxChannels,
                                    soundSettings->maxMelodicVoices,
                                    soundSettings->maxStreamingVoices,
                                    (uint16_t)soundSettings->config,
                                    (char)soundSettings->levelFlags)) {
                app_Settings_7905C8->display = *displaySettings;
                app_Settings_7905C8->graphics = *graphicsSettings;
                app_Settings_7905C8->sound = *soundSettings;
                return 1;
            }
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  app_GetSystemInfo_587C20                                           */
/* ------------------------------------------------------------------ */

/** Original: app_GetSystemInfo (app.c @ 0x587C20). */
char app_GetSystemInfo_587C20(void) {
    SYSTEM_INFO   sysInfo;
    OSVERSIONINFO verInfo;

    memset(&verInfo, 0, sizeof(verInfo));
    verInfo.dwOSVersionInfoSize = sizeof(verInfo);
#pragma warning(push)
#pragma warning(disable: 4996) /* GetVersionExA deprecated; faithful port */
    GetVersionExA(&verInfo);
#pragma warning(pop)

    switch (verInfo.dwPlatformId) {
        case VER_PLATFORM_WIN32s:
            return 0;
        case VER_PLATFORM_WIN32_WINDOWS:
            app_Instance_796620.systemInfo.minorVersion = (int)verInfo.dwMinorVersion;
            app_Instance_796620.systemInfo.platformType =
                (verInfo.dwMinorVersion == 10) ? 1 : 0;
            break;
        case VER_PLATFORM_WIN32_NT:
            app_Instance_796620.systemInfo.platformType = 2;
            app_Instance_796620.systemInfo.minorVersion = (int)verInfo.dwMinorVersion;
            break;
        default:
            goto skipVersionFields;
    }
    app_Instance_796620.systemInfo.majorVersion = (int)verInfo.dwMajorVersion;
    app_Instance_796620.systemInfo.buildNumber  = (int)(verInfo.dwBuildNumber & 0xFFFF);

skipVersionFields:
    GetSystemInfo(&sysInfo);
    app_Instance_796620.systemInfo.allocationGranularity = (int)sysInfo.dwAllocationGranularity;
    app_Instance_796620.systemInfo.pageSize              = (int)sysInfo.dwPageSize;
    app_Instance_796620.systemInfo.activeProcessorMask   = (int)(uintptr_t)sysInfo.dwActiveProcessorMask;
    app_Instance_796620.systemInfo.numberOfProcessors    = (int)sysInfo.dwNumberOfProcessors;

    if (sysInfo.dwProcessorType == PROCESSOR_INTEL_386) {
        app_Instance_796620.systemInfo.processorType = 0;
        app_Instance_796620.systemInfo.processorFreq = 0;
        return 1;
    } else if (sysInfo.dwProcessorType == PROCESSOR_INTEL_486) {
        app_Instance_796620.systemInfo.processorType = 1;
        app_Instance_796620.systemInfo.processorFreq = 0;
        return 1;
    } else {
        if (sysInfo.dwProcessorType == PROCESSOR_INTEL_PENTIUM) {
            app_Instance_796620.systemInfo.processorType = 2;
        } else {
            app_Instance_796620.systemInfo.processorType = -1;
        }
        app_Instance_796620.systemInfo.processorFreq =
            (uint16_t)boot_MeasureProcessorFrequency_587B10();
        return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  app_EnumerateGraphicsDevices (in app layer, not boot.lib)          */
/* ------------------------------------------------------------------ */

/** Real port of @c boot_EnumerateGraphicsDevices_587D60 (boot.c @
 *  0x587D60), placed in the app layer to avoid a reverse
 *  @c boot -> @c d3d dependency edge. The binary calls this from
 *  WinMain right before @c app_SelectGraphicsDevice; we keep that
 *  ordering.
 *
 *  Glide enumeration is dropped (no Glide support in the reimpl).
 *  The D3D part is d3d_EnumerateDevices_57B8C0, which fills
 *  @c boot_DeviceList_6DF628 with up to four D3D-capable devices. */
static HRESULT app_EnumerateGraphicsDevices(void) {
    boot_DeviceList_6DF628.sst_count = 0;
    /* Glide skipped. */
    return d3d_EnumerateDevices_57B8C0(&boot_DeviceList_6DF628);
}

/* ------------------------------------------------------------------ */
/*  WinMain                                                            */
/* ------------------------------------------------------------------ */

#include <stdlib.h>   /* wcstombs */
/* [WINDOWED-DEV] Override the CRT assertion handler so a failed assert() LOGS
 * and CONTINUES instead of popping a modal Abort/Retry/Ignore dialog and
 * aborting. With the whole flight/mission cluster co-linked into the exe, its
 * many pro-tem `assert(0 && "... not implemented")` stubs would each halt a
 * run. assert() calls _wassert; defining our own makes every assert() in the
 * exe + statically-linked cluster non-fatal (mirrored into the app log so we
 * still see which stub fired). The CRT lib also defines _wassert, so the exe
 * links with /FORCE:MULTIPLE to take this definition.
 * Scope, measured rather than assumed: every one of the 125 library
 * .vcxproj files (and the app project) defines NDEBUG in its Release
 * configuration, so assert() expands to ((void)0) there and this override
 * is reached only from Debug builds. Release therefore has no
 * log-and-continue coverage and never traps on an assert -- it falls
 * through the failed precondition and keeps running, which is what the
 * retail binary does as well. The definition is deliberately left
 * un-gated (no #ifdef _DEBUG) so the symbol exists in both configurations
 * and the /FORCE:MULTIPLE link resolves identically. */
void __cdecl _wassert(wchar_t const *expr, wchar_t const *file, unsigned line)
{
    /* De-duplicate: hot-path stubs (e.g. per-frame input polls) assert every
     * frame; log each distinct assertion SITE only once so the log stays
     * readable while still surfacing the full set of stubs the run hit. */
    static char seen[256][160];
    static int  seenCount = 0;
    char e[400] = { 0 };
    char f[200] = { 0 };
    char key[220];
    char buf[640];
    int  i;

    if (file) {
        (void)wcstombs(f, file, sizeof(f) - 1);
    }
    sprintf(key, "%s:%u", f, line);
    for (i = 0; i < seenCount; ++i) {
        if (strcmp(seen[i], key) == 0) {
            return;   /* already reported this site */
        }
    }
    if (seenCount < 256) {
        strncpy(seen[seenCount], key, sizeof(seen[0]) - 1);
        seen[seenCount][sizeof(seen[0]) - 1] = '\0';
        ++seenCount;
    }
    if (expr) {
        (void)wcstombs(e, expr, sizeof(e) - 1);
    }
    sprintf(buf, "[assert-continue] %s  (%s)", e, key);
    app_LogMessage_587A10(buf);
}

#ifdef _DEBUG
/* [RTC-DIAG] Debug-only /RTC1 error hook. Without it a Run-Time Check failure
 * pops a modal Abort/Retry/Ignore box that names the corrupted variable but NOT
 * the function it lives in -- useless when two functions in the same
 * translation unit declare identically-named locals. The hook logs
 * file:line + the rendered message and returns 0 (continue), so a single run
 * surfaces every distinct check site instead of stopping at the first.
 * SCAFFOLDING -- remove once the aiMovement stack-corruption thread closes. */
#include <rtcapi.h>
#include <stdarg.h>

static int __cdecl osq_RtcErrorHandler_dev(int errType,
                                           const wchar_t *filename,
                                           int linenumber,
                                           const wchar_t *moduleName,
                                           const wchar_t *format, ...)
{
    static char seen[128][192];
    static int  seenCount = 0;
    wchar_t wmsg[512];
    char    msg[512] = { 0 };
    char    f[220]   = { 0 };
    char    key[256];
    char    buf[900];
    va_list ap;
    int     i;

    (void)moduleName;

    if (filename) {
        (void)wcstombs(f, filename, sizeof(f) - 1);
    }
    /* /RTCs stack-variable checks pass filename == NULL and linenumber == 0,
     * so "%d@%s:%d" collapsed to the SAME key ("2@:0") for every stack
     * corruption anywhere in the process. The dedupe below then reported the
     * first one and silently swallowed every other site -- which made a
     * corruption that fires many times per frame look like a once-per-run
     * rarity, and hid a second corrupting site behind the first. Discriminate
     * by the reporting frame instead: frame #4 is the function whose epilogue
     * tripped the check (#0 is this handler, #3 is _RTC_CheckStackVars). */
    if (filename) {
        sprintf(key, "%d@%s:%d", errType, f, linenumber);
    } else {
        void  *keyFrames[8];
        USHORT keyDepth = CaptureStackBackTrace(0, 8, keyFrames, NULL);
        sprintf(key, "%d@frame:%p", errType,
                (keyDepth > 4) ? keyFrames[4] : (void *)0);
    }
    for (i = 0; i < seenCount; ++i) {
        if (strcmp(seen[i], key) == 0) {
            return 0;   /* already reported this site -- keep running */
        }
    }
    if (seenCount < 128) {
        strncpy(seen[seenCount], key, sizeof(seen[0]) - 1);
        seen[seenCount][sizeof(seen[0]) - 1] = '\0';
        ++seenCount;
    }

    if (format) {
        va_start(ap, format);
        _vsnwprintf(wmsg, (sizeof(wmsg) / sizeof(wmsg[0])) - 1, format, ap);
        va_end(ap);
        wmsg[(sizeof(wmsg) / sizeof(wmsg[0])) - 1] = L'\0';
        (void)wcstombs(msg, wmsg, sizeof(msg) - 1);
    }
    sprintf(buf, "[RTC#%d] %s  at %s:%d", errType, msg, f, linenumber);
    app_LogMessage_587A10(buf);
    {
        FILE *fp = fopen("RTC_DIAG.LOG", "a");
        if (fp) {
            /* /RTCs stack checks pass no filename/line, so the caller chain is
             * the only way to name the offending function. Symbolize it. */
            void  *frames[12];
            USHORT n = CaptureStackBackTrace(0, 12, frames, NULL);
            USHORT k;
            static int symReady = 0;
            HANDLE proc = GetCurrentProcess();
            char   symBuf[sizeof(SYMBOL_INFO) + 256];
            SYMBOL_INFO *sym = (SYMBOL_INFO *)symBuf;
            DWORD64 disp64;

            fprintf(fp, "%s\n", buf);
            if (!symReady) {
                SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
                SymInitialize(proc, NULL, TRUE);
                symReady = 1;
            }
            memset(sym, 0, sizeof(symBuf));
            sym->SizeOfStruct = sizeof(SYMBOL_INFO);
            sym->MaxNameLen   = 255;
            for (k = 0; k < n; ++k) {
                disp64 = 0;
                if (SymFromAddr(proc, (DWORD64)(uintptr_t)frames[k], &disp64, sym)) {
                    fprintf(fp, "    #%u %p  %s +0x%llx\n",
                            (unsigned)k, frames[k], sym->Name,
                            (unsigned long long)disp64);
                } else {
                    fprintf(fp, "    #%u %p  <unresolved>\n",
                            (unsigned)k, frames[k]);
                }
            }
            fclose(fp);
        }
    }
    return 0;   /* 0 = continue execution, no modal dialog, no debug break */
}
#endif /* _DEBUG */

/** Original: WinMain (app.c @ 0x588200). */
int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                     LPSTR lpCmdLine, int nShowCmd) {
    MSG  msg;
    char windowName[512];
    char buffer[640];
    int  halInitOk = 0;   /* windowed-stub mode: set when dd_Initialize + hal_InitRenderer succeed */

    (void)hPrevInstance;
    (void)nShowCmd;

#ifdef _DEBUG
    /* [RTC-DIAG] scaffolding -- see osq_RtcErrorHandler_dev above. */
    (void)_RTC_SetErrorFuncW(osq_RtcErrorHandler_dev);
#endif

    /* Phase 1: app_Instance bootstrap. */
    app_Instance_796620.instance    = hInstance;
    app_Instance_796620.commandLine = lpCmdLine;

    strncpy(windowName, app_GetWindowName_588170(), sizeof(windowName) - 1);
    windowName[sizeof(windowName) - 1] = '\0';

    app_RendererState_790830.rendererType  = 0xFF;
    boot_HalInitialized_6DF520                  = 0;
    app_Instance_796620.debugWindowEnabled = 0;

    /* Phase 2: debug console and log-file setup, as in the binary: the console
     * is always enabled here (the binary requires <EXE>_ENABLE_LOG) and depends on the
     * class registration succeeding; the log file by <EXE>_ENABLE_LOGFILE or by
     * the console being on. */
    if (appDebug_RegisterClass_58A540()) {
        app_Instance_796620.debugWindowEnabled = 1;
    }
    sprintf(buffer, "%s_ENABLE_LOGFILE", windowName);
    if (GetEnvironmentVariableA(buffer, NULL, 0) > 0 || app_Instance_796620.debugWindowEnabled) {
        app_Instance_796620.logEnabled = 1;
        sprintf(buffer, "%s.LOG", windowName);
        (void)app_LogApplicationStart_587970(buffer);
        if (app_Instance_796620.debugWindowEnabled) {
            boot_DebugPrintHook_dev = appDebug_Print_589E50;
            app_Instance_796620.debugWindow =
                appDebug_CreateConsole_58A3E0("MAIN_LOG", 0, 0, 80, 30, 120, 200, 1);
        }
    } else {
        app_Instance_796620.logEnabled = 0;
    }
    /* boot_GameThreadProc_587D80 calls hal_InitDebugFont_56F650(thread index)
     * in the original; boot cannot reference hal, so the call goes through
     * this hook. The int return value is unused by that call site. */
    boot_InitDebugFontHook_dev = (boot_InitDebugFontFn)hal_InitDebugFont_56F650;
    app_LogMessage_587A10("OpenSquadron -- WinMain");

    /* Route gsys's log into the app log. gsys sits below the app and never
     * calls upward on its own, so it takes a sink instead; without one its
     * messages reach only printf, which a windowed build discards. That
     * silently swallowed the allocator's guard-damage reports -- the engine's
     * one warning that something has written past an allocation. */
    gsys_SetLogSink(osq_GsysLogSink);

    /* Display-mode selection. Fullscreen is the default, as in the original
     * binary; running in a window is a forced mode. The static default in
     * d3d_render.c is 0 (fullscreen). The env var selects bidirectionally:
     *   OPENSQUADRON_WINDOWED=1 -> windowed
     *   OPENSQUADRON_WINDOWED=0 -> fullscreen, the binary's own path
     *   (env var unset)         -> the static default (= fullscreen) */
    sprintf(buffer, "%s_WINDOWED", windowName);
    {
        char value[8] = {0};
        DWORD got = GetEnvironmentVariableA(buffer, value, sizeof(value));
        if (got > 0 && got < sizeof(value)) {
            if (value[0] == '0') {
                d3d_WindowedMode_dev = 0;
                app_LogMessage_587A10("[display] OPENSQUADRON_WINDOWED=0 -- fullscreen");
            } else {
                d3d_WindowedMode_dev = 1;
                app_LogMessage_587A10("[display] OPENSQUADRON_WINDOWED=1 -- windowed");
            }
        }
    }

    /* Phase 3: window class + window. */
    if (!app_CreateWindow_587880(windowName)) {
        return 0;
    }

    /* Phase 4: system info (OS + CPU). */
    app_GetSystemInfo_587C20();

    /* Faithful: WinMain logs the detected platform + CPU straight after
     * app_GetSystemInfo. processorFreq is what game_AutoDetectQuality_475368
     * later thresholds to pick low-FX mode (<= 210 MHz) and the LOD level,
     * so a bad calibration is only visible through this line. */
    {
        const char *cpuName;
        const char *osName;

        if (app_Instance_796620.systemInfo.processorType) {
            if (app_Instance_796620.systemInfo.processorType == 1) {
                cpuName = X486_63E698;
            } else {
                cpuName = PENTIUM_63E690;
                if (app_Instance_796620.systemInfo.processorType != 2)
                    cpuName = UNKNOWN_63E688;
            }
        } else {
            cpuName = X386_63E69C;
        }

        if (app_Instance_796620.systemInfo.platformType) {
            osName = WIN_98_63E680;
            if (app_Instance_796620.systemInfo.platformType != 1)
                osName = WIN_NT_63E67C;
        } else {
            osName = WIN_95_63E684;
        }

        app_LogPrintf_587A50(
            "System information:\nWindows %s Version %d.%d Build %d\n%d processor(s) (%s,%dMhz)\n\n",
            osName,
            app_Instance_796620.systemInfo.majorVersion,
            app_Instance_796620.systemInfo.minorVersion,
            app_Instance_796620.systemInfo.buildNumber,
            app_Instance_796620.systemInfo.numberOfProcessors,
            cpuName,
            app_Instance_796620.systemInfo.processorFreq);
    }

    /* Phase 5: settings + game-thread proc.
     *
     * Faithful: the binary calls app_ParseCommandLine_46BD9F here (after the
     * window is created) to fold the command-line switches + the registry
     * "SoundCard" flag into the launch config; it returns &app_settings_5F8898.
     * The OPENSQUADRON_WINDOWED override was already applied above (before the
     * window was sized).
     *
     * The game-thread proc is the real game_ThreadProc_46CC00 (game.lib): it
     * runs the faithful boot chain (FettMain_Initialize_4DBF00 -> game_InitLecShare
     * -> ApplicationRun -> InitFettModules -> game_MainLoop_46CC75). */
    app_Settings_7905C8 = app_ParseCommandLine_46BD9F(lpCmdLine);
    app_Settings_7905C8->gameThreadProc = game_ThreadProc_46CC00;

    /* Phase 6: gsys memory manager (gsys_CreateThread allocates the
     * thread descriptor via gsys_Malloc), thread manager, then the
     * game thread. The binary uses a 64 MB heap budget. */
    if (!gsys_InitializeMemoryManager_5845B0(0x4000000)) {
        app_FatalError_587640("Could not initialize gsys memory manager.");
        return 0;
    }
    if (!gsys_InitializeThreadManager_588760()) {
        app_FatalError_587640("Could not initialize gsys thread manager.");
        return 0;
    }

    /* Phase 6.25: file system + resource manager.
     *
     * Faithful to binary WinMain @ 0x588200, lines 311276-311285. The
     * splash code path needs DATA.HDR/DAT loaded so that
     * fonts_LoadDefinition can locate "credits" + "credits_mm1..mm7"
     * inside the DATA archive. dirName / headerFileName / dataFileName
     * / cacheSize come from app_settings_5F8898's static defaults --
     * they already match the binary's defaults. */
    if (!gsys_InitializeFileSystem_5891A0(app_Settings_7905C8->dirName)) {
        app_FatalError_587640("Could not initialize gsys file system.");
        return 0;
    }
    app_LogMessage_587A10("[boot] gsys file system OK");

    if (!gsys_SetupPCResourceManager_586A00(
            (unsigned int)app_Settings_7905C8->cacheSize, 0,
            app_Settings_7905C8->headerFileName,
            app_Settings_7905C8->dataFileName)) {
        app_FatalError_587640("Could not initialize gsys resource manager.");
        return 0;
    }
    app_LogMessage_587A10("[boot] gsys resource manager OK");

    /* Phase 6.3: DirectInput. Faithful to binary WinMain @ 0x588200 --
     * input_Init_586050 runs after the gsys resource manager and before
     * snd_Initialize. Creates the DirectInput device + brings up the
     * mouse/joystick/keyboard state so WM_KEY* dispatch through input.lib has a
     * destination. */
    /* [WINDOWED-DEV] In windowed mode the WS_POPUP render window does not hold
     * reliable foreground activation, so tell input.lib to acquire the keyboard
     * with DISCL_BACKGROUND (else input_PollKeyboard bails before draining the
     * WM event buffer whenever focus lapses -> keys only register while the
     * mouse moves over the window). Must be set before input_Init_586050/di_InitKeyboard. */
    {
        extern int input_WindowedKeyboardCoop_dev;   /* input.lib */
        input_WindowedKeyboardCoop_dev = d3d_WindowedMode_dev;
    }
    (void)input_Init_586050();

    /* Phase 6.4: sound (MoSysFX). Faithful: WinMain brings up snd_Initialize
     * after the resource manager and before the window/DDraw. With the static
     * defaults (sound.maxChannels = 20) sound is enabled, so this creates the
     * real DirectSound device + the MMX mixer; a zero-channel config disables
     * it. The binary app_FatalError()s on failure -- the reimpl instead logs +
     * continues without sound so a dev box lacking a usable DirectSound device
     * still reaches the menu. */
    if (!app_Settings_7905C8->sound.maxChannels) {
        app_SoundEnabled_6DF510 = 0;
        app_LogMessage_587A10("[snd] sound disabled (maxChannels == 0)");
    } else {
        app_SoundEnabled_6DF510 = 1;
        if (snd_Initialize_593C34(
                app_Settings_7905C8->sound.frequency,
                app_Settings_7905C8->sound.maxChannels,
                app_Settings_7905C8->sound.maxMelodicVoices,
                app_Settings_7905C8->sound.maxStreamingVoices,
                1,
                (uint16_t)app_Settings_7905C8->sound.config,
                (char)app_Settings_7905C8->sound.levelFlags,
                (int)(intptr_t)app_Instance_796620.handle)) {
            app_SoundEnabled_6DF510 = 0;
            app_LogMessage_587A10("[snd] snd_Initialize FAILED -- continuing without sound");
        } else {
            app_LogMessage_587A10("[snd] MoSysFX sound initialized");
        }
    }

    /* Phase 6.5: show the window BEFORE DirectDraw bring-up.
     *
     * The binary's WinMain creates a WS_POPUP fullscreen-styled
     * window and shows it before dd_Initialize takes over via
     * DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE. The cooperative-level
     * dance assumes a visible window.
     *
     * Critical for the windowed-mode dev override
     * (d3d_WindowedMode_dev = 1): the windowed path binds an
     * IDirectDrawClipper to the HWND -- if the window is hidden
     * when that happens, the clipper's client-rect query yields
     * an empty/invalid rect, every per-frame Blt clips to nothing,
     * and the screen stays black. Showing the window first makes
     * the clipper see real client coords. */
    app_ShowWindow_587950();

    /* [WINDOWED-DEV] ShowWindow(SW_SHOWNORMAL) does not guarantee this
     * process becomes the Win32 foreground/focus owner -- particularly
     * when the exe is launched from another process (a script, a
     * launcher, a debugger) rather than an interactive double-click.
     * Without real foreground+focus, WM_KEYDOWN never reaches
     * app_MainWndProc, which silently kills text entry (menu name-entry
     * fields, Enter-to-confirm) even though DirectInput's focus-
     * independent GetDeviceState poll still drives menu-button nav fine
     * -- see project_keyboard_text_toascii_fix's "windowed-dev focus
     * flap" note. Force it explicitly in the dev override. */
    if (d3d_WindowedMode_dev) {
        SetForegroundWindow(app_Instance_796620.handle);
        SetFocus(app_Instance_796620.handle);
    }

    /* Phase 7: device enumeration + DDraw + HAL bring-up.
     *
     * Best-effort: failures fall through to a windowed fallback. WinMain
     * still registers the window / spawns the game thread / runs the
     * message loop, but the game thread's per-frame BeginFrame/PresentFrame
     * calls only do real work when hal_Initialized is set. Lets us
     * smoke-test on dev machines without a fullscreen-capable D3D device. */
    {
        HRESULT hr = app_EnumerateGraphicsDevices();
        app_LogPrintf_587A50("[boot] DDraw enumeration HRESULT=0x%08X, devices=%u\n",
                             (unsigned)hr,
                             (unsigned)d3d_DDState_6D26E8.ddDeviceCount);

        /* Faithful `unk_704CD8 = deviceList` (normally done by
         * app_SelectGraphicsDevice_46BB80, not fully ported): expose the
         * enumerated device list to game.lib so the config video-tab mode
         * probe (game_InitFettDefaults) can read driver names + resolutions. */
        game_GfxDeviceList_704CD8 = &boot_DeviceList_6DF628;

        /* TARGET (original WinMain, 0x588200): the launch config carries the
         * selector and WinMain runs it right after parsing the command line:
         *
         *   app_Settings_7905C8 = app_ParseCommandLine_46BD9F(app_Instance_796620.commandLine);
         *   if (app_Settings_7905C8->findGraphicsDeviceProc) {
         *       boot_EnumerateGraphicsDevices_587D60();
         *       app_Settings_7905C8->findGraphicsDeviceProc(&boot_DeviceList_6DF628);
         *   }
         *
         * with app_settings_5F8898.findGraphicsDeviceProc = app_SelectGraphicsDevice_46BB80
         * (libs/app: honours -d, the registry VDEVICE value and the first-run latch,
         * stores the list in game_GfxDeviceList_704CD8). Restore this flow together
         * with the renderer lookup below once the Glide/D3D device enumeration is
         * ported; until then the device is forced to the first D3D board. */
        /* app_SelectGraphicsDevice_46BB80 (not fully ported) normally resolves
         * the selected device index from the registry / cmdline against the
         * enumerated list; for a single enumerated device it is 0. The launch
         * config default is 0xFF, which would make game_InitFettDefaults' mode
         * probe read resolutions[255] out of bounds -- select device 0. */
        if (boot_DeviceList_6DF628.sst_count > 0)
            app_settings_5F8898.graphics.deviceIndex = 0;

        if (d3d_DDState_6D26E8.ddDeviceCount > 0) {
            uint8_t  rendererType = 1; /* hardcode D3D. */
            uint8_t  boardIndex   = 0;
            /* TARGET (original WinMain, after app_ShowWindow_587950):
             *   uint8_t rendererType = app_GetRendererType_588710();
             *   uint8_t boardIndex   = (app_Settings_7905C8->graphics.deviceIndex == 0xFF)
             *                              ? 0
             *                              : boot_DeviceList_6DF628.board_index[app_Settings_7905C8->graphics.deviceIndex];
             *   dd_Initialize_5812C0(rendererType,
             *                        (app_Settings_7905C8->graphics.forceFeedback & 0x80000000) != 0,
             *                        boardIndex);
             */
            int      colorDepth   = (int)app_Settings_7905C8->display.colorDepth;
            int      vsyncFlag    = app_Settings_7905C8->display.vsync;
            char     gfxFlags     = (char)app_Settings_7905C8->graphics.flags;

            app_RendererState_790830.rendererType = rendererType;

            /* Install the D3D backend vtable into the HAL backend-dispatch seam
             * before dd_Initialize / hal_InitRenderer dispatch through it. (The
             * binary inlines the backend; the reimpl HAL routes via an installed
             * vtable -- this is that install, not in the original WinMain.) */
            (void)d3d_Init();

            if (dd_Initialize_5812C0(rendererType, 0, boardIndex)) {
                app_LogMessage_587A10("[boot] dd_Initialize OK");
                if (hal_InitRenderer_56EB10(
                        app_Settings_7905C8->display.xResolution,
                        app_Settings_7905C8->display.yResolution,
                        colorDepth,
                        (int16_t)app_Settings_7905C8->graphics.viewportScaleX,
                        (int16_t)app_Settings_7905C8->graphics.viewportScaleY,
                        0,
                        vsyncFlag,
                        rendererType,
                        gfxFlags,
                        boardIndex)) {
                    app_LogMessage_587A10("[boot] hal_InitRenderer OK");
                    /* Pick a friendly clear colour so smoke tests can
                     * see at-a-glance that the frame loop is running. */
                    (void)hal_SetClearColor_56EA70(48, 96, 128);
                    halInitOk = 1;
                } else {
                    app_LogMessage_587A10("[boot] hal_InitRenderer FAILED -- continuing windowed-stub");
                }
            } else {
                app_LogMessage_587A10("[boot] dd_Initialize FAILED -- continuing windowed-stub");
            }
        } else {
            app_LogMessage_587A10("[boot] no DDraw devices enumerated -- windowed-stub mode");
        }
    }

    /* Phase 8: spawn the game thread. */
    if (!boot_StartGameThread_587DB0()) {
        app_FatalError_587640("Could not start game thread.");
        return 0;
    }
    if (halInitOk) {
        boot_HalInitialized_6DF520 = 1;
    }

    /* Phase 9: classic Win32 message loop.
     * (ShowWindow moved up to phase 6.5 -- before dd_Initialize --
     * so the windowed-mode clipper sees a visible HWND.) */
    while (GetMessageA(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    /* Phase 10: shutdown. */
    boot_Shutdown_587F40();
    if (halInitOk) {
        /* Stops the hook timer and tears down the renderer (hal_RenderShutdown
         * is only valid after a successful hal_InitRenderer). */
        hal_RenderShutdown_56EE50();
    }
    dd_ShutdownDirectDraw_5814E0();   /* releases only non-NULL interfaces */
    /* Tear down the sound subsystem (paired with the Phase 6.4 snd_Initialize).
     * Idempotent + safe when sound was disabled / failed to init. */
    snd_ShutdownFull_593D46();
    gsys_ShutdownMemoryManager_5845F0();
    app_LogMessage_587A10("OpenSquadron -- WinMain exit");

    if (app_Instance_796620.debugWindowEnabled) {
        appDebug_DestroyAll_58A5F0();
    }
    return (int)msg.wParam;
}
