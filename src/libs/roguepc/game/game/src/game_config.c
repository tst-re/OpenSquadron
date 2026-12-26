/**
 * @file game_config.c
 * @brief Player settings, player roster and profile files, offered display
 *        modes, high-score file and the settings-related FCode builtins.
 *
 * game_ConfigData_7035E0 holds the active player's settings (struct
 * game_config_data). game_OnConfigChanged_4DA20B pushes them into the live
 * game state after every SetGameData call; game_ResetToDefaults_4DA5BB
 * rebuilds them from the factory tables. The roster is
 * game_PlayerProfiles_703970[game_PlayerCount_703968]; each profile is the file
 * .\PlayerProfiles\Player_NN.sav (NN = slotId) with a rolling backup
 * .\PlayerProfiles\Backup\Player_NN.bak:
 *
 *   +0x000  u32   version 0x0001000F (1.15)
 *   +0x004  char  name[20]
 *   +0x018  int   sortOrder
 *   +0x01C  game_save_slot (0x44)
 *   +0x060  game_config_data (0x388)            -- 1000 bytes
 *
 * The same object file also holds registry_ReadAppValue_4D9F40 /
 * registry_WriteAppValue_4DA085 (registry lib) and
 * score_SyncOptionsToConfig_4DA4D6 (score lib).
 *
 * Original source file: the Fett configuration object file at 0x4D9F40
 * (source name unknown; RoguePC tree).
 */

#include <direct.h>   /* _mkdir */
#include <io.h>       /* _filelength, _fileno */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <windows.h>  /* BYTE, LPBYTE, DWORD, HIWORD */

#include "game/config.h"
#include "game/settings.h"      /* game_player_profile, roster globals, game_InitAudio, high-score table */
#include "game/state.h"         /* gfx_DisplayModeTable_603520, offered-mode globals, VDEVICE cache */
#include "game/builtins.h"      /* game_CoreConstants_602CE8, game_GameConstants_602F10, game_SeedCoreModuleStrings_602CE8 */
#include "game/init_app.h"      /* game_AppendScriptConstants_4EA2F0 */

#include "boot/app_state.h"          /* struct app_launch_config, app_CmdLineConfig_5F8870 */
#include "boot/default_display.h"    /* APP_DEFAULT_X_RESOLUTION, APP_DEFAULT_Y_RESOLUTION */
#include "boot/log.h"                /* app_LogPrintf_587A50 */
#include "controller/controller.h"   /* controller_ApplyPlayerConfig_4668B5 */
#include "hal/state.h"               /* hal_SetGammaCorrection_56EAD0 */
#include "hal/types.h"               /* struct hal_device_list, hal_resolution */
#include "input/types.h"             /* struct input_device_info */
#include "input/device.h"            /* input_SetForceFeedbackLock_5861E0 */
#include "insane/services.h"         /* insane_Game_708638, insane_Video_70861C */
#include "registry/registry_app.h"   /* registry_ReadAppValue_4D9F40, registry_WriteAppValue_4DA085 */
#include "snd/snd.h"                 /* snd_SetVolume_593414 */
#include "snd/snd_songpage.h"        /* snd_KeyOnPageLocked_58EE59 */
#include "speech/speech.h"           /* speech_SetUserVolume_48B3CC */
#include "speech/speech_cues.h"      /* speech_PlayConditional_48B44B, SPEECH_FLAG_PREEMPT */

/* ------------------------------------------------------------------ */
/*  Externals.                                                          */
/* ------------------------------------------------------------------ */

extern struct input_device_info input_DeviceInfo_704280;    /* input lib (0x704280) */
extern struct app_launch_config app_settings_5F8898;        /* app launch config (0x5F8898) */
extern struct hal_device_list *game_GfxDeviceList_704CD8;   /* game_state_block.c (0x704CD8) */
extern int game_ForceOption_64C724;                         /* game_settings.c (0x64C724) */

extern void __cdecl loadsave_UnpackMedals_43B2F2(struct game_save_slot *slot, uint8_t *medalCounts);
extern void __cdecl loadsave_InitProfile_43AD75(char *playerName, uint8_t slotIndex);

/* ------------------------------------------------------------------ */
/*  Data.                                                               */
/* ------------------------------------------------------------------ */

char game_ConfigSaved_602CCC = 1;   /* 0x602CCC */

static char *game_ProfilePathFmt_602CD0        = ".\\PlayerProfiles\\Player_%.2d.sav";         /* 0x602CD0 -> 0x6035A0 */
static char *game_ProfileBackupFmt_602CD4      = ".\\PlayerProfiles\\Backup\\Player_%.2d.bak"; /* 0x602CD4 -> 0x6035C4 */
static char *game_ProfileDirPath_602CD8        = ".\\PlayerProfiles";                           /* 0x602CD8 */
static char *game_ProfileBackupDirPath_602CDC  = ".\\PlayerProfiles\\Backup";                   /* 0x602CDC */
char        *game_HighScoreFilePath_602CE0     = ".\\PlayerProfiles\\highscores.dat";           /* 0x602CE0 -> 0x603618 */

int game_DefaultAudio_6034D8[6]   = { 110, 127, 127, 0, 0, 0 };                          /* 0x6034D8 */
int game_DefaultVideo_6034F0[6]   = { GAMECFG_RES_640X480, 13, -1, 0, 1, 0 };            /* 0x6034F0 */
int game_DefaultGeneral_603508[6] = { 1, 1, 1, 1, 0, 0 };                                /* 0x603508 */

static bool game_PlayersNeedLoad_603598 = true;    /* 0x603598 */

/* Registry value name of the active player index; the two copies are
 * separate string constants in the executable. */
static const char CURRENTPLAYER_60522C[] = "CurrentPlayer";
static const char CURRENTPLAYER_605244[] = "CurrentPlayer";

static const char RB_60523C[] = "rb";
static const char WB_605240[] = "wb";
static const char RB_605254[] = "rb";
static const char WB_605320[] = "wb";
static const char WB_6053A4[] = "wb";
static const char RB_60540C[] = "rb";

static uint8_t game_BackupCopyBuffer_652ED0[50];   /* 0x652ED0 */
static char    game_BackupSrcPath_652F08[56];      /* 0x652F08 .sav path: BackupFile source, SavePlayer target */
static char    game_DeletePathBuf_652F40[56];      /* 0x652F40 */
static char    game_BackupDstPath_652F78[52];      /* 0x652F78 .bak path: BackupFile destination */
static char    game_PlayerDataLoaded_652FAC;       /* 0x652FAC */

/** Launch config the options menu edits: game_OnConfigChanged_4DA20B writes
 *  its display / sound / graphics fields, game_RunFrontend swaps it with
 *  game_SettingsBackup_647C98 around FettMain_FruteLoop. Original:
 *  game_MenuLaunchConfig (0x703580). */
struct app_launch_config game_MenuLaunchConfig_703580;

/* ------------------------------------------------------------------ */
/*  Functions (address order).                                          */
/* ------------------------------------------------------------------ */

void __cdecl game_CopyDisplaySettings_4DA1DB(struct app_launch_config *dst, struct app_launch_config src)
{
    dst->graphics.forceFeedback = src.graphics.forceFeedback;
    memcpy(&dst->graphics.flags, &src.graphics.flags, 4);
    dst->display = src.display;
}

void __cdecl game_OnConfigChanged_4DA20B(void)
{
    uint32_t gfxFlagsTmp;
    int modeRow;

    if ((game_ActivePlayer_70396C & 0x80u) == 0) {
        if (input_DeviceInfo_704280.joystick[0].hasForceFeedback)
            input_SetForceFeedbackLock_5861E0(
                game_ConfigData_7035E0.controlMisc[GAMECFG_DEV_JOYSTICK][GAMECFG_MISC_FORCE_FEEDBACK_ENABLED] == 0);
        else
            input_SetForceFeedbackLock_5861E0(1);
        game_Volumes_704250[GAME_VOLUME_MUSIC] = (uint8_t)game_ConfigData_7035E0.audio[GAMECFG_MUSIC_VOLUME];
        game_Volumes_704250[GAME_VOLUME_SFX] = (uint8_t)game_ConfigData_7035E0.audio[GAMECFG_EFFECTS_VOLUME];
        game_Volumes_704250[GAME_VOLUME_SPEECH] = (uint8_t)game_ConfigData_7035E0.audio[GAMECFG_VOICE_VOLUME];
        game_InitAudio_43BD11();
        /* graphics.flags, antialias and _pad02 form one dword (+0x2C of the launch config) */
        memcpy(&gfxFlagsTmp, &game_MenuLaunchConfig_703580.graphics.flags, 4);
        if (game_ConfigData_7035E0.video[GAMECFG_VSYNC_ENABLED])
            gfxFlagsTmp |= 1u;
        else
            gfxFlagsTmp = (gfxFlagsTmp & ~0xFFu) | (game_MenuLaunchConfig_703580.graphics.flags & 0xFEu);
        memcpy(&game_MenuLaunchConfig_703580.graphics.flags, &gfxFlagsTmp, 4);
        for (modeRow = 0; gfx_DisplayModeTable_603520[modeRow].width; ++modeRow) {
            if (game_ConfigData_7035E0.video[GAMECFG_RESOLUTION] == gfx_DisplayModeTable_603520[modeRow].modeIndex) {
                game_MenuLaunchConfig_703580.display.xResolution = (int16_t)gfx_DisplayModeTable_603520[modeRow].width;
                game_MenuLaunchConfig_703580.display.yResolution = (int16_t)gfx_DisplayModeTable_603520[modeRow].height;
                break;
            }
        }
        if (!gfx_DisplayModeTable_603520[modeRow].width) {
            game_MenuLaunchConfig_703580.display.xResolution = APP_DEFAULT_X_RESOLUTION;
            game_MenuLaunchConfig_703580.display.yResolution = APP_DEFAULT_Y_RESOLUTION;
        }
        if (game_ConfigData_7035E0.general[GAMECFG_AUTO_LEVEL_ENABLED])
            loadsave_Flags_70423C[0] = (loadsave_Flags_70423C[0] & ~0xFFu) | ((loadsave_Flags_70423C[0] | 2) & 0xFFu);
        else
            loadsave_Flags_70423C[0] &= ~2u;
        if (game_ConfigData_7035E0.general[GAMECFG_AUTO_ROLL_ENABLED])
            loadsave_Flags_70423C[0] = (loadsave_Flags_70423C[0] & ~0xFFu) | ((loadsave_Flags_70423C[0] | 4) & 0xFFu);
        else
            loadsave_Flags_70423C[0] &= ~4u;
        if (game_ConfigData_7035E0.general[GAMECFG_IMMORTAL_CROSSHAIR])
            loadsave_Flags_70423C[0] = (loadsave_Flags_70423C[0] & ~0xFF00u)
                                     | ((((loadsave_Flags_70423C[0] >> 8) | 1) << 8) & 0xFF00u);
        else
            loadsave_Flags_70423C[0] = (loadsave_Flags_70423C[0] & ~0xFF00u)
                                     | ((((loadsave_Flags_70423C[0] >> 8) & 0xFE) << 8) & 0xFF00u);
        if (game_ConfigData_7035E0.general[GAMECFG_OVERLAYS_ENABLED])
            loadsave_Flags_70423C[0] = (loadsave_Flags_70423C[0] & ~0xFFu) | ((loadsave_Flags_70423C[0] | 0x10) & 0xFFu);
        else
            loadsave_Flags_70423C[0] &= ~0x10u;
        if (game_ConfigData_7035E0.general[GAMECFG_SUBTITLES_ENABLED])
            game_Options_704240 = (game_Options_704240 & ~0xFFu) | (game_Options_704240 & 0xEFu);
        else
            game_Options_704240 |= 0x10u;
        game_ConfigData_7035E0.savedCheatFlags[0] = game_CheatFlags_704248[0];
        game_ConfigData_7035E0.savedCheatFlags[1] = game_CheatFlags_704248[1];
        /* video[3]: low-res display modes unlocked by cheat slot 30 */
        game_ConfigData_7035E0.video[GAMECFG_LOWRES_MODES_UNLOCKED] = (game_CheatFlags_704248[0] & CHEATF_LOWRES_MODES) != 0;
        if (app_CmdLineConfig_5F8870.soundLevel < 0 && !game_ConfigData_7035E0.audio[GAMECFG_D3D_SOUND_ENABLED])
            game_MenuLaunchConfig_703580.sound.levelFlags =
                (game_MenuLaunchConfig_703580.sound.levelFlags & ~0xFF) | ((game_MenuLaunchConfig_703580.sound.levelFlags | 1) & 0xFF);
        if (app_CmdLineConfig_5F8870.frequencyLevel < 0) {
            if (game_ConfigData_7035E0.audio[GAMECFG_HIRES_SOUND_ENABLED])
                game_MenuLaunchConfig_703580.sound.frequency = 22050;
            else
                game_MenuLaunchConfig_703580.sound.frequency = 11025;
        }
        controller_ApplyPlayerConfig_4668B5(
            0,
            (const int16_t *)game_ConfigData_7035E0.inputBindings[0],
            (const int16_t *)game_ConfigData_7035E0.inputBindings[1],
            (const int16_t *)game_ConfigData_7035E0.inputBindings[2],
            (const int16_t *)game_ConfigData_7035E0.inputBindings[3],
            (const int16_t *)game_ConfigData_7035E0.inputBindings[4],
            (const int16_t *)game_ConfigData_7035E0.axisMap[0],
            (const int16_t *)game_ConfigData_7035E0.axisMap[1],
            (const struct controller_joystick_config_src *)game_ConfigData_7035E0.controlMisc[0],
            (const struct controller_mouse_config_src *)game_ConfigData_7035E0.controlMisc[1]);
    }
}

void __cdecl game_ResetToDefaults_4DA5BB(int playerIndex)
{
    int bindDevice;
    int axisDevice;
    int miscDevice;
    int generalField;
    int videoField;
    int audioField;
    int keyFn;
    int axisFn;
    int miscField;
    void *defaultValue;

    (void)playerIndex;
    for (bindDevice = 0; bindDevice < GAMECFG_CONTROL_MAX; ++bindDevice) {
        for (keyFn = 0; keyFn < 34; ++keyFn) {
            insane_Game_708638->QueryConfig_4DCA88(GAMECFG_GET_DEFAULT, GAMECFG_CONTROL, bindDevice, keyFn, (int *)&defaultValue);
            insane_Game_708638->SetConfig_4DCF42(GAMECFG_CONTROL, bindDevice, keyFn, 0, defaultValue);
        }
    }
    for (axisDevice = 0; axisDevice < GAMECFG_CONTROL_MAX; ++axisDevice) {
        for (axisFn = 0; axisFn < 5; ++axisFn) {
            insane_Game_708638->QueryConfig_4DCA88(GAMECFG_GET_DEFAULT, GAMECFG_CONTROL_AXIS, axisDevice, axisFn, (int *)&defaultValue);
            insane_Game_708638->SetConfig_4DCF42(GAMECFG_CONTROL_AXIS, axisDevice, axisFn, 0, defaultValue);
        }
    }
    for (miscDevice = 0; miscDevice < GAMECFG_CONTROL_MAX; ++miscDevice) {
        for (miscField = 0; miscField < GAMECFG_CONTROLLER_MISC_MAX; ++miscField) {
            insane_Game_708638->QueryConfig_4DCA88(GAMECFG_GET_DEFAULT, GAMECFG_CONTROL_MISC, miscDevice, miscField, (int *)&defaultValue);
            insane_Game_708638->SetConfig_4DCF42(GAMECFG_CONTROL_MISC, miscDevice, miscField, 0, defaultValue);
        }
    }
    for (generalField = 0; generalField < GAMECFG_GENERAL_MAX; ++generalField)
        insane_Game_708638->SetConfig_4DCF42(GAMECFG_GENERAL, generalField, 0, 0,
                                             (void *)(intptr_t)game_DefaultGeneral_603508[generalField]);
    if (game_ForceOption_64C724 > 0)
        insane_Game_708638->SetConfig_4DCF42(GAMECFG_GENERAL, GAMECFG_SUBTITLES_ENABLED, 0, 0, (void *)1);
    insane_Game_708638->QueryConfig_4DCA88(GAMECFG_GET_DEFAULT, GAMECFG_GENERAL, GAMECFG_PASSCODE, 0, 0);
    for (videoField = 0; videoField < GAMECFG_VIDEO_MAX; ++videoField)
        insane_Game_708638->SetConfig_4DCF42(GAMECFG_VIDEO, videoField, 0, 0,
                                             (void *)(intptr_t)game_DefaultVideo_6034F0[videoField]);
    for (audioField = 0; audioField < GAMECFG_AUDIO_MAX; ++audioField)
        insane_Game_708638->SetConfig_4DCF42(GAMECFG_AUDIO, audioField, 0, 0,
                                             (void *)(intptr_t)game_DefaultAudio_6034D8[audioField]);
    game_AssignProfileSlotId_4DA7FC((char)game_ActivePlayer_70396C);
}

void __cdecl game_AssignProfileSlotId_4DA7FC(int playerIndex)
{
    int slotId;
    int otherPlayer;

    for (slotId = 0; slotId < 11; ++slotId) {
        for (otherPlayer = 0;
             otherPlayer < game_PlayerCount_703968
             && (otherPlayer == playerIndex || game_PlayerProfiles_703970[otherPlayer].slotId != slotId);
             ++otherPlayer)
            ;
        if (otherPlayer == game_PlayerCount_703968) {
            game_PlayerProfiles_703970[playerIndex].slotId = slotId;
            return;
        }
    }
}

void __cdecl game_InitFettDefaults_4DA876(void)
{
    int resolutionBpp;
    int modeRow;
    int resIndex;
    int resolutionCount;
    int deviceIndex;
    struct hal_resolution *halResolution;
    char modeFound;

    game_LoadAllPlayers_4DB2DF();
    game_OfferedResModeMask_7035CC = 0;
    /* Guard (not in the binary): the device-list block below runs only for a valid selected
     * device. app_SelectGraphicsDevice_46BB80 always selects one before the
     * game starts; here no device may be enumerated (deviceIndex stays
     * 0xFF), which would index resolutions[] / board_index[] out of bounds. */
    deviceIndex = app_settings_5F8898.graphics.deviceIndex;
    if (game_GfxDeviceList_704CD8 && deviceIndex < game_GfxDeviceList_704CD8->sst_count) {
        /* resolution count of the selected device: byte at device list +9+deviceIndex */
        game_NumOfferedResModes_703DBC = game_GfxDeviceList_704CD8->resolutions_count[deviceIndex];
        resolutionCount = game_NumOfferedResModes_703DBC;
        for (resIndex = 0; resIndex < resolutionCount; ++resIndex) {
            halResolution = &((struct hal_resolution *)game_GfxDeviceList_704CD8->resolutions[deviceIndex])[resIndex];
            resolutionBpp = halResolution->bpp;
            if (resolutionBpp == insane_Video_70861C->GetInfo_4E7B9F()->bitsPerPixel) {
                modeFound = 0;
                for (modeRow = 0; gfx_DisplayModeTable_603520[modeRow].width; ++modeRow) {
                    if (halResolution->x == gfx_DisplayModeTable_603520[modeRow].width
                        && halResolution->y == gfx_DisplayModeTable_603520[modeRow].height) {
                        if (gfx_DisplayModeTable_603520[modeRow].modeIndex > GAMECFG_RES_640X400
                            || game_ConfigData_7035E0.video[GAMECFG_LOWRES_MODES_UNLOCKED])
                            game_OfferedResModeMask_7035CC |= (uint16_t)(1 << gfx_DisplayModeTable_603520[modeRow].modeIndex);
                        else
                            --game_NumOfferedResModes_703DBC;
                        modeFound = 1;
                        break;
                    }
                }
                if (!modeFound)
                    --game_NumOfferedResModes_703DBC;
            } else {
                --game_NumOfferedResModes_703DBC;
            }
        }

        /* Not in the binary: app_SelectGraphicsDevice_46BB80 reads the "VDEVICE"
         * registry value, which this implementation never writes, so game_GetVDEVICE_4DBB95
         * would return an empty name. The cache is seeded from the selected
         * device's driver name instead and the lazy registry read is skipped. */
        strncpy(game_VDeviceName_652FB0, game_GfxDeviceList_704CD8->driver_name[deviceIndex],
                sizeof(game_VDeviceName_652FB0) - 1);
        game_VDeviceName_652FB0[sizeof(game_VDeviceName_652FB0) - 1] = '\0';
        game_VDeviceDirty_60359C = 0;
    }
    if (hal_SetGammaCorrection_56EAD0(1.3f)) {
        if (game_ConfigData_7035E0.video[GAMECFG_GAMMA_CORRECTION] == -1)
            game_ConfigData_7035E0.video[GAMECFG_GAMMA_CORRECTION] = 13;
    } else {
        game_ConfigData_7035E0.video[GAMECFG_GAMMA_CORRECTION] = -1;
    }
    /* low byte of game_ActivePlayer_70396C: 0xFF = no player */
    if ((char)game_ActivePlayer_70396C <= -1) {
        game_Volumes_704250[GAME_VOLUME_MUSIC] = (uint8_t)game_DefaultAudio_6034D8[GAMECFG_MUSIC_VOLUME];
        game_Volumes_704250[GAME_VOLUME_SFX] = (uint8_t)game_DefaultAudio_6034D8[GAMECFG_EFFECTS_VOLUME];
        game_Volumes_704250[GAME_VOLUME_SPEECH] = (uint8_t)game_DefaultAudio_6034D8[GAMECFG_VOICE_VOLUME];
    } else {
        game_Volumes_704250[GAME_VOLUME_MUSIC] = (uint8_t)game_ConfigData_7035E0.audio[GAMECFG_MUSIC_VOLUME];
        game_Volumes_704250[GAME_VOLUME_SFX] = (uint8_t)game_ConfigData_7035E0.audio[GAMECFG_EFFECTS_VOLUME];
        game_Volumes_704250[GAME_VOLUME_SPEECH] = (uint8_t)game_ConfigData_7035E0.audio[GAMECFG_VOICE_VOLUME];
    }
    game_InitAudio_43BD11();
    if (!game_LoadHighScores_4DBAD0()) {
        loadsave_InitHighScoreDefaults_43B403();
        game_SaveHighScores_4DBA0B();
    }
}

void __cdecl game_RegisterScriptConstants_4DAA83(void)
{
    game_SeedCoreModuleStrings_602CE8();
    game_AppendScriptConstants_4EA2F0(game_CoreConstants_602CE8);
    game_AppendScriptConstants_4EA2F0(game_GameConstants_602F10);
}

void __cdecl game_QueryPlayerData_4DAAA2(enum game_config_player query, int playerIndex,
                                         enum game_config_player_data field, int *outValue)
{
    struct game_save_slot saveSlotCopy;

    switch (query) {
        case GAMECFG_NUM_PLAYERS:
            *outValue = game_PlayerCount_703968;
            break;
        case GAMECFG_CUR_PLAYER:
            *outValue = (char)game_ActivePlayer_70396C;
            break;
        case GAMECFG_PLAYER_DATA:
            switch (field) {
                case GAMECFG_PLAYER_DATA_NAME:
                    *outValue = (int)(intptr_t)game_PlayerProfiles_703970[playerIndex].name;
                    break;
                case GAMECFG_PLAYER_DATA_LEVEL:
                    *outValue = game_PlayerProfiles_703970[playerIndex].saveData.level;
                    break;
                case GAMECFG_PLAYER_DATA_RANK:
                    *outValue = game_PlayerProfiles_703970[playerIndex].saveData.rankIndex;
                    break;
                case GAMECFG_PLAYER_DATA_GOLD:
                    memcpy(&saveSlotCopy, &game_PlayerProfiles_703970[playerIndex].saveData, sizeof(saveSlotCopy));
                    *outValue = game_CountMedals_4DAC3A(saveSlotCopy, 3u);
                    break;
                case GAMECFG_PLAYER_DATA_SILVER:
                    memcpy(&saveSlotCopy, &game_PlayerProfiles_703970[playerIndex].saveData, sizeof(saveSlotCopy));
                    *outValue = game_CountMedals_4DAC3A(saveSlotCopy, 2u);
                    break;
                case GAMECFG_PLAYER_DATA_BRONZE:
                    memcpy(&saveSlotCopy, &game_PlayerProfiles_703970[playerIndex].saveData, sizeof(saveSlotCopy));
                    *outValue = game_CountMedals_4DAC3A(saveSlotCopy, 1u);
                    break;
                case GAMECFG_PLAYER_DATA_LOADED_BACKUP:
                    *outValue = game_PlayerProfiles_703970[playerIndex].loadedBackup;
                    break;
                default:
                    return;
            }
            break;
        case GAMECFG_PLAYER_SAVE_SLOT:
            /* query 6 (no script constant): copy the active game_save_slot; zero-extended index */
            memcpy(outValue, &game_PlayerProfiles_703970[(uint8_t)game_ActivePlayer_70396C].saveData, 0x44u);
            break;
        default:
            return;
    }
}

int __cdecl game_CountMedals_4DAC3A(struct game_save_slot saveSlot, uint8_t medalTier)
{
    struct game_mission_medals medals;
    int missionIndex;
    int count;

    loadsave_UnpackMedals_43B2F2(&saveSlot, medals.tier);
    missionIndex = 0;
    count = 0;
    while (missionIndex < 19) {
        if (medals.tier[missionIndex] == medalTier)
            ++count;
        ++missionIndex;
    }
    return count;
}

void __cdecl game_SetPlayerData_4DAC97(enum game_config_player op, int playerIndex,
                                       enum game_config_player_data field, char *value)
{
    char *playerName;
    int newIndex;
    int slotTmp;   /* loop index in PLAYER_DELETE, previous active player in PLAYER_CREATE, new index in PLAYER_CLONE */

    switch (op) {
        case GAMECFG_CUR_PLAYER:
            game_SaveCurrentPlayer_4DB037();
            if ((char *)(intptr_t)(char)game_ActivePlayer_70396C != value) {
                game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | ((int)(intptr_t)value & 0xFF);
                game_PlayerDataLoaded_652FAC = 0;
                game_ConfigSaved_602CCC = 1;
            }
            break;
        case GAMECFG_PLAYER_DATA:
            if (field == GAMECFG_PLAYER_DATA_NAME)
                strcpy(game_PlayerProfiles_703970[playerIndex].name, value);
            game_ConfigSaved_602CCC = 0;
            break;
        case GAMECFG_PLAYER_DELETE:
            if (game_PlayerCount_703968 > 0) {
                game_DeletePlayerProfile_4DAFD6((char)game_ActivePlayer_70396C);
                game_ConfigSaved_602CCC = 1;
                for (slotTmp = (char)game_ActivePlayer_70396C; slotTmp < game_PlayerCount_703968 - 1; ++slotTmp)
                    game_CopyPlayerProfile_4DAF0C(slotTmp, slotTmp + 1, 0, 0);
                if ((char)game_ActivePlayer_70396C == --game_PlayerCount_703968)
                    game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | ((game_ActivePlayer_70396C - 1) & 0xFF);
            }
            break;
        case GAMECFG_PLAYER_CREATE:
            game_SaveCurrentPlayer_4DB037();
            if (game_PlayerCount_703968 < 11) {
                newIndex = game_PlayerCount_703968++;
                insane_Game_708638->QueryConfig_4DCA88(GAMECFG_PLAYER, GAMECFG_CUR_PLAYER, 0, 0, &slotTmp);
                insane_Game_708638->SetConfig_4DCF42(GAMECFG_PLAYER, GAMECFG_CUR_PLAYER, 0, 0, (void *)(intptr_t)newIndex);
                insane_Game_708638->SetConfig_4DCF42(GAMECFG_PLAYER, GAMECFG_PLAYER_DATA, newIndex, 0, value);
                game_ResetToDefaults_4DA5BB(slotTmp);   /* argument unused by the callee */
                insane_Game_708638->QueryConfig_4DCA88(GAMECFG_PLAYER, GAMECFG_PLAYER_DATA, newIndex, 0, (int *)&playerName);
                loadsave_InitProfile_43AD75(playerName, (uint8_t)newIndex);
                insane_Game_708638->SetConfig_4DCF42(GAMECFG_PLAYER, GAMECFG_CUR_PLAYER, 0, 0, (void *)(intptr_t)slotTmp);
            }
            break;
        case GAMECFG_PLAYER_CLONE:
            if (game_PlayerCount_703968 < 11) {
                slotTmp = game_PlayerCount_703968++;
                game_CopyPlayerProfile_4DAF0C(slotTmp, playerIndex, 1, value);
            }
            break;
        case GAMECFG_PLAYER_SAVE_SLOT:
            /* op 6 (no script constant): overwrite the active game_save_slot; zero-extended index */
            memcpy(&game_PlayerProfiles_703970[(uint8_t)game_ActivePlayer_70396C].saveData, value, 0x44u);
            game_ConfigSaved_602CCC = 0;
            break;
        default:
            break;
    }
    registry_WriteAppValue_4DA085((BYTE *)&game_ActivePlayer_70396C, CURRENTPLAYER_60522C, 4u);
}

void __cdecl game_CopyPlayerProfile_4DAF0C(int destIndex, int srcIndex, char assignSlotId, char *name)
{
    char savedActivePlayer;

    game_SaveCurrentPlayer_4DB037();
    savedActivePlayer = (char)game_ActivePlayer_70396C;
    game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | (srcIndex & 0xFF);
    game_PlayerDataLoaded_652FAC = 0;
    game_LoadAllPlayers_4DB2DF();
    memcpy(&game_PlayerProfiles_703970[destIndex], &game_PlayerProfiles_703970[srcIndex], 0x64u);
    game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | (destIndex & 0xFF);
    if (assignSlotId)
        game_AssignProfileSlotId_4DA7FC(destIndex);
    if (name) {
        strcpy(game_PlayerProfiles_703970[destIndex].name, name);
        strcpy(game_PlayerProfiles_703970[destIndex].saveData.name, name);
    }
    game_ConfigSaved_602CCC = 0;
    game_SaveCurrentPlayer_4DB037();
    game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | (savedActivePlayer & 0xFF);
    game_PlayerDataLoaded_652FAC = 0;
    game_LoadAllPlayers_4DB2DF();
}

void __cdecl game_DeletePlayerProfile_4DAFD6(int playerIndex)
{
    sprintf(game_DeletePathBuf_652F40, game_ProfilePathFmt_602CD0, game_PlayerProfiles_703970[playerIndex].slotId);
    remove(game_DeletePathBuf_652F40);
    sprintf(game_DeletePathBuf_652F40, game_ProfileBackupFmt_602CD4, game_PlayerProfiles_703970[playerIndex].slotId);
    remove(game_DeletePathBuf_652F40);
}

void __cdecl game_SaveCurrentPlayer_4DB037(void)
{
    int cheatIndex;
    int playerIndex;
    DWORD cheatFlags0;
    DWORD cheatFlags1;
    int slotId;

    if (game_PlayerCount_703968 && (game_ActivePlayer_70396C & 0x80u) == 0) {
        if (game_ConfigSaved_602CCC) {
            game_CheatFlags_704248[0] = game_ConfigData_7035E0.savedCheatFlags[0];
            game_CheatFlags_704248[1] = game_ConfigData_7035E0.savedCheatFlags[1];
        } else {
            playerIndex = (char)game_ActivePlayer_70396C;
            slotId = game_PlayerProfiles_703970[(char)game_ActivePlayer_70396C].slotId;
            cheatFlags0 = game_CheatFlags_704248[0];
            cheatFlags1 = game_CheatFlags_704248[1];
            game_ConfigData_7035E0.savedCheatFlags[0] = 0;
            game_ConfigData_7035E0.savedCheatFlags[1] = 0;
            for (cheatIndex = 0; cheatIndex < 35; ++cheatIndex) {
                if (((1 << (cheatIndex & 0x1F)) & game_CheatFlags_704248[cheatIndex >> 5]) != 0
                    && game_IsPersistentCheat_429642((uint8_t)cheatIndex)) {
                    game_ConfigData_7035E0.savedCheatFlags[cheatIndex >> 5] |= 1 << (cheatIndex & 0x1F);
                }
            }
            _mkdir(game_ProfileDirPath_602CD8);
            _mkdir(game_ProfileBackupDirPath_602CDC);
            sprintf(game_BackupSrcPath_652F08, game_ProfilePathFmt_602CD0, slotId);
            sprintf(game_BackupDstPath_652F78, game_ProfileBackupFmt_602CD4, slotId);
            game_BackupFile_4DB1DF(game_BackupSrcPath_652F08, game_BackupDstPath_652F78);
            if (!game_SavePlayer_4DB8C4(playerIndex, game_BackupSrcPath_652F08))
                game_ConfigSaved_602CCC = 1;   /* game_SavePlayer returns 0 on success -> config now matches the file */
            game_CheatFlags_704248[0] = cheatFlags0;
            game_CheatFlags_704248[1] = cheatFlags1;
            game_ConfigData_7035E0.savedCheatFlags[0] = (int)cheatFlags0;
            game_ConfigData_7035E0.savedCheatFlags[1] = (int)cheatFlags1;
        }
    }
}

void __cdecl game_BackupFile_4DB1DF(char *srcPath, char *dstPath)
{
    FILE *srcFile;
    FILE *dstFile;
    unsigned int bytesLeft;

    srcFile = fopen(srcPath, RB_60523C);
    if (srcFile) {
        dstFile = fopen(dstPath, WB_605240);
        if (dstFile) {
            for (bytesLeft = (unsigned int)_filelength(_fileno(srcFile)); bytesLeft > 0x32; bytesLeft -= 50) {
                fread(game_BackupCopyBuffer_652ED0, 1u, 0x32u, srcFile);
                fwrite(game_BackupCopyBuffer_652ED0, 1u, 0x32u, dstFile);
            }
            if (bytesLeft) {
                fread(game_BackupCopyBuffer_652ED0, 1u, bytesLeft, srcFile);
                fwrite(game_BackupCopyBuffer_652ED0, 1u, bytesLeft, dstFile);
            }
            fclose(srcFile);
            fclose(dstFile);
            remove(srcPath);
        } else {
            fclose(srcFile);
        }
    }
}

void __cdecl game_LoadAllPlayers_4DB2DF(void)
{
    int orderedDiskSlot;
    int diskSlot;
    int orderIndex;
    int activeIndex;
    int order[11];
    int profileCount;
    char path[52];

    if (game_PlayersNeedLoad_603598) {
        game_PlayersNeedLoad_603598 = 0;
        diskSlot = 0;
        profileCount = 0;
        while (diskSlot < 11) {
            sprintf(path, game_ProfilePathFmt_602CD0, diskSlot);
            if (game_LoadPlayer_4DB751(profileCount, path)) {
                sprintf(path, game_ProfileBackupFmt_602CD4, diskSlot);
                if (!game_LoadPlayer_4DB751(profileCount, path))
                    game_PlayerProfiles_703970[profileCount++].slotId = diskSlot;
            } else {
                game_PlayerProfiles_703970[profileCount++].slotId = diskSlot;
            }
            ++diskSlot;
        }
        game_PlayerCount_703968 = profileCount;
        game_SortProfiles_4DB616(order);
        orderIndex = 0;
        profileCount = 0;
        while (orderIndex < game_PlayerCount_703968) {
            orderedDiskSlot = order[orderIndex];
            sprintf(path, game_ProfilePathFmt_602CD0, orderedDiskSlot);
            if (game_LoadPlayer_4DB751(profileCount, path)) {
                sprintf(path, game_ProfileBackupFmt_602CD4, orderedDiskSlot);
                if (!game_LoadPlayer_4DB751(profileCount, path)) {
                    /* only the .bak loaded: flag loadedBackup (+0x60) and rewrite the .sav from it */
                    sprintf(path, game_ProfilePathFmt_602CD0, orderedDiskSlot);
                    game_PlayerProfiles_703970[profileCount].slotId = orderedDiskSlot;
                    game_PlayerProfiles_703970[profileCount].loadedBackup = 1;
                    game_SavePlayer_4DB8C4(profileCount++, path);
                }
            } else {
                game_PlayerProfiles_703970[profileCount].slotId = orderedDiskSlot;
                game_PlayerProfiles_703970[profileCount++].loadedBackup = 0;
            }
            ++orderIndex;
        }
        game_PlayerCount_703968 = profileCount;
        game_PlayerDataLoaded_652FAC = 0;
        registry_ReadAppValue_4D9F40((LPBYTE)&game_ActivePlayer_70396C, CURRENTPLAYER_605244, 4);
        if ((game_ActivePlayer_70396C & 0x80u) == 0) {
            if ((char)game_ActivePlayer_70396C >= game_PlayerCount_703968)
                game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | ((game_PlayerCount_703968 - 1) & 0xFF);
        } else {
            game_ActivePlayer_70396C = (game_ActivePlayer_70396C & ~0xFF) | 0xFF;
        }
    } else if (game_PlayerCount_703968) {
        if (!game_PlayerDataLoaded_652FAC && (game_ActivePlayer_70396C & 0x80u) == 0) {
            activeIndex = (char)game_ActivePlayer_70396C;
            sprintf(path, game_ProfilePathFmt_602CD0, game_PlayerProfiles_703970[(char)game_ActivePlayer_70396C].slotId);
            if (game_LoadPlayer_4DB751(activeIndex, path)) {
                sprintf(path, game_ProfileBackupFmt_602CD4, game_PlayerProfiles_703970[activeIndex].slotId);
                if (game_LoadPlayer_4DB751(activeIndex, path))
                    game_ResetToDefaults_4DA5BB(-1);   /* both files failed: reset this profile's settings to defaults */
                else
                    game_PlayerDataLoaded_652FAC = 1;
            } else {
                game_PlayerDataLoaded_652FAC = 1;
            }
        }
        if (game_PlayerDataLoaded_652FAC) {
            game_CheatFlags_704248[0] = game_ConfigData_7035E0.savedCheatFlags[0];
            game_CheatFlags_704248[1] = game_ConfigData_7035E0.savedCheatFlags[1];
        }
    }
}

void __cdecl game_SortProfiles_4DB616(int *order)
{
    int pos;
    int writeIndex;
    int count;
    int clearIndex;
    int profileIndex;
    int scanIndex;

    count = game_PlayerCount_703968;
    for (clearIndex = 0; clearIndex < 11; ++clearIndex)
        order[clearIndex] = -1;
    for (profileIndex = 0; profileIndex < count; ++profileIndex) {
        for (pos = game_PlayerProfiles_703970[profileIndex].sortOrder; pos < count && order[pos] != -1; ++pos)
            ;
        if (pos == 11) {
            for (pos = game_PlayerProfiles_703970[profileIndex].sortOrder - 1; pos >= 0 && order[pos] != -1; --pos)
                ;
        }
        /* forward probe stops at count (not 11), backward probe only at exactly 11; no free-slot check here */
        order[pos] = game_PlayerProfiles_703970[profileIndex].slotId;
    }
    scanIndex = 0;
    writeIndex = 0;
    while (scanIndex < 11) {
        if (order[scanIndex] != -1) {
            order[writeIndex++] = order[scanIndex];
            if (scanIndex > writeIndex)
                order[scanIndex] = -1;
        }
        ++scanIndex;
    }
}

char __cdecl game_LoadPlayer_4DB751(int profileIndex, char *fileName)
{
    FILE *file;
    unsigned int version;
    char failed;

    version = 0;
    failed = 0;
    file = fopen(fileName, RB_605254);
    if (file) {
        if (fread(&version, 1u, 4u, file)) {
            if (version == 65551) {
                if (!fread(&game_PlayerProfiles_703970[profileIndex], 1u, 0x14u, file))
                    failed = 1;
                if (!fread(&game_PlayerProfiles_703970[profileIndex].sortOrder, 1u, 4u, file))
                    failed = 1;
                if (!fread(&game_PlayerProfiles_703970[profileIndex].saveData, 1u, 0x44u, file))
                    failed = 1;
                if (!fread(&game_ConfigData_7035E0, 1u, 0x388u, file))
                    failed = 1;
            } else {
                failed = 1;
            }
        } else {
            failed = 1;
        }
        fclose(file);
    } else {
        failed = 1;
    }
    if (failed) {
        if (version) {
            app_LogPrintf_587A50(
                "LoadPlayer: Nonexistant or Invalid RoguePC settings file \"%s\", using defaults.\n",
                fileName);
            app_LogPrintf_587A50(
                "    Found version %d.%d, expecting version %d.%d.\n",
                HIWORD(version),
                (uint16_t)version,
                1,
                15);
        }
    } else {
        app_LogPrintf_587A50(
            "LoadPlayer: Found valid data in settings file \"%s\".  Version %d.%d\n",
            fileName,
            HIWORD(version),
            (uint16_t)version);
    }
    return failed;
}

char __cdecl game_SavePlayer_4DB8C4(int profileIndex, char *fileName)
{
    FILE *file;
    unsigned int version;
    char failed;

    version = 65551;
    failed = 0;
    file = fopen(fileName, WB_605320);
    if (file) {
        failed = fwrite(&version, 1u, 4u, file) == 0;
        if (!fwrite(&game_PlayerProfiles_703970[profileIndex], 1u, 0x14u, file))
            failed = 1;
        game_PlayerProfiles_703970[profileIndex].sortOrder = profileIndex;   /* sortOrder (+0x5C) = current list position */
        if (!fwrite(&game_PlayerProfiles_703970[profileIndex].sortOrder, 1u, 4u, file))
            failed = 1;
        if (!fwrite(&game_PlayerProfiles_703970[profileIndex].saveData, 1u, 0x44u, file))
            failed = 1;
        if (!fwrite(&game_ConfigData_7035E0, 1u, 0x388u, file))
            failed = 1;
        fclose(file);
    } else {
        failed = 1;
    }
    if (failed)
        app_LogPrintf_587A50("SavePlayer: Couldn't write file \"%s\".  Disk full or file is READ-ONLY.\n", fileName);
    else
        app_LogPrintf_587A50(
            "SavePlayer: Saved player %d, file \"%s\", version %d.%d.\n",
            profileIndex,
            fileName,
            HIWORD(version),
            (uint16_t)version);
    return failed;
}

int __cdecl game_SaveHighScores_4DBA0B(void)
{
    FILE *file;
    int i;
    struct game_high_score *highScoreTable;
    char failed;

    failed = 0;
    highScoreTable = loadsave_GetHighScoreTable_43B49D();
    file = fopen(game_HighScoreFilePath_602CE0, WB_6053A4);
    if (file) {
        for (i = 0; i < 10; ++i) {
            if (!fwrite(&highScoreTable[i], 1u, 0x1Au, file))
                failed = 1;
        }
        fclose(file);
    } else {
        failed = 1;
    }
    if (failed)
        app_LogPrintf_587A50("HighScores: Couldn't WRITE file %s.  Disk full or file is READ-ONLY.\n",
                             game_HighScoreFilePath_602CE0);
    else
        app_LogPrintf_587A50("HighScores: SAVED file  %s\n", game_HighScoreFilePath_602CE0);
    return failed == 0;
}

int __cdecl game_LoadHighScores_4DBAD0(void)
{
    FILE *file;
    int i;
    struct game_high_score *highScoreTable;
    char failed;

    failed = 0;
    highScoreTable = loadsave_GetHighScoreTable_43B49D();
    file = fopen(game_HighScoreFilePath_602CE0, RB_60540C);
    if (file) {
        for (i = 0; i < 10; ++i) {
            if (!fread(&highScoreTable[i], 1u, 0x1Au, file))
                failed = 1;
        }
        fclose(file);
    } else {
        failed = 1;
    }
    if (failed)
        app_LogPrintf_587A50("HighScores: Couldn't READ file %s\n", game_HighScoreFilePath_602CE0);
    else
        app_LogPrintf_587A50("HighScores: LOADED file  %s\n", game_HighScoreFilePath_602CE0);
    return failed == 0;
}

char *__cdecl game_GetVDEVICE_4DBB95(void)
{
    if (game_VDeviceDirty_60359C) {
        game_VDeviceDirty_60359C = 0;
        registry_ReadAppValue_4D9F40((LPBYTE)game_VDeviceName_652FB0, VDEVICE_605454, 64);
    }
    return game_VDeviceName_652FB0;
}

char __cdecl game_TestVolume_4DBBC5(enum game_config_audio volumeType, uint8_t level, int playTestSound)
{
    char lastResult = 0;

    if (volumeType) {
        if (volumeType == GAMECFG_EFFECTS_VOLUME) {
            lastResult = (char)snd_SetVolume_593414(level, 0, 0, 1);
            if (playTestSound) {
                snd_KeyOnPageLocked_58EE59(35, 100, 0x40u);
                lastResult = (char)snd_KeyOnPageLocked_58EE59(12, 100, 0x40u);
            }
        } else if (volumeType == GAMECFG_VOICE_VOLUME) {
            speech_SetUserVolume_48B3CC(level);
            if (playTestSound)
                speech_PlayConditional_48B44B(116, (char)level, 0.0f, SPEECH_FLAG_PREEMPT);
        }
    } else {
        lastResult = (char)snd_SetVolume_593414(level, 0, 1, 0);
    }
    return lastResult;
}

int __cdecl game_GetNumResModes_4DBC42(void)
{
    return game_NumOfferedResModes_703DBC;
}

int __cdecl game_GetResModeInfo_4DBC4C(int index, char *outLabel, int *outModeIndex)
{
    int modeRow;
    int remaining;

    remaining = index + 1;
    for (modeRow = 0; gfx_DisplayModeTable_603520[modeRow].width; ++modeRow) {
        if (((1 << gfx_DisplayModeTable_603520[modeRow].modeIndex) & game_OfferedResModeMask_7035CC) != 0 && !--remaining) {
            if (outLabel)
                sprintf(outLabel, "%d x %d",
                        gfx_DisplayModeTable_603520[modeRow].width,
                        gfx_DisplayModeTable_603520[modeRow].height);
            if (outModeIndex)
                *outModeIndex = gfx_DisplayModeTable_603520[modeRow].modeIndex;
            return 0;
        }
    }
    return 0;
}

int __cdecl game_GetCheatName_4DBCFF(int index, char *outName)
{
    int activeCount;
    int cheatSlot;

    activeCount = 0;
    for (cheatSlot = 0; cheatSlot < 35 && activeCount <= index; ++cheatSlot) {
        if (((1 << (cheatSlot & 0x1F)) & game_CheatFlags_704248[cheatSlot >> 5]) != 0)
            ++activeCount;
    }
    /* cheatNames[cheatSlot - 1] (11-byte rows) */
    strcpy(outName, (const char *)&game_ConfigData_7035E0
                    + offsetof(struct game_config_data, cheatNames) + 11 * (cheatSlot - 1));
    return 0;
}

int __cdecl game_AddCheat_4DBD78(char *cheatStr)
{
    uint8_t cheatIndex;
    char outIsPersistent;
    char *dash;
    size_t nameLength;
    char cheatResult;

    nameLength = 10;
    outIsPersistent = 0;
    cheatResult = game_ActivateCheat_4291E0(cheatStr, 0, &outIsPersistent);
    cheatIndex = game_GetCheatIndex_4294EB(cheatStr);
    if (cheatIndex < 0x23u) {
        dash = strchr(cheatStr, '-');
        if (dash)
            nameLength = (size_t)(dash - cheatStr);
        strncpy(game_ConfigData_7035E0.cheatNames[cheatIndex], cheatStr, nameLength);
    }
    return cheatResult != 0;
}

int __cdecl game_RemoveCheat_4DBE0F(char *cheatStr)
{
    uint8_t cheatIndex;
    char outIsPersistent;
    int length;
    char paddedCode[12];
    char cheatResult;

    outIsPersistent = 0;
    length = (int)strlen(cheatStr);
    strcpy(paddedCode, cheatStr);
    while (length < 10)
        paddedCode[length++] = '-';   /* pads over the terminator; only 10 bytes are hashed */
    cheatResult = game_ActivateCheat_4291E0(paddedCode, 1, &outIsPersistent);
    cheatIndex = game_GetCheatIndex_4294EB(paddedCode);
    if (cheatIndex < 0x23u)
        game_ConfigData_7035E0.cheatNames[cheatIndex][0] = 0;
    return cheatResult != 0;
}

bool __cdecl game_IsFastGlideSystem_4DBEA7(void)
{
    struct gsys_cpu_info cpuInfo;

    gsys_GetCPUInfo_584580(&cpuInfo);
    return cpuInfo.processorFreq >= 0xC8u
        && game_GfxDeviceList_704CD8->device_type[app_settings_5F8898.graphics.deviceIndex] == 1;
}
