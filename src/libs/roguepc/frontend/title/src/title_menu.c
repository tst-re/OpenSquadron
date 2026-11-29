/**
 * @file title_menu.c
 * @brief Front-end (N64-style) menu page state-machine core.
 *
 * Faithful 1:1 port of the 2D menu path from the binary's title module:
 * page build (title_LoadMenuPage_45085A), entry install
 * (title_InstallMenuEntries_451EE6), dynamic option entries
 * (title_AppendOptionEntries_452006), per-frame step
 * (title_StepMenuPage_4521D2), status-message cross-fade
 * (title_Stage/StepMenuStatus), and the confirm dialogs
 * (title_BuildAreYouSurePrompt_452B04 / title_PushQuitConfirmDialog_452C01).
 *
 * Control flow, struct field order, and constants match the binary.
 * The CRT helpers helpers map to the standard C library (ftol = truncating
 * cast, sin/fmod/fabs = <math.h>, sprintf/strcpy/strlen/memcpy = libc).
 *
 * Original source file: title.c (binary).
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "layers/types.h"
#include "math/misc.h"
#include "hal/view.h"
#include "game/game.h"      /* app_IsN64Platform_43C1C2 */
#include "game/state.h"     /* game_CheatFlags_704248 */

/* Cheat-flag bits read by the case-2 main-menu builder. Values from the
 * binary's cheat enum (Rogue Squadron.EXE_types.h). The enum is not yet
 * surfaced in a ported header; define the two bits the menu core needs. */
/* CHEATF_CONCERT_HALL / CHEATF_AT_THE_MOVIES come from enum
 * game_cheat_mask (game/cheats.h, pulled in via game/state.h). */

/* title_Background_64A474 is defined in title_globals.c (C2): the
 * orchestrator owns it. The pageFamily==8 branch of StepMenuPage reads
 * it through the extern in title_internal.h. */

/* _ftol: truncating double -> int (standard CRT). */

/* Cross-lib callees resolved at the final exe link (game/loadsave are on
 * title.lib's include path but these two are not surfaced in the public
 * game headers -- declared locally with the binary's exact signature). */
extern char game_ActivateCheat_4291E0(const char *cheatCode, char mode, char *outIsPersistent);
extern void loadsave_ClearSaveSlot_43B285(uint8_t slotIndex);

/* DASH3_5F438C -- the "---" placeholder written into an erased slot's
 * name field (decoded from the PE; export blanks it). */
static char DASH3_5F438C[] = "---";

/* ------------------------------------------------------------------ */
/*  title_LoadMenuPage_45085A (0x45085A)                                */
/* ------------------------------------------------------------------ */

struct title_menu_state *title_LoadMenuPage_45085A(uint8_t page,
                                                   uint8_t controllerIndex,
                                                   char    entryFlags)
{
    char *v3;
    int v4;
    uint8_t v5;
    char *v6;
    int v7;
    int16_t v8;
    char *String_48CD2A;
    char *v11;
    int16_t v12;
    char v13;
    struct layer *Layer_434254;
    uint8_t i;
    uint8_t v16;
    uint8_t appended;
    uint8_t v18;
    uint8_t v19;
    uint8_t j;
    uint8_t k;

    title_MenuState_6492E8.pageSubFamily = page;
    title_MenuState_6492E8.pageFamily = page;
    title_MenuState_6492E8.pageYBase = 40;
    title_MenuState_6492E8.statusFade = 0.0f;
    title_MenuState_6492E8.statusText = 0;
    for (i = 0; i < 8u; ++i)
    {
        title_MenuState_6492E8.entryPos[i].x = 0;
        title_MenuState_6492E8.entryPos[i].y = 0;
        title_MenuState_6492E8.entryAlphas[i] = 1.0f;
    }
    title_MenuState_6492E8.pageOffsetY = 0;
    title_MenuState_6492E8.pageOffsetX = 0;
    title_MenuState_6492E8.cursorIndex = 0;
    v16 = 0;
    switch (page)
    {
        case 0u:
            title_MenuState_6492E8.title = "";
            title_MenuState_6492E8.pageYBase = 165;
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(162);
            title_MenuState_6492E8.entryActions[0] = 1;
            title_MenuState_6492E8.entryArgs[0] = 1;
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(163);
            title_MenuState_6492E8.entryActions[1] = 1;
            title_MenuState_6492E8.entryArgs[1] = 2;
            v16 = 2;
            title_MenuState_6492E8.entryPos[0].x = -156;
            title_MenuState_6492E8.entryPos[1].x = -143;
            break;
        case 1u:
            title_MenuState_6492E8.title = text_GetString_48CD2A(168);
            title_MenuState_6492E8.pageYBase = -35;
            title_MenuState_6492E8.entryLabels[0] = "";
            title_MenuState_6492E8.entryActions[0] = 3;
            title_MenuState_6492E8.entryLabels[1] = "";
            title_MenuState_6492E8.entryActions[1] = 0;
            title_MenuState_6492E8.entryLabels[2] = "";
            title_MenuState_6492E8.entryActions[2] = 0;
            title_MenuState_6492E8.entryLabels[3] = "";
            title_MenuState_6492E8.entryActions[3] = 0;
            title_MenuState_6492E8.entryLabels[4] = text_GetString_48CD2A(169);
            title_MenuState_6492E8.entryActions[4] = 9;
            v16 = 5;
            title_RefreshSavePanelLabels_44FAAF(&title_MenuState_6492E8);
            title_MenuState_6492E8.entryPos[2].x = -70;
            title_MenuState_6492E8.entryPos[3].x = 70;
            title_MenuState_6492E8.entryPos[0].y = 140;
            title_MenuState_6492E8.entryPos[1].y = 135;
            title_MenuState_6492E8.entryPos[2].y = 187;
            title_MenuState_6492E8.entryPos[3].y = 151;
            title_MenuState_6492E8.entryPos[4].y = 159;
            title_MenuState_6492E8.entryAlphas[0] = 0.89999998f;
            title_MenuState_6492E8.entryAlphas[1] = 0.60000002f;
            title_MenuState_6492E8.entryAlphas[2] = 0.60000002f;
            title_MenuState_6492E8.entryAlphas[3] = 0.60000002f;
            break;
        case 2u:
            title_MenuState_6492E8.pageSubFamily = 0;
            title_MenuState_6492E8.title = text_GetString_48CD2A(163);
            if ((game_CheatFlags_704248[0] & CHEATF_CONCERT_HALL) != 0
                || (game_CheatFlags_704248[0] & CHEATF_AT_THE_MOVIES) != 0)
            {
                title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(172);
                title_MenuState_6492E8.entryActions[0] = 1;
                title_MenuState_6492E8.entryArgs[0] = 8;
                title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(175);
                title_MenuState_6492E8.entryActions[1] = 1;
                title_MenuState_6492E8.entryArgs[1] = 4;
                title_MenuState_6492E8.entryLabels[2] = text_GetString_48CD2A(222);
                title_MenuState_6492E8.entryActions[2] = 26;
                title_MenuState_6492E8.entryLabels[3] = text_GetString_48CD2A(176);
                title_MenuState_6492E8.entryActions[3] = 1;
                title_MenuState_6492E8.entryArgs[3] = 7;
                title_MenuState_6492E8.entryLabels[4] = text_GetString_48CD2A(177);
                title_MenuState_6492E8.entryActions[4] = 1;
                title_MenuState_6492E8.entryArgs[4] = 3;
                title_MenuState_6492E8.entryLabels[5] = text_GetString_48CD2A(178);
                title_MenuState_6492E8.entryActions[5] = 1;
                title_MenuState_6492E8.entryArgs[5] = 6;
                title_MenuState_6492E8.entryLabels[6] = text_GetString_48CD2A(164);
                title_MenuState_6492E8.entryActions[6] = 25;
                v16 = 7;
                title_MenuState_6492E8.pageYBase = 20;
                title_MenuState_6492E8.pageOffsetY = 10;
                title_MenuState_6492E8.entryPos[7].y = 20;
                title_MenuState_6492E8.entryPos[6].y = 20;
                title_MenuState_6492E8.entryPos[5].y = 20;
                title_MenuState_6492E8.entryPos[4].y = 20;
            }
            else
            {
                title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(172);
                title_MenuState_6492E8.entryActions[0] = 1;
                title_MenuState_6492E8.entryArgs[0] = 8;
                title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(175);
                title_MenuState_6492E8.entryActions[1] = 1;
                title_MenuState_6492E8.entryArgs[1] = 4;
                title_MenuState_6492E8.entryLabels[2] = text_GetString_48CD2A(176);
                title_MenuState_6492E8.entryActions[2] = 1;
                title_MenuState_6492E8.entryArgs[2] = 7;
                title_MenuState_6492E8.entryLabels[3] = "";
                title_MenuState_6492E8.entryLabels[4] = text_GetString_48CD2A(177);
                title_MenuState_6492E8.entryActions[4] = 1;
                title_MenuState_6492E8.entryArgs[4] = 3;
                title_MenuState_6492E8.entryLabels[5] = text_GetString_48CD2A(178);
                title_MenuState_6492E8.entryActions[5] = 1;
                title_MenuState_6492E8.entryArgs[5] = 6;
                title_MenuState_6492E8.entryLabels[6] = text_GetString_48CD2A(164);
                title_MenuState_6492E8.entryActions[6] = 25;
                v16 = 7;
                title_MenuState_6492E8.pageYBase = 30;
                title_MenuState_6492E8.pageOffsetY = 10;
                title_MenuState_6492E8.entryPos[7].y = -10;
                title_MenuState_6492E8.entryPos[6].y = -10;
                title_MenuState_6492E8.entryPos[5].y = -10;
                title_MenuState_6492E8.entryPos[4].y = -10;
            }
            break;
        case 3u:
            title_MenuState_6492E8.pageSubFamily = 2;
            title_MenuState_6492E8.title = text_GetString_48CD2A(177);
            appended = title_AppendOptionEntries_452006(controllerIndex, &title_MenuState_6492E8, 3u, 0, 0);
            String_48CD2A = text_GetString_48CD2A(title_LanguageNameIds_5F2B18[text_LanguageId_704226]);
            v3 = text_GetString_48CD2A(181);
            sprintf(title_Buffer_64A9A8, "%s: %s", v3, String_48CD2A);
            if (app_IsN64Platform_43C1C2())
            {
                title_MenuState_6492E8.entryLabels[appended] = text_GetString_48CD2A(181);
                title_MenuState_6492E8.entryActions[appended] = 1;
                title_MenuState_6492E8.entryArgs[appended] = 9;
            }
            else
            {
                title_MenuState_6492E8.entryLabels[appended] = "";
            }
            v18 = appended + 1;
            title_MenuState_6492E8.entryLabels[v18] = text_GetString_48CD2A(182);
            title_MenuState_6492E8.entryActions[v18++] = 14;
            title_MenuState_6492E8.entryLabels[v18] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[v18] = 25;
            v16 = v18 + 1;
            break;
        case 4u:
            title_MenuState_6492E8.pageSubFamily = 2;
            title_MenuState_6492E8.title = text_GetString_48CD2A(175);
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(170);
            title_MenuState_6492E8.entryActions[0] = 1;
            title_MenuState_6492E8.entryArgs[0] = 10;
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[1] = 25;
            v16 = 2;
            title_MenuState_6492E8.pageYBase = -86;
            title_MenuState_6492E8.entryPos[0].x = -160;
            title_MenuState_6492E8.entryPos[0].y = 308;
            title_MenuState_6492E8.entryPos[1].x = 160;
            title_MenuState_6492E8.entryPos[1].y = 254;
            title_MenuState_6492E8.cursorIndex = 1;
            break;
        case 5u:
            title_MenuState_6492E8.pageSubFamily = 2;
            title_FormatControlPresetTitle_45D070(title_Buffer_64A9A8);
            title_MenuState_6492E8.title = title_Buffer_64A9A8;
            title_MenuState_6492E8.pageYBase = -90;
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[0] = 25;
            v16 = 1;
            title_MenuState_6492E8.entryPos[0].y = 265;
            break;
        case 6u:
            title_MenuState_6492E8.pageSubFamily = 2;
            title_MenuState_6492E8.title = text_GetString_48CD2A(178);
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(183);
            title_MenuState_6492E8.entryActions[0] = 21;
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(184);
            title_MenuState_6492E8.entryActions[1] = 22;
            title_MenuState_6492E8.entryLabels[2] = text_GetString_48CD2A(185);
            title_MenuState_6492E8.entryActions[2] = 23;
            v5 = title_AppendOptionEntries_452006(controllerIndex, &title_MenuState_6492E8, 6u, 3u, 0);
            title_MenuState_6492E8.entryLabels[v5] = "";
            v19 = v5 + 1;
            title_MenuState_6492E8.entryLabels[v19] = text_GetString_48CD2A(182);
            title_MenuState_6492E8.entryActions[v19++] = 15;
            title_MenuState_6492E8.entryLabels[v19] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[v19] = 25;
            v16 = v19 + 1;
            break;
        case 7u:
            title_MenuState_6492E8.pageSubFamily = 2;
            title_MenuState_6492E8.title = text_GetString_48CD2A(176);
            title_MenuState_6492E8.pageYBase = -25;
            title_MenuState_6492E8.entryLabels[0] = title_PasscodeDigits_5F4014;
            title_MenuState_6492E8.entryActions[0] = 20;
            strcpy(title_PasscodeDigits_5F4014, "--------");
            title_MenuState_6492E8.entryLabels[1] = "";
            title_MenuState_6492E8.entryLabels[2] = text_GetString_48CD2A(188);
            title_MenuState_6492E8.entryActions[2] = 18;
            title_MenuState_6492E8.entryLabels[3] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[3] = 19;
            v16 = 4;
            title_MenuState_6492E8.entryAlphas[0] = 1.4f;
            title_MenuState_6492E8.entryPos[2].y = 142;
            title_MenuState_6492E8.entryPos[3].x = -4;
            title_MenuState_6492E8.entryPos[3].y = 165;
            break;
        case 8u:
            title_MenuState_6492E8.pageSubFamily = 2;
            title_MenuState_6492E8.title =
                text_GetString_48CD2A(title_PilotBios_5F29E8[(uint8_t)title_CurrentPilot_649804].nameStringId);
            title_MenuState_6492E8.pageYBase = -40;
            if (title_CurrentPilot_649804 <= 0)
            {
                title_MenuState_6492E8.entryLabels[0] = "";
                title_MenuState_6492E8.entryActions[0] = 0;
            }
            else
            {
                title_MenuState_6492E8.entryLabels[0] = "<<<";
                title_MenuState_6492E8.entryActions[0] = 7;
            }
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[1] = 6;
            v4 = title_CurrentPilot_649804;
            if (v4 >= title_GetPilotBioCount_43D2E0((uint8_t)game_HighestLevelUnlocked_70495F))
            {
                title_MenuState_6492E8.entryLabels[2] = "";
                title_MenuState_6492E8.entryActions[2] = 0;
            }
            else
            {
                title_MenuState_6492E8.entryLabels[2] = ">>>";
                title_MenuState_6492E8.entryActions[2] = 8;
            }
            v16 = 3;
            title_MenuState_6492E8.entryPos[0].x = -160;
            title_MenuState_6492E8.entryPos[2].x = 160;
            title_MenuState_6492E8.entryPos[0].y = 267;
            title_MenuState_6492E8.entryPos[1].y = 231;
            title_MenuState_6492E8.entryPos[2].y = 195;
            title_MenuState_6492E8.pageOffsetX =
                title_PilotBios_5F29E8[(uint8_t)title_CurrentPilot_649804].pageOffsetX + 160;
            title_MenuState_6492E8.pageOffsetY = -10;
            if (title_BioDirection_64A470 == -1
                || !strlen(title_MenuState_6492E8.entryLabels[(uint8_t)title_BioDirection_64A470]))
            {
                v13 = 1;
            }
            else
            {
                v13 = title_BioDirection_64A470;
            }
            title_MenuState_6492E8.cursorIndex = v13;
            break;
        case 9u:
            title_MenuState_6492E8.pageSubFamily = 3;
            title_MenuState_6492E8.title = text_GetString_48CD2A(181);
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(122);
            title_MenuState_6492E8.entryActions[0] = 24;
            title_MenuState_6492E8.entryArgs[0] = 0;
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(123);
            title_MenuState_6492E8.entryActions[1] = 24;
            title_MenuState_6492E8.entryArgs[1] = 1;
            title_MenuState_6492E8.entryLabels[2] = text_GetString_48CD2A(124);
            title_MenuState_6492E8.entryActions[2] = 24;
            title_MenuState_6492E8.entryArgs[2] = 2;
            title_MenuState_6492E8.entryLabels[3] = text_GetString_48CD2A(125);
            title_MenuState_6492E8.entryActions[3] = 24;
            title_MenuState_6492E8.entryArgs[3] = 3;
            title_MenuState_6492E8.entryLabels[4] = text_GetString_48CD2A(126);
            title_MenuState_6492E8.entryActions[4] = 24;
            title_MenuState_6492E8.entryArgs[4] = 4;
            v16 = 5;
            if ((entryFlags & 8) == 0)
            {
                title_MenuState_6492E8.entryLabels[5] = text_GetString_48CD2A(164);
                title_MenuState_6492E8.entryActions[5] = 25;
                v16 = 6;
            }
            break;
        case 0xAu:
            title_MenuState_6492E8.pageSubFamily = 4;
            v11 = text_GetString_48CD2A(175);
            v6 = text_GetString_48CD2A(170);
            sprintf(title_PageTitleBuffer_649280, "%s %s", v6, v11);
            title_MenuState_6492E8.title = title_PageTitleBuffer_649280;
            title_MenuState_6492E8.pageYBase = 85;
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(191);
            title_MenuState_6492E8.entryActions[0] = 27;
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(192);
            title_MenuState_6492E8.entryActions[1] = 1;
            title_MenuState_6492E8.entryArgs[1] = 4;
            v16 = 2;
            title_MenuState_6492E8.entryPos[0].x = -128;
            title_MenuState_6492E8.entryPos[0].y = 0;
            title_MenuState_6492E8.entryPos[1].x = 128;
            title_MenuState_6492E8.entryPos[1].y = -36;
            title_MenuState_6492E8.cursorIndex = 1;
            break;
        case 0xBu:
            title_MenuState_6492E8.title = text_GetString_48CD2A(222);
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(223);
            title_MenuState_6492E8.entryActions[0] = 1;
            title_MenuState_6492E8.entryArgs[0] = 12;
            title_MenuState_6492E8.entryLabels[1] = text_GetString_48CD2A(224);
            title_MenuState_6492E8.entryActions[1] = 1;
            title_MenuState_6492E8.entryArgs[1] = 13;
            title_MenuState_6492E8.entryLabels[2] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[2] = 25;
            v16 = 3;
            title_MenuState_6492E8.entryAlphas[0] = 0.89999998f;
            title_MenuState_6492E8.entryAlphas[1] = 0.89999998f;
            title_MenuState_6492E8.entryAlphas[2] = 0.89999998f;
            break;
        case 0xCu:
            title_MenuState_6492E8.title = "";
            title_MenuState_6492E8.pageSubFamily = 11;
            title_MenuState_6492E8.entryLabels[0] = "<<<";
            title_MenuState_6492E8.entryActions[0] = 28;
            title_MenuState_6492E8.entryLabels[1] = MAY_THE_FORCE_BE_WITH_YOU_5F4030;
            title_MenuState_6492E8.entryActions[1] = 30;
            title_MenuState_6492E8.entryLabels[2] = ">>>";
            title_MenuState_6492E8.entryActions[2] = 29;
            v16 = 3;
            strcpy((char *)title_MenuState_6492E8.entryLabels[1],
                   title_MusicTracks_5F2F28[(uint8_t)title_MusicCursor_649854].name);
            title_MenuState_6492E8.entryPos[0].x = -243;
            title_MenuState_6492E8.entryPos[0].y = 125;
            title_MenuState_6492E8.entryPos[1].y = 89;
            title_MenuState_6492E8.entryPos[2].x = 243;
            title_MenuState_6492E8.entryPos[2].y = 53;
            title_MenuState_6492E8.entryAlphas[0] = 0.89999998f;
            title_MenuState_6492E8.entryAlphas[1] = 0.89999998f;
            title_MenuState_6492E8.entryAlphas[2] = 0.89999998f;
            title_MenuState_6492E8.cursorIndex = 2;
            break;
        case 0xDu:
            title_MenuState_6492E8.title = "";
            title_MenuState_6492E8.entryLabels[0] = text_GetString_48CD2A(164);
            title_MenuState_6492E8.entryActions[0] = 1;
            title_MenuState_6492E8.entryArgs[0] = 11;
            v16 = 1;
            break;
        default:
            break;
    }
    title_MenuState_6492E8.entryCount = v16;
    /* assert(v16 <= 8) -- title.c:3565. Sizes are bounded by the table. */
    title_MenuState_6492E8.visibilityMask = 0;
    for (j = 0; j < title_MenuState_6492E8.entryCount; ++j)
    {
        if (strlen(title_MenuState_6492E8.entryLabels[j]))
            title_MenuState_6492E8.visibilityMask |= (uint16_t)(1 << j);
    }
    /* Advance the cursor to the first visible (non-empty label) and
     * actionable entry. Quirk: the binary's scan is unbounded -- with no
     * selectable entry it never stops and reads past entryActions[8]. The
     * port stops at entryCount and falls back to entry 0; the result is
     * the same whenever an entry is selectable. */
    while (title_MenuState_6492E8.cursorIndex < title_MenuState_6492E8.entryCount
           && (((1 << title_MenuState_6492E8.cursorIndex) & title_MenuState_6492E8.visibilityMask) == 0
               || !title_MenuState_6492E8.entryActions[title_MenuState_6492E8.cursorIndex]))
        ++title_MenuState_6492E8.cursorIndex;
    if (title_MenuState_6492E8.cursorIndex >= title_MenuState_6492E8.entryCount)
        title_MenuState_6492E8.cursorIndex = 0;
    for (k = 0; k < title_MenuState_6492E8.entryCount; ++k)
    {
        if (((1 << k) & title_MenuState_6492E8.visibilityMask) != 0)
        {
            v7 = -(title_MenuState_6492E8.entryActions[k] != 25);
            v7 = (v7 & 0xEE) | (v7 & ~0xFF);
            title_MenuState_6492E8.entryPos[k].y += (int16_t)((char)v7 + 18);
        }
    }
    title_InstallMenuEntries_451EE6(&title_MenuState_6492E8,
                                    (1 << title_MenuState_6492E8.entryCount) - 1, 1);
    fonts_SetupLayer_43432A(
        5u,
        (char *)title_MenuState_6492E8.title,
        9u,
        (int16_t)(title_MenuState_6492E8.pageOffsetX - 320),
        (int16_t)(title_MenuState_6492E8.pageOffsetY
                  + title_MenuState_6492E8.pageYBase
                  + -72
                  - 36 * title_MenuState_6492E8.entryCount / 2));
    fonts_SetLayerColor_433C82(5u, 9u, &ui_PromptColor_5F29C4);
    Layer_434254 = fonts_GetLayer_434254(5u, 9u);
    title_MenuState_6492E8.titleLayerLeft = Layer_434254->left;
    title_MenuState_6492E8.titleLayerTop = Layer_434254->top;
    title_MenuState_6492E8.shadowOffset = 0.0f;
    v12 = (int16_t)(float)((title_MenuState_6492E8.pageYBase + 36 * title_MenuState_6492E8.entryCount / -2)
                           + 0.0f * 5.0f / 6.0f
                           + title_MenuState_6492E8.entryPos[0].y);
    v8 = (int16_t)(title_MenuState_6492E8.shadowOffset + -320.0f
                   + title_MenuState_6492E8.entryPos[0].x);
    fonts_SetupLayer_43432A(5u, (char *)title_MenuState_6492E8.entryLabels[0], 8u, v8, v12);
    fonts_SetLayerAlpha_433D0E(5u, 8u, 0);
    fonts_SetupLayer_43432A(
        5u,
        (char *)title_MenuState_6492E8.title,
        0xAu,
        (int16_t)(title_MenuState_6492E8.pageOffsetX - 320),
        (int16_t)(title_MenuState_6492E8.pageOffsetY
                  + title_MenuState_6492E8.pageYBase
                  + -72
                  - 36 * title_MenuState_6492E8.entryCount / 2));
    fonts_SetLayerAlpha_433D0E(5u, 0xAu, 0);
    return &title_MenuState_6492E8;
}

/* ------------------------------------------------------------------ */
/*  title_InstallMenuEntries_451EE6 (0x451EE6)                          */
/* ------------------------------------------------------------------ */

void title_InstallMenuEntries_451EE6(struct title_menu_state *menuState, int entryMask, char fadeIn)
{
    struct layer *Layer_434254;
    uint16_t layerIndex;

    for (layerIndex = 0; layerIndex < menuState->entryCount; ++layerIndex)
    {
        if (((1 << (int8_t)layerIndex) & entryMask) != 0)
        {
            fonts_SetupLayer_43432A(
                5u,
                (char *)menuState->entryLabels[layerIndex],
                layerIndex,
                (int16_t)(menuState->entryPos[layerIndex].x - 320),
                (int16_t)(menuState->entryPos[layerIndex].y + menuState->pageYBase
                          + 36 * layerIndex - 36 * menuState->entryCount / 2));
            fonts_SetLayerScale_434073(5u, layerIndex, menuState->entryAlphas[layerIndex]);
            if (fadeIn == 1)
                fonts_SetLayerAlpha_433D0E(5u, layerIndex, 0);
            Layer_434254 = fonts_GetLayer_434254(5u, layerIndex);
            menuState->entryRestLeft[layerIndex] = Layer_434254->left;
            menuState->entryRestTop[layerIndex] = Layer_434254->top;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  title_AppendOptionEntries_452006 (0x452006)                         */
/* ------------------------------------------------------------------ */

uint8_t title_AppendOptionEntries_452006(uint8_t                  controllerIndex,
                                         struct title_menu_state *menuState,
                                         uint8_t                  pageId,
                                         uint8_t                  baseEntryIndex,
                                         char                     language)
{
    const struct title_option_record *rec;
    char *label;
    unsigned int optionCount = 7;
    unsigned int i;

    for (i = 0; i < optionCount; ++i)
    {
        rec = &title_OptionTable_5F2AC0[i];
        if (rec->bit == 0 && rec->isGlobal != 0 && game_ExpansionPak_704253 == 0)
            continue;
        if (rec->page != pageId)
            continue;
        if ((uint8_t)language != rec->lang)
            continue;
        if (rec->isGlobal == 0)
        {
            if ((loadsave_Flags_70423C[controllerIndex] & (1u << rec->bit)) != 0)
                label = text_GetString_48CD2A(rec->onStr);
            else
                label = text_GetString_48CD2A(rec->offStr);
        }
        else
        {
            if ((game_Options_704240 & (1u << rec->bit)) != 0)
                label = text_GetString_48CD2A(rec->onStr);
            else
                label = text_GetString_48CD2A(rec->offStr);
        }
        menuState->entryLabels[baseEntryIndex] = label;
        menuState->entryActions[baseEntryIndex] = 5;
        menuState->entryArgs[baseEntryIndex] = (int)i;
        ++baseEntryIndex;
    }
    return baseEntryIndex;
}

/* ------------------------------------------------------------------ */
/*  title_ClearMenuEntries_4521B7 (0x4521B7)                         */
/* ------------------------------------------------------------------ */

void title_ClearMenuEntries_4521B7(struct title_menu_state *menuState)
{
    menuState->entryCount = 0;
    menuState->visibilityMask = 0;
}

/* ------------------------------------------------------------------ */
/*  title_StepMenuPage_4521D2 (0x4521D2)                                */
/* ------------------------------------------------------------------ */

void title_StepMenuPage_4521D2(struct title_menu_state *menuState,
                               float                    deltaTime,
                               float                    t,
                               char                     drawEntries,
                               char                     slideMode)
{
    double v5, v6, v7, v8, v9, v11;
    int properties;
    uint8_t v12, v13;
    float X_4, X_4a, v16;
    char v17, v19, v21;
    uint8_t v18, v20, v22;
    double b, g, r;
    struct hal_color_rgba *rgb;
    struct layer *Layer_42839E;
    float v28;
    int v29;
    uint16_t layerIndex;
    struct layer *src, *srca;
    int16_t v33;
    struct layer *dsta, *Layer_434254, *dstb, *dstc, *dst;
    int16_t v39, v40;
    struct hal_color_rgba v41;
    int16_t v42;
    float v43;

    menuState->highlightPhase = deltaTime * 2.0f + menuState->highlightPhase;
    r = ui_PromptColor_5F29C4.r;
    v5 = sin(menuState->highlightPhase * 3.1415927f + 3.1415927f);
    v39 = (int16_t)(int)(v5 * t * 20.0 + r - 20.0);
    g = ui_PromptColor_5F29C4.g;
    v6 = sin(menuState->highlightPhase * 3.1415927f + 3.1415927f);
    v33 = (int16_t)(int)(v6 * t * 55.0 + g - 55.0);
    b = ui_PromptColor_5F29C4.b;
    v7 = sin(menuState->highlightPhase * 3.1415927f + 3.1415927f);
    v40 = (int16_t)(int)(v7 * t * 10.0 + b);
    if (v39 >= 0)
    {
        if (v39 <= 255)
            v21 = (char)v39;
        else
            v21 = -1;
        v22 = (uint8_t)v21;
    }
    else
    {
        v22 = 0;
    }
    if (v33 >= 0)
    {
        if (v33 <= 255)
            v19 = (char)v33;
        else
            v19 = -1;
        v20 = (uint8_t)v19;
    }
    else
    {
        v20 = 0;
    }
    if (v40 >= 0)
    {
        if (v40 <= 255)
            v17 = (char)v40;
        else
            v17 = -1;
        v18 = (uint8_t)v17;
    }
    else
    {
        v18 = 0;
    }
    v41.r = v22;
    v41.g = v20;
    v41.b = v18;
    v29 = 0;
    v43 = 250.0f;
    v8 = math_SmoothStep_43D9C4(t);
    v42 = (int16_t)(int)(v8 * 254.0);
    if (slideMode == 1)
    {
        dsta = fonts_GetLayer_434254(5u, 9u);
        X_4 = 1.0f - t;
        dsta->left = (float)(math_SmoothStep_43D9C4(X_4) * 1.0 * v43 + menuState->titleLayerLeft);
        v43 = v43 + 50.0f;
        v29 = 1;
        if (menuState->pageFamily == 8)
        {
            if (title_BackdropStayBright_6493E8)
                v9 = math_SmoothStep_43D9C4(1.0f);
            else
                v9 = math_SmoothStep_43D9C4(t);
            v28 = (float)((1.0 - v9 / 1.75) * 255.0);
            Layer_42839E = backdrop_GetLayer_42839E(title_Background_64A474);
            properties = Layer_42839E->properties;
            properties = (properties & ~0xFF) | ((properties | 2) & 0xFF);
            Layer_42839E->properties = properties;
            Layer_42839E->color.r = (uint8_t)(int)v28;
            Layer_42839E->color.g = (uint8_t)(int)v28;
            Layer_42839E->color.b = (uint8_t)(int)v28;
            Layer_42839E->color.a = (uint8_t)-1;
        }
    }
    for (layerIndex = 0; layerIndex < menuState->entryCount; ++layerIndex)
    {
        if (((1 << layerIndex) & menuState->visibilityMask) != 0)
        {
            rgb = &title_Color_5F29C8;
            if (layerIndex == menuState->cursorIndex)
                rgb = &v41;
            if (!menuState->entryActions[layerIndex])
                rgb = &ui_PromptColor_5F29C4;
            if (menuState->pageFamily == 1 && !menuState->cursorIndex && layerIndex == 1)
                rgb = &v41;
            fonts_SetLayerColor_433C82(5u, layerIndex, rgb);
            if (drawEntries == 1)
            {
                fonts_SetLayerAlpha_433D0E(5u, layerIndex, (uint8_t)v42);
                if (slideMode == 1)
                {
                    Layer_434254 = fonts_GetLayer_434254(5u, layerIndex);
                    if (v29)
                        v16 = -1.0f;
                    else
                        v16 = 1.0f;
                    X_4a = 1.0f - t;
                    v11 = math_SmoothStep_43D9C4(X_4a);
                    Layer_434254->left = (float)(v11 * v16 * v43 + menuState->entryRestLeft[layerIndex]);
                    v29 = !v29;
                    v43 = v43 + 50.0f;
                }
            }
        }
    }
    if (menuState->shadowOffset < 5.0f || t < 1.0f)
    {
        menuState->shadowOffset = deltaTime * 14.0f + menuState->shadowOffset;
        if (menuState->shadowOffset >= 5.0f)
            menuState->shadowOffset = 5.0f;
        dstb = fonts_GetLayer_434254(5u, 0xAu);
        src = fonts_GetLayer_434254(5u, 9u);
        memcpy(dstb, src, 0x30u);
        dstb->left = 5.0f * t + src->left;
        dstb->top = t * 5.0f + src->top;
        dstb->color = title_Color_5F29B8;
        dstc = fonts_GetLayer_434254(5u, 8u);
        srca = fonts_GetLayer_434254(5u, menuState->cursorIndex);
        memcpy(dstc, srca, 0x30u);
        dstc->left = srca->left + menuState->shadowOffset;
        dstc->top = menuState->shadowOffset + srca->top;
        dstc->color = title_Color_5F29B8;
    }
    dst = fonts_GetLayer_434254(5u, menuState->cursorIndex);
    v12 = (uint8_t)(int)(85.0 * t * (dst->color.a / 255.0));
    fonts_SetLayerAlpha_433D0E(5u, 8u, v12);
    v13 = (uint8_t)(int)(85.0f * t);
    fonts_SetLayerAlpha_433D0E(5u, 0xAu, v13);
    fonts_SetLayerAlpha_433D0E(5u, 9u, (uint8_t)v42);
}

/* ------------------------------------------------------------------ */
/*  title_StageMenuStatus_45286E (0x45286E)                             */
/* ------------------------------------------------------------------ */

void title_StageMenuStatus_45286E(struct title_menu_state *menuState, const char *statusText)
{
    if (menuState->statusFade == 0.0f)
        menuState->statusText = (char *)statusText;
}

/* ------------------------------------------------------------------ */
/*  title_StepMenuStatus_452895 (0x452895)                             */
/* ------------------------------------------------------------------ */

void title_StepMenuStatus_452895(struct title_menu_state *menuState, float deltaTime)
{
    uint8_t v2, v3, v4, v5;
    int16_t v6, v7;
    int16_t v8, v9;
    struct layer *v10;
    struct layer *Layer_434254;

    if (menuState->statusText && menuState->statusFade == 0.0f)
    {
        Layer_434254 = fonts_GetLayer_434254(5u, 9u);
        v8 = (int16_t)(int)Layer_434254->top;
        fonts_SetupLayer_43432A(5u, menuState->statusText, 0xBu, -320, v8);
        v9 = (int16_t)(int)(Layer_434254->top + 5.0f);
        fonts_SetupLayer_43432A(5u, menuState->statusText, 0xCu, -315, v9);
        fonts_SetLayerScale_434073(5u, 0xBu, 1.0f);
        fonts_SetLayerColor_433C82(5u, 0xBu, &ui_PromptColor_5F29C4);
        menuState->statusFade = 1.0f;
    }
    if (menuState->statusFade > 0.0f)
    {
        menuState->statusFade = menuState->statusFade - deltaTime;
        if (menuState->statusFade < 0.0f)
            menuState->statusFade = 0.0f;
        v2 = (uint8_t)(int)(menuState->statusFade * 254.0f);
        fonts_SetLayerAlpha_433D0E(5u, 9u, v2);
        v3 = (uint8_t)(int)(menuState->statusFade * 85.0f);
        fonts_SetLayerAlpha_433D0E(5u, 0xAu, v3);
        v4 = (uint8_t)(int)((1.0f - menuState->statusFade) * 254.0f);
        fonts_SetLayerAlpha_433D0E(5u, 0xBu, v4);
        v5 = (uint8_t)(int)((1.0f - menuState->statusFade) * 85.0f);
        fonts_SetLayerAlpha_433D0E(5u, 0xCu, v5);
        if (menuState->statusFade == 0.0f)
        {
            v10 = fonts_GetLayer_434254(5u, 9u);
            v6 = (int16_t)(int)v10->top;
            fonts_SetupLayer_43432A(5u, menuState->statusText, 9u, -320, v6);
            v7 = (int16_t)(int)(v10->top + 5.0f);
            fonts_SetupLayer_43432A(5u, menuState->statusText, 0xAu, -315, v7);
            fonts_SetLayerAlpha_433D0E(5u, 9u, 0xFEu);
            fonts_SetLayerAlpha_433D0E(5u, 0xAu, 0x55u);
            fonts_SetLayerAlpha_433D0E(5u, 0xBu, 0);
            fonts_SetLayerAlpha_433D0E(5u, 0xCu, 0);
            menuState->statusText = 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  title_BuildAreYouSurePrompt_452B04 (0x452B04)                       */
/* ------------------------------------------------------------------ */

void title_BuildAreYouSurePrompt_452B04(struct title_menu_state *menuState,
                                        uint8_t                  confirmAction,
                                        char                     startOnYes)
{
    uint16_t visibilityMask;

    menuState->entryLabels[2] = text_GetString_48CD2A(189);
    menuState->entryLabels[3] = text_GetString_48CD2A(191);
    menuState->entryLabels[4] = text_GetString_48CD2A(192);
    menuState->entryActions[0] = confirmAction;
    menuState->entryActions[2] = 0;
    menuState->entryActions[3] = 11;
    menuState->entryActions[4] = 12;
    menuState->entryPos[2].x = 0;
    menuState->entryPos[3].x = -52;
    menuState->entryPos[4].x = 52;
    menuState->entryPos[2].y = 152;
    menuState->entryPos[3].y = 162;
    menuState->entryPos[4].y = 126;
    menuState->entryAlphas[2] = 1.0f;
    menuState->entryAlphas[3] = 0.80000001f;
    menuState->entryAlphas[4] = 0.80000001f;
    menuState->cursorIndex = 4 - (startOnYes != 0);
    visibilityMask = menuState->visibilityMask;
    visibilityMask = (uint16_t)((visibilityMask & ~0xFF) | ((visibilityMask | 0x1C) & 0xFF));
    menuState->visibilityMask = visibilityMask;
    title_InstallMenuEntries_451EE6(menuState, 28, 0);
    menuState->shadowOffset = 0.0f;
}

/* ------------------------------------------------------------------ */
/*  title_PushQuitConfirmDialog_452C01 (0x452C01)                      */
/* ------------------------------------------------------------------ */

struct title_menu_state *title_PushQuitConfirmDialog_452C01(struct title_menu_state *menuState)
{
    memcpy(&title_MenuStateCopy_64A4A8, menuState, 0xF8u);
    menuState->entryLabels[0] = text_GetString_48CD2A(189);
    menuState->entryLabels[1] = text_GetString_48CD2A(191);
    menuState->entryLabels[2] = text_GetString_48CD2A(192);
    menuState->entryActions[0] = 0;
    menuState->entryActions[1] = 16;
    menuState->entryActions[2] = 17;
    menuState->entryPos[0].x = 0;
    menuState->entryPos[1].x = -52;
    menuState->entryPos[2].x = 52;
    menuState->entryPos[0].y = 37;
    menuState->entryPos[1].y = 47;
    menuState->entryPos[2].y = 11;
    menuState->entryAlphas[0] = 1.1f;
    menuState->entryAlphas[1] = 0.89999998f;
    menuState->entryAlphas[2] = 0.89999998f;
    menuState->cursorIndex = 2;
    menuState->visibilityMask = 7;
    title_InstallMenuEntries_451EE6(menuState, menuState->visibilityMask, 1);
    menuState->shadowOffset = 0.0f;
    return &title_MenuStateCopy_64A4A8;
}

/* ------------------------------------------------------------------ */
/*  title_BuildSavePanelMenu_452CFD (0x452CFD)                          */
/* ------------------------------------------------------------------ */

/** @brief Build the save-slot carousel page menu entries. */
void title_BuildSavePanelMenu_452CFD(struct title_menu_state *menuState)
{
    menuState->entryLabels[4] = text_GetString_48CD2A(169);
    title_RefreshSavePanelLabels_44FAAF(menuState);
    menuState->entryActions[0] = 3;
    menuState->entryActions[2] = 0;
    menuState->entryActions[3] = 0;
    menuState->entryActions[4] = 9;
    menuState->entryPos[2].x = -70;
    menuState->entryPos[3].x = 70;
    menuState->entryPos[4].x = 0;
    menuState->entryPos[2].y = 187;
    menuState->entryPos[3].y = 151;
    menuState->entryPos[4].y = 159;
    menuState->entryAlphas[2] = 0.60000002f;
    menuState->entryAlphas[3] = 0.60000002f;
    menuState->entryAlphas[4] = 1.0f;
    menuState->cursorIndex = 0;
    title_InstallMenuEntries_451EE6(menuState, 31, 0);
    menuState->shadowOffset = 0.0f;
}

/* ------------------------------------------------------------------ */
/*  title_RefreshOptionEntryLabels_452DB8 (0x452DB8)                    */
/* ------------------------------------------------------------------ */

/** @brief Refresh the labels on every option-page entry (entryActions == 5) and re-install them as
 *  fonts slot 5 layers. */
void title_RefreshOptionEntryLabels_452DB8(struct title_menu_state *menuState, uint8_t controllerIndex)
{
    const struct title_option_record *rec;
    unsigned int layerIndex;
    int optionIndex;
    char isOn;

    for (layerIndex = 0; layerIndex < 8u; ++layerIndex)
    {
        if (menuState->entryActions[layerIndex] != 5)
            continue;
        optionIndex = menuState->entryArgs[layerIndex];
        rec = &title_OptionTable_5F2AC0[optionIndex];
        if (rec->isGlobal == 1)
        {
            /* Quirk: the masked word is stored to a byte, so a global bit
             * above 7 always reads as clear (`mov byte ptr [ebp-0Ch], al`). */
            isOn = (char)(game_Options_704240 & (1u << rec->bit));
            if (rec->bit == 4 && title_OptionSubPageGate_649C64)
                isOn = 1;
            menuState->entryLabels[layerIndex] = text_GetString_48CD2A((uint8_t)isOn ? rec->onStr : rec->offStr);
        }
        else
        {
            if ((loadsave_Flags_70423C[controllerIndex] & (1u << rec->bit)) != 0)
                menuState->entryLabels[layerIndex] = text_GetString_48CD2A(rec->onStr);
            else
                menuState->entryLabels[layerIndex] = text_GetString_48CD2A(rec->offStr);
        }
        fonts_SetupLayer_43432A(
            5u,
            (char *)menuState->entryLabels[layerIndex],
            (uint16_t)layerIndex,
            -320,
            (int16_t)(menuState->pageYBase + 36 * (int)layerIndex - 36 * menuState->entryCount / 2));
    }
}

/* ------------------------------------------------------------------ */
/*  title_HandleCheatEntry_455D62 (0x455D62)                            */
/* ------------------------------------------------------------------ */

/** @brief Validate a player-entered cheat code and respond. */
void title_HandleCheatEntry_455D62(const char *cheatStr)
{
    char outIsLevel[4];
    char v2;

    outIsLevel[0] = 0;
    v2 = game_ActivateCheat_4291E0(cheatStr, 0, outIsLevel);
    if (v2)
    {
        if (v2 == 1)
            snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
    }
    else
    {
        snd_KeyOnPageLocked_58EE59(103, 110, 0x40u);
    }
    if (outIsLevel[0])
        game_SaveSettings_43BAA8();
}

/* ------------------------------------------------------------------ */
/*  title_HandleEraseConfirm_455A08 (0x455A08)                          */
/* ------------------------------------------------------------------ */

/** @brief Two-step "Erase Save Slot" confirmation dialog handler. */
int16_t title_HandleEraseConfirm_455A08(char reset, int16_t currentPage, float deltaTime,
                                        struct title_menu_state *menuState, float alpha,
                                        char playerIdx)
{
    double v7;
    uint8_t v8;
    double v9;
    uint8_t v10;
    char *pageTitle;
    float v12;
    float v13;
    struct layer *Layer_434254;
    struct layer *v15;

    if (reset == 1)
    {
        title_EraseStage_64A964 = 0;
        title_EraseState_64A970 = 0;
        title_EraseFade_649838 = 0.0f;
        return 0;
    }
    switch (title_EraseState_64A970)
    {
        case 0:
            v7 = deltaTime * 2.0 + title_EraseFade_649838;
            title_EraseFade_649838 = (float)v7;
            if (v7 > 1.0)
                title_EraseFade_649838 = 1.0f;
            v12 = 1.0f - title_EraseFade_649838;
            title_FadeCarouselEntries_44FDA3(v12, title_EraseStage_64A964 == 0, 1, 0, 0);
            Layer_434254 = fonts_GetLayer_434254(5u, menuState->cursorIndex);
            v8 = (uint8_t)(int32_t)(85.0 * alpha * (Layer_434254->color.a / 255.0));
            fonts_SetLayerAlpha_433D0E(5u, 8u, v8);
            if (title_EraseFade_649838 == 1.0f)
            {
                title_BuildAreYouSurePrompt_452B04(menuState, 0xDu, 0);
                if (title_EraseStage_64A964)
                {
                    menuState->entryLabels[2] = text_GetString_48CD2A(190);
                    menuState->entryAlphas[2] = 1.2f;
                    title_InstallMenuEntries_451EE6(menuState, 4, 0);
                }
                title_StepMenuPage_4521D2(menuState, deltaTime, alpha, 0, 0);
                title_EraseState_64A970 = 1;
            }
            return currentPage;
        case 1:
            v9 = title_EraseFade_649838 - deltaTime * 2.0;
            title_EraseFade_649838 = (float)v9;
            if (v9 < 0.0)
            {
                title_EraseFade_649838 = 0.0f;
                title_EraseState_64A970 = 2;
            }
            v13 = 1.0f - title_EraseFade_649838;
            title_FadeCarouselEntries_44FDA3(v13, 0, 1, 0, 0);
            v15 = fonts_GetLayer_434254(5u, menuState->cursorIndex);
            v10 = (uint8_t)(int32_t)(85.0 * alpha * (v15->color.a / 255.0));
            fonts_SetLayerAlpha_433D0E(5u, 8u, v10);
            return currentPage;
        case 2:
            if ((input_GetButtonsPressed_43E4BE(playerIdx) & 0x9000) == 0)
            {
                input_ClearButtonsPressed_43E500(playerIdx, 53248);
                return -1;
            }
            if (menuState->cursorIndex == 3)
            {
                if (!title_EraseStage_64A964)
                {
                    snd_KeyOnPageLocked_58EE59(106, 100, 0x40u);
                    ++title_EraseStage_64A964;
                    title_EraseState_64A970 = 0;
                    return currentPage;
                }
                snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                loadsave_ClearSaveSlot_43B285(title_SelectedSavePanel_64A9CC);
                title_SavePanels_64A880[(uint8_t)title_SelectedSavePanel_64A9CC].saveData = 0;
                title_SavePanels_64A880[(uint8_t)title_SelectedSavePanel_64A9CC].rankIndex = 0;
                strcpy(title_SavePanels_64A880[(uint8_t)title_SelectedSavePanel_64A9CC].name, DASH3_5F438C);
                title_ClearSlotFade_64AAC8 = 0.0f;
                title_ClearSlotState_64AAD8 = 0;
                title_EraseFlowActive_64AAD0 = 1;
            }
            else
            {
                snd_KeyOnPageLocked_58EE59(25, 100, 0x40u);
            }
            title_SavePageFade_64AAC4 = 1.0f;
            title_RenameMenuBuilt_64AACC = 0;
            title_EraseFadeSkip2_64AAD4 = 1;
            pageTitle = text_GetString_48CD2A(168);
            title_StageMenuStatus_45286E(menuState, pageTitle);
            return 9;
    }
    return currentPage;
}
