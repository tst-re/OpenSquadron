/**
 * @file settings.h
 * @brief Game options / saved-settings block + the save/restore/reset cluster.
 *
 * Public surface of game_settings.c -- the cohesive "options + saved settings"
 * subsystem (load_save.c): the typed @c game_saved_settings on-disk block, the
 * options / volume / language globals it mirrors, and the functions that reset,
 * save and restore them.
 *
 * The options / volume / control-preset / language globals and the load/save
 * flags are fields of the 0x704220 block (game_LevelState_704220, aliases in
 * game/level_state.h).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\frontend\load_save.c
 * (game_settings.c); the player-profile globals and QueryConfig / SetConfig
 * at the end live in game_playerdata.c.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>  /* offsetof */
#include "game/level_state.h" /* game_Options_704240, loadsave_Flags_70423C, game_Volumes_704250, ... (fields of game_LevelState_704220) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Saved-settings block layout (game_saved_settings, 0x414 B packed). */
/* ------------------------------------------------------------------ */

#pragma pack(push, 1)

/** @brief One save-game slot record (68 B). Original: game_save_slot. */
struct game_save_slot {
    char     name[21];
    uint8_t  rankIndex;        /* pilot rank 0..15 */
    uint8_t  level;
    char     timestamp[32];
    uint8_t  medals[5];
    uint32_t unlockFlags;
    uint8_t  marker;
    uint8_t  pad_41[3];
};
_Static_assert(sizeof(struct game_save_slot) == 68, "game_save_slot must be 68 bytes");

/** @brief One player-profile record (0x64 B). Original: game_player_profile. */
struct game_player_profile {
    char                  name[20];      /* +0x00 */
    struct game_save_slot saveData;      /* +0x14 */
    int                   slotId;        /* +0x58 Player_NN file number */
    int                   sortOrder;     /* +0x5C list position stored in the file */
    uint8_t               loadedBackup;  /* +0x60 1 = loaded from the .bak file */
    uint8_t               pad_61[3];     /* +0x61 */
};
_Static_assert(sizeof(struct game_player_profile) == 100, "game_player_profile must be 100 bytes");
_Static_assert(offsetof(struct game_player_profile, saveData) == 0x14, "game_player_profile.saveData");
_Static_assert(offsetof(struct game_player_profile, slotId) == 0x58, "game_player_profile.slotId");
_Static_assert(offsetof(struct game_player_profile, sortOrder) == 0x5C, "game_player_profile.sortOrder");
_Static_assert(offsetof(struct game_player_profile, loadedBackup) == 0x60, "game_player_profile.loadedBackup");

/** @brief Per-mission medal-tier array (20 B). Original: game_mission_medals. */
struct game_mission_medals {
    uint8_t  tier[19];
    uint8_t  pad;
};
_Static_assert(sizeof(struct game_mission_medals) == 20, "game_mission_medals must be 20 bytes");

/** @brief One high-score table entry (26 B). Original: game_high_score. */
struct game_high_score {
    char     name[20];
    uint8_t  level;
    uint8_t  pad_15;
    uint16_t packedMedals;   /* three 5-bit medal counts at bits 0, 5, 10 */
    uint8_t  marker;
    uint8_t  pad_19;
};
_Static_assert(sizeof(struct game_high_score) == 26, "game_high_score must be 26 bytes");

/**
 * @brief Persisted settings + save-slots + high-scores block (0x414 B).
 *
 * Original: game_saved_settings (0x6477F0). The save/restore functions mirror
 * the scalar option fields (options = game_Options_704240, loadsaveFlags =
 * loadsave_Flags_70423C & 0x116, volumes = music, sfx, speech, controlPreset =
 * game_ControlPreset_704225, languageIndex = text_LanguageId_704226,
 * persistentCheatFlags = the persistent cheat bits). cutsceneSeenBits is
 * maintained by game_MarkCutsceneSeen_43BCAA; expansionPakFlag is only read
 * (game_RestoreSettings_43B8FB). saveSlots / highScores are the save-game
 * subsystem's storage.
 */
struct game_saved_settings {
    int                    options;              /* +0x000  game_Options_704240 copy */
    int                    loadsaveFlags;        /* +0x004  loadsave_Flags_70423C & 0x116 */
    int                    persistentCheatFlags[2]; /* +0x008  persistent game_CheatFlags_704248 bits */
    uint8_t                volumes[3];           /* +0x010  game_Volumes_704250 copy (music, sfx, speech) */
    char                   controlPreset;        /* +0x013  game_ControlPreset_704225 copy */
    struct game_save_slot  saveSlots[11];      /* +0x014 */
    uint8_t                savedSlotMask;      /* +0x300 */
    uint8_t                currentSlot;        /* +0x301 */
    struct game_high_score highScores[10];     /* +0x302 */
    uint8_t                pad_406;            /* +0x406 */
    uint8_t                cutsceneSeenBits[5];/* +0x407 */
    char                   languageIndex;      /* +0x40C */
    char                   expansionPakFlag;   /* +0x40D */
    char                   _tail[6];           /* +0x40E */
};

#pragma pack(pop)

/* ------------------------------------------------------------------ */
/*  Block + option / volume / language globals (game_settings.c).      */
/* ------------------------------------------------------------------ */

/** @brief Persisted settings block. Original: game_SavedSettings (0x6477F0). */
extern struct game_saved_settings game_SavedSettings_6477F0;

/* game_Options_704240 (+0x20) and loadsave_Flags_70423C (+0x1C) are fields of
 * game_LevelState_704220 -- aliases in game/level_state.h. */
/**
 * @brief Named bits of loadsave_Flags_70423C[slot]. The option bits are the
 *        ones toggled by the option menus (title_OptionTable_5F2AC0 and the
 *        pause menu; set = the menu's "on" text).
 */
enum loadsave_flags {
    LSF_RELATIVE_CONTROLS   = 0x1,      /* RELATIVE CONTROLS (clear: ABSOLUTE) */
    LSF_AUTO_LEVEL          = 0x2,      /* AUTO LEVEL */
    LSF_AUTO_ROLL           = 0x4,      /* AUTO ROLL */
    LSF_DISPLAYS            = 0x10,     /* DISPLAYS (HUD overlays) */
    LSF_COCKPIT             = 0x20,     /* COCKPIT (cockpit model in the cockpit view) */
    LSF_CROSSHAIRS          = 0x100,    /* CROSSHAIRS */
    LSF_BONUS_ALL_BRONZE    = 0x40000,
    LSF_BONUS_ALL_SILVER    = 0x80000,
    LSF_BONUS_ALL_GOLD      = 0x100000,
    LSF_CAMPAIGN_ALL_BRONZE = 0x200000,
    LSF_CAMPAIGN_ALL_SILVER = 0x400000,
    LSF_CAMPAIGN_ALL_GOLD   = 0x800000
};
/** @brief Index into game_Volumes_704250 (option texts 183 MUSIC VOLUME,
 *  184 SOUND FX VOLUME, 185 SPEECH VOLUME; [2] feeds speech_Startup_48AF00 and
 *  speech_SetUserVolume_48B3CC, [0] the MusyX music CC ramp). */
enum game_volume_index {
    GAME_VOLUME_MUSIC  = 0,
    GAME_VOLUME_SFX    = 1,
    GAME_VOLUME_SPEECH = 2
};
/* game_Volumes_704250 (+0x30, volumes 0..127 indexed by game_volume_index; the
 * title volume slider walks them as one byte array) and game_ControlPreset_704225
 * (+0x05) are fields of game_LevelState_704220 -- aliases in game/level_state.h. */
/** @brief Scratch buffer for the unlock / medal message text.
 *  Original: game_MessageBuf_647C50 (game_loadsave.c). */
extern char     game_MessageBuf_647C50[256];
/* game_PlayerHighScoreRank_704254 (+0x34, per-player rank reached in the
 * high-score table, 0 = none) is a field of game_LevelState_704220. */
/** @brief Campaign medal tier reached flag. */
/* text_LanguageId_704226 (+0x06) is a field of game_LevelState_704220. */

/* ------------------------------------------------------------------ */
/*  Functions (game_settings.c).                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Boot-time frontend init: blank frames, game-state reset, settings restore.
 */
void game_InitDisplay_43AC40(void);

/**
 * @brief Reset the control/display option flags (0x337) + sync option bit 0 with the Expansion Pak.
 */
void __cdecl game_ResetOptions_43BBBE(void);

/**
 * @brief Reset the volumes (127) and sound option bits to defaults.
 */
void __cdecl game_ResetAudioDefaults_43BC1F(void);

/**
 * @brief Reset the runtime game state (0x704220 / 0x704940 blocks, run stats) to boot defaults.
 *
 * Original: load_save.c
 */
void __cdecl game_ResetGameState_43BDE8(void);

/**
 * @brief Reset game state + saved settings to factory defaults and store them (unreferenced).
 */
void __cdecl game_ResetAllSettings_43BE3B(void);

/**
 * @brief Mirror the live options/volumes/cheats into the saved block + flush.
 *
 * Original: load_save.c
 */
void game_SaveSettings_43BAA8(void);

/**
 * @brief Restore options/volumes/language/cheats from the saved block.
 *
 * Original: load_save.c
 */
void game_RestoreSettings_43B8FB(void);

/**
 * @brief Apply user volumes + mute bits to the mixer.
 */
void game_InitAudio_43BD11(void);

/**
 * @brief Save-to-disk flush hook (empty in the shipped binary).
 */
void loadsave_Stub_43B47D(void);

/* loadsave_PlayerName_704227 (+0x07, max 20 chars + NUL) is a field of
 * game_LevelState_704220. */

/**
 * @brief High-score table (10 entries) inside the saved-settings block.
 */
struct game_high_score *loadsave_GetHighScoreTable_43B49D(void);
/**
 * @brief Fill the high-score table with the default names/scores.
 */
void loadsave_InitHighScoreDefaults_43B403(void);

/* ------------------------------------------------------------------ */
/*  Player-profile / config-query cluster (game_playerdata.c).          */
/* ------------------------------------------------------------------ */

/** @brief Loaded player-profile table (11 slots). Original: game_PlayerProfiles (0x703970). */
extern struct game_player_profile game_PlayerProfiles_703970[11];
/** @brief Loaded profile count. Original: game_PlayerCount (0x703968, init -1). */
extern int  game_PlayerCount_703968;
/** @brief Active profile index (low byte). Original: game_ActivePlayer (0x70396C, init -1). */
extern int  game_ActivePlayer_70396C;

/* game_QueryConfig_4DCA88 / game_SetConfig_4DCF42 and the factory control
 * tables are declared in game/config.h. */
/* The configuration object file's functions (game_QueryPlayerData_4DAAA2 ..
 * game_IsFastGlideSystem_4DBEA7) are declared in game/config.h. */

#ifdef __cplusplus
}
#endif

#include "game/config.h"   /* game_config_data, GAMECFG_* enums, game_config.c functions */
