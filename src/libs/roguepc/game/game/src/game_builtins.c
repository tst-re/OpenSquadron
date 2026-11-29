/**
 * @file game_builtins.c
 * @brief The FCode builtin function + constant tables.
 *
 * The two tables back script.lib's builtin lookup. Wire them at boot
 * via the existing script_ParseConfig keys 3 (funcs) and 4 (consts)
 * before script_Startup runs InitGlobals.
 *
 * The str_* utilities the table points at (strcmpi, strstri, str_SkipTokens,
 * str_SkipLines, str_ReadLong, str_ReadHexLong, str_ReadToken, str_ReadLine)
 * live in the str library.
 *
 * Original source file: game.c (tables).
 */

#include <stdio.h>      /* sprintf / sscanf */
#include <stdlib.h>     /* atoi */
#include <string.h>     /* strcpy / strcat / strlen / memset */

#include "game/builtins.h"
#include "game/script_builtins.h"  /* handlers of the 0x503610 / 0x5036F0 object files */
#include "game/config.h"       /* settings / cheat / display-mode builtins (game_config.c) */
#include "script/types.h"
#include "database/database.h"   /* database_* builtin-table entries (type-checked) */
#include "str/str.h"             /* str_* builtin-table entries */
#include "game/m12_5c_state.h"    /* swe_* sound-slot builtins */
#include "game/menu_app.h"        /* swe_KeyboardRead_4EC10E */
#include "game/roguepc.h"         /* RoguePC object-file builtins (mouse, joystick, view, keyboard, time, disk) */

/* ------------------------------------------------------------------ */
/*  External symbols referenced by the builtin table (resolved at the  */
/*  final link).                                                       */
/* ------------------------------------------------------------------ */

/* Already-real bodies in sibling libs. */
#include "random/random.h"   /* random_Range_550A30 */
extern int  lec_LogMessage_550950(const char *fmt, ...);

/* Handlers without a public header, declared with their signatures so the
 * table addresses-of are well-typed. The casts to the table's
 * @c void *handler slot are uniform (cdecl, returns int). */
extern int  __cdecl swe_CursorLoad_5070CC(char *path, char *name);
extern int  __cdecl swe_UnloadCursorAnim_507136(void);
extern int  __cdecl swe_FontLoad_5072BD(char *path, char *name);
extern int  __cdecl swe_FontFree_507372(int handle);
extern int  __cdecl rogueKeyboard_ScanToString_4E933B(int scanCode, char *outBuffer);
struct sobj_instance;
extern struct sobj_instance *__cdecl sobj_FindByName_4EF02A(char *name);
extern struct sobj_instance *__cdecl sobj_GetCurrent_4EF0B3(void);
extern struct sobj_instance *__cdecl sobj_GetHilite_4EF0BD(void);
extern int  __cdecl sobj_GetProperty_4ED0A1(struct sobj_instance *instance, int propId, int *out1, int *out2, int *out3, int *out4);
extern int  __cdecl sobj_SetProperty_4ECD46(struct sobj_instance *instance, int propId, int arg1, int arg2, int arg3, int arg4);
extern int  __cdecl sobj_HandleClick_4ECCA3(struct sobj_instance *instance, int mouseX, int mouseY, int mouseBtn, int prevMouseBtn, int reserved);
extern void __cdecl sobj_ShowAutoHideObjects_4F1214(int show);
#include "game/menu.h"   /* FettMain_IsGameInProgress_4DC5D7 */
#include "game/game.h"   /* game_EnableExplanationLine / GotoCredits / GotoBiographies / GotoHighScores */
#include "boot/log.h"   /* app_LogPrintf_587A50 */
extern int  __cdecl rogueVideo_SetGamma_4E82E2(int gamma);
/* TestVolume / GetNumResModes / GetResModeInfo / AddCheat / RemoveCheat /
 * GetCheatName / GetVDEVICE: game/config.h. */
extern int  __cdecl game_GetNumCheats_429494(void);

/* ------------------------------------------------------------------ */
/*  game_BuiltinFuncs_60B470 -- the 130-entry builtin function table   */
/*  (verbatim from the binary; final entry is the NULL terminator).    */
/* ------------------------------------------------------------------ */

struct script_builtin_func game_BuiltinFuncs_60B470[131] = {
    { "Sleep",                    (void *)&game_ScriptSleep_5037A0,                0,  1, 0, 0 },
    { "Priority",                 (void *)&game_ScriptPriority_503888,             1,  1, 0, 0 },
    { "Random",                   (void *)&random_Range_550A30,                   1,  0, 0, 0 },
    { "Delay",                    (void *)&game_ScriptDelay_5037B1,                1,  1, 0, 0 },
    { "GetTicks",                 (void *)&game_ScriptGetTicks_50386A,             0,  0, 0, 0 },
    { "Exit",                     (void *)&game_ScriptExit_4EBDB6,                 1,  0, 0, 0 },
    { "ViewForward",              (void *)&game_ViewForward_4EBEBC,                1,  1, 0, 0 },
    { "ViewBackward",             (void *)&game_ViewBackward_4EBF4B,               1,  1, 0, 0 },
    { "ViewGetPrev",              (void *)&game_ViewGetPrev_4EBFF5,                3,  0, 0, 0 },
    { "ViewGetNext",              (void *)&game_ViewGetNext_4EC082,                3,  0, 0, 0 },
    { "ViewGoto",                 (void *)&game_ViewGoto_4EBE97,                   3,  1, 0, 0 },
    { "wor_CursorLoad",           (void *)&swe_CursorLoad_5070CC,            2,  0, 0, 0 },
    { "wor_CursorFree",           (void *)&swe_UnloadCursorAnim_507136,            0,  0, 0, 0 },
    { "wor_FontLoad",             (void *)&swe_FontLoad_5072BD,              2,  0, 0, 0 },
    { "wor_FontFree",             (void *)&swe_FontFree_507372,                  1,  0, 0, 0 },
    { "wor_SetDiskMessage",       (void *)&game_SetDiskSwapMessage_50376F,         1,  0, 0, 0 },
    { "wor_GetStartupDisk",       (void *)&game_GetStartupDisk_4EC13D,             0,  0, 0, 0 },
    { "wor_GetCurrentDisk",       (void *)&game_FindLastBundle_4EC147,             0,  0, 0, 0 },
    { "prc_SortDatabase",         (void *)&database_SortDatabase_5059BB,           5,  0, 0, 0 },
    { "prc_FilterDatabase",       (void *)&database_FilterDatabase_505C7E,         7,  0, 0, 0 },
    { "printf",                   (void *)&lec_LogMessage_550950,                 -1,  0, 0, 0 },
    { "sprintf",                  (void *)&sprintf,                               -2,  0, 0, 0 },
    { "sscanf",                   (void *)&sscanf,                                -3,  0, 0, 0 },
    { "strcpy",                   (void *)&strcpy,                                 2,  0, 0, 0 },
    { "strcat",                   (void *)&strcat,                                 2,  0, 0, 0 },
    { "strlen",                   (void *)&strlen,                                 1,  0, 0, 0 },
    { "strcmpi",                  (void *)&str_StriCmp_505849,                     2,  0, 0, 0 },
    { "strstri",                  (void *)&str_StriStr_503E74,                     2,  0, 0, 0 },
    { "memset",                   (void *)&memset,                                 3,  0, 0, 0 },
    { "str_SkipTokens",           (void *)&str_SkipTokens_505307,                  2,  0, 0, 0 },
    { "str_SkipLines",            (void *)&str_SkipLines_505553,                   2,  0, 0, 0 },
    { "str_ReadLong",             (void *)&str_ReadLong_50538E,                    2,  0, 0, 0 },
    { "str_ReadHexLong",          (void *)&str_ReadHexLong_5053F4,                 2,  0, 0, 0 },
    { "str_ReadToken",            (void *)&str_ReadToken_50545A,                   3,  0, 0, 0 },
    { "str_ReadLine",             (void *)&str_ReadLine_5054DB,                    3,  0, 0, 0 },
    { "reg_RegistryWriteValue",   (void *)&game_RegistryWriteValue_503A99,         2,  0, 0, 0 },
    { "reg_RegistryReadValue",    (void *)&game_RegistryReadValue_503AB2,          1,  0, 0, 0 },
    { "reg_RegistryWriteData",    (void *)&game_RegistryWriteData_503AC7,          3,  0, 0, 0 },
    { "reg_RegistryReadData",     (void *)&game_RegistryReadData_503AE3,           3,  0, 0, 0 },
    { "reg_RegistryWriteString",  (void *)&game_RegistryWriteString_503AFF,        2,  0, 0, 0 },
    { "reg_RegistryReadString",   (void *)&game_RegistryReadData_503AE3,           3,  0, 0, 0 },
    { "reg_RegistrySetEntry",     (void *)&game_RegistrySetEntry_503A79,           4,  0, 0, 0 },
    { "dbs_DatabaseOpen",         (void *)&database_Open_504158,                   2,  0, 0, 0 },
    { "dbs_DatabaseClose",        (void *)&database_Close_504529,                  1,  0, 0, 0 },
    { "dbs_RecordTell",           (void *)&database_RecordTell_5046E9,             1,  0, 0, 0 },
    { "dbs_RecordSeek",           (void *)&database_SeekLine_504700,               3,  0, 0, 0 },
    { "dbs_RecordCount",          (void *)&database_RecordCount_504B3F,            1,  0, 0, 0 },
    { "dbs_RecordSize",           (void *)&database_GetRemainingLineLen_504BCC,    1,  0, 0, 0 },
    { "dbs_RecordGet",            (void *)&database_ReadLine_504C56,               3,  0, 0, 0 },
    { "dbs_FieldCount",           (void *)&database_FieldCount_504CE6,             1,  0, 0, 0 },
    { "dbs_FieldGet",             (void *)&database_ReadField_504D91,              4,  0, 0, 0 },
    { "dbs_FieldSize",            (void *)&database_GetFieldLength_504EAF,         2,  0, 0, 0 },
    { "dbs_IndexCreate",          (void *)&database_IndexCreate_504FA7,            2,  0, 0, 0 },
    { "ctl_KeyboardRead",         (void *)&swe_KeyboardRead_4EC10E,                0,  0, 0, 0 },
    { "ctl_KeyboardQuery",        (void *)&game_KeyboardQuery_503A64,              1,  0, 0, 0 },
    { "ctl_KeyboardReadScanCode", (void *)&game_KeyboardReadScanCode_4EC118,       0,  0, 0, 0 },
    { "ctl_KeyboardGetKeyState",  (void *)&game_KeyboardGetKeyState_4EC122,        1,  0, 0, 0 },
    { "ctl_KeyboardScanToString", (void *)&rogueKeyboard_ScanToString_4E933B,      2,  0, 0, 0 },
    { "ctl_MouseSet",             (void *)&game_MouseSet_4EBC34,                   1,  0, 0, 0 },
    { "ctl_MouseGetX",            (void *)&game_MouseGetX_4EBC4C,                  0,  0, 0, 0 },
    { "ctl_MouseGetY",            (void *)&game_MouseGetY_4EBC56,                  0,  0, 0, 0 },
    { "ctl_MouseGetB",            (void *)&game_MouseGetB_4EBC6A,                  0,  0, 0, 0 },
    { "ctl_MouseSetXY",           (void *)&game_MouseSetXY_4EBC74,                 2,  0, 0, 0 },
    { "ctl_MouseDeselectOn",      (void *)&game_MouseDeselectOn_4EBC90,            0,  0, 0, 0 },
    { "ctl_MouseDeselectOff",     (void *)&game_MouseDeselectOff_4EBCA1,           0,  0, 0, 0 },
    { "ctl_MouseShow",            (void *)&game_MouseShow_4EBCB2,                  0,  0, 0, 0 },
    { "ctl_MouseHide",            (void *)&game_MouseHide_4EBCC1,                  0,  0, 0, 0 },
    { "ctl_MouseRestore",         (void *)&game_MouseRestore_4EBCD0,               0,  0, 0, 0 },
    { "ctl_JoystickGetX",         (void *)&game_JoystickGetX_4EBCDF,               0,  0, 0, 0 },
    { "ctl_JoystickGetY",         (void *)&game_JoystickGetY_4EBCE9,               0,  0, 0, 0 },
    { "ctl_JoystickGetZ",         (void *)&game_JoystickGetZ_4EBCF3,               0,  0, 0, 0 },
    { "ctl_JoystickGetXRot",      (void *)&game_JoystickGetXRot_4EBCFD,            0,  0, 0, 0 },
    { "ctl_JoystickGetYRot",      (void *)&game_JoystickGetYRot_4EBD07,            0,  0, 0, 0 },
    { "ctl_JoystickGetZRot",      (void *)&game_JoystickGetZRot_4EBD11,            0,  0, 0, 0 },
    { "ctl_JoystickGetPOV",       (void *)&game_JoystickGetPOV_4EBD1B,             0,  0, 0, 0 },
    { "ctl_JoystickGetB",         (void *)&game_JoystickGetB_4EBD25,               0,  0, 0, 0 },
    { "ctl_JoystickRead",         (void *)&game_JoystickRead_4EBD2F,               0,  0, 0, 0 },
    { "gra_DrawRect",             (void *)&game_DrawRect_503B18,                   5,  1, 0, 0 },
    { "gra_DrawRectAlpha",        (void *)&game_DrawRect_503B18,                   6,  1, 0, 0 },
    { "gra_DrawBox",              (void *)&game_DrawBox_503C86,                    5,  1, 0, 0 },
    { "gra_DrawBoxAlpha",         (void *)&game_DrawBoxAlpha_503CD2,               6,  1, 0, 0 },
    { "gra_DrawLine",             (void *)&game_DrawLine_503D22,                   5,  1, 0, 0 },
    { "gra_XYPrintTres",          (void *)&game_XYPrintTres_503DE5,                6,  1, 0, 0 },
    { "gra_XYPrintf",             (void *)&game_XYPrintf_503DED,                  -6,  1, 0, 0 },
    { "gra_RefreshRect",          (void *)&game_RefreshRect_4EBC0B,                4,  0, 0, 0 },
    { "gra_BlitRawScreen",        (void *)&game_BlitRawScreen_4EB162,              0,  0, 0, 0 },
    { "obj_ObjectFind",           (void *)&sobj_FindByName_4EF02A,                 1,  0, 0, 0 },
    { "obj_ObjectGetCurrent",     (void *)&sobj_GetCurrent_4EF0B3,                 0,  0, 0, 0 },
    { "obj_ObjectGetHilite",      (void *)&sobj_GetHilite_4EF0BD,                  0,  0, 0, 0 },
    { "obj_ObjectGetVal",         (void *)&sobj_GetProperty_4ED0A1,                6,  0, 0, 0 },
    { "obj_ObjectSetVal",         (void *)&sobj_SetProperty_4ECD46,                6,  0, 0, 0 },
    { "obj_ObjectActivate",       (void *)&sobj_HandleClick_4ECCA3,                6,  0, 0, 0 },
    { "sou_SoundLoad",            (void *)&swe_RegisterSoundSlot_503407,                2,  0, 0, 0 },
    { "sou_SoundStart",           (void *)&swe_SoundStart_503493,                  4,  0, 0, 0 },
    { "sou_SoundStop",            (void *)&swe_SoundStop_503469,                  1,  0, 0, 0 },
    { "sou_SoundStopAll",         (void *)&swe_SoundStopAll_50347E,                0,  0, 0, 0 },
    { "sou_SoundSetHVol",         (void *)&swe_SoundSetHVol_503485,                1,  0, 0, 0 },
    { "sou_SoundGetHVol",         (void *)&swe_SoundGetHVol_50348C,                0,  0, 0, 0 },
    { "sou_SoundSetVol",          (void *)&swe_SoundSetVol_5034E9,                 2,  0, 0, 0 },
    { "sou_SoundGetVol",          (void *)&swe_SoundGetVol_503518,                 1,  0, 0, 0 },
    { "anm_AnimPlay",             (void *)&game_AnimPlay_50389A,                   8,  0, 0, 0 },
    { "anm_AnimSetRate",          (void *)&game_AnimSetRate_503A5D,                1,  0, 0, 0 },
    { "GetTime",                  (void *)&game_GetTime_4EC133,                    0,  0, 0, 0 },
    { "StartGame",                (void *)&game_StartGame_503677,                  1,  0, 0, 0 },
    { "PauseGame",                (void *)&game_PauseGame_503688,                  1,  0, 0, 0 },
    { "GetSavedGames",            (void *)&game_GetSavedGames_503610,              1,  0, 0, 0 },
    { "SetSavedGame",             (void *)&game_SetSavedGame_503625,               3,  0, 0, 0 },
    { "GetHighScores",            (void *)&game_GetHighScores_503641,              1,  0, 0, 0 },
    { "SetHighScore",             (void *)&game_SetHighScore_503656,               4,  4, 0, 0 },
    { "GetGameData",              (void *)&game_GetGameData_50369A,                5,  0, 0, 0 },
    { "SetGameData",              (void *)&game_SetGameData_5036BF,                5,  0, 0, 0 },
    { "ctl_MouseGetZ",            (void *)&game_MouseGetZ_4EBC60,                  0,  0, 0, 0 },
    { "WhichController",          (void *)&game_WhichController_4EC2F6,            0,  0, 0, 0 },
    { "ShowAutoHideObjects",      (void *)&sobj_ShowAutoHideObjects_4F1214,        1,  0, 0, 0 },
    { "IsGameInProgress",         (void *)&FettMain_IsGameInProgress_4DC5D7,        0,  0, 0, 0 },
    { "log_printf",               (void *)&app_LogPrintf_587A50,                  -1,  0, 0, 0 },
    { "EnableExplanationLine",    (void *)&game_EnableExplanationLine_4DD46B,      1,  0, 0, 0 },
    { "GotoCredits",              (void *)&game_GotoCredits_4DD47A,                0,  0, 0, 0 },
    { "GotoBiographies",          (void *)&game_GotoBiographies_4DD498,            0,  0, 0, 0 },
    { "GotoHighScores",           (void *)&game_GotoHighScores_4DD4B6,             1,  0, 0, 0 },
    { "SetGamma",                 (void *)&rogueVideo_SetGamma_4E82E2,             1,  0, 0, 0 },
    { "TestVolume",               (void *)&game_TestVolume_4DBBC5,                 3,  0, 0, 0 },
    { "GetNumResModes",           (void *)&game_GetNumResModes_4DBC42,             0,  0, 0, 0 },
    { "GetResModeInfo",           (void *)&game_GetResModeInfo_4DBC4C,             3,  0, 0, 0 },
    { "AddCheat",                 (void *)&game_AddCheat_4DBD78,                   1,  0, 0, 0 },
    { "RemoveCheat",              (void *)&game_RemoveCheat_4DBE0F,                1,  0, 0, 0 },
    { "GetNumCheats",             (void *)&game_GetNumCheats_429494,               0,  0, 0, 0 },
    { "GetCheatName",             (void *)&game_GetCheatName_4DBCFF,               2,  0, 0, 0 },
    { "GetVDEVICE",               (void *)&game_GetVDEVICE_4DBB95,                 0,  0, 0, 0 },
    { "sou_SoundLoadAllSounds",   (void *)&swe_RegisterAllSoundSlots_5035D2,            0,  0, 0, 0 },
    { NULL, NULL, 0, 0, 0, 0 }
};

/* ------------------------------------------------------------------ */
/*  game_AppConstants_60C0B8 -- the 89-entry compile-time-constants   */
/*  table (verbatim from the binary; final entry is NULL terminator).  */
/* ------------------------------------------------------------------ */

struct script_builtin_const game_AppConstants_60C0B8[89] = {
    { "TRUE",                          1 },
    { "FALSE",                         0 },
    { "COL_white",                    -1 },
    { "COL_yellow",            -16744320 },
    { "COL_magenta",            -8388480 },
    { "COL_red",               -16777088 },
    { "COL_cyan",               -8355840 },
    { "COL_green",             -16744448 },
    { "COL_blue",               -8388608 },
    { "COL_black",             -16777216 },
    { "SEEK_SET",                      0 },
    { "SEEK_CUR",                      1 },
    { "SEEK_END",                      2 },
    { "VIEWGOTO_FLAG_norestart",       1 },
    { "VIEWGOTO_FLAG_nohistory",       2 },
    { "OBJECT_SETVAL_value",         256 },
    { "OBJECT_SETVAL_bounds",        257 },
    { "OBJECT_SETVAL_enable",        258 },
    { "OBJECT_SETVAL_bord_color",    259 },
    { "OBJECT_SETVAL_fore_color",    260 },
    { "OBJECT_SETVAL_back_color",    261 },
    { "OBJECT_SETVAL_bord_thickness",262 },
    { "OBJECT_SETVAL_bord_spacing",  263 },
    { "OBJECT_SETVAL_polypoint",     265 },
    { "OBJECT_SETVAL_select",        266 },
    { "OBJECT_SETVAL_slide",         268 },
    { "OBJECT_GETVAL_value",         256 },
    { "OBJECT_GETVAL_bounds",        257 },
    { "OBJECT_GETVAL_enable",        258 },
    { "OBJECT_GETVAL_bord_color",    259 },
    { "OBJECT_GETVAL_fore_color",    260 },
    { "OBJECT_GETVAL_back_color",    261 },
    { "OBJECT_GETVAL_bord_thickness",262 },
    { "OBJECT_GETVAL_bord_spacing",  263 },
    { "OBJECT_GETVAL_polypoint",     265 },
    { "OBJECT_GETVAL_select",        266 },
    { "OBJECT_GETVAL_name",          267 },
    { "TEXT_SETVAL_source_database",   1 },
    { "TEXT_SETVAL_source_text",       2 },
    { "TEXT_SETVAL_final_opacity",     3 },
    { "TEXT_SETVAL_clear",             4 },
    { "TEXT_SETVAL_alignment",         5 },
    { "TEXT_SETVAL_font",              6 },
    { "TEXT_GETVAL_source_database",   1 },
    { "TEXT_GETVAL_source_text",       2 },
    { "TEXT_GETVAL_target_text",       7 },
    { "TEXT_GETVAL_final_opacity",     3 },
    { "TEXT_GETVAL_text_bottom",       4 },
    { "TEXT_GETVAL_alignment",         5 },
    { "TEXT_GETVAL_font",              6 },
    { "FIELD_GETVAL_text",             1 },
    { "FIELD_SETVAL_text",             1 },
    { "GRAPHIC_SETVAL_source_image",   1 },
    { "GRAPHIC_SETVAL_bricon",         2 },
    { "GRAPHIC_SETVAL_render_frame",   3 },
    { "GRAPHIC_SETVAL_clear",          4 },
    { "GRAPHIC_SETVAL_final_opacity",  5 },
    { "GRAPHIC_SETVAL_clone",          7 },
    { "GRAPHIC_SETVAL_rotate_flip",    6 },
    { "GRAPHIC_SETVAL_source_cr",      8 },
    { "GRAPHIC_GETVAL_source_image",   1 },
    { "GRAPHIC_GETVAL_bricon",         2 },
    { "GRAPHIC_GETVAL_render_frame",   3 },
    { "GRAPHIC_GETVAL_final_opacity",  5 },
    { "GRAPHIC_GETVAL_rotate_flip",    6 },
    { "GRAPHIC_GETVAL_source_cr",      8 },
    { "SCROLL_SETVAL_source_database", 1 },
    { "SCROLL_GETVAL_source_database", 1 },
    { "SCROLL_SETVAL_scroll_y",        4 },
    { "SCROLL_GETVAL_scroll_y",        4 },
    { "SCROLL_SETVAL_clear",           2 },
    { "ANIM_SETVAL_source_anim",       1 },
    { "ANIM_SETVAL_framerate",         3 },
    { "ANIM_GETVAL_stream_status",     2 },
    { "KEY_ctrl",                    360 },
    { "KEY_up",                      328 },
    { "KEY_down",                    336 },
    { "KEY_left",                    331 },
    { "KEY_right",                   333 },
    { "KEY_pgup",                    329 },
    { "KEY_pgdn",                    337 },
    { "NULL",                          0 },
    { "JOY_up",                        1 },
    { "JOY_down",                      4 },
    { "JOY_left",                      8 },
    { "JOY_right",                     2 },
    { "JOY_but1",                     16 },
    { "JOY_but2",                     32 },
    { NULL, 0 }
};
