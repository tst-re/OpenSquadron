#pragma once

/**
 * @file level_state.h
 * @brief The campaign / level-select runtime state (game_level_state) plus the
 *        per-run mission statistics record. The level state is stored in
 *        src/state.c of this library.
 *
 * The binary keeps a single packed @c game_level_state instance at 0x704220;
 * the frontend state machine (game_RunFrontend_43C230) threads its address
 * through every screen handler. game_LevelBaseCraft_5F8498 maps a level id to
 * its default craft variant.
 *
 * Original source files: game.c (struct + globals).
 */

#include <stddef.h>   /* offsetof */
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Campaign level identifier (1 byte). Original: game_level_id.
 */
enum game_level_id {
    GAME_LV_MOS_EISLEY         = 0x00,
    GAME_LV_BARKHESH           = 0x01,
    GAME_LV_NONNAH             = 0x02,
    GAME_LV_CORELLIA           = 0x03,
    GAME_LV_GERRARD_V          = 0x04,
    GAME_LV_JADE_MOON          = 0x05,
    GAME_LV_CONSTRUCTION_YARDS = 0x06,
    GAME_LV_KILE_II            = 0x07,
    GAME_LV_KESSEL_RESCUE      = 0x08,
    GAME_LV_KESSEL_PRISONS     = 0x09,
    GAME_LV_TALORAAN           = 0x0A,
    GAME_LV_FEST               = 0x0B,
    GAME_LV_CHANDRILA          = 0x0C,
    GAME_LV_SULLUST            = 0x0D,
    GAME_LV_SEERDON            = 0x0E,
    GAME_LV_CALAMARI           = 0x0F,
    GAME_LV_BEGGARS_CANYON     = 0x10,
    GAME_LV_DEATH_STAR         = 0x11,
    GAME_LV_HOTH               = 0x12,
    GAME_LV_LEC_LOGO           = 0x13,
};

/** @brief Language of the game's texts: the block of a text table that is shown. */
enum text_language
{
    TEXT_LANGUAGE_ENGLISH = 0,
    TEXT_LANGUAGE_GERMAN = 1,
    TEXT_LANGUAGE_FRENCH = 2,
    TEXT_LANGUAGE_ITALIAN = 3,
    TEXT_LANGUAGE_SPANISH = 4,
    TEXT_LANGUAGE_COUNT /**< Number of languages. */
};

#pragma pack(push, 1)
/**
 * @brief Campaign / level-select / player-settings block (packed, 0x40 bytes).
 *
 * One contiguous .bss block at 0x704220, cleared as a whole by
 * game_ResetGameState_43BDE8 (memset 0x40). game_RunFrontend_43C230 writes it
 * through a pointer; every other module reads the same bytes through the
 * absolute-address names aliased below.
 *
 * Original: game_level_state (typelib; instance @c game_LevelState_704220).
 */
struct game_level_state {
    uint8_t  currentLevel;        /**< +0x00 game_level_id. */
    uint8_t  playerCraftKind;     /**< +0x01 game_player_craft_kind. */
    uint8_t  selectedDifficulty;  /**< +0x02 */
    uint8_t  secondaryWeaponSel;  /**< +0x03 craft_secondary_weapon_type. */
    char     activeSlot;          /**< +0x04 save-slot mode. */
    uint8_t  controlPreset;       /**< +0x05 control preset index 0..3. */
    uint8_t languageId;           /**< +0x06 text_language. */
    char     playerName[21];      /**< +0x07 */
    uint32_t loadsaveFlags[1];    /**< +0x1C per-pad option / unlock bits. */
    uint32_t options;             /**< +0x20 */
    uint8_t  demoIndex;           /**< +0x24 */
    uint8_t  demoAdvanceCounter;  /**< +0x25 */
    uint8_t  inputLocked;         /**< +0x26 */
    uint8_t  pad_27;              /**< +0x27 */
    int32_t  cheatFlags[2];       /**< +0x28 */
    uint8_t  volumes[3];          /**< +0x30 music, sfx, speech (GAME_VOLUME_*). */
    char     expansionPak;        /**< +0x33 */
    uint8_t  highScoreRank[4];    /**< +0x34 */
    int32_t  koelschResource;     /**< +0x38 */
    uint8_t  field_3C;            /**< +0x3C written (cleared) only. */
    uint8_t  cutsceneType;        /**< +0x3D */
    uint8_t  field_3E;            /**< +0x3E */
    uint8_t  pad_3F;              /**< +0x3F */
};
#pragma pack(pop)
_Static_assert(sizeof(struct game_level_state) == 0x40, "game_level_state must be 0x40 bytes");
_Static_assert(offsetof(struct game_level_state, currentLevel)       == 0x00, "game_level_state.currentLevel");
_Static_assert(offsetof(struct game_level_state, playerCraftKind)    == 0x01, "game_level_state.playerCraftKind");
_Static_assert(offsetof(struct game_level_state, selectedDifficulty) == 0x02, "game_level_state.selectedDifficulty");
_Static_assert(offsetof(struct game_level_state, secondaryWeaponSel) == 0x03, "game_level_state.secondaryWeaponSel");
_Static_assert(offsetof(struct game_level_state, activeSlot)         == 0x04, "game_level_state.activeSlot");
_Static_assert(offsetof(struct game_level_state, controlPreset)      == 0x05, "game_level_state.controlPreset");
_Static_assert(offsetof(struct game_level_state, languageId)         == 0x06, "game_level_state.languageId");
_Static_assert(offsetof(struct game_level_state, playerName)         == 0x07, "game_level_state.playerName");
_Static_assert(offsetof(struct game_level_state, loadsaveFlags)      == 0x1C, "game_level_state.loadsaveFlags");
_Static_assert(offsetof(struct game_level_state, options)            == 0x20, "game_level_state.options");
_Static_assert(offsetof(struct game_level_state, demoIndex)          == 0x24, "game_level_state.demoIndex");
_Static_assert(offsetof(struct game_level_state, demoAdvanceCounter) == 0x25, "game_level_state.demoAdvanceCounter");
_Static_assert(offsetof(struct game_level_state, inputLocked)        == 0x26, "game_level_state.inputLocked");
_Static_assert(offsetof(struct game_level_state, cheatFlags)         == 0x28, "game_level_state.cheatFlags");
_Static_assert(offsetof(struct game_level_state, volumes)            == 0x30, "game_level_state.volumes");
_Static_assert(offsetof(struct game_level_state, expansionPak)       == 0x33, "game_level_state.expansionPak");
_Static_assert(offsetof(struct game_level_state, highScoreRank)      == 0x34, "game_level_state.highScoreRank");
_Static_assert(offsetof(struct game_level_state, koelschResource)    == 0x38, "game_level_state.koelschResource");
_Static_assert(offsetof(struct game_level_state, field_3C)           == 0x3C, "game_level_state.field_3C");
_Static_assert(offsetof(struct game_level_state, cutsceneType)       == 0x3D, "game_level_state.cutsceneType");
_Static_assert(offsetof(struct game_level_state, field_3E)           == 0x3E, "game_level_state.field_3E");

/**
 * @brief Per-run mission statistics (16 bytes). Original: mission_run_stats.
 *
 * game_RunFrontend hands @c mission_RunStats_7041D0 to the tally screen.
 * Field order matches the five tally rows and the five medal thresholds in
 * medal.info; title_CheckMedalRequirements_43E29F tests each with @c &lt;
 * against its requirement, so on every stat except completionTime a higher
 * value is better.
 */
struct mission_run_stats {
    int      completionTime;   /**< +0x00 seconds; the only stat where lower is better. */
    int      shotsFired;       /**< +0x04 accuracy numerator input. */
    int      shotsHit;         /**< +0x08 accuracy is derived, not stored. */
    uint16_t enemiesDestroyed; /**< +0x0C vs medal_requirement.enemiesDestroyed. */
    uint8_t  friendlySaves;    /**< +0x0E vs medal_requirement.friendlySaves. See note. */
    uint8_t  bonusesCollected; /**< +0x0F vs medal_requirement.bonusesCollected. */
};
_Static_assert(sizeof(struct mission_run_stats) == 16, "mission_run_stats must be 16 bytes");

/*
 * Note on friendlySaves and Beggar's Canyon (level 16).
 *
 * Every level's Finalize hook writes this slot through
 * mission_SetFriendlySaves_40B4FC as "starting count minus losses" --
 * game_Level0_Finalize passes 51 - losses against a gold requirement of 50,
 * game_Level1_Finalize passes 19 - losses against a gold requirement of 19.
 *
 * Level 16 instead writes a small 0..3 rank. That does not conflict: its
 * medal.info friendlySaves requirement is 0 for bronze, silver and gold
 * alike, so the "stat &lt; requirement" test can never fail there and this
 * slot does not gate its medal. Beggar's Canyon scores through a separate
 * path (the reader of the rank is not identified). The name describes the field's role on the other 19 levels.
 */

/** @brief Campaign / level-select runtime state. Original: 0x704220. */
extern struct game_level_state game_LevelState_704220;

/*
 * The names below are not standalone globals: each is a field of the one
 * 0x40-byte block at 0x704220. The binary reaches the same bytes both through
 * the frontend's game_level_state pointer (state->playerCraftKind) and through
 * absolute addresses (0x43C5B0 `mov byte ptr ds:704221h, 7`), and the reset
 * clears all of them with one memset. The struct owns the storage; these
 * names are aliases so every module reads and writes that one storage.
 */
#define game_PlayerCraftKind_704221           (game_LevelState_704220.playerCraftKind)
#define game_SelectedDifficulty_704222        (game_LevelState_704220.selectedDifficulty)
#define craft_SecondaryWeaponSelection_704223 (game_LevelState_704220.secondaryWeaponSel)
#define loadsave_ActiveSlot_704224            (game_LevelState_704220.activeSlot)
#define game_ControlPreset_704225             (game_LevelState_704220.controlPreset)
#define text_LanguageId_704226                (game_LevelState_704220.languageId)
#define loadsave_PlayerName_704227            (game_LevelState_704220.playerName)
#define loadsave_Flags_70423C                 (game_LevelState_704220.loadsaveFlags)
#define game_Options_704240                   (game_LevelState_704220.options)
#define game_DemoIndex_704244                 (game_LevelState_704220.demoIndex)
#define game_DemoAdvanceCounter_704245        (game_LevelState_704220.demoAdvanceCounter)
#define input_Locked_704246                   (game_LevelState_704220.inputLocked)
#define game_CheatFlags_704248                (game_LevelState_704220.cheatFlags)
#define game_Volumes_704250                   (game_LevelState_704220.volumes)
#define game_ExpansionPak_704253              (game_LevelState_704220.expansionPak)
#define game_PlayerHighScoreRank_704254       (game_LevelState_704220.highScoreRank)
#define addCraft_KoelschResource_704258       (game_LevelState_704220.koelschResource)

/**
 * @brief Player session / profile block (0x28 bytes).
 *
 * One contiguous .bss block at 0x704940, cleared as a whole by
 * game_ResetGameState_43BDE8 (memset 0x28) and otherwise reached only
 * through the absolute-address names aliased below: lives, pilot rank,
 * the secondary-weapon loadout, the menu entry state, the mission flag
 * bits, the unlock snapshot, the medal tiers and the frontend / profile
 * flags.
 *
 * Original: game_session_state (typelib; instance @c game_SessionState_704940).
 */
struct game_session_state {
    int8_t   playerLives[1];           /**< +0x00 one slot per player (1 on PC); signed. */
    uint8_t  pilotRank;                /**< +0x01 rank index 0..15. */
    uint8_t  secondaryWeaponType;      /**< +0x02 craft_secondary_weapon_type. */
    uint8_t  secondaryWeaponCount;     /**< +0x03 0xFF = craft has no secondary weapon. */
    uint8_t  menuEntryState;           /**< +0x04 frontend re-entry request. */
    uint8_t  secondaryFlagBits;        /**< +0x05 mission secondary-objective bits. */
    uint8_t  primaryFlagBits;          /**< +0x06 mission primary-objective bits. */
    uint8_t  levelObjectiveCount;      /**< +0x07 */
    uint32_t unlockFlagsAtLevelStart;  /**< +0x08 loadsave_Flags_70423C[0] & 0xFFFC00 at level start. */
    uint8_t  medalCounts[19];          /**< +0x0C per-level medal tier 0..3. */
    uint8_t  highestLevelUnlocked;     /**< +0x1F */
    uint8_t  firstBootPass;            /**< +0x20 */
    uint8_t  profileLoaded;            /**< +0x21 */
    uint8_t  frontendReentry;          /**< +0x22 */
    uint8_t  frontendReentryAux;       /**< +0x23 cleared together with frontendReentry; never read. */
    uint8_t  profileId;                /**< +0x24 save-slot marker of the active profile. */
    uint8_t  campaignMedalTierReached; /**< +0x25 */
    uint8_t  pad_26[2];                /**< +0x26 */
};
_Static_assert(sizeof(struct game_session_state) == 0x28, "game_session_state must be 0x28 bytes");
_Static_assert(offsetof(struct game_session_state, pilotRank)                == 0x01, "game_session_state.pilotRank");
_Static_assert(offsetof(struct game_session_state, secondaryWeaponType)      == 0x02, "game_session_state.secondaryWeaponType");
_Static_assert(offsetof(struct game_session_state, menuEntryState)           == 0x04, "game_session_state.menuEntryState");
_Static_assert(offsetof(struct game_session_state, levelObjectiveCount)      == 0x07, "game_session_state.levelObjectiveCount");
_Static_assert(offsetof(struct game_session_state, unlockFlagsAtLevelStart)  == 0x08, "game_session_state.unlockFlagsAtLevelStart");
_Static_assert(offsetof(struct game_session_state, medalCounts)              == 0x0C, "game_session_state.medalCounts");
_Static_assert(offsetof(struct game_session_state, highestLevelUnlocked)     == 0x1F, "game_session_state.highestLevelUnlocked");
_Static_assert(offsetof(struct game_session_state, firstBootPass)            == 0x20, "game_session_state.firstBootPass");
_Static_assert(offsetof(struct game_session_state, frontendReentryAux)       == 0x23, "game_session_state.frontendReentryAux");
_Static_assert(offsetof(struct game_session_state, profileId)                == 0x24, "game_session_state.profileId");
_Static_assert(offsetof(struct game_session_state, campaignMedalTierReached) == 0x25, "game_session_state.campaignMedalTierReached");

/** @brief Player session / profile block. Original: 0x704940. */
extern struct game_session_state game_SessionState_704940;

/*
 * As with 0x704220: these names are fields of the one block at 0x704940,
 * not standalone globals. The struct owns the storage.
 */
#define game_PlayerLives_704940                 (game_SessionState_704940.playerLives)
#define loadsave_PilotRank_704941               (game_SessionState_704940.pilotRank)
#define craft_SecondaryWeaponType_704942        (game_SessionState_704940.secondaryWeaponType)
#define craft_SecondaryWeaponCount_704943       (game_SessionState_704940.secondaryWeaponCount)
#define game_MenuEntryState_704944              (game_SessionState_704940.menuEntryState)
#define mission_SecondaryFlagBits_704945        (game_SessionState_704940.secondaryFlagBits)
#define mission_PrimaryFlagBits_704946          (game_SessionState_704940.primaryFlagBits)
#define score_LevelObjectiveCount_704947        (game_SessionState_704940.levelObjectiveCount)
#define loadsave_UnlockFlagsAtLevelStart_704948 (game_SessionState_704940.unlockFlagsAtLevelStart)
#define title_medalCounts_70494C                (game_SessionState_704940.medalCounts)
#define game_HighestLevelUnlocked_70495F        (game_SessionState_704940.highestLevelUnlocked)
#define game_FirstBootPass_704960               (game_SessionState_704940.firstBootPass)
#define game_ProfileLoaded_704961               (game_SessionState_704940.profileLoaded)
#define game_FrontendReentry_704962             (game_SessionState_704940.frontendReentry)
#define game_FrontendReentryAux_704963          (game_SessionState_704940.frontendReentryAux)
#define loadsave_ProfileId_704964               (game_SessionState_704940.profileId)
#define title_CampaignMedalTierReached_704965   (game_SessionState_704940.campaignMedalTierReached)

/** @brief Per-run mission statistics. Original: 0x7041D0. */
extern struct mission_run_stats mission_RunStats_7041D0;

/** @brief Level id -> default craft variant. Original: game_LevelBaseCraft (0x5F8498). */
extern int game_LevelBaseCraft_5F8498[19];

#ifdef __cplusplus
}
#endif
