/**
 * @file game_init_app.c
 * @brief The application object file 0x4EA2F0..0x4EA9EF: FCode constant
 *        table merging, the first-run LecShare bring-up / run / teardown,
 *        the LecShare teardown and the restart-path application bring-up.
 *
 * FettMain_Initialize_4DBF00 (FettMain.c) enters game_InitLecShare_4EA42C on
 * the first run and game_InitApplication_4EA726 on a restart;
 * FettMain_MenuShutdown_4DC052 calls game_Shutdown_4EA707. The LecShare
 * module-init table, the interface table and game_ModuleFlags_658830 are in
 * game_module_table.c; game_InitFettModules_4EA9F0 is in game_roguepc.c.
 *
 * Original source file: unknown (application object file, no assert string).
 */

#include <stdio.h>       /* printf, sscanf */
#include <stdlib.h>      /* malloc, free, getenv, atoi */
#include <string.h>      /* strcat */

#include "game/init_app.h"          /* this file's prototypes */
#include "game/roguepc.h"           /* game_InitFettModules_4EA9F0 */
#include "game/builtins.h"          /* script_builtin_const, game_BuiltinFuncs_60B470, game_AppConstants_60C0B8 */
#include "game/module_table.h"      /* lec_ModuleInitTable_60D450, game_LecShareInterfaces_60D320, game_ModuleFlags_658830, game_ShowDiskSwapPrompt_5036F0 */
#include "game/settings.h"          /* game/config.h: game_InitFettDefaults_4DA876 */

#include "lecshare/lifecycle.h"     /* lec_Initialize / lec_Startup / lec_Cleanup / lec_Shutdown */
#include "lecshare/subscribe.h"     /* BatchSubscribe / BatchUnsubscribe */
#include "lecshare/log.h"           /* lec_LogMessage_550950, lec_ReadMessage_5509C2 */
#include "insane/services.h"        /* insane_Game_708638 */
#include "rogue/video.h"            /* rogueVideo_Configure_4E7696 */

extern int __cdecl zfilio_Configure_51E061(int command, ...);
extern int __cdecl registry_Configure_552461(int command, ...);
extern int __cdecl script_ParseConfig_50DBCE(int key, ...);
extern int __cdecl bundle_SetConfig_51E765(int configId, ...);
extern void __cdecl rogueMemory_LogMemoryUsage_4EA1E6(const char *label);

/* lec_ShareInstance_708614: the LecShare instance returned by lec_Initialize
 * (game_module_table.c). */
extern struct lec_share *lec_ShareInstance_708614;

/* ------------------------------------------------------------------ */
/*  Object-file data.                                                  */
/* ------------------------------------------------------------------ */

/** @brief Merged FCode constant table handed to script_ParseConfig_50DBCE
 *  under key 4 (0x658844, .bss); built by game_AppendScriptConstants_4EA2F0. */
struct script_builtin_const *game_ScriptConstants_658844;

/** @brief Module selection string assembled by game_InitLecShare_4EA42C (0x658848). */
char game_ModuleListString_658848[256];

/** @brief Module selection string assembled by game_InitApplication_4EA726 (0x658948). */
char game_stringBuffer_658948[264];

/* game_InitLecShare_4EA42C strings (0x60D7F4..0x60D998). */
static char MAIN_60D7F4[]             = "main";
static char VIDEO_INSANE_60D7FC[]     = "VIDEO=rogue ";
static char VIDEO_INSANE_60D80C[]     = "VIDEO=insane ";
static char MOUSE_ROGUE__60D81C[]     = "MOUSE=rogue ";
static char MOUSE_INSANE__60D82C[]    = "MOUSE=insane ";
static char KEYBOARD_ROGUE__60D83C[]  = "KEYBOARD=rogue ";
static char KEYBOARD_INSANE__60D84C[] = "KEYBOARD=insane ";
static char JOYSTICK_ROGUE_60D860[]   = "JOYSTICK=rogue ";
static char JOYSTICK_INSANE_60D870[]  = "JOYSTICK=insane ";
static char MEMORY_ROGUE_60D884[]     = "MEMORY=rogue";
static char MEMORY_INSANE_60D894[]    = "MEMORY=insane";
static char MAIN_BEFORE_LECSHARE_INITIALIZE_60D8A4[] = "main, before LecShare_Initialize";
static char READANIM_INSANE_AUTO_60D8C8[] = "READANIM=insane_auto";
static char ZNM_EXTENSION_60D8E4[]        = ".znm";
static char V1_0_60D8EC[]                 = "v1.0";
static char ROGUE_SQUADRON_60D8F4[]       = "Rogue Squadron";
static char LUCASARTS_ENTERTAINMENT_COMPANY_LLC_60D904[] = "LucasArts Entertainment Company LLC";
static char SOFTWARE_60D928[]             = "software";
static char SCOUNDREL_DATA_FETT_PATH_60D934[] = "\\scoundrel\\data\\fett\\";
static char MAIN_BEFORE_LECSHARE_BATCHSUBSCRIBE_60D94C[] = "main, before LECSHARE_BatchSubscribe";
static char MAIN_AFTER_LECSHARE_BATCHSUBSCRIBE_60D974[]  = "main, after LECSHARE_BatchSubscribe";
static char APPLICATION_SUBSCRIPTION_FAILED_60D998[] = "Application Subscription failed";

/* game_InitApplication_4EA726 strings (0x60D9BC..0x60DAE8). */
static char VIDEO_ROGUE_60D9BC[]      = "VIDEO=rogue ";
static char VIDEO_INSANE_60D9CC[]     = "VIDEO=insane ";
static char MOUSE_ROGUE__60D9DC[]     = "MOUSE=rogue ";
static char MOUSE_INSANE__60D9EC[]    = "MOUSE=insane ";
static char KEYBOARD_ROGUE__60D9FC[]  = "KEYBOARD=rogue ";
static char KEYBOARD_INSANE__60DA0C[] = "KEYBOARD=insane ";
static char JOYSTICK_ROGUE_60DA20[]   = "JOYSTICK=rogue ";
static char JOYSTICK_INSANE_60DA30[]  = "JOYSTICK=insane ";
static char MEMORY_ROGUE_60DA44[]     = "MEMORY=rogue";
static char MEMORY_INSANE_60DA54[]    = "MEMORY=insane";
static char READANIM_INSANE_AUTO_60DA64[] = "READANIM=insane_auto";
static char ZNM_EXTENSION_60DA80[]        = ".znm";
static char V1_0_60DA88[]                 = "v1.0";
static char ROGUE_SQUADRON_60DA90[]       = "Rogue Squadron";
static char LUCASARTS_ENTERTAINMENT_COMPANY_LLC_60DAA0[] = "LucasArts Entertainment Company LLC";
static char SOFTWARE_60DAC4[]             = "software";
static char SCOUNDREL_DATA_FETT_PATH_60DAD0[] = "\\scoundrel\\data\\fett\\";
static char APPLICATION_SUBSCRIPTION_FAILED_60DAE8[] = "Application Subscription failed";


/* ------------------------------------------------------------------ */
/*  game_AppendScriptConstants_4EA2F0                                   */
/* ------------------------------------------------------------------ */

void __cdecl game_AppendScriptConstants_4EA2F0(struct script_builtin_const *constants)
{
    int copyIndex;
    int appendIndex;
    int oldCount;
    struct script_builtin_const *merged;
    int newCount;

    for (newCount = 0; constants[newCount].name; ++newCount)
        ;
    if (game_ScriptConstants_658844) {
        for (oldCount = 0; game_ScriptConstants_658844[oldCount].name; ++oldCount)
            ;
    } else {
        oldCount = 0;
    }
    merged = (struct script_builtin_const *)malloc(8 * (oldCount + newCount) + 8);
    for (copyIndex = 0; copyIndex < oldCount; ++copyIndex) {
        merged[copyIndex].name  = game_ScriptConstants_658844[copyIndex].name;
        merged[copyIndex].value = game_ScriptConstants_658844[copyIndex].value;
    }
    for (appendIndex = oldCount; appendIndex < newCount + oldCount; ++appendIndex)
        merged[appendIndex] = constants[appendIndex - oldCount];
    merged[newCount + oldCount].name = 0;
    if (game_ScriptConstants_658844)
        free(game_ScriptConstants_658844);
    game_ScriptConstants_658844 = merged;
}

/* ------------------------------------------------------------------ */
/*  game_InitLecShare_4EA42C                                            */
/* ------------------------------------------------------------------ */

void __cdecl game_InitLecShare_4EA42C(int argc, char **argv)
{
    char  argChar;
    char *logMessage;
    int   argIndex;
    int   videoMode;

    rogueMemory_LogMemoryUsage_4EA1E6(MAIN_60D7F4);
    if (game_ModuleFlags_658830.useNativeVideo)
        strcat(game_ModuleListString_658848, VIDEO_INSANE_60D7FC);
    else
        strcat(game_ModuleListString_658848, VIDEO_INSANE_60D80C);
    if (game_ModuleFlags_658830.useNativeMouse)
        strcat(game_ModuleListString_658848, MOUSE_ROGUE__60D81C);
    else
        strcat(game_ModuleListString_658848, MOUSE_INSANE__60D82C);
    if (game_ModuleFlags_658830.useNativeKeyboard)
        strcat(game_ModuleListString_658848, KEYBOARD_ROGUE__60D83C);
    else
        strcat(game_ModuleListString_658848, KEYBOARD_INSANE__60D84C);
    if (game_ModuleFlags_658830.useNativeJoystick)
        strcat(game_ModuleListString_658848, JOYSTICK_ROGUE_60D860);
    else
        strcat(game_ModuleListString_658848, JOYSTICK_INSANE_60D870);
    if (game_ModuleFlags_658830.useNativeMemory)
        strcat(game_ModuleListString_658848, MEMORY_ROGUE_60D884);
    else
        strcat(game_ModuleListString_658848, MEMORY_INSANE_60D894);
    rogueMemory_LogMemoryUsage_4EA1E6(MAIN_BEFORE_LECSHARE_INITIALIZE_60D8A4);
    lec_ShareInstance_708614 = lec_Initialize_50B720(
        (int (*)(const char *, ...))lec_LogMessage_550950,
        lec_ModuleInitTable_60D450,
        READANIM_INSANE_AUTO_60D8C8,
        game_ModuleListString_658848);
    if (lec_ShareInstance_708614) {
        videoMode = 273;
        for (argIndex = 1; argIndex < argc; ++argIndex) {
            if (*argv[argIndex] == '/') {
                argChar = argv[argIndex][1];
                if (argChar == 'l') {
                    bundle_SetConfig_51E765(3, argv[argIndex] + 2, 0);
                } else if (argChar == 'v') {
                    sscanf(argv[argIndex] + 2, "%x", (unsigned int *)&videoMode);
                }
            }
        }
        zfilio_Configure_51E061(1, ZNM_EXTENSION_60D8E4, 0);
        registry_Configure_552461(
            2, SOFTWARE_60D928,
            3, LUCASARTS_ENTERTAINMENT_COMPANY_LLC_60D904,
            1, ROGUE_SQUADRON_60D8F4,
            4, V1_0_60D8EC,
            0);
        rogueVideo_Configure_4E7696(1, videoMode, 0);
        bundle_SetConfig_51E765(2, SCOUNDREL_DATA_FETT_PATH_60D934, 4, game_ShowDiskSwapPrompt_5036F0, 0);
        game_AppendScriptConstants_4EA2F0(game_AppConstants_60C0B8);
        script_ParseConfig_50DBCE(1, 200, 2, 35, 3, game_BuiltinFuncs_60B470, 4, game_ScriptConstants_658844, 0);
        rogueMemory_LogMemoryUsage_4EA1E6(MAIN_BEFORE_LECSHARE_BATCHSUBSCRIBE_60D94C);
        if (lec_ShareInstance_708614->BatchSubscribe_50BE26(game_LecShareInterfaces_60D320, 0)) {
            lec_LogMessage_550950(APPLICATION_SUBSCRIPTION_FAILED_60D998);
        } else {
            rogueMemory_LogMemoryUsage_4EA1E6(MAIN_AFTER_LECSHARE_BATCHSUBSCRIBE_60D974);
            if (!lec_Startup_50B840()) {
                insane_Game_708638->ApplicationRun_4DD07C(argc, argv);
                lec_Cleanup_50B93D();
            }
            lec_ShareInstance_708614->BatchUnsubscribe_50BF15(game_LecShareInterfaces_60D320);
        }
        lec_Shutdown_50B79C();
    }
    while (1) {
        logMessage = lec_ReadMessage_5509C2(0);
        if (!logMessage)
            break;
        printf("%s\n", logMessage);
    }
}

/* ------------------------------------------------------------------ */
/*  game_Shutdown_4EA707                                                */
/* ------------------------------------------------------------------ */

void __cdecl game_Shutdown_4EA707(void)
{
    lec_Cleanup_50B93D();
    lec_ShareInstance_708614->BatchUnsubscribe_50BF15(game_LecShareInterfaces_60D320);
    lec_Shutdown_50B79C();
}

/* ------------------------------------------------------------------ */
/*  game_InitApplication_4EA726                                         */
/* ------------------------------------------------------------------ */

void __cdecl game_InitApplication_4EA726(int argc, char **argv, int editorMode)
{
    char  argChar;
    char *logMessage;
    int   argIndex;
    int   videoMode;

    if (game_ModuleFlags_658830.useNativeVideo)
        strcat(game_stringBuffer_658948, VIDEO_ROGUE_60D9BC);
    else
        strcat(game_stringBuffer_658948, VIDEO_INSANE_60D9CC);
    if (game_ModuleFlags_658830.useNativeMouse)
        strcat(game_stringBuffer_658948, MOUSE_ROGUE__60D9DC);
    else
        strcat(game_stringBuffer_658948, MOUSE_INSANE__60D9EC);
    if (game_ModuleFlags_658830.useNativeKeyboard)
        strcat(game_stringBuffer_658948, KEYBOARD_ROGUE__60D9FC);
    else
        strcat(game_stringBuffer_658948, KEYBOARD_INSANE__60DA0C);
    if (game_ModuleFlags_658830.useNativeJoystick)
        strcat(game_stringBuffer_658948, JOYSTICK_ROGUE_60DA20);
    else
        strcat(game_stringBuffer_658948, JOYSTICK_INSANE_60DA30);
    if (game_ModuleFlags_658830.useNativeMemory)
        strcat(game_stringBuffer_658948, MEMORY_ROGUE_60DA44);
    else
        strcat(game_stringBuffer_658948, MEMORY_INSANE_60DA54);
    lec_ShareInstance_708614 = lec_Initialize_50B720(
        (int (*)(const char *, ...))lec_LogMessage_550950,
        lec_ModuleInitTable_60D450,
        READANIM_INSANE_AUTO_60DA64,
        game_stringBuffer_658948);
    if (lec_ShareInstance_708614) {
        videoMode = 273;
        for (argIndex = 1; argIndex < argc; ++argIndex) {
            if (*argv[argIndex] == '/') {
                argChar = argv[argIndex][1];
                if (argChar == 'l') {
                    bundle_SetConfig_51E765(3, argv[argIndex] + 2, 0);
                } else if (argChar == 'v') {
                    sscanf(argv[argIndex] + 2, "%x", (unsigned int *)&videoMode);
                }
            }
        }
        zfilio_Configure_51E061(1, ZNM_EXTENSION_60DA80, 0);
        registry_Configure_552461(
            2, SOFTWARE_60DAC4,
            3, LUCASARTS_ENTERTAINMENT_COMPANY_LLC_60DAA0,
            1, ROGUE_SQUADRON_60DA90,
            4, V1_0_60DA88,
            0);
        rogueVideo_Configure_4E7696(1, videoMode, 0);
        bundle_SetConfig_51E765(2, SCOUNDREL_DATA_FETT_PATH_60DAD0, 4, game_ShowDiskSwapPrompt_5036F0, 0);
        game_AppendScriptConstants_4EA2F0(game_AppConstants_60C0B8);
        script_ParseConfig_50DBCE(1, 200, 2, 35, 3, game_BuiltinFuncs_60B470, 4, game_ScriptConstants_658844, 0);
        if (lec_ShareInstance_708614->BatchSubscribe_50BE26(game_LecShareInterfaces_60D320, 0)) {
            lec_LogMessage_550950(APPLICATION_SUBSCRIPTION_FAILED_60DAE8);
        } else {
            if (!lec_Startup_50B840()) {
                if (!editorMode) {
                    game_InitFettDefaults_4DA876();
                    game_InitFettModules_4EA9F0(argc, argv);
                    return;
                }
                insane_Game_708638->ApplicationRun_4DD07C(argc, argv);
                lec_Cleanup_50B93D();
            }
            lec_ShareInstance_708614->BatchUnsubscribe_50BF15(game_LecShareInterfaces_60D320);
        }
        lec_Shutdown_50B79C();
    }
    while (1) {
        logMessage = lec_ReadMessage_5509C2(0);
        if (!logMessage)
            break;
        printf("%s\n", logMessage);
    }
}
