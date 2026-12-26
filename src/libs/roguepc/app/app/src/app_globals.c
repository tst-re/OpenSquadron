/**
 * @file app_globals.c
 * @brief app.lib-owned data: command-line/launch config storage, the
 *        6-tier LOD distance table, LOD/sound/shutdown scalar latches,
 *        the command-line scratch buffer, the private WNDCLASSA used by
 *        app_CreateWindow_587880, and reconstructed .rdata string /
 *        byte constants app.c's 14 ported functions reference.
 *
 * Faithful 1:1 port of app.c's data declarations
 * (D:\Scoundrel\Code\RoguePC\src\App\app.c). The string constants below
 * hold the exact .rdata bytes of the original. Log-format strings that are
 * used only once (the D3D device-found messages, "OPKG type is %i.\n",
 * the illegal-option message) are written inline at their call sites in
 * app.c with the same text.
 */

#include "internal/app_internal.h"

#include "boot/default_display.h"

/* ================================================================== */
/*  app-owned globals                                                  */
/* ================================================================== */

/** @brief Parsed command-line launch options. Original: 0x5F8870.
 *
 * Original initializer: { -1, 1u, "", 1u, "", 1u, "", 1, -1, -1, -2, 1, 0 }
 * (lodSwitchLevel, idfEnabled, pad_5, showFrontend, pad_9, crapEnabled,
 * pad_D, opkgType, soundLevel, frequencyLevel, d3dDeviceIndex,
 * d3dFirstRun, field_24). Padding bytes zero-fill via designated init.
 */
app_cmdline_config app_CmdLineConfig_5F8870 = {
    .lodSwitchLevel = -1,
    .idfEnabled     = 1u,
    .showFrontend   = 1u,
    .crapEnabled    = 1u,
    .opkgType       = 1,
    .soundLevel     = -1,
    .frequencyLevel = -1,
    .d3dDeviceIndex = -2,
    .d3dFirstRun    = 1,
    .field_24       = 0,
};

/** @brief Static launch-config defaults + command-line overrides. Original: 0x5F8898.
 *
 * Original initializer: { &app_SelectGraphicsDevice_46BB80,
 * &game_ThreadProc_46CC00, NULL, 0, { 0, 640, 480, 16, 1u, 0u }, 0,
 * { 22050, 20u, 16u, 7u, 0u, 0, 0 }, { 1u, 0u, 0, 2u, 0u, 0u, 255u, 0u, 0 },
 * "data\\out", "data.hdr", "data.dat", 5242880 }.
 */
/* clang-format off */
app_launch_config app_settings_5F8898 = {
    .findGraphicsDeviceProc = app_SelectGraphicsDevice_46BB80,
    .gameThreadProc         = (int (__stdcall *)(LPVOID))&game_ThreadProc_46CC00,
    .timerCallback          = NULL,
    .timerInterval          = 0,
    .display  = { .modeIndex = 0, .xResolution = APP_DEFAULT_X_RESOLUTION,
                  .yResolution = APP_DEFAULT_Y_RESOLUTION,
                  .colorDepth = 16, .fullscreen = 1u, .vsync = 0u },
    ._pad1A   = 0,
    .sound    = { .frequency = 22050, .maxChannels = 20u, .maxMelodicVoices = 16u,
                  .maxStreamingVoices = 7u, ._pad = 0u, .config = 0, .levelFlags = 0 },
    .graphics = { .flags = 1u, .antialias = 0u, ._pad02 = 0, .forceFeedback = 2u,
                  .viewportScaleX = 0u, .viewportScaleY = 0u, .deviceIndex = 255u,
                  ._pad0D = 0u, ._pad0E = 0 },
    .dirName        = "data\\out",
    .headerFileName = "data.hdr",
    .dataFileName   = "data.dat",
    .cacheSize      = 5242880,
};
/* clang-format on */

/** @brief Command-line scratch buffer for app_GetWindowName_588170. Original: 0x6DF524.
 *  Zero-initialised .bss (256 B). */
char app_CommandLineBuffer_6DF524[256];

/** @brief Shutdown-in-progress latch. Original: 0x6DFB98. Zero-initialised .bss. */
uint8_t app_IsShuttingDown_6DFB98;

/** @brief Squared LOD-switch distance table (6 levels). Original: 0x5F9940. */
app_lod_distances app_LODDistanceTable_5F9940[6] = {
    { 256.0f,   0.0f,     0.0f,     0.0f,   0.0f,   0.0f },
    { 256.0f,   49.0f,    30.25f,   0.0f,   0.0f,   0.0f },
    { 10000.0f, 10201.0f, 10404.0f, 0.0f,   0.0f,   0.0f },
    { 10000.0f, 10201.0f, 10404.0f, 196.0f, 210.25f,0.0f },
    { 10000.0f, 10201.0f, 10404.0f, 10609.0f, 10816.0f, 0.0f },
    { 576.0f,   256.0f,   225.0f,   121.0f, 100.0f, 0.0f },
};

/** @brief Active LOD level. Original: 0x5F99D0 ("weak"). */
int app_LODLevel_dword_5F99D0 = -1;

/** @brief Sound-enabled latch. Original: 0x6DF510. Zero-initialised .bss ("weak"). */
char app_SoundEnabled_6DF510;

/* ================================================================== */
/*  app-private globals (used only by app.c)                           */
/* ================================================================== */

/** @brief Main-window class descriptor, populated + registered by
 *  app_CreateWindow_587880. Original: 0x7ACEA0. Zero-initialised .bss;
 *  not referenced outside app_CreateWindow_587880. */
WNDCLASSA app_WndClass_7ACEA0;

/** @brief "-a all FX" byte latch, set by app_ParseCommandLine_46BD9F, read
 *  by game_ThreadProc_46CC00. Original: 0x704CD4. Zero-initialised .bss. */
char app_AllFxForced_704CD4;

/** @brief "-o OPKG seen" byte latch, set by app_ParseCommandLine_46BD9F,
 *  read by game_ThreadProc_46CC00. Original: 0x704CD5. Zero-initialised
 *  .bss. */
char app_OpkgSeen_704CD5;

/* ================================================================== */
/*  String constants (app.c .rdata)                                    */
/* ================================================================== */

/* app_SelectGraphicsDevice_46BB80: registry value names. */
char VDEVICE_5F890C[] = "VDEVICE";
char DRIVER_5F8914[]  = "Driver";

/* app_ParseCommandLine_46BD9F: log-format strings. */
char GLIDE_HAS_BEEN_SELECTED_GO_WITH_GLIDE_5F89D4[] =
    "GLIDE has been selected.  Go with Glide.\n";
char SOUND_PLAYBACK_FREQUENCY_44_1_KHZ_BEST_QUALITY_MOST_COMPUTATIONS_5F8A40[] =
    "Sound Playback Frequency:  44.1 Khz (best quality, most computations)\n";
char SOUND_PLAYBACK_FREQUENCY_22_05_KHZ_DEFAULT_MIDRANGE_QUALITY_COMPUTATION_5F8A88[] =
    "Sound Playback Frequency:  22.05 Khz (default; midrange quality/computation)\n";
char SOUND_PLAYBACK_FREQUENCY_11_025_KHZ_WORST_QUALITY_LEAST_COMPUTATION_5F8AD8[] =
    "Sound Playback Frequency:  11.025 Khz (worst quality, least computation)\n";
char FREQUENCY_USAGE_5F8B24[] = "FREQUENCY...  '-f' usage:   -f  [1/2/4]\n";
char FREQUENCY_USAGE_5F8B50[] = "FREQUENCY...  '-f' usage:   -f  [1/2/4]\n";
char IDF_TURNED_OFF_5F8CC4[] = "IDF turned OFF.\n";
char LOD_SWITCH_LEVEL_OUT_OF_RANGE_5F8CA4[] = "LOD switch level out of range.\n";
char SOUND_LEVEL_3_GOOD_5F8BA8[] = "Sound Level 3 (good):  2Ch, interpolated.\n";
char SOUND_LEVEL_2_FAIR_5F8BD4[] = "Sound Level 2 (fair):  4Ch, non-interpolated.\n";
char SOUND_LEVEL_1_POOR_5F8C04[] = "Sound Level 1 (poor):  2Ch, non-interpolated.\n";
char SILENCE_SOUND_TURNED_OFF_5F8C34[] = "Silence!  Sound turned off.\n";
char DEFAULT_SOUND_BEST_4CH_INTERPOLATED_5F8B7C[] =
    "Default sound (best):  4Ch, interpolated.\n";
char SOUND_S_USAGE_5F8C54[] = "SOUND...  '-s' usage:   -s  [0-4]\n";
char NO_CRAP_SELECTED_5F8C78[] = "No Crap selected.\n";
char ALL_FX_ARE_ENABLED_NO_PERFORMANCE_CHECK_TAKES_PLACE_5F8CEC[] =
    "All FX are enabled (no performance check takes place).\n";
char SOUND_CARD_5F8D54[] = "SoundCard";
char FALSE_5F8D60[] = "FALSE";
char NO_SOUND_CARD_DETECTED_SOUND_TURNED_OFF_5F8D68[] =
    "NO SOUND CARD DETECTED.  Sound turned off.\n";

/* app_FatalError_587640 / app_CreateWindow_587880: shared 0x63Exxx rdata
 * string pool (boot.lib already owns the LOG_STARTS_HERE/W_/A_/NL_
 * neighbours of this same pool -- see src/libs/engine/platform/boot/src/boot_log.c). */
char FATAL_ERROR_63E2F4[] = "Fatal Error";
char HAL_CLASS_63E300[]   = "HALClass";

/* app_GetWindowName_588170 fallback. Original: 0x63E410 (recovered
 * non-blank in the master export: "HAL"). */
const char HAL_63E410[] = "HAL";
