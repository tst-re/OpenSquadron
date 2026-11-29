/**
 * @file app_cmdline.c
 * @brief Command-line parsing + launch-config bootstrap.
 *
 * Faithful port of app.c's command-line front door: @c app_ParseCommandLine
 * walks the raw command line, applies the recognized switches to
 * @c app_CmdLineConfig_5F8870 + @c app_settings_5F8898, consults the registry
 * for an explicit "sound disabled" flag, and returns the launch config that
 * WinMain hands to the rest of the boot chain.
 *
 * The log strings and the two registry tokens ("SoundCard" value name,
 * "FALSE" compare value, compared case-insensitively) are the exact .rdata
 * texts of the original.
 *
 * Original source: app.c (app_ParseCommandLine @ 0x46BD9F,
 * app_GetNextCommandLineToken @ 0x46C257, app_SetLODLevel @ 0x4752AD).
 */

#include <stdlib.h>     /* atol */
#include <string.h>     /* _stricmp */
#include <windows.h>

#include "boot/app_state.h"
#include "boot/log.h"           /* app_LogPrintf_587A50 */
#include "registry/registry_app.h"
#include "world/world.h"        /* app_lod_distances + world_SetActiveLODDistances */

/* app_settings_5F8898: the static launch-config defaults, defined in main.c. */
extern struct app_launch_config app_settings_5F8898;

/* ------------------------------------------------------------------ */
/*  app_CmdLineConfig_5F8870 -- parsed launch options (.data).         */
/* ------------------------------------------------------------------ */

/** Original: app_CmdLineConfig_5F8870 (app.c). Static defaults from the
 *  binary's .data initializer. */
struct app_cmdline_config app_CmdLineConfig_5F8870 = {
    -1,        /* lodSwitchLevel */
    1,         /* idfEnabled     */ { 0, 0, 0 },
    1,         /* showFrontend   */ { 0, 0, 0 },
    1,         /* crapEnabled    */ { 0, 0, 0 },
    1,         /* opkgType       */
    -1,        /* soundLevel     */
    -1,        /* frequencyLevel */
    -2,        /* d3dDeviceIndex */
    1,         /* d3dFirstRun    */ { 0, 0, 0 },
    0          /* field_24       */
};

/* Two byte latches written by the parser: 0x704CD4 = "-a all FX",
 * 0x704CD5 = "-o OPKG seen". game_AutoDetectQuality_475368 reads both. */
char app_AllFxForced_704CD4;
char app_OpkgSeen_704CD5;

/* The active LOD detail level (0x5F99D0); -1 until app_SetLODLevel_4752AD
 * first runs. */
int app_LODLevel_5F99D0 = -1;

/** Original: app_LODDistanceTable_5F9940[6] (app.c, .data). Six detail levels,
 *  each six squared world-space distance thresholds. app_SetLODLevel installs
 *  the selected entry via world_SetActiveLODDistances_4D8AA2. */
struct app_lod_distances app_LODDistanceTable_5F9940[6] = {
    { 256.0f,   0.0f,     0.0f,     0.0f,     0.0f,    0.0f },
    { 256.0f,   49.0f,    30.25f,   0.0f,     0.0f,    0.0f },
    { 10000.0f, 10201.0f, 10404.0f, 0.0f,     0.0f,    0.0f },
    { 10000.0f, 10201.0f, 10404.0f, 196.0f,   210.25f, 0.0f },
    { 10000.0f, 10201.0f, 10404.0f, 10609.0f, 10816.0f, 0.0f },
    { 576.0f,   256.0f,   225.0f,   121.0f,   100.0f,  0.0f }
};

/* ------------------------------------------------------------------ */
/*  app_GetNextCommandLineToken_46C257                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Extract the next whitespace-delimited token from the command line.
 * @param input  Current position in the command-line string.
 * @param output Buffer for the extracted (NUL-terminated) token.
 * @return Updated position past the extracted token.
 *
 * Original: app_GetNextCommandLineToken (app.c @ 0x46C257).
 */
const char *__cdecl app_GetNextCommandLineToken_46C257(const char *input, char *output)
{
    while (*input == ' ' || *input == '\t')
        ++input;
    while (*input != ' ' && *input != '\t' && *input)
        *output++ = *input++;
    *output = 0;
    return input;
}

/* ------------------------------------------------------------------ */
/*  app_Noop_46C2C4                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Empty function taking one int argument.
 *
 * Called once by game_ThreadProc_46CC00 (argument 1) and fourteen times by
 * game_MainLoop_46CC75 before the frontend / cutscene / mission steps with
 * argument 0, 1 or 2. The body is empty and the argument is not read.
 *
 * @param unusedArg Mode value pushed by the callers (0, 1 or 2).
 *
 * Original: app_Noop (app.c @ 0x46C2C4).
 */
void __cdecl app_Noop_46C2C4(int unusedArg)
{
    (void)unusedArg;
}

/* ------------------------------------------------------------------ */
/*  app_SetLODLevel_4752AD -- faithful subset (clamp only).            */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the LOD detail level (0-5); -2 increments, -3 decrements.
 * @param level LOD level (0-5) or -2/-3 for a relative change.
 * @return 1 on success, 0 if @p level >= 6.
 *
 * Original: app_SetLODLevel (app.c @ 0x4752AD). Clamps the level to 0..5 and
 * installs the matching @c app_LODDistanceTable_5F9940 entry as the active LOD
 * distance table via @c world_SetActiveLODDistances_4D8AA2.
 */
char __cdecl app_SetLODLevel_4752AD(int level)
{
    int v2;

    if (level >= 6)
        return 0;
    if (level <= -1) {
        if (level == -2)
            ++app_LODLevel_5F99D0;
        else if (level == -3)
            --app_LODLevel_5F99D0;
    } else {
        app_LODLevel_5F99D0 = level;
    }
    if (app_LODLevel_5F99D0 < 0)
        v2 = 0;
    else if (app_LODLevel_5F99D0 > 5)
        v2 = 5;
    else
        v2 = app_LODLevel_5F99D0;
    app_LODLevel_5F99D0 = v2;
    world_SetActiveLODDistances_4D8AA2(&app_LODDistanceTable_5F9940[v2]);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  app_ParseCommandLine_46BD9F                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Parse the command line into the launch config.
 *
 * Recognized switches: -a (all FX, no perf check), -c (no "crap"), -d N (D3D
 * device index, negative => Glide), -f N (frequency level 1/2/4), -i (no IDF),
 * -l N (LOD switch level), -o N (OPKG type, clamped 0..1), -s N (sound level
 * 0..3, 0 = silence). After parsing, the registry "SoundCard" value is read;
 * if it equals "FALSE" (case-insensitive), sound is forced off.
 *
 * @param commandLine Raw command-line string from WinMain.
 * @return &app_settings_5F8898 (always).
 *
 * Original: app_ParseCommandLine (app.c @ 0x46BD9F). __stdcall.
 */
struct app_launch_config *__stdcall app_ParseCommandLine_46BD9F(const char *commandLine)
{
    char        regValue[64];
    char        token[512];
    const char *input;

    app_OpkgSeen_704CD5  = 0;
    app_AllFxForced_704CD4 = 0;
    input = commandLine;
    do {
        input = app_GetNextCommandLineToken_46C257(input, token);
        if (token[0] == '-') {
            switch (token[1]) {
                case 'a':
                    app_LogPrintf_587A50("All FX are enabled (no performance check takes place).\n");
                    app_AllFxForced_704CD4 = 1;
                    break;
                case 'c':
                    app_CmdLineConfig_5F8870.crapEnabled = 0;
                    app_LogPrintf_587A50("No Crap selected.\n");
                    break;
                case 'd':
                    input = app_GetNextCommandLineToken_46C257(input, token);
                    if (token[0])
                        app_CmdLineConfig_5F8870.d3dDeviceIndex = atol(token);
                    if (app_CmdLineConfig_5F8870.d3dDeviceIndex >= 0) {
                        app_LogPrintf_587A50(
                            "D3D device # %i has been selected.  Your fate is in the air...\n",
                            app_CmdLineConfig_5F8870.d3dDeviceIndex);
                    } else {
                        app_CmdLineConfig_5F8870.d3dDeviceIndex = -1;
                        app_LogPrintf_587A50("GLIDE has been selected.  Go with Glide.\n", -1);
                    }
                    break;
                case 'f':
                    input = app_GetNextCommandLineToken_46C257(input, token);
                    if (token[0]) {
                        app_CmdLineConfig_5F8870.frequencyLevel = atol(token);
                        switch (app_CmdLineConfig_5F8870.frequencyLevel) {
                            case 4:
                                app_settings_5F8898.sound.frequency = 44100;
                                app_LogPrintf_587A50("Sound Playback Frequency:  44.1 Khz (best quality, most computations)\n");
                                break;
                            case 2:
                                app_settings_5F8898.sound.frequency = 22050;
                                app_LogPrintf_587A50("Sound Playback Frequency:  22.05 Khz (default; midrange quality/computation)\n");
                                break;
                            case 1:
                                app_settings_5F8898.sound.frequency = 11025;
                                app_LogPrintf_587A50("Sound Playback Frequency:  11.025 Khz (worst quality, least computation)\n");
                                break;
                            default:
                                app_LogPrintf_587A50("FREQUENCY...  '-f' usage:   -f  [1/2/4]\n");
                                break;
                        }
                    } else {
                        app_LogPrintf_587A50("FREQUENCY...  '-f' usage:   -f  [1/2/4]\n");
                    }
                    break;
                case 'i':
                    app_CmdLineConfig_5F8870.idfEnabled = 0;
                    app_LogPrintf_587A50("IDF turned OFF.\n");
                    break;
                case 'l':
                    input = app_GetNextCommandLineToken_46C257(input, token);
                    if (token[0]) {
                        app_CmdLineConfig_5F8870.lodSwitchLevel = atol(token);
                        if (app_SetLODLevel_4752AD(app_CmdLineConfig_5F8870.lodSwitchLevel))
                            app_LogPrintf_587A50("LOD switch level:  %i\n", app_CmdLineConfig_5F8870.lodSwitchLevel);
                        else
                            app_LogPrintf_587A50("LOD switch level out of range.\n");
                    }
                    break;
                case 'o':
                    input = app_GetNextCommandLineToken_46C257(input, token);
                    if (token[0]) {
                        app_CmdLineConfig_5F8870.opkgType = atol(token);
                        if (app_CmdLineConfig_5F8870.opkgType < 0)
                            app_CmdLineConfig_5F8870.opkgType = 0;
                        if (app_CmdLineConfig_5F8870.opkgType > 1)
                            app_CmdLineConfig_5F8870.opkgType = 1;
                    }
                    app_LogPrintf_587A50("OPKG type is %i.\n", app_CmdLineConfig_5F8870.opkgType);
                    app_OpkgSeen_704CD5 = 1;
                    break;
                case 's':
                    input = app_GetNextCommandLineToken_46C257(input, token);
                    if (token[0]) {
                        app_CmdLineConfig_5F8870.soundLevel = atol(token);
                        if (app_CmdLineConfig_5F8870.soundLevel <= 3) {
                            switch (app_CmdLineConfig_5F8870.soundLevel) {
                                case 3:
                                    app_settings_5F8898.sound.levelFlags |= 1;
                                    app_LogPrintf_587A50("Sound Level 3 (good):  2Ch, interpolated.\n");
                                    break;
                                case 2:
                                    app_settings_5F8898.sound.levelFlags |= 2;
                                    app_LogPrintf_587A50("Sound Level 2 (fair):  4Ch, non-interpolated.\n");
                                    break;
                                case 1:
                                    app_settings_5F8898.sound.levelFlags |= 3;
                                    app_LogPrintf_587A50("Sound Level 1 (poor):  2Ch, non-interpolated.\n");
                                    break;
                                case 0:
                                    app_settings_5F8898.sound.maxChannels = 0;
                                    app_settings_5F8898.sound.maxMelodicVoices = 0;
                                    app_settings_5F8898.sound.maxStreamingVoices = 0;
                                    app_LogPrintf_587A50("Silence!  Sound turned off.\n");
                                    break;
                            }
                        } else {
                            app_settings_5F8898.sound.levelFlags = 0;
                            app_LogPrintf_587A50("Default sound (best):  4Ch, interpolated.\n");
                        }
                    } else {
                        app_LogPrintf_587A50("SOUND...  '-s' usage:   -s  [0-4]\n");
                    }
                    break;
                default:
                    app_LogPrintf_587A50("*** Illegal option %s found on command line.\n", token);
                    break;
            }
        }
    } while (*input);

    registry_ReadAppValue_4D9F40((LPBYTE)regValue, "SoundCard", 64);
    if (!_stricmp(regValue, "FALSE")) {
        app_CmdLineConfig_5F8870.soundLevel = 0;
        app_settings_5F8898.sound.maxChannels = 0;
        app_settings_5F8898.sound.maxMelodicVoices = 0;
        app_settings_5F8898.sound.maxStreamingVoices = 0;
        app_LogPrintf_587A50("NO SOUND CARD DETECTED.  Sound turned off.\n");
    }
    return &app_settings_5F8898;
}
