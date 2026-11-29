/**
 * @file app.c
 * @brief app.lib translation unit -- the Win32 application/WinMain
 *        bootstrap layer: main window creation + message pump,
 *        command-line parsing, graphics-device selection, launch-config
 *        storage, LOD level switching, system-info detection, and
 *        thread-safe environment-variable wrappers.
 *
 * Faithful 1:1 port of app.c (D:\Scoundrel\Code\RoguePC\src\App\).
 */

#include "internal/app_internal.h"

/* GetVersionExA is flagged deprecated by the toolset; the original engine
 * uses it (via app_GetSystemInfo) to detect the Win9x/NT platform family.
 * Suppress the deprecation locally -- the faithful port keeps the call. */
#pragma warning(push)
#pragma warning(disable: 4996)

char __cdecl app_GetSystemInfo_587C20(void)
{
    SYSTEM_INFO     sysInfo;
    OSVERSIONINFOA  verInfo;

    memset(&verInfo, 0, sizeof(verInfo));
    verInfo.dwOSVersionInfoSize = sizeof(verInfo);
    GetVersionExA(&verInfo);

    switch (verInfo.dwPlatformId)
    {
    case VER_PLATFORM_WIN32s:
        return 0;
    case VER_PLATFORM_WIN32_WINDOWS:
        app_Instance_796620.systemInfo.minorVersion = verInfo.dwMinorVersion;
        app_Instance_796620.systemInfo.platformType = (verInfo.dwMinorVersion == 10);
        break;
    case VER_PLATFORM_WIN32_NT:
        app_Instance_796620.systemInfo.platformType = 2;
        app_Instance_796620.systemInfo.minorVersion = verInfo.dwMinorVersion;
        break;
    default:
        goto skip_version_fields;
    }
    app_Instance_796620.systemInfo.majorVersion = verInfo.dwMajorVersion;
    app_Instance_796620.systemInfo.buildNumber = LOWORD(verInfo.dwBuildNumber);

skip_version_fields:
    GetSystemInfo(&sysInfo);
    app_Instance_796620.systemInfo.allocationGranularity = (int)sysInfo.dwAllocationGranularity;
    app_Instance_796620.systemInfo.pageSize              = (int)sysInfo.dwPageSize;
    app_Instance_796620.systemInfo.activeProcessorMask   = (int)sysInfo.dwActiveProcessorMask;
    app_Instance_796620.systemInfo.numberOfProcessors    = (int)sysInfo.dwNumberOfProcessors;

    if (sysInfo.dwProcessorType == PROCESSOR_INTEL_386)
    {
        app_Instance_796620.systemInfo.processorType = 0;
        app_Instance_796620.systemInfo.processorFreq = 0;
        return 1;
    }
    else if (sysInfo.dwProcessorType == PROCESSOR_INTEL_486)
    {
        app_Instance_796620.systemInfo.processorType = 1;
        app_Instance_796620.systemInfo.processorFreq = 0;
        return 1;
    }
    else
    {
        if (sysInfo.dwProcessorType == PROCESSOR_INTEL_PENTIUM)
            app_Instance_796620.systemInfo.processorType = 2;
        else
            app_Instance_796620.systemInfo.processorType = -1;
        app_Instance_796620.systemInfo.processorFreq = (uint16_t)boot_MeasureProcessorFrequency_587B10();
        return 1;
    }
}

#pragma warning(pop)

void __stdcall app_SelectGraphicsDevice_46BB80(struct hal_device_list *deviceList)
{
    /* Both buffers are 64 bytes: registry_ReadAppValue_4D9F40 is called
     * with a 64-byte limit. Byte 0 is seeded from an empty-string constant
     * and the remaining 63 bytes are zeroed. The registry read results are
     * not consumed. */
    char    requestedDevice[64];
    uint8_t requestedDriver[64];
    int     v9;
    int     v10;

    requestedDevice[0] = app_EmptyString_64B220;
    memset(&requestedDevice[1], 0, 63u);
    requestedDriver[0] = (uint8_t)app_EmptyString_64B224;
    memset(&requestedDriver[1], 0, 63u);

    if (app_CmdLineConfig_5F8870.d3dFirstRun)
    {
        app_CmdLineConfig_5F8870.d3dFirstRun = 0;
        game_GfxDeviceList_704CD8 = deviceList;
        registry_ReadAppValue_4D9F40((LPBYTE)requestedDevice, VDEVICE_5F890C, 64);
        registry_ReadAppValue_4D9F40(requestedDriver, DRIVER_5F8914, 64);
    }

    if (app_CmdLineConfig_5F8870.d3dDeviceIndex >= -1)
    {
        v10 = (app_CmdLineConfig_5F8870.d3dDeviceIndex >= 0) ? 2 : 1;

        for (v9 = 0; (uint8_t)v9 < (int)deviceList->sst_count; v9++)
        {
            if (v10 == 1 && deviceList->device_type[(uint8_t)v9] == 1)
            {
                app_settings_5F8898.graphics.deviceIndex = (uint8_t)v9;
                return;
            }
            app_settings_5F8898.graphics.deviceIndex = (uint8_t)v9;
            if (app_CmdLineConfig_5F8870.d3dDeviceIndex == (uint8_t)v9)
                break;
        }
        app_LogPrintf_587A50(
            "Found (and using) D3D device # %i  (%s)\n",
            app_settings_5F8898.graphics.deviceIndex,
            deviceList->driver_name[app_settings_5F8898.graphics.deviceIndex]);
    }
    else
    {
        for (v9 = 0; (uint8_t)v9 < (int)deviceList->sst_count; v9++)
        {
            if (!strcmp(requestedDevice, deviceList->driver_name[(uint8_t)v9]))
            {
                app_settings_5F8898.graphics.deviceIndex = (uint8_t)v9;
                app_LogPrintf_587A50(
                    "Found requested device and driver! # %i  (%s)\n",
                    (uint8_t)v9,
                    deviceList->driver_name[(uint8_t)v9]);
                return;
            }
        }
        if (deviceList->sst_count)
            app_settings_5F8898.graphics.deviceIndex = deviceList->sst_count - 1;
        else
            app_settings_5F8898.graphics.deviceIndex = 0xFFu; /* original: -1, stored into a uint8_t field */
        app_LogPrintf_587A50(
            "Didn't find exact device and driver requested.  Using the following instead: # %i  (%s)\n",
            app_settings_5F8898.graphics.deviceIndex,
            deviceList->driver_name[app_settings_5F8898.graphics.deviceIndex]);
    }
}

app_launch_config *__stdcall app_ParseCommandLine_46BD9F(const char *commandLine)
{
    char        String1[64];
    char        String[512];
    const char *input;

    app_OpkgSeen_704CD5   = 0;
    app_AllFxForced_704CD4 = 0;
    input = commandLine;
    do
    {
        input = app_GetNextCommandLineToken_46C257(input, String);
        if (String[0] == '-')
        {
            switch (String[1])
            {
            case 'a':
                app_LogPrintf_587A50(ALL_FX_ARE_ENABLED_NO_PERFORMANCE_CHECK_TAKES_PLACE_5F8CEC);
                app_AllFxForced_704CD4 = 1;
                break;

            case 'c':
                app_CmdLineConfig_5F8870.crapEnabled = 0;
                app_LogPrintf_587A50(NO_CRAP_SELECTED_5F8C78);
                break;

            case 'd':
                input = app_GetNextCommandLineToken_46C257(input, String);
                if (String[0])
                    app_CmdLineConfig_5F8870.d3dDeviceIndex = atol(String);
                if (app_CmdLineConfig_5F8870.d3dDeviceIndex >= 0)
                {
                    app_LogPrintf_587A50(
                        "D3D device # %i has been selected.  Your fate is in the air...\n",
                        app_CmdLineConfig_5F8870.d3dDeviceIndex);
                }
                else
                {
                    app_CmdLineConfig_5F8870.d3dDeviceIndex = -1;
                    app_LogPrintf_587A50(GLIDE_HAS_BEEN_SELECTED_GO_WITH_GLIDE_5F89D4, -1);
                }
                break;

            case 'f':
                input = app_GetNextCommandLineToken_46C257(input, String);
                if (String[0])
                {
                    app_CmdLineConfig_5F8870.frequencyLevel = atol(String);
                    switch (app_CmdLineConfig_5F8870.frequencyLevel)
                    {
                    case 4:
                        app_settings_5F8898.sound.frequency = 44100;
                        app_LogPrintf_587A50(SOUND_PLAYBACK_FREQUENCY_44_1_KHZ_BEST_QUALITY_MOST_COMPUTATIONS_5F8A40);
                        break;
                    case 2:
                        app_settings_5F8898.sound.frequency = 22050;
                        app_LogPrintf_587A50(SOUND_PLAYBACK_FREQUENCY_22_05_KHZ_DEFAULT_MIDRANGE_QUALITY_COMPUTATION_5F8A88);
                        break;
                    case 1:
                        app_settings_5F8898.sound.frequency = 11025;
                        app_LogPrintf_587A50(SOUND_PLAYBACK_FREQUENCY_11_025_KHZ_WORST_QUALITY_LEAST_COMPUTATION_5F8AD8);
                        break;
                    default:
                        app_LogPrintf_587A50(FREQUENCY_USAGE_5F8B24);
                        break;
                    }
                }
                else
                {
                    app_LogPrintf_587A50(FREQUENCY_USAGE_5F8B50);
                }
                break;

            case 'i':
                app_CmdLineConfig_5F8870.idfEnabled = 0;
                app_LogPrintf_587A50(IDF_TURNED_OFF_5F8CC4);
                break;

            case 'l':
                input = app_GetNextCommandLineToken_46C257(input, String);
                if (String[0])
                {
                    app_CmdLineConfig_5F8870.lodSwitchLevel = atol(String);
                    if (app_SetLODLevel_4752AD(app_CmdLineConfig_5F8870.lodSwitchLevel))
                        app_LogPrintf_587A50("LOD switch level:  %i\n", app_CmdLineConfig_5F8870.lodSwitchLevel);
                    else
                        app_LogPrintf_587A50(LOD_SWITCH_LEVEL_OUT_OF_RANGE_5F8CA4);
                }
                break;

            case 'o':
                input = app_GetNextCommandLineToken_46C257(input, String);
                if (String[0])
                {
                    app_CmdLineConfig_5F8870.opkgType = atol(String);
                    if (app_CmdLineConfig_5F8870.opkgType < 0)
                        app_CmdLineConfig_5F8870.opkgType = 0;
                    if (app_CmdLineConfig_5F8870.opkgType > 1)
                        app_CmdLineConfig_5F8870.opkgType = 1;
                }
                app_LogPrintf_587A50("OPKG type is %i.\n", app_CmdLineConfig_5F8870.opkgType);
                app_OpkgSeen_704CD5 = 1;
                break;

            case 's':
                input = app_GetNextCommandLineToken_46C257(input, String);
                if (String[0])
                {
                    app_CmdLineConfig_5F8870.soundLevel = atol(String);
                    if (app_CmdLineConfig_5F8870.soundLevel <= 3)
                    {
                        switch (app_CmdLineConfig_5F8870.soundLevel)
                        {
                        case 3:
                            app_settings_5F8898.sound.levelFlags |= 1;
                            app_LogPrintf_587A50(SOUND_LEVEL_3_GOOD_5F8BA8);
                            break;
                        case 2:
                            app_settings_5F8898.sound.levelFlags |= 2;
                            app_LogPrintf_587A50(SOUND_LEVEL_2_FAIR_5F8BD4);
                            break;
                        case 1:
                            /* original: LOBYTE round-trip through a temp --
                             * behaviourally identical to a plain OR. */
                            app_settings_5F8898.sound.levelFlags |= 3;
                            app_LogPrintf_587A50(SOUND_LEVEL_1_POOR_5F8C04);
                            break;
                        case 0:
                            app_settings_5F8898.sound.maxChannels   = 0;
                            app_settings_5F8898.sound.maxMelodicVoices = 0;
                            app_settings_5F8898.sound.maxStreamingVoices    = 0;
                            app_LogPrintf_587A50(SILENCE_SOUND_TURNED_OFF_5F8C34);
                            break;
                        }
                    }
                    else
                    {
                        app_settings_5F8898.sound.levelFlags = 0;
                        app_LogPrintf_587A50(DEFAULT_SOUND_BEST_4CH_INTERPOLATED_5F8B7C);
                    }
                }
                else
                {
                    app_LogPrintf_587A50(SOUND_S_USAGE_5F8C54);
                }
                break;

            default:
                app_LogPrintf_587A50("*** Illegal option %s found on command line.\n", String);
                break;
            }
        }
    } while (*input);

    registry_ReadAppValue_4D9F40((LPBYTE)String1, SOUND_CARD_5F8D54, 64);
    if (!_stricmp(String1, FALSE_5F8D60))
    {
        app_CmdLineConfig_5F8870.soundLevel = 0;
        app_settings_5F8898.sound.maxChannels   = 0;
        app_settings_5F8898.sound.maxMelodicVoices = 0;
        app_settings_5F8898.sound.maxStreamingVoices    = 0;
        app_LogPrintf_587A50(NO_SOUND_CARD_DETECTED_SOUND_TURNED_OFF_5F8D68);
    }
    return &app_settings_5F8898;
}

const char *__cdecl app_GetNextCommandLineToken_46C257(const char *input, char *output)
{
    while (*input == ' ' || *input == '\t')
        ++input;
    while (*input != ' ' && *input != '\t' && *input)
        *output++ = *input++;
    *output = 0;
    return input;
}

void __cdecl app_Noop_46C2C4(int unusedArg)
{
    (void)unusedArg;
}

char __cdecl app_SetLODLevel_4752AD(int level)
{
    int clamped;

    if (level >= 6)
        return 0;

    if (level <= -1)
    {
        if (level == -2)
            ++app_LODLevel_dword_5F99D0;
        else if (level == -3)
            --app_LODLevel_dword_5F99D0;
    }
    else
    {
        app_LODLevel_dword_5F99D0 = level;
    }

    if (app_LODLevel_dword_5F99D0 < 0)
        clamped = 0;
    else
        clamped = (app_LODLevel_dword_5F99D0 > 5) ? 5 : app_LODLevel_dword_5F99D0;

    app_LODLevel_dword_5F99D0 = clamped;
    world_SetActiveLODDistances_4D8AA2(&app_LODDistanceTable_5F9940[clamped]);
    return 1;
}

void __fastcall app_FatalError_587640(LPCSTR lpText)
{
    MessageBoxA(app_Instance_796620.handle, lpText, FATAL_ERROR_63E2F4, MB_ICONHAND | MB_SYSTEMMODAL);
}

LRESULT CALLBACK app_MainWndProc_587670(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    LRESULT result;

    if (Msg > WM_KEYDOWN)
    {
        switch (Msg)
        {
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (!boot_HalInitialized_6DF520)
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            input_HandleKeyEvent((int)wParam, (int16_t)(HIWORD(lParam) & 0x1FF), 0);
            return 0;

        case WM_SYSKEYDOWN:
            goto handle_key_down;

        case WM_SYSCOMMAND:
            if (wParam > 0xF050)
            {
                if (wParam != 0xF130) /* SC_TASKLIST */
                    return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            else if (wParam != 0xF050  /* SC_PREVWINDOW */
                  && wParam != 0xF020  /* SC_MINIMIZE   */
                  && wParam != 0xF040) /* SC_NEXTWINDOW  */
            {
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            }
            return 0;

        default:
            return DefWindowProcA(hWnd, Msg, wParam, lParam);
        }
    }

    if (Msg != WM_KEYDOWN)
    {
        switch (Msg)
        {
        case WM_CREATE:
            return 0;

        case WM_DESTROY:
            if (!boot_HalInitialized_6DF520)
                return 0;
            nullsub_1();
            hal_Lock_56E930();
            app_IsShuttingDown_6DFB98 = 1;
            app_Instance_796620.isActive = 0;
            hal_Unlock_56E940();
            PostQuitMessage(0);
            result = 0;
            break;

        case WM_ACTIVATEAPP:
            if (!boot_HalInitialized_6DF520 || app_IsShuttingDown_6DFB98)
                return DefWindowProcA(hWnd, Msg, wParam, lParam);
            if (wParam)
            {
                hal_Lock_56E930();
                app_Instance_796620.isActive = 1;
                app_ShowWindow_587950();
                hal_RestoreDisplayMode_56EF20();
                if (!app_RendererState_790830.rendererType)
                    glide_RestoreAllTextures_570FD0();
                hal_Unlock_56E940();
                snd_SetTimerActive_593DBA(0);
                result = 1;
            }
            else
            {
                snd_SetTimerActive_593DBA(1);
                hal_Lock_56E930();
                app_Instance_796620.isActive = 0;
                if (!app_RendererState_790830.rendererType)
                    ShowWindow(app_Instance_796620.handle, SW_MINIMIZE);
                hal_ReleaseDisplayMode_56EF00();
                hal_Unlock_56E940();
                result = 1;
            }
            break;

        case WM_SETCURSOR:
            if (boot_HalInitialized_6DF520)
                SetCursor(NULL);
            result = 1;
            break;

        default:
            return DefWindowProcA(hWnd, Msg, wParam, lParam);
        }
        return result;
    }

handle_key_down:
    if (!boot_HalInitialized_6DF520)
        return DefWindowProcA(hWnd, Msg, wParam, lParam);
    input_HandleKeyEvent((int)wParam, (int16_t)(HIWORD(lParam) & 0x1FF), 1);
    return 0;
}

char __fastcall app_CreateWindow_587880(LPCSTR lpWindowName)
{
    int       screenWidth;
    int       screenHeight;
    HINSTANCE instance;

    app_WndClass_7ACEA0.style         = 0;
    app_WndClass_7ACEA0.lpfnWndProc   = app_MainWndProc_587670;
    app_WndClass_7ACEA0.cbClsExtra    = 0;
    app_WndClass_7ACEA0.cbWndExtra    = 0;
    app_WndClass_7ACEA0.hInstance     = app_Instance_796620.instance;
    app_WndClass_7ACEA0.hIcon         = LoadIconA(NULL, IDI_APPLICATION);
    app_WndClass_7ACEA0.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    app_WndClass_7ACEA0.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    app_WndClass_7ACEA0.lpszMenuName  = NULL;
    app_WndClass_7ACEA0.lpszClassName = HAL_CLASS_63E300;
    if (!RegisterClassA(&app_WndClass_7ACEA0))
        return 0;

    instance     = app_Instance_796620.instance;
    screenHeight = GetSystemMetrics(SM_CYSCREEN);
    screenWidth  = GetSystemMetrics(SM_CXSCREEN);
    app_Instance_796620.handle = CreateWindowExA(
        WS_EX_APPWINDOW,
        HAL_CLASS_63E300,
        lpWindowName,
        WS_POPUP,
        0,
        0,
        screenWidth,
        screenHeight,
        NULL,
        NULL,
        instance,
        NULL);
    if (!app_Instance_796620.handle)
        return 0;

    nullsub_1();
    return 1;
}

void __cdecl app_ShowWindow_587950(void)
{
    ShowWindow(app_Instance_796620.handle, SW_SHOWNORMAL);
    UpdateWindow(app_Instance_796620.handle);
}

char __fastcall app_ApplySettings_588070(app_display_settings *displaySettings,
                                         app_graphics_settings *graphicsSettings,
                                         app_sound_settings *soundSettings)
{
    /* Original packs displaySettings->vsync into the low byte of a stack
     * dword (v5), copies that partially-set dword into v8, THEN overwrites
     * v5's low word with colorDepth -- leaving v5/v8's untouched high bits
     * as uninitialised stack garbage (a genuine C4700-class read in the
     * binary). Zero-initialised here for defined behaviour; the two fields
     * that matter (colorDepth in v5's low word, vsync in v8's low byte)
     * are unaffected. */
    int bpp = 0;
    int vsyncArg = 0;
    int maxChannels = 0;

    snd_ShutdownKeepDevice_593D7B();
    hal_Shutdown_56EED0();
    if (gsys_FreeSecondaryBlocks_5846C0())
    {
        vsyncArg = displaySettings->vsync;
        bpp = displaySettings->colorDepth;
        if (hal_SetDisplayMode_56EDD0(
                displaySettings->xResolution,
                displaySettings->yResolution,
                bpp,
                (int16_t)graphicsSettings->viewportScaleX,
                (int16_t)graphicsSettings->viewportScaleY,
                0,
                vsyncArg,
                app_RendererState_790830.rendererType,
                (char)*(uint32_t *)&graphicsSettings->flags))
        {
            hal_InitDebugFont_56F650(boot_GameThreadId_6DF51C);
            if (!app_SoundEnabled_6DF510)
                return 1;
            maxChannels = soundSettings->maxChannels;
            if (!maxChannels)
                return 1;
            if (!snd_Startup_593CC1(
                    (unsigned int)soundSettings->frequency,
                    maxChannels,
                    (char)soundSettings->maxMelodicVoices,
                    (char)soundSettings->maxStreamingVoices,
                    (uint16_t)soundSettings->config,
                    (char)soundSettings->levelFlags))
            {
                app_Settings_7905C8->display  = *displaySettings;
                app_Settings_7905C8->graphics = *graphicsSettings;
                app_Settings_7905C8->sound    = *soundSettings;
                return 1;
            }
        }
    }
    return 0;
}

char *__cdecl app_GetWindowName_588170(void)
{
    const char *commandLine;
    char       *afterBackslash;
    char       *result;
    char       *afterDot;
    char       *afterSpace;

    commandLine = GetCommandLineA();
    if (!commandLine)
        return (char *)HAL_63E410;

    strcpy(app_CommandLineBuffer_6DF524, commandLine);
    afterBackslash = strrchr(app_CommandLineBuffer_6DF524, '\\');
    if (afterBackslash)
        result = afterBackslash + 1;
    else
        result = app_CommandLineBuffer_6DF524;

    afterDot = strrchr(app_CommandLineBuffer_6DF524, '.');
    if (afterDot)
        *afterDot = 0;
    afterSpace = strchr(app_CommandLineBuffer_6DF524, ' ');
    if (afterSpace)
        *afterSpace = 0;

    _strupr(result);
    return result;
}

uint8_t __cdecl app_GetRendererType_588710(void)
{
    uint8_t result;

    if (app_Settings_7905C8->graphics.deviceIndex == 0xFF)
        result = (uint8_t)app_Settings_7905C8->display.modeIndex;
    else
        result = boot_DeviceList_6DF628.device_type[app_Settings_7905C8->graphics.deviceIndex];

    switch (result)
    {
    case 0:
        return !glide_IsAvailable_576850();
    case 1:
        return 0;
    case 2:
        return 1;
    default:
        return result;
    }
}

/* crt_lib_getenv_5A3C30 / crt_lib_putenv_5A3EE0 and the CRT lock helpers no longer exist: glide calls getenv/_putenv directly. */
/*  */

