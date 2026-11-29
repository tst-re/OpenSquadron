/**
 * @file game_settings.c
 * @brief The game_ part of the frontend load/save object: boot-time display
 *        init, frontend setup/cleanup markers, high-score entries, the
 *        options / volumes / cheat save + restore + reset cluster, cutscene-seen
 *        bits, the game-state reset, craft secondary ammo, unlock-flag restore
 *        and the attract-demo index.
 *
 * The loadsave_* functions of the same object file live in game_loadsave.c.
 *
 * NOTE on the LOBYTE bit-twiddles: the decompiler renders the binary's
 * "set/clear bit 0 of game_Options" as `LOBYTE(v) = options | 1` / `& 0xFE`
 * patterns. Those touch only the low byte, leaving the upper 3 bytes intact, so
 * they are exactly `options |= 1` / `options &= ~1u` -- rendered here as the
 * equivalent masked ops (bit-for-bit identical).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\frontend\load_save.c
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>         /* memset / strcpy / _strupr */

#include "game/settings.h"
#include "game/cheats.h"    /* game_IsPersistentCheat_429642 */
#include "game/state.h"     /* game_CheatFlags_704248 */
#include "game/game.h"      /* glide_sub_573D40 */
#include "game/frontend.h"  /* game_FrontendFlag_647C90 / game_FrontendLastScreen_5F0C98 */
#include "game/menu.h"      /* game_MenuEntryState_704944 */
#include "game/game_mission_infra.h"
#include "game/level_state.h" /* game_LevelState_704220 + field aliases, mission_RunStats_7041D0 */
#include "hal/view.h"       /* hal_scene_view */
#include "hal/scene.h"      /* hal_BeginFrame_56A210 / hal_PresentFrame_56E7E0 */
#include "hal/state.h"      /* hal_SetClearColor_56EA70 */
struct hal_cache_ref;
#include "hal/command.h"    /* hal_BuildViewportCommands_56D110 / hal_EndCommandList_56E780 */
#include "input/device.h"   /* input_PollAll_586180 */
#include "snd/snd.h"        /* snd_SetVolume_593414 / snd_SetMute_593084 */
#include "speech/speech.h"  /* speech_SetUserVolume_48B3CC */

/* math.lib */
extern void __fastcall math_SetIdentity_568550(struct math_matrix4x3 *m);

/* Boot / cutscene latches cleared by game_InitDisplay_43AC40. */
extern unsigned char l3d_PrecacheModeFlag_7041E0;     /* 0x7041E0 (l3d_state.c, l3d.lib) */
extern uint8_t game_CutsceneActive_7041CF;            /* 0x7041CF */
extern uint8_t l3d_CutsceneExtrpFlag_704200;          /* 0x704200 */
extern uint8_t game_CorelliaMedalCutscene_70426C[20]; /* 0x70426C */

/* The 0x704940..0x704967 block cleared by game_ResetGameState_43BDE8. The
 * reimplementation homes it as separate globals across game / craft / mission /
 * score, so the binary's memset(0x704940, 0, 0x28) is one clear per global. */

/* ------------------------------------------------------------------ */
/*  Owned globals.                                                      */
/* ------------------------------------------------------------------ */

/** Original: game_SavedSettings (0x6477F0). Zero-init (.bss); game_InitDisplay
 *  memsets it before first use. sizeof must be 0x414 (the on-disk block size). */
struct game_saved_settings game_SavedSettings_6477F0;
_Static_assert(sizeof(struct game_saved_settings) == 0x414,
               "game_saved_settings must be 0x414 bytes");

/* game_Options_704240 / game_Volumes_704250 / game_ControlPreset_704225 /
 * loadsave_Flags_70423C / text_LanguageId_704226 are fields of
 * game_LevelState_704220 (game_state_block.c, aliases in game/level_state.h). */

/* game_ForceOption_64C724: forced-language option latched by text_Init from
 * LNGM.DAT (text.lib writes it via extern; game reads it). Original: 0x64C724. */
int      game_ForceOption_64C724;

/** Original: game_FrontendFlag (0x647C90). Written only (no reader in the PC binary). */
char game_FrontendFlag_647C90;

/** Original: game_FrontendLastScreen (0x5F0C98). .data initial value -1;
 *  written only (no reader in the PC binary). */
int  game_FrontendLastScreen_5F0C98 = -1;

/* ------------------------------------------------------------------ */
/*  Functions (address order).                                          */
/* ------------------------------------------------------------------ */

void game_InitDisplay_43AC40(void)
{
    struct hal_scene_view view;
    unsigned int          frame;

    memset(&view, 0, 0x5C);
    view.viewportWidth  = 320;   /* +0x10 viewport width */
    view.viewportHeight = 224;   /* +0x14 viewport height */
    view.centerX  = 160;
    view.centerY = 112;
    view.fov        = 45.0f;
    view.nearClip   = 0.5f;
    view.farClip    = 10.0f;
    math_SetIdentity_568550(&view.matrix);
    hal_SetClearColor_56EA70(0, 0, 0);
    for (frame = 0; frame < 0x20; ++frame) {
        input_PollAll_586180();
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        hal_BuildViewportCommands_56D110(&view);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
    }
    memset(&game_SavedSettings_6477F0, 0, 0x414);
    game_ResetGameState_43BDE8();
    l3d_PrecacheModeFlag_7041E0          = 0;
    game_CutsceneActive_7041CF           = 0;
    l3d_CutsceneExtrpFlag_704200         = 0;
    game_CorelliaMedalCutscene_70426C[0] = 0;
    game_FirstBootPass_704960            = 1;
    game_ProfileLoaded_704961            = 0;
    for (frame = 0; frame < 8; ++frame) {
        input_PollAll_586180();
        glide_sub_573D40();
        hal_BeginFrame_56A210();
        hal_BuildViewportCommands_56D110(&view);
        hal_EndCommandList_56E780();
        hal_PresentFrame_56E7E0();
    }
    input_Locked_704246 = !game_AlwaysTrue_43E41D(0);   /* always unlocked on PC */
    game_RestoreSettings_43B8FB();
}

void loadsave_Stub_43B47D(void)
{
    ;
}

void game_FrontendSetup_43B482(void)
{
    game_FrontendFlag_647C90 = 0;
}

void game_FrontendCleanup_43B48E(void)
{
    game_FrontendLastScreen_5F0C98 = -1;
}

int __cdecl game_GetHighScoreValue_43B820(uint8_t entryIndex)
{
    int sortKey;

    sortKey = 2
            * ((game_SavedSettings_6477F0.highScores[entryIndex].packedMedals & 0x1F)
               + 2 * (((int)game_SavedSettings_6477F0.highScores[entryIndex].packedMedals >> 5) & 0x1F)
               + 4 * (((int)game_SavedSettings_6477F0.highScores[entryIndex].packedMedals >> 10) & 0x1F));
    if (game_SavedSettings_6477F0.highScores[entryIndex].marker == loadsave_ProfileId_704964)
        ++sortKey;
    return sortKey;
}

void __cdecl game_SetHighScoreEntry_43B88D(uint8_t entryIndex, uint16_t packedMedals, uint8_t level)
{
    char *playerName;

    playerName = _strupr(loadsave_PlayerName_704227);
    strcpy(game_SavedSettings_6477F0.highScores[entryIndex].name, playerName);
    game_SavedSettings_6477F0.highScores[entryIndex].level  = level;
    game_SavedSettings_6477F0.highScores[entryIndex].packedMedals  = packedMedals;
    game_SavedSettings_6477F0.highScores[entryIndex].marker = loadsave_ProfileId_704964;
}

void game_RestoreSettings_43B8FB(void)
{
    char    player;
    uint8_t slot;

    game_Options_704240 = (uint32_t)game_SavedSettings_6477F0.options;
    for (player = 0; !player; player = 1)
        loadsave_Flags_70423C[0] = ((uint32_t)game_SavedSettings_6477F0.loadsaveFlags & 0x116u)
                                 | (loadsave_Flags_70423C[0] & 0xFFFFFEE9u);
    game_Volumes_704250[0] = game_SavedSettings_6477F0.volumes[0];
    game_Volumes_704250[1] = game_SavedSettings_6477F0.volumes[1];
    game_Volumes_704250[2] = game_SavedSettings_6477F0.volumes[2];
    game_ControlPreset_704225 = (uint8_t)game_SavedSettings_6477F0.controlPreset;
    text_LanguageId_704226    = (uint8_t)game_SavedSettings_6477F0.languageIndex;
    game_CheatFlags_704248[0] = 0;
    game_CheatFlags_704248[1] = 0;
    for (slot = 0; slot < 0x23u; ++slot) {
        if (((1 << (slot & 0x1F)) & game_SavedSettings_6477F0.persistentCheatFlags[(int)slot >> 5]) != 0
            && game_IsPersistentCheat_429642(slot)) {
            game_CheatFlags_704248[(int)slot >> 5] |= 1 << (slot & 0x1F);
        }
    }
    if (game_ExpansionPak_704253) {
        if (!game_SavedSettings_6477F0.expansionPakFlag) {
            /* pak present, saved flag 0: set option bit 0 and store it */
            game_Options_704240 |= 1u;
            game_SaveSettings_43BAA8();
        }
    } else {
        /* no pak: clear option bit 0; store it when the saved flag is 1 */
        game_Options_704240 &= 0xFFFFFFFEu;
        if (game_SavedSettings_6477F0.expansionPakFlag == 1)
            game_SaveSettings_43BAA8();
    }
}

void game_SaveSettings_43BAA8(void)
{
    uint8_t slot;

    game_SavedSettings_6477F0.options       = (int)game_Options_704240;
    game_SavedSettings_6477F0.loadsaveFlags = (int)(loadsave_Flags_70423C[0] & 0x116u);
    game_SavedSettings_6477F0.volumes[0]    = game_Volumes_704250[0];
    game_SavedSettings_6477F0.volumes[1]    = game_Volumes_704250[1];
    game_SavedSettings_6477F0.volumes[2]    = game_Volumes_704250[2];
    game_SavedSettings_6477F0.controlPreset = (char)game_ControlPreset_704225;
    game_SavedSettings_6477F0.languageIndex = (char)text_LanguageId_704226;
    game_SavedSettings_6477F0.persistentCheatFlags[0] = 0;
    game_SavedSettings_6477F0.persistentCheatFlags[1] = 0;
    for (slot = 0; slot < 0x23u; ++slot) {
        if (((1 << (slot & 0x1F)) & game_CheatFlags_704248[(int)slot >> 5]) != 0
            && game_IsPersistentCheat_429642(slot))
            game_SavedSettings_6477F0.persistentCheatFlags[(int)slot >> 5] |= 1 << (slot & 0x1F);
    }
    loadsave_Stub_43B47D();
}

void __cdecl game_ResetOptions_43BBBE(void)
{
    char player;

    for (player = 0; !player; player = 1)
        loadsave_Flags_70423C[0] = 0x337u;
    game_Options_704240 &= 0xFFFFFFFEu;   /* and al, 0FEh */
    if (game_ExpansionPak_704253)
        game_Options_704240 |= 1u;
}

void __cdecl game_ResetAudioDefaults_43BC1F(void)
{
    game_Volumes_704250[0] = 127u;
    game_Volumes_704250[1] = 127u;
    game_Volumes_704250[2] = 127u;
    /* clear 0x80 mute, 0x04 sfx mute, 0x08 speech mute; set 0x10 subtitles off
     * (all in the low byte, upper 3 bytes preserved) */
    game_Options_704240 = (game_Options_704240 & 0xFFFFFF73u) | 0x10u;
}

bool __cdecl game_HasSeenCutscene_43BC6F(uint8_t cutsceneId)
{
    return ((1 << (cutsceneId & 7)) & game_SavedSettings_6477F0.cutsceneSeenBits[cutsceneId / 8]) != 0;
}

void __cdecl game_MarkCutsceneSeen_43BCAA(uint8_t cutsceneId)
{
    if (!game_HasSeenCutscene_43BC6F(cutsceneId)) {
        game_SavedSettings_6477F0.cutsceneSeenBits[cutsceneId / 8] |= (uint8_t)(1 << (cutsceneId & 7));
        game_FrontendCleanup_43B48E();
        loadsave_Stub_43B47D();
    }
}

void game_InitAudio_43BD11(void)
{
    uint8_t sfxVolume;
    uint8_t speechVolume;

    sfxVolume    = game_Volumes_704250[1];
    speechVolume = game_Volumes_704250[2];
    game_Options_704240 &= 0xFFFFFFFDu;   /* and al, 0FDh (clear bit 1) */
    game_Options_704240 &= 0xFFFFFFF3u;   /* clear bits 2, 3 */
    if (!game_Volumes_704250[0])
        game_Options_704240 |= 2u;
    if (!game_Volumes_704250[1])
        game_Options_704240 |= 4u;
    if (!game_Volumes_704250[2])
        game_Options_704240 |= 8u;
    snd_SetVolume_593414(game_Volumes_704250[0], 0, 1, 0);   /* music -> CC ramp slot 0x15 */
    snd_SetVolume_593414(sfxVolume, 0, 0, 1);                /* sfx -> CC ramp slot 0x16 */
    speech_SetUserVolume_48B3CC(speechVolume);
    snd_SetMute_593084((char)(game_Options_704240 & 0x80));  /* 0x80 = global mute */
}

void __cdecl game_ResetGameState_43BDE8(void)
{
    /* 0x704220..0x70425F, also clears options, cheat flags, volumes and
     * game_ExpansionPak_704253 */
    memset(&game_LevelState_704220, 0, 0x40);

    /* 0x704940..0x704967: lives, pilot rank, secondary weapon, menu entry
     * state, mission flag bits, unlock snapshot, medal tiers, profile flags */
    memset(&game_SessionState_704940, 0, 0x28);

    memset(&mission_RunStats_7041D0, 0, 0x10);
    game_Options_704240 = 16;
    game_LevelState_704220.field_3C = 0;   /* byte store; already zero after the memset above */
    game_ResetOptions_43BBBE();            /* game_ExpansionPak_704253 is 0 here -> option bit 0 stays clear */
    game_ResetAudioDefaults_43BC1F();
}

void __cdecl game_ResetAllSettings_43BE3B(void)
{
    game_ResetGameState_43BDE8();
    game_ResetSavedSettings_43BE4F();
    game_SaveSettings_43BAA8();
}

void game_ResetSavedSettings_43BE4F(void)
{
    memset(&game_SavedSettings_6477F0, 0, 0x414u);
    loadsave_InitHighScoreDefaults_43B403();
    loadsave_Stub_43B47D();
}

uint8_t __cdecl game_GetCraftSecondaryCount_43BE72(uint8_t craftKind, uint8_t secondaryType)
{
    uint8_t count;

    count = 0;
    switch (craftKind) {
        case 0:   /* CRAFT_XWING */
            count = 6;
            if (secondaryType == 1)   /* SECWPN_ION_CANNON */
                count = 0xFF;
            break;
        case 1:   /* CRAFT_YWING */
            count = 20;
            break;
        case 2:   /* CRAFT_AWING */
            count = 8;
            break;
        case 3:   /* CRAFT_VWING */
            count = 6;
            break;
        case 4:   /* CRAFT_SNOWSPEEDER */
            count = 6;
            break;
        case 5:   /* CRAFT_FALCON */
            count = 15;
            break;
        case 6:   /* CRAFT_TIE */
            count = 8;
            break;
        case 7:   /* CRAFT_T16 */
            count = 0xFF;
            break;
        case 8:   /* CRAFT_KOELSCH */
            count = 10;
            break;
        default:
            return count;
    }
    return count;
}

void game_RestoreUnlockFlags_43BF1C(void)
{
    loadsave_Flags_70423C[0] = (loadsave_Flags_70423C[0] & 0xFF0003FFu)
                             | (loadsave_UnlockFlagsAtLevelStart_704948 & loadsave_Flags_70423C[0] & 0xFFFC00u);
}

void game_AdvanceDemoIndex_43C1D9(void)
{
    game_DemoIndex_704244 = (uint8_t)((game_DemoIndex_704244 + 1) % 6);
    if (game_DemoIndex_704244 == 5) {
        if (game_DemoAdvanceCounter_704245 >= 4u) {
            game_DemoAdvanceCounter_704245 = 0;
        } else {
            ++game_DemoAdvanceCounter_704245;
            game_DemoIndex_704244 = 0;   /* skip demo 5 on 4 of every 5 passes */
        }
    }
}
