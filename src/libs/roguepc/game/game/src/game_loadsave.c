/**
 * @file game_loadsave.c
 * @brief Player-profile + save-slot subsystem (LOAD_SAVE.C).
 *
 * Profile init, save-slot pack/unpack/write/clear, and free-slot-id search.
 * Owns the active-profile name buffer + the scratch save slot. The save-slot
 * storage + high-score table live in game_SavedSettings_6477F0.
 *
 * Original source file: LOAD_SAVE.C (binary, RoguePC tree).
 */

#include "gsys/log.h"         /* gsys_ReportFatalAssert (original _assert; returns on Ignore) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "game/settings.h"      /* game_save_slot, game_saved_settings,
                                   game_SavedSettings_6477F0, loadsave_Flags_70423C */
#include "game/level_state.h"   /* game_LevelState_704220, GAME_LV_MOS_EISLEY */
#include "game/state.h"         /* game_CheatFlags_704248 */
#include "insane/services.h"    /* insane_Game_708638 (QueryConfig_4DCA88) */
#include "game/config.h"        /* game_SetConfig_4DCF42, GAMECFG_* */

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Externs -- game-state globals owned elsewhere (resolve at app link) */
/* ------------------------------------------------------------------ */

/* game_ProfileLoaded_704961, game_PlayerLives_704940, title_medalCounts_70494C, game_HighestLevelUnlocked_70495F, loadsave_PilotRank_704941, loadsave_UnlockFlagsAtLevelStart_704948, title_CampaignMedalTierReached_704965, loadsave_ProfileId_704964: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */

/* game_SetConfig_4DCF42 (game_module.c): game/config.h. */


/* Profile / progress globals relocated here from title.lib (title_globals.c):
 * the dev exe does not link title.lib, so these .data/.bss owners must live in a
 * linked lib. InitProfile seeds them at startup. Original addresses in suffixes. */
/* Moved from title.lib (title_globals.c) for the same reason. */
char    game_MessageBuf_647C50[256];

/* CHEATF_ALL_POWERUPS: enum game_cheat_mask (game/cheats.h). */

/* ------------------------------------------------------------------ */
/*  Owned globals                                                       */
/* ------------------------------------------------------------------ */

/** @brief Scratch save slot assembled by SaveProfile. Original @ 0x647C08. */
struct game_save_slot loadsave_saveSlot_647C08;

/* loadsave_PlayerName_704227, loadsave_ActiveSlot_704224 and
 * game_PlayerHighScoreRank_704254 are fields of game_LevelState_704220. */

/** @brief Disk-slot marker id assigned to the active profile. Original @ 0x704964. */

/* Assertion message / file-name string constants (.rdata). Content is blank in
 * the decompiler export; the text is read from the shipped EXE's string table. */
char LOAD_SAVE_C_5F0D64[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\load_save.c";
char STRLEN_PLAYER_NAME_LT__MAX_PLAYERNAME_5F0D98[] = "strlen(player_name) <= MAX_PLAYERNAME";
char LOAD_SAVE_C_5F0DC8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\load_save.c";
char SLOT_ID_LT_MAX_SAVE_SLOT_5F0DFC[] = "slot_id < MAX_SAVE_SLOT";
char LOAD_SAVE_C_5F0E14[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\load_save.c";
char SLOT_ID_LT_MAX_SAVE_SLOT_5F0E48[] = "slot_id < MAX_SAVE_SLOT";
char LOAD_SAVE_C_5F0E60[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\load_save.c";
char SLOT_ID_LT_MAX_SAVE_SLOT_5F0E94[] = "slot_id < MAX_SAVE_SLOT";
char LOAD_SAVE_C_5F0EAC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\load_save.c";
char SLOT_ID_NEQ_0_AND_SLOT_ID_NEQ_255_5F0EE0[] = "slot_id != 0 && slot_id != 255";

/** @brief Default high-score player names. Original @ 0x5F0CA0. */
char *game_DefaultPlayerNames_5F0CA0[10] = {
    "BREETOI TUASTO", "AMVI SALIOV", "TMAESE ENGLAK", "FLOR SAAAR", "HELGOR SMILT",
    "MICOS DIELON", "MARTIAM SSUMPSI", "KOVAN GRINNDX", "MURKO HU HUTT-SAN", "LUKE SKYWALKER"
};

/* Forward decls for intra-module calls. */
void __cdecl loadsave_InitProfile_43AD75(char *playerName, uint8_t slotIndex);
void loadsave_ResetPlayerLives_43AE82(void);
struct game_save_slot *__cdecl loadsave_SaveProfile_43B062(uint8_t slotIndex);
void __cdecl loadsave_WriteSaveSlot_43B1C3(struct game_save_slot *source, uint8_t slotIndex);
void __cdecl loadsave_UnpackMedals_43B2F2(struct game_save_slot *slot, uint8_t *medalCounts);
void __cdecl loadsave_PackMedals_43B355(struct game_save_slot *slot, const uint8_t *medalCounts);
uint8_t loadsave_FindFreeSlotId_43B4A7(void);

/** @brief Initialize a player profile: name, fresh state, mode, default slot.
 *  Original: LOAD_SAVE.C */
void __cdecl loadsave_InitProfile_43AD75(char *playerName, uint8_t slotIndex)
{
    int i;

    loadsave_ResetPlayerLives_43AE82();
    for (i = 0; !i; i = 1) {
        loadsave_PilotRank_704941 = 0;
        strcpy(loadsave_PlayerName_704227, playerName);
        if (strlen(playerName) > 20)
            _assert(STRLEN_PLAYER_NAME_LT__MAX_PLAYERNAME_5F0D98, LOAD_SAVE_C_5F0D64, 241);
        loadsave_Flags_70423C[0] &= 0xFF0003FF;
    }
    game_HighestLevelUnlocked_70495F = 0;
    memset(title_medalCounts_70494C, 0, 0x13u);
    game_LevelState_704220.currentLevel = GAME_LV_MOS_EISLEY;
    loadsave_ActiveSlot_704224 = slotIndex;
    game_ProfileLoaded_704961 = 1;
    if ((game_CheatFlags_704248[0] & CHEATF_ALL_POWERUPS) != 0)
        loadsave_Flags_70423C[0] |= 0x3FC00u;
    loadsave_ProfileId_704964 = loadsave_FindFreeSlotId_43B4A7();
    loadsave_SaveProfile_43B062(slotIndex);
}

/** @brief Reset the per-profile runtime state (player lives -> 3).
 *  Original: LOAD_SAVE.C */
void loadsave_ResetPlayerLives_43AE82(void)
{
    char i;

    for (i = 0; !i; i = 1)
        game_PlayerLives_704940[0] = 3;
}

/** @brief Load an existing save profile from slot @p slotIndex and make it the active game session. */
void __cdecl loadsave_LoadProfile_43AEB8(uint8_t slotIndex)
{
    int                    i;
    uint8_t                src[20];
    struct game_save_slot *gameSaveSlot;
    unsigned int           v4;

    loadsave_ResetPlayerLives_43AE82();
    gameSaveSlot = &game_SavedSettings_6477F0.saveSlots[slotIndex];
    for (i = 0; !i; i = 1) {
        loadsave_PilotRank_704941 = (char)gameSaveSlot->rankIndex;
        strcpy(loadsave_PlayerName_704227, gameSaveSlot->name);
        v4 = (gameSaveSlot->unlockFlags & 0xFFFC00) | (loadsave_Flags_70423C[0] & 0xFF0003FF);
        loadsave_Flags_70423C[0] = v4;
    }
    game_HighestLevelUnlocked_70495F      = (char)gameSaveSlot->level;
    game_LevelState_704220.currentLevel   = gameSaveSlot->level;
    loadsave_ProfileId_704964     = gameSaveSlot->marker;
    loadsave_ActiveSlot_704224           = (char)slotIndex;
    loadsave_UnpackMedals_43B2F2(gameSaveSlot, src);
    memcpy(title_medalCounts_70494C, src, 0x13u);
    game_ProfileLoaded_704961 = 1;
    if ((game_CheatFlags_704248[0] & CHEATF_ALL_POWERUPS) != 0)
        loadsave_Flags_70423C[0] |= 0x3FC00u;
    if (game_SavedSettings_6477F0.currentSlot != slotIndex) {
        game_SavedSettings_6477F0.currentSlot = slotIndex;
        loadsave_Stub_43B47D();
    }
}

/** @brief Assemble the scratch save slot from current profile state, timestamp it, and write it to the
 *  active slot.
 *  Original: LOAD_SAVE.C */
struct game_save_slot *__cdecl loadsave_SaveProfile_43B062(uint8_t slotIndex)
{
    CHAR       DateStr[20];
    CHAR       TimeStr[20];
    SYSTEMTIME SystemTime;

    strcpy(loadsave_saveSlot_647C08.name, loadsave_PlayerName_704227);
    loadsave_saveSlot_647C08.rankIndex    = loadsave_PilotRank_704941;
    loadsave_saveSlot_647C08.level       = game_HighestLevelUnlocked_70495F;
    loadsave_saveSlot_647C08.unlockFlags = loadsave_Flags_70423C[0] & 0xFFFC00;
    loadsave_saveSlot_647C08.marker      = loadsave_ProfileId_704964;
    loadsave_PackMedals_43B355(&loadsave_saveSlot_647C08, title_medalCounts_70494C);
    GetLocalTime(&SystemTime);
    GetTimeFormatA(0x400u, 0x80000000, &SystemTime, 0, TimeStr, 20);
    GetDateFormatA(0x400u, 1u, &SystemTime, 0, DateStr, 20);
    sprintf(loadsave_saveSlot_647C08.timestamp, "%s  %s", DateStr, TimeStr);
    loadsave_WriteSaveSlot_43B1C3(&loadsave_saveSlot_647C08, slotIndex);
    return &loadsave_saveSlot_647C08;
}

/** @brief Bitmask of used save slots. */
uint8_t loadsave_GetSlotUsedMask_43B131(void)
{
    return (uint8_t)game_SavedSettings_6477F0.savedSlotMask;
}

/** @brief Index of the last-written save slot. */
uint8_t loadsave_GetLastSlotIndex_43B13B(void)
{
    return (uint8_t)game_SavedSettings_6477F0.currentSlot;
}

/** @brief Write a save slot into the saved-settings array + trigger the config save pipeline.
 *  Original: LOAD_SAVE.C */
void __cdecl loadsave_WriteSaveSlot_43B1C3(struct game_save_slot *source, uint8_t slotIndex)
{
    if (slotIndex >= 0xBu)
        _assert(SLOT_ID_LT_MAX_SAVE_SLOT_5F0E48, LOAD_SAVE_C_5F0E14, 495);
    if (source->level > 0x10u)
        source->level = 16;
    if (source != &game_SavedSettings_6477F0.saveSlots[slotIndex])
        memcpy(&game_SavedSettings_6477F0.saveSlots[slotIndex], source, 0x44u);
    game_SavedSettings_6477F0.savedSlotMask |= 1 << slotIndex;
    game_SavedSettings_6477F0.currentSlot = slotIndex;
    loadsave_Stub_43B47D();
    game_SetConfig_4DCF42(GAMECFG_PLAYER, GAMECFG_PLAYER_SAVE_SLOT, 0, 0, (void *)source);
    game_SetConfig_4DCF42(GAMECFG_SAVE_DATA, 0, 0, 0, (void *)0);
}

/** @brief Clear a save slot + mark it unused.
 *  Original: LOAD_SAVE.C */
void __cdecl loadsave_ClearSaveSlot_43B285(uint8_t slotIndex)
{
    if (slotIndex >= 0xBu)
        _assert(SLOT_ID_LT_MAX_SAVE_SLOT_5F0E94, LOAD_SAVE_C_5F0E60, 540);
    memset(&game_SavedSettings_6477F0.saveSlots[slotIndex], 0, 0x44u);
    game_SavedSettings_6477F0.savedSlotMask &= ~(1 << slotIndex);
    loadsave_Stub_43B47D();
}

/** @brief Unpack the 19 per-level medal tiers (2 bits each) from a slot's 5-byte medals field.
 *  Original: LOAD_SAVE.C */
void __cdecl loadsave_UnpackMedals_43B2F2(struct game_save_slot *slot, uint8_t *medalCounts)
{
    uint8_t i;

    for (i = 0; i < 0x13u; ++i)
        medalCounts[i] = (slot->medals[i / 4] >> (2 * (i & 3))) & 3;
}

/** @brief Pack the 19 per-level medal tiers (2 bits each) into a slot's 5-byte medals field.
 *  Original: LOAD_SAVE.C */
void __cdecl loadsave_PackMedals_43B355(struct game_save_slot *slot, const uint8_t *medalCounts)
{
    uint8_t i;
    uint8_t j;

    for (i = 0; i < 5u; ++i)
        slot->medals[i] = 0;
    for (j = 0; j < 0x13u; ++j)
        slot->medals[j / 4] |= (medalCounts[j] & 3) << (2 * (j & 3));
}

/** @brief First unused disk-slot id (1..254), checking the high-score markers.
 *  Original: LOAD_SAVE.C */
uint8_t loadsave_FindFreeSlotId_43B4A7(void)
{
    uint8_t j;
    uint8_t i;
    char    v3;

    for (i = 1; i != 255; ++i) {
        v3 = 0;
        for (j = 0; j < 0xAu; ++j) {
            if (game_SavedSettings_6477F0.highScores[j].marker == i) {
                v3 = 1;
                break;
            }
        }
        if (!v3)
            break;
    }
    if (!i || i == 255)
        _assert(SLOT_ID_NEQ_0_AND_SLOT_ID_NEQ_255_5F0EE0, LOAD_SAVE_C_5F0EAC, 896);
    return i;
}

struct game_save_slot *__cdecl loadsave_GetSaveSlot_43B145(uint8_t slotId)
{
    /* Binary at 0x43B145 pushes five arguments; the decompiler folds all but the
     * first away. The disassembly is:
     *     mov  eax, [ebp+8] / and eax, 0FFh / imul eax, 44h
     *     add  eax, 647804h        ; &game_SavedSettings_6477F0.saveSlots[slotId]
     *     push eax / push 0 / push 0 / push 6 / push 6
     *     mov  ecx, [708638h] / call [ecx+18h]
     * i.e. QueryConfig(6, 6, 0, 0, &saveSlots[slotId]) -- category 6 routes to
     * game_QueryPlayerData_4DAAA2(6, ...), whose query 6 memcpy's the active
     * player's on-disk profile payload (0x44 B) into the slot. This call IS the
     * disk -> saveSlots refill; it must not write to a scratch buffer. */
    insane_Game_708638->QueryConfig_4DCA88(
        GAMECFG_PLAYER, GAMECFG_PLAYER_SAVE_SLOT, 0, 0, (int *)&game_SavedSettings_6477F0.saveSlots[slotId]);
    if (slotId >= 0xBu) {
        _assert(SLOT_ID_LT_MAX_SAVE_SLOT_5F0DFC, LOAD_SAVE_C_5F0DC8, 461);
    }
    if (game_SavedSettings_6477F0.saveSlots[slotId].level > 0x10u) {
        game_SavedSettings_6477F0.saveSlots[slotId].level = 16;
    }
    return &game_SavedSettings_6477F0.saveSlots[slotId];
}

struct game_high_score *loadsave_GetHighScoreTable_43B49D(void)
{
    return game_SavedSettings_6477F0.highScores;
}

void loadsave_InitHighScoreDefaults_43B403(void)
{
    int i;

    for (i = 0; i < 10; ++i) {
        strcpy(game_SavedSettings_6477F0.highScores[i].name, game_DefaultPlayerNames_5F0CA0[i]);
        game_SavedSettings_6477F0.highScores[i].packedMedals = (uint16_t)(10 - i - 1);
        game_SavedSettings_6477F0.highScores[i].level = (uint8_t)(10 - i - 1);
    }
}
