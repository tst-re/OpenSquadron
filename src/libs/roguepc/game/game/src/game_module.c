/**
 * @file game_module.c
 * @brief The GAME.app module-table object file: the LECMODULE=game lifecycle,
 *        the GAME=game service vtable slots and the FCode helpers that follow
 *        them (explanation line, title case, credits / biographies / high-score
 *        jumps).
 *
 * The GAME slots drive the Fett menu loop through three flag bytes polled by
 * FettMain_FruteLoop_4DC09A: game_MenuLeaveRequested_703529 (leave the menu),
 * game_PauseMenuActive_70352A (pause menu over a mission; the loop only leaves
 * while it is 0) and game_QuitRequested_703564 (application quit).
 * GetGameData / SetGameData (slots 6 / 7) read and write game_ConfigData_7035E0,
 * the factory defaults (game_playerdata.c, game_config.c) and the player
 * roster (game_config.c).
 *
 * Service-name strings use writable char[] storage (lecshare strips whitespace
 * in place).
 *
 * Original source file: the GAME.app module-table object file at 0x4DC980
 * (source name unknown; RoguePC tree).
 */

#include <stdint.h>
#include <stdio.h>     /* sprintf */
#include <string.h>    /* strcmp / strcpy */

#include "game/game.h"               /* this file's prototypes */
#include "game/config.h"             /* game_config_category, game_ConfigData_7035E0, defaults */
#include "game/settings.h"           /* game_PlayerProfiles / PlayerCount / ActivePlayer */
#include "game/state.h"              /* PauseState / NextState / menu-loop flags / explanation table */
#include "game/cheats.h"             /* CHEATF_CONCERT_HALL / CHEATF_AT_THE_MOVIES */
#include "game/init_app.h"           /* game_MainLoop_46CC75 */
#include "game/roguepc.h"            /* game_InitFettModules_4EA9F0 */
#include "game/game_mission_infra.h" /* loadsave_GetSaveSlot_43B145 */

#include <controller/controller.h>   /* controller_GetAxisIndex_46829C / controller_DemoState_64AEC0 */
#include <input/types.h>             /* struct input_device_info */
#include <insane/services.h>         /* struct game_vtable */
#include <lecshare/types.h>          /* struct lec_share, lec_module_vtable */
#include <swe/sobj.h>                /* sobj_FindByName_4EF02A / sobj_SetProperty_4ECD46 */

/* ------------------------------------------------------------------ */
/*  Cross-module edges (resolved at the final exe link).               */
/* ------------------------------------------------------------------ */

extern void loadsave_LoadProfile_43AEB8(uint8_t slotIndex);
extern void rogueMemory_LogMemoryUsage_4EA1E6(const char *label);
extern char *__cdecl text_GetString_48CD2A(int stringId);
extern struct input_device_info input_DeviceInfo_704280;   /* input lib (0x704280) */

/* ------------------------------------------------------------------ */
/*  Strings.                                                           */
/* ------------------------------------------------------------------ */

static char LECMODULE_GAME_608DCC[] = "LECMODULE=game";
static char GAME_EQ_GAME_608DDC[]   = "GAME=game";
static char GAME_EQ_GAME_608DE8[]   = "GAME=game";
static char LECMODULE_GAME_608DF4[] = "LECMODULE=game";

static const char APPLICATION_RUN_START_608E04[] = "ApplicationRun, start";
static const char APPLICATION_RUN_AFTER_INIT_FETT_DEFAULTS_608E1C[] = "ApplicationRun, after InitFettDefaults";
static const char APPLICATION_RUN_AFTER_FETT_MODULE_INITIALIZE_BEFORE_GAME_START_PART2_608E44[] =
    "ApplicationRun, after fett_module_initialize, before game_start_part2";

static char EXPLINE_608E8C[]             = "expline";
static char SELECTED_PLAYER_BOX_608EA0[] = "selected_player_box";
static char EXPLINE_608EB4[]             = "expline";
static char EXPLINE_608ECC[]             = "expline";

/* Empty strings that clear the line and the last-name cache (.bss zero). */
static char game_EmptyString_653124[4];
static char game_EmptyString_653128[4];
static char game_EmptyString_65312C[4];

/* ------------------------------------------------------------------ */
/*  Globals and vtables.                                               */
/* ------------------------------------------------------------------ */

struct lec_share *game_Share_6530B8;
void             *game_Config_6530BC;

struct lec_module_vtable game_ModuleVtable_608D90 =
{
    &game_Init_4DC980,
    &game_Shutdown_4DC9C1,
    &game_Startup_4DC9E7,
    &game_Cleanup_4DCA03
};

struct game_vtable game_GameVtable_608DA0 =
{
    &game_StartGame_4DCA08,
    &game_TogglePause_4DCA3A,
    &game_GetSavedGames_4DCA6C,
    &game_SetSavedGame_4DCA73,
    &game_GetHighScores_4DCA7A,
    &game_SetHighScore_4DCA81,
    /* insane/services.h types the category as int (insane sits below game). */
    (int (__cdecl *)(int, int, int, int, int *))&game_QueryConfig_4DCA88,
    (int (__cdecl *)(int, int, int, int, void *))&game_SetConfig_4DCF42,
    &game_ApplicationRun_4DD07C,
    &game_RequestExit_4DD0C4,
    &game_UpdateExplanationLine_4DD0D2
};

/* ------------------------------------------------------------------ */
/*  LECMODULE lifecycle.                                               */
/* ------------------------------------------------------------------ */

int __cdecl game_Init_4DC980(struct lec_share *share, void *param)
{
    game_Share_6530B8 = share;
    game_Config_6530BC = param;
    share->RegisterService_50BB16(LECMODULE_GAME_608DCC, &game_ModuleVtable_608D90);
    game_Share_6530B8->RegisterService_50BB16(GAME_EQ_GAME_608DDC, &game_GameVtable_608DA0);
    return 0;
}

int __cdecl game_Shutdown_4DC9C1(void)
{
    game_Share_6530B8->UnregisterService_50BBDE(GAME_EQ_GAME_608DE8);
    return game_Share_6530B8->UnregisterService_50BBDE(LECMODULE_GAME_608DF4);
}

int __cdecl game_Startup_4DC9E7(void)
{
    game_MenuLeaveRequested_703529 = 0;
    game_PauseMenuActive_70352A = 0;
    game_QuitRequested_703564 = 0;
    return 0;
}

void __cdecl game_Cleanup_4DCA03(void)
{
    ;
}

/* ------------------------------------------------------------------ */
/*  GAME service slots.                                                */
/* ------------------------------------------------------------------ */

int __cdecl game_StartGame_4DCA08(void)
{
    game_PauseMenuActive_70352A = 0;
    game_MenuLeaveRequested_703529 = 1;
    loadsave_GetSaveSlot_43B145((uint8_t)game_ActivePlayer_70396C);
    loadsave_LoadProfile_43AEB8((uint8_t)game_ActivePlayer_70396C);
    return 0;
}

int __cdecl game_TogglePause_4DCA3A(void)
{
    game_PauseMenuActive_70352A = (unsigned char)(game_PauseMenuActive_70352A == 0);
    game_MenuLeaveRequested_703529 = 1;
    if (game_PauseMenuActive_70352A)
        game_PauseState_653004 = 3;
    return 0;
}

int __cdecl game_GetSavedGames_4DCA6C(int unused0)
{
    (void)unused0;
    return 0;
}

int __cdecl game_SetSavedGame_4DCA73(int unused0, int unused1, int unused2)
{
    (void)unused0;
    (void)unused1;
    (void)unused2;
    return 0;
}

int __cdecl game_GetHighScores_4DCA7A(int unused0)
{
    (void)unused0;
    return 0;
}

int __cdecl game_SetHighScore_4DCA81(int unused0, int unused1, int unused2, int unused3)
{
    (void)unused0;
    (void)unused1;
    (void)unused2;
    (void)unused3;
    return 0;
}

int __cdecl game_QueryConfig_4DCA88(enum game_config_category category, int index1, int index2, int index3, int *outValue)
{
    BOOL isPovCode;
    int axisIndex;
    uint8_t buttonCount;
    /* deviceAvailable and axisAvailable share the frame slot ebp-14h. For
     * CONTROL_MISC, row 0 index3 1..4 and row 1 index3 != 0 do not assign it,
     * so the executable gates those fields on the stale stack byte (in the
     * game_ResetToDefaults_4DA5BB sweep, the presence value of the index3 0
     * iteration). Seeded to 1 here so the read is deterministic instead of an
     * uninitialised C read. */
    char deviceAvailable = 1;
    char axisAvailable;

    if (category == GAMECFG_GET_DEFAULT) {
        switch (index1) {
            case GAMECFG_CONTROL:
                if (game_DefaultInputBindings_603490[index2] && (*game_DefaultInputBindings_603490[index2])[index3]) {
                    if ((unsigned int)index2 > 1) {
                        *outValue = (*game_DefaultInputBindings_603490[index2])[index3];
                    } else {
                        /* Joystick / mouse rows: keep the code only when the device can produce it. */
                        buttonCount = 0;
                        axisIndex = controller_GetAxisIndex_46829C((*game_DefaultInputBindings_603490[index2])[index3]);
                        *outValue = 0;
                        if (index2 == 1) {
                            buttonCount = input_DeviceInfo_704280.mouse.buttonCount;
                        } else if (input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].povCount
                                   && ((*game_DefaultInputBindings_603490[0])[index3] < 0x1000u
                                       ? (isPovCode = 0)
                                       : (isPovCode = (*game_DefaultInputBindings_603490[0])[index3] <= 0x8000u),
                                       isPovCode)) {
                            *outValue = (*game_DefaultInputBindings_603490[0])[index3];
                        } else {
                            buttonCount = input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].buttonCount;
                        }
                        if (axisIndex < buttonCount && !*outValue)
                            *outValue = (*game_DefaultInputBindings_603490[index2])[index3];
                    }
                } else {
                    *outValue = 0;
                }
                break;
            case GAMECFG_CONTROL_AXIS:
                if (game_DefaultAxisMap_6034A8[index2]) {
                    if (index2)
                        axisAvailable = 1;
                    else   /* byte store: mask bits 8..15 read as absent */
                        axisAvailable = (char)(input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].axisMask
                                               & (1 << (game_DefaultAxisMap_6034A8[0][index3] - 1)));
                    if (axisAvailable)
                        *outValue = game_DefaultAxisMap_6034A8[index2][index3];
                    else
                        *outValue = 0;
                } else {
                    *outValue = 0;
                }
                break;
            case GAMECFG_CONTROL_MISC:
                if (game_DefaultControlMisc_6034C0[index2]) {
                    if (index2) {
                        if (index2 == 1) {
                            if (!index3)
                                deviceAvailable = input_DeviceInfo_704280.mouse.present;
                        } else {
                            deviceAvailable = 1;
                        }
                    } else if (index3) {
                        if (index3 == GAMECFG_MISC_FORCE_FEEDBACK_ENABLED)
                            deviceAvailable = input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].hasForceFeedback;
                    } else {
                        deviceAvailable = input_DeviceInfo_704280.joystick[controller_DemoState_64AEC0.preferredJoystick].present;
                    }
                    if (deviceAvailable)
                        *outValue = game_DefaultControlMisc_6034C0[index2][index3];
                    else
                        *outValue = 0;
                } else {
                    *outValue = 0;
                }
                break;
            case GAMECFG_VIDEO:
                *outValue = game_DefaultVideo_6034F0[index2];
                break;
            case GAMECFG_AUDIO:
                *outValue = game_DefaultAudio_6034D8[index2];
                break;
            case GAMECFG_GENERAL:
                if (index2 >= GAMECFG_GENERAL_MAX) {
                    if (index2 == GAMECFG_PASSCODE) {
                        /* Clear the live cheat flags; *outValue not written. */
                        game_CheatFlags_704248[0] = 0;
                        game_CheatFlags_704248[1] = 0;
                    }
                } else {
                    *outValue = game_DefaultGeneral_603508[index2];
                }
                break;
            default:
                return 0;
        }
    } else {
        switch (category) {
            case GAMECFG_CONTROL:
                *outValue = game_ConfigData_7035E0.inputBindings[index1][index2];
                break;
            case GAMECFG_CONTROL_AXIS:
                *outValue = game_ConfigData_7035E0.axisMap[index1][index2];
                break;
            case GAMECFG_CONTROL_MISC:
                *outValue = game_ConfigData_7035E0.controlMisc[index1][index2];
                break;
            case GAMECFG_VIDEO:
                *outValue = game_ConfigData_7035E0.video[index1];
                break;
            case GAMECFG_AUDIO:
                *outValue = game_ConfigData_7035E0.audio[index1];
                break;
            case GAMECFG_GENERAL:
                if (index1 >= GAMECFG_GENERAL_MAX) {
                    if (index1 == GAMECFG_PASSCODE) {
                        /* Restore the saved cheat flags; *outValue not written. */
                        game_CheatFlags_704248[0] = game_ConfigData_7035E0.savedCheatFlags[0];
                        game_CheatFlags_704248[1] = game_ConfigData_7035E0.savedCheatFlags[1];
                    }
                } else {
                    *outValue = game_ConfigData_7035E0.general[index1];
                }
                break;
            case GAMECFG_PLAYER:
                game_QueryPlayerData_4DAAA2((enum game_config_player)index1, index2,
                                            (enum game_config_player_data)index3, outValue);
                break;
            case GAMECFG_LOAD_DATA:   /* GAMECFG_SAVE_DATA does nothing here */
                game_LoadAllPlayers_4DB2DF();
                break;
            default:
                return 0;
        }
    }
    return 0;
}

int __cdecl game_SetConfig_4DCF42(enum game_config_category category, int index1, int index2, int index3, void *value)
{
    if (category != GAMECFG_PLAYER && category != GAMECFG_SAVE_DATA)
        game_ConfigSaved_602CCC = 0;
    switch (category) {
        case GAMECFG_CONTROL:
            game_ConfigData_7035E0.inputBindings[index1][index2] = (uint16_t)(uintptr_t)value;
            break;
        case GAMECFG_CONTROL_AXIS:
            game_ConfigData_7035E0.axisMap[index1][index2] = (uint16_t)(uintptr_t)value;
            break;
        case GAMECFG_CONTROL_MISC:
            game_ConfigData_7035E0.controlMisc[index1][index2] = (uint16_t)(uintptr_t)value;
            break;
        case GAMECFG_VIDEO:
            game_ConfigData_7035E0.video[index1] = (int)(intptr_t)value;
            break;
        case GAMECFG_AUDIO:
            game_ConfigData_7035E0.audio[index1] = (int)(intptr_t)value;
            break;
        case GAMECFG_GENERAL:
            if (index1 >= GAMECFG_GENERAL_MAX) {
                if (index1 == GAMECFG_PASSCODE) {
                    /* Save the live cheat flags. */
                    game_ConfigData_7035E0.savedCheatFlags[0] = game_CheatFlags_704248[0];
                    game_ConfigData_7035E0.savedCheatFlags[1] = game_CheatFlags_704248[1];
                }
            } else {
                game_ConfigData_7035E0.general[index1] = (int)(intptr_t)value;
            }
            break;
        case GAMECFG_PLAYER:
            game_SetPlayerData_4DAC97((enum game_config_player)index1, index2,
                                      (enum game_config_player_data)index3, (char *)value);
            break;
        case GAMECFG_SAVE_DATA:
            game_SaveCurrentPlayer_4DB037();
            break;
        default:
            break;
    }
    game_OnConfigChanged_4DA20B();
    return 0;
}

void __cdecl game_ApplicationRun_4DD07C(int argc, char **argv)
{
    rogueMemory_LogMemoryUsage_4EA1E6(APPLICATION_RUN_START_608E04);
    game_InitFettDefaults_4DA876();
    rogueMemory_LogMemoryUsage_4EA1E6(APPLICATION_RUN_AFTER_INIT_FETT_DEFAULTS_608E1C);
    game_InitFettModules_4EA9F0(argc, argv);
    rogueMemory_LogMemoryUsage_4EA1E6(APPLICATION_RUN_AFTER_FETT_MODULE_INITIALIZE_BEFORE_GAME_START_PART2_608E44);
    game_MainLoop_46CC75(0);
}

int __cdecl game_RequestExit_4DD0C4(void)
{
    game_QuitRequested_703564 = 1;
    return 0;
}

int __cdecl game_UpdateExplanationLine_4DD0D2(char *objectName)
{
    char *levelNameA;
    char *levelNameB;
    char *levelNameC;
    char *timestampA;
    char *timestampB;
    char handled;
    char playerObjectName[20];
    int index;
    char lineText[152];
    struct sobj_instance *instance;

    if (game_ExplanationLineEnabled_608D8C) {
        handled = 0;
        if (objectName) {
            if (strcmp(objectName, game_LastExplanationName_6530C0)) {
                for (index = 0; game_ExplanationTable_6056E8[index].objectName; ++index) {
                    if (!strcmp(game_ExplanationTable_6056E8[index].objectName, objectName)
                        && game_ExplanationTable_6056E8[index].helpText) {
                        instance = sobj_FindByName_4EF02A(EXPLINE_608E8C);
                        if (instance)
                            sobj_SetProperty_4ECD46(instance, 2,
                                                    (int)(intptr_t)game_ExplanationTable_6056E8[index].helpText,
                                                    0, 0, 0);
                        handled = 1;
                        break;
                    }
                }
                if (!handled && game_PlayerCount_703968) {
                    for (index = 0; index < game_PlayerCount_703968; ++index) {
                        sprintf(playerObjectName, "player_%d", index + 1);
                        if (!strcmp(playerObjectName, objectName)) {
                            handled = 1;
                            break;
                        }
                    }
                    if (!handled && !strcmp(SELECTED_PLAYER_BOX_608EA0, objectName)) {
                        index = (signed char)game_ActivePlayer_70396C;
                        handled = 1;
                    }
                    if (handled) {
                        /* The result is not NULL-checked before the SetProperty below. */
                        instance = sobj_FindByName_4EF02A(EXPLINE_608EB4);
                        if (game_PlayerProfiles_703970[index].saveData.level) {
                            timestampA = game_PlayerProfiles_703970[index].saveData.timestamp;
                            levelNameA = text_GetString_48CD2A(game_PlayerProfiles_703970[index].saveData.level);
                            sprintf(lineText, "%s, %s", levelNameA, timestampA);
                        } else if (game_PlayerProfiles_703970[index].saveData.level <= 0xFu) {
                            /* level is 0 here, so this test always holds and the
                             * GetString(15) branch below is unreachable. */
                            levelNameC = text_GetString_48CD2A(0);
                            strcpy(lineText, levelNameC);
                        } else {
                            timestampB = game_PlayerProfiles_703970[index].saveData.timestamp;
                            levelNameB = text_GetString_48CD2A(15);
                            sprintf(lineText, "%s, %s", levelNameB, timestampB);
                        }
                        game_ToTitleCase_4DD400(lineText);
                        sobj_SetProperty_4ECD46(instance, 2, (int)(intptr_t)lineText, 0, 0, 0);
                    }
                }
            } else {
                handled = 1;   /* same object as last call: keep the current line */
            }
            strcpy(game_LastExplanationName_6530C0, objectName);
        } else {
            strcpy(game_LastExplanationName_6530C0, game_EmptyString_653128);
        }
        if (!handled) {
            instance = sobj_FindByName_4EF02A(EXPLINE_608ECC);
            if (instance)
                sobj_SetProperty_4ECD46(instance, 2, (int)(intptr_t)game_EmptyString_65312C, 0, 0, 0);
        }
        return 0;
    } else {
        strcpy(game_LastExplanationName_6530C0, game_EmptyString_653124);
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  FCode helpers.                                                     */
/* ------------------------------------------------------------------ */

void __cdecl game_ToTitleCase_4DD400(char *str)
{
    int capitalize;

    capitalize = 1;
    while (*str) {
        if (*str == ' ') {
            capitalize = 1;
        } else if (*str >= 'A' && *str <= 'Z') {
            if (capitalize)
                capitalize = 0;
            else
                *str += ' ';
        }
        ++str;
    }
}

int __cdecl game_EnableExplanationLine_4DD46B(int enable)
{
    game_ExplanationLineEnabled_608D8C = enable;
    return 0;
}

int __cdecl game_GotoCredits_4DD47A(void)
{
    game_NextState_605464 = 9;
    game_PauseMenuActive_70352A = 0;
    game_MenuLeaveRequested_703529 = 1;
    return 0;
}

int __cdecl game_GotoBiographies_4DD498(void)
{
    game_NextState_605464 = 13;
    game_PauseMenuActive_70352A = 0;
    game_MenuLeaveRequested_703529 = 1;
    return 0;
}

int __cdecl game_GotoHighScores_4DD4B6(int unusedFlag)
{
    (void)unusedFlag;
    game_NextState_605464 = 12;
    game_PauseMenuActive_70352A = 0;
    game_MenuLeaveRequested_703529 = 1;
    if ((game_CheatFlags_704248[0] & CHEATF_CONCERT_HALL) != 0
        || (game_CheatFlags_704248[0] & CHEATF_AT_THE_MOVIES) != 0)
        game_NextState_605464 = 11;
    return 0;
}
