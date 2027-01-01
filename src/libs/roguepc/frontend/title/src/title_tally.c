/**
 * @file title_tally.c
 * @brief Faithful 1:1 port of the title module's mission-end tally screen
 *        -- 2D stats column + per-frame driver.
 *
 * Covers (faithful 2D):
 *   - title_RunTallyScreen_457046     (per-frame tally driver loop)
 *   - title_RenderTallyStats_4586BE   (mission-end stats column layout)
 *   - title_StartTallyMusic_4579A4    (tally music + instrument set)
 *   - title_SetupMissionStatusBanner_4583E4 (status banner overlay)
 *
 * The 3D medal display sub-parts (title_SetupTallyMedalDisplay_457A21,
 * title_RenderVictoryMedal_457CFE, title_RenderRebelLogoTally_4576E9,
 * title_LoadMedalPalette_45807E, title_SetupMedalShadowLayers_4581AE,
 * title_StepMedalShadowLayer_4582DB, title_LoadRebelLogos_457B6F,
 * title_InstallMedalLight_45AF08) are implemented in this file, except
 * title_InstallMedalLight_45AF08, which lives in title_splash.c. The tally music load
 * primitives come from audio.lib / snd.lib.
 *
 * decompiler stack-aliasing notes:
 *   - RenderTallyStats `tabStops`/`v65` is one int16 tab-stop array; the
 *     leading 0x11C00C0 literal is the low/high words 192/284, so the
 *     three stops are {192, 284, 294}.
 *   - `requirement` is the decoded medal_requirement record pointer;
 *     `*requirement`/`*(requirement+N)` read its int/int16/byte fields
 *     (completionTimeSec @ +0, enemiesDestroyed @ +4, accuracyPercent @
 *     +6, friendlySaves @ +7, bonusesCollected @ +8).
 *
 * Original source file: title.c (binary).
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "title_internal.h"

#include "fonts/fonts.h"
#include "backdrop/backdrop.h"
#include "layers/layers.h"
#include "math/misc.h"      /* math_SmoothStep_43D9C4 */
#include "math/vec.h"       /* math_Vec3Normalize_568A80 */
#include "math/matrix.h"    /* math_SetScaleMatrix_568670 + friends */
#include "title/title_splash.h" /* title_InstallMedalLight_45AF08 */
#include "hal/view.h"
#include "hal/command.h"
#include "hal/backend.h"
#include "hal/scene.h"
#include "hal/surface.h"
#include "game/game.h"
#include "input/device.h"
#include "snd/snd.h"
#include "snd/snd_songpage.h"

/* Mission-status banner asset stems + language paths (decoded from the
 * PE; export blanks them). ASCII only. */
static char       TY_COMPLETE_5F46A4[] = "ty_complete";
static char       TY_FAILED_5F46BC[]   = "ty_failed";
static char       TY_FAILED_5F46D4[]   = "ty_failed";
static char       TY_OVER_5F46E8[]     = "ty_over";
static const char LANGID_EN_PATH_5F4710[] = "\\LANGID\\en";
static const char DE_5F471C[] = "de";
static const char FR_5F4728[] = "fr";
static const char SP_5F4734[] = "sp";
static const char IT_5F4740[] = "it";

/* title_TallyModeTitles_5F2EC8 (tally banner string-id table) is defined in
 * title_globals.c; the rdata medal-tier label colours come from the
 * shared title palette. */

/* object_part / object_instance_hdr / object_simple_instance /
 * object_mesh_dir_entry / hal_object: object/object_types.h (via title_internal.h). */

/* Model / mesh resource keys for the 3D medal + rebel-logo display,
 * decoded from the PE image (the decompiler symbol names are upper-cased and
 * would miss the case-sensitive resource lookups). ASCII only. */
static const char FRONTEND_MEDAL_MEDAL_PATH_5F44EC[] = "frontend/medal/medal";
static const char MEDAL_5F4504[]                     = "medal";
static const char GNRC_STUFF_R_LOGO_REF_PATH_5F4584[] = "gnrc_stuff/r_logo_ref";
static const char R_LOGO_REF_5F459C[]                = "r_logo_ref";
static const char WND_A_5F45E8[]                     = "wnd_a";

/* Row separator appended to the "requirement not met" column once per
 * stats row (binary asc_5F4768 = the two bytes 0x0A 0x00). The decompiler
 * data export strips control characters, so the literal renders as an
 * empty string there -- decoded from the PE image instead. Without it the
 * unmet-stat lines collapse onto one row and no longer line up with the
 * met-stat / requirement column drawn from Buffer. */
static char asc_5F4768[] = "\n";

/* Medal drop-shadow backdrop stems (decoded from the PE; export blanks
 * them). ASCII only. */
static char REBEL_SH_5F4674[] = "rebel_sh";
static char MEDAL_SH_5F4680[] = "medal_sh";
static char MEDAL_SH_5F468C[] = "medal_sh";

/* _ftol: truncating double -> int (standard CRT). */

/** @brief Begin the post-mission tally-screen music.
 *  Original: title.c */
void title_StartTallyMusic_4579A4(void)
{
    audio_SetInstrument_45D488(0xC);
    audio_SetInstrument_45D488(0x1D);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 28);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 53);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 54);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 55);
    snd_SendCommand_5933DA(0x7F, 0x32, 0xFE);
    snd_SendCommand_5933DA(0x78, 0x32, 0xFD);
}

/** @brief Install the full-screen mission-status banner overlay.
 *  Original: title.c */
void title_SetupMissionStatusBanner_4583E4(uint8_t mode)
{
    struct backdrop *v1;
    const char *Str1;
    char  buffer[32];
    float scale[4];
    char *Source[4];

    Source[0] = TY_COMPLETE_5F46A4;
    Source[1] = TY_FAILED_5F46BC;
    Source[2] = TY_FAILED_5F46D4;
    Source[3] = TY_OVER_5F46E8;
    scale[0] = 1.0f;
    scale[1] = 1.0f;
    scale[2] = 1.0f;
    scale[3] = 1.0f;
    strcpy(buffer, Source[mode]);
    if (mode != 3) {
        if (text_LanguageId_704226 == TEXT_LANGUAGE_GERMAN)
        {
            sprintf(buffer, "%s_d", Source[mode]);
        }
        if (text_LanguageId_704226 == TEXT_LANGUAGE_FRENCH)
        {
            sprintf(buffer, "%s_f", Source[mode]);
        }
        if (text_LanguageId_704226 == TEXT_LANGUAGE_ITALIAN)
        {
            sprintf(buffer, "%s_i", Source[mode]);
        }
        if (text_LanguageId_704226 == TEXT_LANGUAGE_SPANISH)
        {
            sprintf(buffer, "%s_s", Source[mode]);
        }
        Str1 = config_FindEntry_4C8516(LANGID_EN_PATH_5F4710);
        if (strcmp(Str1, DE_5F471C)) {
            if (strcmp(Str1, FR_5F4728)) {
                if (strcmp(Str1, SP_5F4734)) {
                    if (!strcmp(Str1, IT_5F4740))
                        sprintf(buffer, "%s_i", Source[mode]);
                } else {
                    sprintf(buffer, "%s_s", Source[mode]);
                }
            } else {
                sprintf(buffer, "%s_f", Source[mode]);
            }
        } else {
            sprintf(buffer, "%s_d", Source[mode]);
        }
    }
    v1 = backdrop_CreateFromNative_427CBC(buffer, 64, 64, 1);
    title_FadeLayer_64AA14 = backdrop_GetLayer_42839E(v1);
    title_FadeLayer_64AA14->properties |= 0x6C00003u;
    title_FadeLayer_64AA14->color = title_Color_5F29DC;
    title_FadeLayer_64AA14->color.a = 0;
    title_FadeLayer_64AA14->xScale = scale[mode];
    title_FadeLayer_64AA14->yScale = scale[mode];
    title_FadeLayer_64AA14->left = -224.0f * title_FadeLayer_64AA14->xScale;
    title_FadeLayer_64AA14->top = -96.0f * title_FadeLayer_64AA14->yScale;
    layers_Insert_43A665(game_shadowPool_6493E0, title_FadeLayer_64AA14, 0xF);
    layers_SetVisible_43A922(game_shadowPool_6493E0, title_FadeLayer_64AA14, 1);
}

/** @brief Per-mission tally-screen stats column renderer.
 *  Original: title.c */
char title_RenderTallyStats_4586BE(struct mission_run_stats *scoreCtx, uint8_t level, uint8_t mode)
{
    char *string;
    char *String_48CD2A;
    char *v5;
    char *v6;
    char *v7;
    int   v8;
    char *v9;
    char *v10;
    char *v11;
    char *v12;
    char *v16;
    char *v18;
    char *v21;
    char *v22;
    char *v23;
    char *v24;
    char *v25;
    struct layer *Layer_434254;
    struct layer *v27;
    char *v29;
    unsigned int v30;
    unsigned int v31;
    char *v32;
    char *v33;
    char *v34;
    char *v35;
    char *v36;
    char *v37;
    char *v38;
    char *v39;
    unsigned int v40;
    unsigned int v41;
    int enemiesDestroyed;
    int v43;
    int v44;
    int v45;
    int friendlySaves;
    int v47;
    int bonusesCollected;
    int v49;
    char *v50;
    int v51;
    int v52;
    char *v53;
    const char *v54;
    char *text;
    const char *Format;
    char *v57;
    uint8_t medalType;
    uint8_t v62;
    char *Source;
    int16_t tabStops[3];
    char  Str[256];
    struct medal_requirement_decoded *requirement;
    uint16_t layerIndex[2];
    uint8_t  tierImproved;
    uint8_t  oldProgress;
    uint8_t  nextMedalType;
    uint8_t  accuracyPercent;
    char  Buffer[256];
    uint8_t  newProgress;
    uint8_t  metMask;
    uint16_t bufferLen;
    uint16_t strLen;
    uint16_t canyonTierIds[4];

    tabStops[0] = 192;
    tabStops[1] = 284;
    tabStops[2] = 294;
    /* The binary keeps these results in the low byte of dword stack
     * slots and only ever reads that byte back; plain bytes here. */
    tierImproved = 0;
    oldProgress = (uint8_t)loadsave_PilotRank_704941;
    if (mode) {
        scoreCtx->completionTime = 0;
    } else {
        v62 = title_ComputeMedalTier_43E22D(level, scoreCtx);
        if (v62 > title_medalCounts_70494C[level]) {
            title_medalCounts_70494C[level] = v62;
            title_RecordHighScore_43B55F(level);
            tierImproved = 1;
        }
        title_SetUnlockFlagsForLevel_43BF5A(level);
    }
    if (title_medalCounts_70494C[level] == 3)
        medalType = 3;
    else
        medalType = title_medalCounts_70494C[level] + 1;
    nextMedalType = medalType;
    requirement = medals_GetRequirement_43E124(level, nextMedalType);
    metMask = (uint8_t)title_CheckMedalRequirements_43E29F(requirement, scoreCtx);
    accuracyPercent = title_CalcStatPercent_43E1ED(scoreCtx);
    newProgress = title_ComputeMedalProgress_43E346(title_medalCounts_70494C);
    if (mode)
        v57 = 0;
    else
        v57 = title_FormatUnlockMessage_43BF96(level);
    Source = v57;
    loadsave_PilotRank_704941 = (char)newProgress;
    game_FrontendCleanup_43B48E();
    title_UpdateMedalFlags_43D2F8(title_medalCounts_70494C);
    loadsave_SaveProfile_43B062(loadsave_ActiveSlot_704224);
    /* Quirk: the binary pushes a stray 4 to this argument-less call. */
    game_FrontendSetup_43B482();
    string = text_GetString_48CD2A(title_TallyModeTitles_5F2EC8[mode]);
    fonts_SetupLayer_43432A(8, string, 0xE, -320, -100);
    String_48CD2A = text_GetString_48CD2A(title_TallyModeTitles_5F2EC8[mode]);
    fonts_SetupLayer_43432A(8, String_48CD2A, 0xF, -319, -98);
    v5 = text_GetString_48CD2A(level);
    fonts_SetupLayer_43432A(5, v5, 0, -320, -140);
    v6 = text_GetString_48CD2A(level);
    fonts_SetupLayer_43432A(5, v6, 1, -319, -138);
    if (game_PlayerLives_704940[0] > 0 && mode) {
        if (game_PlayerLives_704940[0] == 1)
            Format = text_GetString_48CD2A(212);
        else
            Format = text_GetString_48CD2A(211);
        sprintf(Buffer, Format, game_PlayerLives_704940[0]);
    } else {
        Buffer[0] = 0;
    }
    if (Source)
        strcpy(Buffer, Source);
    fonts_SetupLayer_43432A(8, Buffer, 2, -320, -72);
    fonts_SetupLayer_43432A(8, Buffer, 3, -319, -70);
    v38 = text_GetString_48CD2A(nextMedalType + 87);
    v7 = text_GetString_48CD2A(198);
    sprintf(Buffer, v7, v38);
    fonts_SetupLayer_43432A(8, Buffer, 4, -212, level != 16 ? -50 : -22);
    v8 = -(level != 16);
    v8 = (v8 & ~0xFF) | (v8 & 0xE4);
    fonts_SetupLayer_43432A(8, Buffer, 5, -211, (int16_t)(v8 - 20));
    fonts_SetTabStops_436316(8, tabStops, 3);
    fonts_SetLayoutFlags_434B08(1, 0, 0);
    if (level == 16)
        text = text_GetString_48CD2A(200);
    else
        text = text_GetString_48CD2A(199);
    fonts_SetupLayer_43432A(8, text, 6, -202, -15);
    if (level == 16)
        v54 = text_GetString_48CD2A(200);
    else
        v54 = text_GetString_48CD2A(199);
    fonts_SetupLayer_43432A(8, (char *)v54, 7, -201, -13);
    if (level == 16) {
        /* Beggar's Canyon shows the race tier names instead of the stats
         * column: one u16 table indexed by tier (stack -0x240, word
         * stride, 0x458BA3 / 0x458BDC). */
        canyonTierIds[0] = 99;
        canyonTierIds[1] = 99;
        canyonTierIds[2] = 98;
        canyonTierIds[3] = 97;
        if (title_medalCounts_70494C[level] == 3) {
            v39 = text_GetString_48CD2A(canyonTierIds[3]);
            v11 = text_GetString_48CD2A(canyonTierIds[3]);
            sprintf(Buffer, "\n\n\t%s\t\t%s", v11, v39);
            Str[0] = 0;
        } else {
            v9 = text_GetString_48CD2A(canyonTierIds[nextMedalType]);
            sprintf(Buffer, "\n\n\t\t\t%s", v9);
            v10 = text_GetString_48CD2A(canyonTierIds[title_medalCounts_70494C[level]]);
            sprintf(Str, "\n\n\t%s", v10);
        }
    } else {
        Str[0] = 0;
        Buffer[0] = 0;
        strLen = 0;
        bufferLen = strLen;
        for (layerIndex[0] = 0; layerIndex[0] < 5; ++layerIndex[0]) {
            if (((1 << layerIndex[0]) & metMask) != 0)
                v53 = &Buffer[bufferLen];
            else
                v53 = &Str[strLen];
            switch (layerIndex[0]) {
            case 0:
                /* Unsigned divisions (`div`, 0x458D3D..0x458D8D). */
                v40 = (unsigned int)scoreCtx->completionTime % 0x3Cu;
                v30 = (unsigned int)scoreCtx->completionTime / 0x3Cu;
                v12 = text_GetString_48CD2A(201);
                sprintf(v53, v12, v30, v40);
                v41 = (unsigned int)requirement->completionTimeSec % 0x3Cu;
                v31 = (unsigned int)requirement->completionTimeSec / 0x3Cu;
                v29 = text_GetString_48CD2A(206);
                sprintf(&Buffer[strlen(Buffer)], v29, v31, v41);
                break;
            case 1:
                enemiesDestroyed = scoreCtx->enemiesDestroyed;
                v32 = text_GetString_48CD2A(202);
                sprintf(v53, v32, enemiesDestroyed);
                v43 = (uint16_t)requirement->enemiesDestroyed;   /* movzx */
                v33 = text_GetString_48CD2A(207);
                sprintf(&Buffer[strlen(Buffer)], v33, v43);
                break;
            case 2:
                v44 = accuracyPercent;
                v34 = text_GetString_48CD2A(203);
                sprintf(v53, v34, v44);
                v45 = requirement->accuracyPercent;
                v35 = text_GetString_48CD2A(208);
                sprintf(&Buffer[strlen(Buffer)], v35, v45);
                break;
            case 3:
                friendlySaves = scoreCtx->friendlySaves;
                v16 = text_GetString_48CD2A(204);
                sprintf(v53, v16, friendlySaves);
                v47 = requirement->friendlySaves;
                v36 = text_GetString_48CD2A(209);
                sprintf(&Buffer[strlen(Buffer)], v36, v47);
                break;
            case 4:
                bonusesCollected = scoreCtx->bonusesCollected;
                v18 = text_GetString_48CD2A(205);
                sprintf(v53, v18, bonusesCollected);
                v49 = requirement->bonusesCollected;
                v37 = text_GetString_48CD2A(210);
                sprintf(&Buffer[strlen(Buffer)], v37, v49);
                break;
            default:
                break;
            }
            sprintf(&Str[strlen(Str)], asc_5F4768);
            bufferLen = (uint16_t)strlen(Buffer);
            strLen = (uint16_t)strlen(Str);
        }
    }
    fonts_SetupLayer_43432A(8, Buffer, 8, -202, -15);
    fonts_SetupLayer_43432A(8, Buffer, 9, -201, -13);
    fonts_SetupLayer_43432A(8, Str, 0xA, -202, -15);
    fonts_SetupLayer_43432A(8, Str, 0xB, -201, -13);
    fonts_ClearTabStops_436370(8);
    fonts_SetLayoutFlags_434B08(2, 640, 0);
    if (tierImproved == 1) {
        v50 = text_GetString_48CD2A(title_medalCounts_70494C[level] + 87);
        v21 = text_GetString_48CD2A(215);
        sprintf(Str, v21, v50);
    } else {
        v22 = text_GetString_48CD2A(216);
        sprintf(Str, "%s", v22);
    }
    if (newProgress == oldProgress)
        v23 = text_GetString_48CD2A(218);
    else
        v23 = text_GetString_48CD2A(217);
    sprintf(Buffer, v23, Str);
    fonts_SetupLayer_43432A(8, Buffer, 0xC, -320, 80);
    fonts_SetupLayer_43432A(8, Buffer, 0xD, -319, 82);
    v51 = tierImproved != 0 ? 150 : 132;
    v24 = text_GetString_48CD2A(newProgress + 146);
    fonts_SetupLayer_43432A(5, v24, 2, -320, (int16_t)v51);
    v52 = tierImproved != 0 ? 152 : 134;
    v25 = text_GetString_48CD2A(newProgress + 146);
    fonts_SetupLayer_43432A(5, v25, 3, -319, (int16_t)v52);
    for (layerIndex[0] = 2; layerIndex[0] <= 0xF; ++layerIndex[0]) {
        fonts_SetLayerScale_434073(8, layerIndex[0], 1.0f);
        fonts_SetLayerColor_433C82(8, layerIndex[0], &title_Color_5F29B8);
        if ((layerIndex[0] & 1) != 0) {
            Layer_434254 = fonts_GetLayer_434254(8, layerIndex[0]);
            layers_SetPriority_43A9D7(game_shadowPool_6493E0, Layer_434254, 0x19);
        }
    }
    fonts_SetLayerColor_433C82(8, 2, &app_CopyrightColor_5F29BC);
    fonts_SetLayerScale_434073(8, 2, 1.1f);
    fonts_SetLayerScale_434073(8, 3, 1.1f);
    fonts_SetLayerColor_433C82(8, 4, &ui_PromptColor_5F29C4);
    fonts_SetLayerColor_433C82(8, 6, &ui_PromptColor_5F29C4);
    fonts_SetLayerColor_433C82(8, 8, &title_Color_5F29D4);
    fonts_SetLayerColor_433C82(8, 0xA, &title_Color_5F29D8);
    fonts_SetLayerColor_433C82(8, 0xC, &app_CopyrightColor_5F29BC);
    fonts_SetLayerColor_433C82(8, 0xE, &ui_PromptColor_5F29C4);
    for (layerIndex[0] = 0; layerIndex[0] < 4; ++layerIndex[0]) {
        if ((layerIndex[0] & 1) != 0) {
            fonts_SetLayerColor_433C82(5, layerIndex[0], &title_Color_5F29B8);
            v27 = fonts_GetLayer_434254(5, layerIndex[0]);
            layers_SetPriority_43A9D7(game_shadowPool_6493E0, v27, 0x19);
        } else {
            fonts_SetLayerColor_433C82(5, layerIndex[0], &app_CopyrightColor_5F29BC);
        }
        if (layerIndex[0] >= 2)
            fonts_SetLayerScale_434073(5, layerIndex[0], 0.75f);
        else
            fonts_SetLayerScale_434073(5, layerIndex[0], 0.80000001f);
    }
    title_TallyResetWord_6492E4 = 0;
    title_TallyResetValue_6492E0 = 5.0f;
    title_TallyResetWord_64985C = 0;
    return (char)title_medalCounts_70494C[level];
}

/** @brief Load and register the rebel-logo model instances. */
void title_LoadRebelLogos_457B6F(char multiInstance, uint8_t setupRefNode)
{
    uint8_t i;

    object_LoadModel_46FA6C(GNRC_STUFF_R_LOGO_REF_PATH_5F4584, NULL, 0, 0);
    for (i = 0; i < (multiInstance != 0 ? 3 : 1); ++i) {
        title_RebelLogo_6493F8[i] = object_LookupAndAllocInstance_4706D7(R_LOGO_REF_5F459C);
        if (!title_RebelLogo_6493F8[i]) {
            /* assert(RebelLogo[i]) -- REBEL_LOGO_I_5F45D8 : 3084. */
            return;
        }
        /* The decompiler renders the packed flag literal as
         * `&loc_460006 + 2` because 0x460008 collides with a code label
         * address; the operand really is the constant 0x460008. */
        object_SetFlags_471D89(&title_RebelLogo_6493F8[i]->header, 0, 0x460008u, 0);
        if (multiInstance)
            object_SetFlags_471D89(&title_RebelLogo_6493F8[i]->header, 0, 0x200000u, 0);
    }
    if (setupRefNode) {
        title_RebelRefFaceNode_64A478 =
            object_LookupMeshByName_471CFC(&title_RebelLogo_6493F8[0]->header, WND_A_5F45E8);
        if (!title_RebelRefFaceNode_64A478) {
            /* assert(RebelRefFaceNode) -- REBELREFFACENODE_5F4620 : 3093. */
            return;
        }
        ((uint32_t *)title_RebelRefFaceNode_64A478->meshPtr)[3] &= ~8u;
        ((uint32_t *)title_RebelRefFaceNode_64A478->meshPtr)[3] |= 0x1000000u;
        object_RemapFaceMaterials_471DCC(title_RebelRefFaceNode_64A478->meshPtr, 0xFFFFu,
                                         title_RebelLogoMatId_64A974);
    } else {
        title_RebelRefFaceNode_64A478 = 0;
    }
}

/** @brief One-shot setup for the 3D medal model shown on the tally screen. */
void title_SetupTallyMedalDisplay_457A21(void)
{
    uint32_t v0;
    char     Buffer[16];
    int      v2;
    struct object_part *PartByName_471C50;

    object_LoadModel_46FA6C(FRONTEND_MEDAL_MEDAL_PATH_5F44EC, NULL, 0, 0);
    title_Medal_649404 = object_LookupAndAllocInstance_4706D7(MEDAL_5F4504);
    if (!title_Medal_649404) {
        /* assert(Medal) -- MEDAL_5F453C : 5638. */
        return;
    }
    object_SetFlags_471D89(&title_Medal_649404->header, NULL, 0x1060000u, 0);
    v2 = 0;
    while ((unsigned int)(v2 & 0xFF) < 3u) {
        sprintf(Buffer, "layer_%d", v2 & 0xFF);
        PartByName_471C50 = object_FindPartByName_471C50(&title_Medal_649404->header, Buffer, NULL);
        if (!PartByName_471C50) {
            /* assert(tn) -- TN_5F4580 : 5646. */
            return;
        }
        title_MedalLayerObjects_649840[v2 & 0xFF] = PartByName_471C50->extras->indirectObject;
        /* Byte-wide clear of flags bit 3 (and byte ptr [..+0Ch], 0F7h). */
        v0 = title_MedalLayerObjects_649840[v2 & 0xFF]->flags;
        v0 = (v0 & ~0xFFu) | ((v0 & 0xF7u) & 0xFFu);
        title_MedalLayerObjects_649840[v2 & 0xFF]->flags = v0;
        /* object.lib names this parameter as a mesh definition; the binary
         * hands it the layer's HAL object. */
        object_RemapFaceMaterials_471DCC((struct hob_meshdef0 *)title_MedalLayerObjects_649840[v2 & 0xFF], 0xFFFFu,
                                         title_RebelLogoMatId_64A974);
        v2 = (v2 & ~0xFF) | ((v2 + 1) & 0xFF);
    }
    title_LoadRebelLogos_457B6F(0, 1u);
}

/** @brief Render the spinning Rebel Alliance logo for the no-medal tally. */
void title_RenderRebelLogoTally_4576E9(struct hal_scene_view *view, float alpha, float elapsed)
{
    float  X_4;
    float  X_4a;
    float  v5;
    double v6;
    float  v7;
    double v8;
    struct math_vec3 cameraOrigin;

    if (alpha > 0.050000001f) {
        /* 0x5F2DD0 == the rim light's worldDir (NoMedal node 1, +0x18). */
        title_NoMedalLights_5F2D60[1].worldDir.x = (float)sin(elapsed / 45.0);
        title_NoMedalLights_5F2D60[1].worldDir.y = (float)cos(elapsed / 45.0);
        title_NoMedalLights_5F2D60[1].worldDir.z = 0.0f;
        math_Vec3Normalize_568A80(&title_NoMedalLights_5F2D60[1].worldDir);
        cameraOrigin.x = (float)(cos(elapsed * (double)1.1f * (double)3.1415927f / 180.0) * 0.4000000059604645);
        cameraOrigin.y = (float)(sin(elapsed * (double)1.3f * (double)3.1415927f / 180.0) * 0.4000000059604645);
        cameraOrigin.z = (float)(sin(elapsed * (double)3.1415927f / 180.0) * 0.1000000014901161 + 8.0);
        craftFx_TransformGlowVerts_414948(title_RebelRefFaceNode_64A478->meshPtr,
                                          &title_RebelLogo_6493F8[0]->part0.matrix,
                                          &cameraOrigin);
        X_4 = (float)(alpha * (double)1.65f * (double)1.075f);
        math_SetScaleMatrix_568670(&title_RebelLogo_6493F8[0]->part0.matrix, X_4, X_4, X_4);
        v8 = sin(elapsed / 39.0) * 2.5 + 180.0;
        v7 = (float)(sin(elapsed / 67.0) * 1.200000047683716 + v8);
        math_RotateMatrixX_5686B0(&title_RebelLogo_6493F8[0]->part0.matrix, v7);
        v6 = sin(elapsed / 47.0) * 2.5;
        v5 = (float)(sin(elapsed / 53.0) * 1.100000023841858 + v6);
        math_RotateMatrixY_568790(&title_RebelLogo_6493F8[0]->part0.matrix, v5);
        X_4a = math_SmoothStep_43D9C4(alpha) * 360.0f + 180.0f;
        math_RotateMatrixZ_568870(&title_RebelLogo_6493F8[0]->part0.matrix, X_4a);
        math_TranslateMatrix_568580(&title_RebelLogo_6493F8[0]->part0.matrix,
                                    0.0f, -0.10000001f, 15.0f);
        view->lightList = title_NoMedalLights_5F2D60;
        object_SetFlags_471D89(&title_RebelLogo_6493F8[0]->header, 0, 0x20u, 0x100000u);
        /* Scene-node aliasing: object_part's links[0]/links[1] are a
         * hal_scene_node's nextSibling / prev_scene_node. */
        title_RebelLogo_6493F8[0]->part0.links[0] = view->sceneRoot;
        if (title_RebelLogo_6493F8[0]->part0.links[0])
            ((void **)title_RebelLogo_6493F8[0]->part0.links[0])[1] =
                &title_RebelLogo_6493F8[0]->part0;
        title_RebelLogo_6493F8[0]->part0.links[1] = 0;
        view->sceneRoot = (struct hal_scene_node *)&title_RebelLogo_6493F8[0]->part0;
    }
}

/** @brief Per-frame renderer for the 3D victory medal (gold/silver/bronze). */
void title_RenderVictoryMedal_457CFE(struct hal_scene_view *view, float scale,
                                     float rotPhase, float t)
{
    double v4;
    float  X_4;
    float  X_4a;
    float  X_4b;
    float  v8;
    float  v9;
    char   Buffer[12];
    float  lightPos[3];
    int    v12;
    float  sx;
    struct hal_scene_node **PartByName_471C50;
    struct math_matrix4x3  m;

    if (scale > 0.050000001f) {
        /* 0x5F2E30 / 0x5F2E88 == the two Victory nodes' worldDir (+0x18). */
        title_VictoryLights_5F2E18[0].worldDir.z = 0.5f;
        title_VictoryLights_5F2E18[1].worldDir.x = (float)sin(rotPhase / 45.0);
        title_VictoryLights_5F2E18[1].worldDir.y = (float)cos(rotPhase / 45.0);
        title_VictoryLights_5F2E18[1].worldDir.z = 0.5f;
        math_Vec3Normalize_568A80(&title_VictoryLights_5F2E18[0].worldDir);
        math_Vec3Normalize_568A80(&title_VictoryLights_5F2E18[1].worldDir);
        view->lightList = title_VictoryLights_5F2E18;
        object_SetFlags_471D89(&title_Medal_649404->header, NULL, 0x20u, 0x100000u);
        lightPos[0] = (float)(cos(rotPhase * (double)1.1f * (double)3.1415927f / 180.0) * 0.8999999761581421);
        lightPos[1] = (float)(sin(rotPhase * (double)1.3f * (double)3.1415927f / 180.0) * 0.800000011920929);
        lightPos[2] = (float)(sin(rotPhase * (double)3.1415927f / 180.0) * 0.5 + 6.0);
        /* The light is evaluated in the frame of the medal instance's
         * part0 matrix (instance + 0x28). */
        title_InstallMedalLight_45AF08(
            title_MedalLayerObjects_649840[0],
            &title_Medal_649404->part0.matrix, lightPos, 0.5f);
        title_InstallMedalLight_45AF08(
            title_MedalLayerObjects_649840[1],
            &title_Medal_649404->part0.matrix, lightPos, 2.5f);
        title_InstallMedalLight_45AF08(
            title_MedalLayerObjects_649840[2],
            &title_Medal_649404->part0.matrix, lightPos, 1.0f);
        X_4 = (float)(scale * (double)1.54f);
        math_SetScaleMatrix_568670(&m, X_4, X_4, X_4);
        v4 = math_SmoothStep_43D9C4(t);
        sx = (float)v4;
        if (v4 > 0.5)
            sx = 1.0f - sx;
        sx = (float)(1.0 - sx / (double)1.4f);
        math_ScaleMatrix_5685F0(&m, sx, sx, sx);
        v9 = (float)(sin(rotPhase / 29.0) * 2.5 + 180.0);
        math_RotateMatrixX_5686B0(&m, v9);
        v8 = (float)(sin(rotPhase / 37.0) * 2.5);
        math_RotateMatrixY_568790(&m, v8);
        X_4a = math_SmoothStep_43D9C4(scale) * 360.0f + 180.0f;
        math_RotateMatrixZ_568870(&m, X_4a);
        X_4b = math_SmoothStep_43D9C4(t) * 360.0f;
        math_RotateMatrixZ_568870(&m, X_4b);
        math_TranslateMatrix_568580(&m, 0.0f, 0.0f, 15.0f);
        v12 = 0;
        while ((unsigned int)(v12 & 0xFF) < 3u) {
            sprintf(Buffer, "layer_%d", 2 - (v12 & 0xFF));
            PartByName_471C50 =
                (struct hal_scene_node **)object_FindPartByName_471C50(&title_Medal_649404->header, Buffer, NULL);
            if (!PartByName_471C50) {
                /* assert(tn) -- TN_5F4670 : 5704. */
                return;
            }
            /* +7 dwords = +0x1C = the part's local transform. */
            memcpy(PartByName_471C50 + 7, &m, 0x30u);
            *PartByName_471C50 = view->sceneRoot;
            if (*PartByName_471C50)
                (*PartByName_471C50)->prev_scene_node = PartByName_471C50;
            PartByName_471C50[1] = 0;
            view->sceneRoot = (struct hal_scene_node *)PartByName_471C50;
            v12 = (v12 & ~0xFF) | ((v12 + 1) & 0xFF);
        }
    }
}

void title_RunTallyScreen_457046(uint8_t playerIdx, struct mission_run_stats *scoreCtx,
                                 uint8_t level, uint8_t mode)
{
    int   v4;
    struct layer *l1;
    struct layer *l2;
    uint8_t v7;
    void *SongData_45D6C0;
    double v9;
    double v10;
    double v11;
    double v12;
    void *v13;
    double v14;
    double v15;
    int   mixerIdle;
    float alpha;
    float scale;
    float deltaTime;
    int   v20;
    float v21;
    int   v22;
    char  buffer[12];
    float t;
    int   tallySongs[4];
    float v29;
    float a1a;
    float v31;
    uint8_t v32;
    float v33;
    uint8_t v34;
    struct hal_scene_node **sceneRoot;
    float v36;
    uint8_t v37;

    v37 = 0;
    /* Song page per tally mode: one int[4] on the stack (-0x34),
     * read as a dword for the song data and as a word for the page. */
    tallySongs[0] = 53;
    tallySongs[1] = 54;
    tallySongs[2] = 54;
    tallySongs[3] = 55;
    v29 = 0.0f;
    title_InitMenuScene_4500A3();
    title_StartTallyMusic_4579A4();
    /* Quirk: the binary pushes &title_SceneContext_64A5A8 to this
     * argument-less call (0x45707D). */
    title_SetupTallyMedalDisplay_457A21();
    v4 = rand();
    sprintf(buffer, "back%d", v4 % 7 + 1);
    title_Background_64A474 = backdrop_LoadFromJPEG_427070(buffer, 2, 64, 32, 0, game_ThreadIndex_704FF0);
    l1 = backdrop_GetLayer_42839E(title_Background_64A474);
    layers_Insert_43A665(layerPool_6493F0, l1, 0xA);
    l2 = backdrop_GetLayer_42839E(title_Background_64A474);
    layers_SetVisible_43A922(layerPool_6493F0, l2, 1);
    backdrop_SetPosition_4283A9(title_Background_64A474, -320, -240);
    title_SetupMissionStatusBanner_4583E4(mode);
    medals_LoadRequirements_43E0F0();
    v7 = title_RenderTallyStats_4586BE(scoreCtx, level, mode);
    v20 = v7;
    title_LoadMedalPalette_45807E(title_Medal_649404, v7);
    v36 = 1.0f;
    title_SetupMedalShadowLayers_4581AE(v20 == 0);
    title_FadeHighScoresEntries_459403(0.0f);
    /* assert(mode < NUM_TALLY_MODES) -- MODE_LT_NUM_TALLY_MODES_5F44D4 : 5414. */
    SongData_45D6C0 = audio_GetSongData_45D6C0(tallySongs[mode]);
    title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(0x1D, (uint16_t)tallySongs[mode],
                                                             SongData_45D6C0, 0);
    a1a = 0.0f;
    title_ScreenElapsed_64A978 = 0.0f;
    v32 = 0;
    t = 0.0f;
    v21 = 1.0f;
    v33 = 0.0f;
    v31 = 0.0f;
    v34 = 0;
    v22 = 0;
    while (1) {
        deltaTime = game_CalcDeltaTime_43D4FB();
        input_PollAll_586180();
        game_PollFrontendInput_43E424();
        title_ScreenElapsed_64A978 = deltaTime * 30.0f + title_ScreenElapsed_64A978;
        rand();
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        title_SceneContext_64A5A8.sceneRoot = 0;
        switch (v22) {
        case 0:
            if (v29 == 1.0f) {
                v9 = v33 + deltaTime;
                v33 = (float)v9;
                if (v9 > 1.0)
                    v33 = 1.0f;
                title_FadeLayer_64AA14->color.a = (uint8_t)(int)(v33 * 255.0f);
                if (v33 == 1.0f)
                    v22 = 1;
            }
            break;
        case 1:
            if ((input_GetButtonsPressed_43E4BE(playerIdx) & 0xD000) != 0 || v34)
                v22 = 2;
            break;
        case 2:
            v10 = a1a + deltaTime;
            a1a = (float)v10;
            if (v10 > 1.0)
                a1a = 1.0f;
            title_FadeHighScoresEntries_459403(a1a);
            title_FadeLayer_64AA14->color.a = (uint8_t)(int)((1.0f - a1a) * 255.0f);
            if (a1a == 1.0f) {
                layers_SetVisible_43A922(game_shadowPool_6493E0, title_FadeLayer_64AA14, 0);
                v22 = 3;
            }
            break;
        case 3:
            v31 = v31 + deltaTime;
            if (!v32 && v31 > 1.5f)
                v32 = (uint8_t)(mode == 0);
            if ((input_GetButtonsPressed_43E4BE(playerIdx) & 0xD000) != 0) {
                if (title_TallyScroller_64A960)
                    queue_RequestStop_43EC20(title_TallyScroller_64A960);
                snd_KeyOnPageLocked_58EE59(68, 110, 0x40);
                snd_PageSetVolumeLocked_594EE1(0, 0x6D6, title_MusicVoice_64A47C, 1);
                glide_sub_573D40();
                v22 = 5;
            }
            title_FadeHighScoresEntries_459403(a1a);
            break;
        case 5:
            v11 = deltaTime / 2.0 + t;
            t = (float)v11;
            if (v11 > 1.0) {
                t = 1.0f;
                v37 = 1;
            }
            title_IrisLayer_6493F4->xScale = math_SmoothStep_43D9C4(t) * 5.0f;
            title_IrisLayer_6493F4->yScale = math_SmoothStep_43D9C4(t) * 5.0f;
            title_IrisLayer_6493F4->left = -128.0f * title_IrisLayer_6493F4->xScale;
            title_IrisLayer_6493F4->top = -128.0f * title_IrisLayer_6493F4->yScale;
            layers_SetVisible_43A922(game_shadowPool_6493E0, title_IrisLayer_6493F4, 1);
            break;
        default:
            break;
        }
        if (!snd_IsPageHandleValid_59471A(title_MusicVoice_64A47C)) {
            v12 = v21 - deltaTime;
            v21 = (float)v12;
            if (v12 < 0.0) {
                v13 = audio_GetSongData_45D6C0(28);
                title_MusicVoice_64A47C = snd_StartSongPageLocked_597258(0xC, 0x1C, v13, 0);
                v34 = 1;
            }
        }
        if (title_TallyScroller_64A960
            && queue_Tick_43EA9E(title_TallyScroller_64A960, deltaTime) == 1) {
            snd_PageSetVolumeLocked_594EE1(0x78, 0x1F4, title_MusicVoice_64A47C, 0);
            title_TallyScroller_64A960 = 0;
        }
        if (v36 <= 0.0f) {
            v15 = v29 - deltaTime;
            v29 = (float)v15;
            if (v15 < 0.0)
                v29 = 0.0f;
        } else {
            v14 = deltaTime / 2.0 + v29;
            v29 = (float)v14;
            if (v14 > 1.0)
                v29 = 1.0f;
        }
        if (v20) {
            scale = math_SmoothStep_43D9C4(v29);
            title_RenderVictoryMedal_457CFE(&title_SceneContext_64A5A8, scale, title_ScreenElapsed_64A978, 0.0f);
            title_StepMedalShadowLayer_4582DB(scale, 0);
        } else {
            alpha = math_SmoothStep_43D9C4(v29);
            title_RenderRebelLogoTally_4576E9(&title_SceneContext_64A5A8, alpha, title_ScreenElapsed_64A978);
            title_StepMedalShadowLayer_4582DB(alpha, 1);
        }
        sceneRoot = (struct hal_scene_node **)title_SceneContext_64A5A8.sceneRoot;
        title_SceneContext_64A5A8.sceneRoot = 0;
        title_SceneContext_64A5A8.overlayPass0 = layers_BuildRenderList_43AA6F(layerPool_6493F0);
        title_SceneContext_64A5A8.overlayPass1 = 0;
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_FlushPass_56E330();
        title_SceneContext_64A5A8.overlayPass1 = layers_BuildRenderList_43AA6F(game_shadowPool_6493E0);
        title_SceneContext_64A5A8.overlayPass0 = 0;
        title_SceneContext_64A5A8.sceneRoot = (struct hal_scene_node *)sceneRoot;
        hal_BuildViewportCommands_56D110(&title_SceneContext_64A5A8);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
        /* 0x457690: the exit flag is the low byte of [ebp-4]. */
        if (v37 == 1)
            break;
        game_PollScreenshotKey_475037();
    }
    hal_WaitForIdle_56E7C0();
    title_CleanupScreen_45032D(1);
    snd_StopAll_592E45();
    do
        mixerIdle = snd_PollMixer_593788();
    while (!mixerIdle);
}

/* ------------------------------------------------------------------ */
/*  title_LoadMedalPalette_45807E (0x45807E)                           */
/* ------------------------------------------------------------------ */

/** @brief Configure the medal-display palette globals for the given medal tier.
 *  Original: title.c */
void title_LoadMedalPalette_45807E(struct object_simple_instance *unused, uint8_t medalType)
{
    (void)unused;
    switch (medalType)
    {
        case 0u:
            /* 0x5F2D84 / 0x5F2DDC == the NoMedal nodes' colour triples. */
            title_NoMedalLights_5F2D60[0].colorR = 0.20769233f;
            title_NoMedalLights_5F2D60[0].colorG = 0.2f;
            title_NoMedalLights_5F2D60[0].colorB = 0.1923077f;
            title_NoMedalLights_5F2D60[1].colorR = 1.4f;
            title_NoMedalLights_5F2D60[1].colorG = 1.344f;
            title_NoMedalLights_5F2D60[1].colorB = 1.316f;
            break;
        case 1u:
            /* 0x5F2E3C / 0x5F2E94 == the Victory nodes' colour triples. */
            title_VictoryLights_5F2E18[0].colorR = 0.1f;
            title_VictoryLights_5F2E18[0].colorG = 0.078000002f;
            title_VictoryLights_5F2E18[0].colorB = 0.078000002f;
            title_VictoryLights_5F2E18[1].colorR = 1.17f;
            title_VictoryLights_5F2E18[1].colorG = 0.69999999f;
            title_VictoryLights_5F2E18[1].colorB = 0.49000001f;
            break;
        case 2u:
            title_VictoryLights_5F2E18[0].colorR = 0.1f;
            title_VictoryLights_5F2E18[0].colorG = 0.1f;
            title_VictoryLights_5F2E18[0].colorB = 0.1f;
            title_VictoryLights_5F2E18[1].colorR = 1.4f;
            title_VictoryLights_5F2E18[1].colorG = 1.4f;
            title_VictoryLights_5F2E18[1].colorB = 1.4f;
            break;
        case 3u:
            title_VictoryLights_5F2E18[0].colorR = 0.0f;
            title_VictoryLights_5F2E18[0].colorG = 0.0f;
            title_VictoryLights_5F2E18[0].colorB = 0.0f;
            title_VictoryLights_5F2E18[1].colorR = 1.7f;
            title_VictoryLights_5F2E18[1].colorG = 1.1900001f;
            title_VictoryLights_5F2E18[1].colorB = 0.0f;
            break;
        default:
            return;
    }
}

/* ------------------------------------------------------------------ */
/*  title_SetupMedalShadowLayers_4581AE (0x4581AE)                     */
/* ------------------------------------------------------------------ */

/** @brief Build the 2-layer drop-shadow stack behind the tally medal.
 *  Original: title.c */
void title_SetupMedalShadowLayers_4581AE(char useRebelShadow)
{
    struct backdrop *b1;
    struct backdrop *b2;

    if (useRebelShadow)
        b1 = backdrop_CreateFromNative_427CBC(REBEL_SH_5F4674, 64, 64, 1);
    else
        b1 = backdrop_CreateFromNative_427CBC(MEDAL_SH_5F4680, 64, 64, 1);
    title_PopupBackdrop_6497F4 = b1;
    title_MedalShadowLayer_6497A0 = backdrop_GetLayer_42839E(b1);
    title_MedalShadowLayer_6497A0->properties |= 0x8C00003u;
    title_MedalShadowLayer_6497A0->color.r = 10;
    title_MedalShadowLayer_6497A0->color.g = 0;
    title_MedalShadowLayer_6497A0->color.b = 0;
    title_MedalShadowLayer_6497A0->color.a = useRebelShadow != 0 ? (uint8_t)-1 : (uint8_t)-56;
    layers_Insert_43A665(layerPool_6493F0, title_MedalShadowLayer_6497A0, 0xFu);
    b2 = backdrop_CreateFromNative_427CBC(MEDAL_SH_5F468C, 64, 64, 1);
    title_IrisLayer_6493F4 = backdrop_GetLayer_42839E(b2);
    title_IrisLayer_6493F4->properties |= 0x2400003u;
    title_IrisLayer_6493F4->color.r = 0;
    title_IrisLayer_6493F4->color.g = 0;
    title_IrisLayer_6493F4->color.b = 0;
    title_IrisLayer_6493F4->color.a = (uint8_t)-1;
    layers_Insert_43A665(game_shadowPool_6493E0, title_IrisLayer_6493F4, 0xFu);
}

/* ------------------------------------------------------------------ */
/*  title_StepMedalShadowLayer_4582DB (0x4582DB)                       */
/* ------------------------------------------------------------------ */

/** @brief Per-frame scaler + visibility driver for the medal foreground shadow layer
 *  (title_MedalShadowLayer_6497A0).
 *  Original: title.c */
void title_StepMedalShadowLayer_4582DB(float t, char highQuality)
{
    int16_t v2;
    int16_t v3;
    float v4;
    float v5;

    if (t > 0.050000001f)
    {
        if (highQuality)
            v5 = 1.075f;
        else
            v5 = 1.0f;
        title_MedalShadowLayer_6497A0->xScale = t * 1.675f * 512.0f / 640.0f * v5;
        if (highQuality)
            v4 = 1.075f;
        else
            v4 = 1.0f;
        title_MedalShadowLayer_6497A0->yScale = t * 1.675f * v4;
        v3 = (int16_t)(int32_t)(-128.0 * title_MedalShadowLayer_6497A0->yScale + 18.0);
        v2 = (int16_t)(int32_t)(-128.0 * title_MedalShadowLayer_6497A0->xScale + 14.0);
        backdrop_SetPosition_4283A9(title_PopupBackdrop_6497F4, v2, v3);
    }
    layers_SetVisible_43A922(layerPool_6493F0, title_MedalShadowLayer_6497A0, t > 0.050000001f);
}
