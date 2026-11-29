#pragma once

/**
 * @file config.h
 * @brief The per-player configuration block (game_config_data), the
 *        GetGameData / SetGameData index enums and the public surface of the
 *        Fett configuration object file (game_config.c).
 *
 * The enums are the values behind the FCode constants CONTROL .. GET_DEFAULT,
 * the device / audio / video / general / player / control-misc / resolution /
 * PLAYER_DATA_* names that the menu scripts pass to GetGameData / SetGameData
 * (game_QueryConfig_4DCA88 / game_SetConfig_4DCF42).
 *
 * The header is self-contained (standard headers only) so modules that write
 * game_ConfigData_7035E0 can include it without the game_state dependencies.
 * It also declares GetGameData / SetGameData themselves, which live in the
 * GAME.app module-table object file (game_module.c).
 *
 * Original source file: the Fett configuration object file at 0x4D9F40
 * (source name unknown; RoguePC tree).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  GetGameData / SetGameData index enums.                              */
/* ------------------------------------------------------------------ */

/** @brief First GetGameData / SetGameData argument. Original: game_config_category. */
enum game_config_category {
    GAMECFG_CONTROL      = 0,   /**< inputBindings[device][keyFn] */
    GAMECFG_CONTROL_AXIS = 1,   /**< axisMap[device][axisFn] */
    GAMECFG_CONTROL_MISC = 2,   /**< controlMisc[device][field] */
    GAMECFG_VIDEO        = 3,   /**< video[field] */
    GAMECFG_AUDIO        = 4,   /**< audio[field] */
    GAMECFG_GENERAL      = 5,   /**< general[field] (6 = PASSCODE: cheat flags) */
    GAMECFG_PLAYER       = 6,   /**< player roster (game_QueryPlayerData / game_SetPlayerData) */
    GAMECFG_SAVE_DATA    = 7,   /**< SetGameData: save the active player */
    GAMECFG_LOAD_DATA    = 8,   /**< GetGameData: load the players */
    GAMECFG_GET_DEFAULT  = 9    /**< GetGameData: factory default of a category */
};

/** @brief Controller row of the CONTROL* categories. Original: game_config_controller. */
enum game_config_controller {
    GAMECFG_DEV_JOYSTICK   = 0,
    GAMECFG_DEV_MOUSE      = 1,
    GAMECFG_DEV_KEYBOARD_1 = 2,
    GAMECFG_DEV_KEYBOARD_2 = 3,
    GAMECFG_DEV_KEYBOARD_3 = 4,
    GAMECFG_CONTROL_MAX    = 5,
    GAMECFG_DEV_TRACKBALL  = 0xFF
};

/** @brief Index into game_config_data.audio. Original: game_config_audio. */
enum game_config_audio {
    GAMECFG_MUSIC_VOLUME        = 0,
    GAMECFG_EFFECTS_VOLUME      = 1,
    GAMECFG_VOICE_VOLUME        = 2,
    GAMECFG_D3D_SOUND_ENABLED   = 3,
    GAMECFG_HIRES_SOUND_ENABLED = 4,
    GAMECFG_AUDIO_MAX           = 5
};

/** @brief Index into game_config_data.video. Original: game_config_video. */
enum game_config_video {
    GAMECFG_RESOLUTION            = 0,   /**< game_config_resolution */
    GAMECFG_GAMMA_CORRECTION      = 1,   /**< -1 = gamma not supported */
    GAMECFG_BRIGHTNESS            = 2,
    GAMECFG_LOWRES_MODES_UNLOCKED = 3,   /**< mirror of cheat CHEATF_LOWRES_MODES */
    GAMECFG_VSYNC_ENABLED         = 4,
    GAMECFG_VIDEO_MAX             = 5
};

/** @brief Index into game_config_data.general. Original: game_config_general. */
enum game_config_general {
    GAMECFG_AUTO_LEVEL_ENABLED = 0,
    GAMECFG_AUTO_ROLL_ENABLED  = 1,
    GAMECFG_IMMORTAL_CROSSHAIR = 2,
    GAMECFG_OVERLAYS_ENABLED   = 3,
    GAMECFG_SUBTITLES_ENABLED  = 4,
    GAMECFG_GENERAL_MAX        = 5,
    GAMECFG_PASSCODE           = 6
};

/** @brief GAMECFG_PLAYER sub-operation. Original: game_config_player. */
enum game_config_player {
    GAMECFG_NUM_PLAYERS      = 0,
    GAMECFG_CUR_PLAYER       = 1,
    GAMECFG_PLAYER_DATA      = 2,
    GAMECFG_PLAYER_DELETE    = 3,
    GAMECFG_PLAYER_CREATE    = 4,
    GAMECFG_PLAYER_CLONE     = 5,
    GAMECFG_PLAYER_SAVE_SLOT = 6,   /**< no script constant: the active game_save_slot */
    GAMECFG_PLAYER_MAX       = 11
};

/** @brief Index into game_config_data.controlMisc[device]. Original: game_config_control_misc. */
enum game_config_control_misc {
    GAMECFG_MISC_ENABLED                = 0,
    GAMECFG_MISC_X_FLIP                 = 1,
    GAMECFG_MISC_Y_FLIP                 = 2,
    GAMECFG_MISC_Z_FLIP                 = 3,
    GAMECFG_MISC_SENSITIVITY            = 4,
    GAMECFG_MISC_FORCE_FEEDBACK_ENABLED = 5,
    GAMECFG_CONTROLLER_MISC_MAX         = 6
};

/** @brief GAMECFG_VIDEO / GAMECFG_RESOLUTION value (gfx_display_mode.modeIndex). Original: game_config_resolution. */
enum game_config_resolution {
    GAMECFG_RES_320X200   = 0,
    GAMECFG_RES_320X240   = 1,
    GAMECFG_RES_320X400   = 2,
    GAMECFG_RES_512X384   = 3,
    GAMECFG_RES_640X400   = 4,
    GAMECFG_RES_640X480   = 5,
    GAMECFG_RES_800X600   = 6,
    GAMECFG_RES_1024X768  = 7,
    GAMECFG_RES_1280X1024 = 8,
    GAMECFG_VIDEO_RES_MAX = 9
};

/** @brief GAMECFG_PLAYER_DATA field. Original: game_config_player_data. */
enum game_config_player_data {
    GAMECFG_PLAYER_DATA_NAME          = 0,
    GAMECFG_PLAYER_DATA_LEVEL         = 1,
    GAMECFG_PLAYER_DATA_RANK          = 2,
    GAMECFG_PLAYER_DATA_GOLD          = 3,
    GAMECFG_PLAYER_DATA_SILVER        = 4,
    GAMECFG_PLAYER_DATA_BRONZE        = 5,
    GAMECFG_PLAYER_DATA_LOADED_BACKUP = 6
};

/* ------------------------------------------------------------------ */
/*  game_config_data -- the per-player settings (0x388 B).              */
/* ------------------------------------------------------------------ */

/**
 * @brief Settings of the active player (904 bytes), stored at +0x60 of every
 *        Player_NN.sav file.
 *
 * The cheat-name slot layout matters for game_AddCheat_4DBD78 /
 * game_RemoveCheat_4DBE0F / game_GetCheatName_4DBCFF.
 *
 * Original: game_config_data (instance game_ConfigData_7035E0).
 */
struct game_config_data {
    int      audio[GAMECFG_AUDIO_MAX];        /**< +0x000 game_config_audio: music / effects / voice volume, D3D sound, hi-res sound */
    int      video[GAMECFG_VIDEO_MAX];        /**< +0x014 game_config_video */
    int      general[GAMECFG_GENERAL_MAX];    /**< +0x028 game_config_general */
    int      savedCheatFlags[2];              /**< +0x03C persisted game_CheatFlags_704248 bits */
    char     cheatNames[35][11];              /**< +0x044 code text per cheat slot (10 chars + NUL) */
    uint8_t  pad_1C5;                         /**< +0x1C5 */
    uint16_t inputBindings[GAMECFG_CONTROL_MAX][34];                      /**< +0x1C6 [device][keyFn] */
    uint16_t axisMap[GAMECFG_CONTROL_MAX][5];                             /**< +0x31A [device][axisFn] */
    uint16_t controlMisc[GAMECFG_CONTROL_MAX][GAMECFG_CONTROLLER_MISC_MAX]; /**< +0x34C [device][game_config_control_misc] */
};
_Static_assert(sizeof(struct game_config_data) == 904, "game_config_data must be 904 bytes");
_Static_assert(offsetof(struct game_config_data, cheatNames) == 0x44, "game_config_data.cheatNames");
_Static_assert(offsetof(struct game_config_data, inputBindings) == 0x1C6, "game_config_data.inputBindings");
_Static_assert(offsetof(struct game_config_data, axisMap) == 0x31A, "game_config_data.axisMap");
_Static_assert(offsetof(struct game_config_data, controlMisc) == 0x34C, "game_config_data.controlMisc");

/** @brief Settings of the active player. Original: game_ConfigData (0x7035E0). */
extern struct game_config_data game_ConfigData_7035E0;

/* ------------------------------------------------------------------ */
/*  Globals of the configuration object file.                           */
/* ------------------------------------------------------------------ */

/** @brief 1 = game_ConfigData_7035E0 equals the active player's .sav file,
 *  0 = it changed and game_SaveCurrentPlayer_4DB037 writes it. Original:
 *  game_ConfigSaved (0x602CCC, init 1). */
extern char game_ConfigSaved_602CCC;

/** @brief Factory audio settings {110, 127, 127, 0, 0}. Original: game_DefaultAudio (0x6034D8). */
extern int game_DefaultAudio_6034D8[6];
/** @brief Factory video settings {RES_640X480, gamma 13, brightness -1, 0, vsync 1}. Original: game_DefaultVideo (0x6034F0). */
extern int game_DefaultVideo_6034F0[6];
/** @brief Factory general settings {1, 1, 1, 1, 0}. Original: game_DefaultGeneral (0x603508). */
extern int game_DefaultGeneral_603508[6];

/** @brief KEYFN_* slot -> DIK code / mouse-button / joystick-button bitmask row. */
typedef uint16_t input_binding_table[34];

/** @brief Factory input bindings per controller row (joystick, mouse,
 *  keyboard 1..3, NULL). Original: game_DefaultInputBindings (0x603490). */
extern input_binding_table *game_DefaultInputBindings_603490[6];
/** @brief Factory axis maps per controller row (joystick, mouse, NULL x4). Original: game_DefaultAxisMap (0x6034A8). */
extern uint16_t *game_DefaultAxisMap_6034A8[6];
/** @brief Factory control-misc rows (joystick, mouse, NULL x4). Original: game_DefaultControlMisc (0x6034C0). */
extern uint16_t *game_DefaultControlMisc_6034C0[6];

/** @brief High-score file path ".\PlayerProfiles\highscores.dat". Original: game_HighScoreFilePath (0x602CE0). */
extern char *game_HighScoreFilePath_602CE0;

struct app_launch_config;
struct game_save_slot;

/** @brief Launch config edited by the options menu (display / sound / graphics
 *  fields written by game_OnConfigChanged_4DA20B). Original: game_MenuLaunchConfig (0x703580). */
extern struct app_launch_config game_MenuLaunchConfig_703580;

/* ------------------------------------------------------------------ */
/*  Functions (address order).                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Copy the display and graphics settings of one launch config into another.
 * @param dst Destination launch config.
 * @param src Source launch config, passed by value (0x4C bytes on the stack).
 * @details Copies src.display (the 10-byte app_display_settings: modeIndex, x/yResolution, colorDepth,
 *          fullscreen, vsync), the first dword of src.graphics (+0x2C: flags, antialias, pad -- copied
 *          as one 32-bit value) and src.graphics.forceFeedback (+0x30) into *dst. Nothing else of the
 *          0x4C-byte config is touched. game_RunFrontend uses it around FettMain_FruteLoop to move the
 *          settings chosen in the options menu between game_SettingsBackup_647C98 and
 *          game_MenuLaunchConfig_703580.
 */
void __cdecl game_CopyDisplaySettings_4DA1DB(struct app_launch_config *dst, struct app_launch_config src);
/**
 * @brief Push the active player's settings into the live game state.
 */
void __cdecl game_OnConfigChanged_4DA20B(void);
/**
 * @brief Reset the whole game_config_data block to the factory defaults.
 * @param playerIndex Pushed by both callers (-1 from game_LoadAllPlayers on a load failure, the
 *       previous active player from PLAYER_CREATE) but never read.
 * @details For every CONTROL / CONTROL_AXIS / CONTROL_MISC cell: QueryConfig(GET_DEFAULT, category,
 *          device, index) then SetConfig(category, device, index). Then GENERAL[0..4] from
 *          game_DefaultGeneral_603508 (SUBTITLES forced on when game_ForceOption_64C724 > 0),
 *          QueryConfig(GET_DEFAULT, GENERAL, PASSCODE) which clears game_CheatFlags_704248, VIDEO[0..4]
 *          from game_DefaultVideo_6034F0 and AUDIO[0..4] from game_DefaultAudio_6034D8. Every SetConfig
 *          re-runs game_OnConfigChanged. Finally gives the active player a free file slot id
 *          (game_AssignProfileSlotId).
 */
void __cdecl game_ResetToDefaults_4DA5BB(int playerIndex);
/**
 * @brief Give a player the lowest Player_NN.sav file number not used by any other player.
 * @param playerIndex Index into game_PlayerProfiles_703970.
 * @details Scans slot ids 0..10 and stores the first one no other loaded profile owns in
 *          game_PlayerProfiles_703970[playerIndex].slotId. Leaves it unchanged when all 11 are taken.
 */
void __cdecl game_AssignProfileSlotId_4DA7FC(int playerIndex);
/**
 * @brief Fett start-up: players, offered display modes, gamma, volumes, high scores.
 */
void __cdecl game_InitFettDefaults_4DA876(void);
/**
 * @brief Register the core and game FCode constant tables.
 */
void __cdecl game_RegisterScriptConstants_4DAA83(void);
/**
 * @brief GetGameData(PLAYER, ...) -- read player-roster data.
 * @param query GAMECFG_PLAYER sub-operation.
 * @param playerIndex Profile index (PLAYER_DATA only).
 * @param field GAMECFG_PLAYER_DATA_* (PLAYER_DATA only).
 * @param outValue Receives the value (a pointer for NAME, 0x44 bytes for query 6).
 */
void __cdecl game_QueryPlayerData_4DAAA2(enum game_config_player query, int playerIndex,
                                         enum game_config_player_data field, int *outValue);
/**
 * @brief Count the missions whose medal equals a tier.
 * @param saveSlot Save slot, by value (0x44 bytes).
 * @param medalTier 1 = bronze, 2 = silver, 3 = gold.
 * @return Number of matching missions (0..19).
 * @details Unpacks the save slot's packed medals into 19 per-mission tiers (loadsave_UnpackMedals) and
 *          counts those equal to medalTier.
 */
int __cdecl game_CountMedals_4DAC3A(struct game_save_slot saveSlot, uint8_t medalTier);
/**
 * @brief SetGameData(PLAYER, ...) -- change the player roster.
 * @param op GAMECFG_PLAYER sub-operation (NUM_PLAYERS is ignored).
 * @param playerIndex Profile index (PLAYER_DATA, PLAYER_CLONE source).
 * @param field GAMECFG_PLAYER_DATA_* (PLAYER_DATA).
 * @param value Player index (CUR_PLAYER), name string, or save-slot pointer (6).
 */
void __cdecl game_SetPlayerData_4DAC97(enum game_config_player op, int playerIndex,
                                       enum game_config_player_data field, char *value);
/**
 * @brief Copy one 100-byte player profile (and its saved config) to another index.
 * @param destIndex Destination profile index.
 * @param srcIndex Source profile index.
 * @param assignSlotId Non-zero: game_AssignProfileSlotId(destIndex) (clone); zero keeps the source file
 *       number (roster shift after delete).
 * @param name New name, or NULL to keep the source name.
 * @details Saves the current player, loads srcIndex as active player (game_LoadAllPlayers reloads its
 *          config), copies game_PlayerProfiles_703970[srcIndex] to [destIndex], makes destIndex active,
 *          optionally gives it a new file slot id, optionally renames it (profile name and save-slot
 *          name), clears game_ConfigSaved_602CCC and saves it -- the source config lands in the
 *          destination file. Then restores the previous active player and reloads.
 */
void __cdecl game_CopyPlayerProfile_4DAF0C(int destIndex, int srcIndex, char assignSlotId, char *name);
/**
 * @brief Delete a player's Player_NN.sav and its Backup Player_NN.bak file.
 * @param playerIndex Index into game_PlayerProfiles_703970.
 * @details NN is the profile's slotId; paths are formatted into game_DeletePathBuf_652F40.
 */
void __cdecl game_DeletePlayerProfile_4DAFD6(int playerIndex);
/**
 * @brief SetGameData(SAVE_DATA): write the active player's .sav file.
 */
void __cdecl game_SaveCurrentPlayer_4DB037(void);
/**
 * @brief Moves a file by copying it in 50-byte chunks, then deleting the source.
 * @param srcPath Source file; removed after the copy.
 * @param dstPath Destination file; truncated and rewritten.
 * @details Opens @p srcPath "rb" and @p dstPath "wb"; if either open fails nothing is copied (the
 *          source handle is closed when only the destination fails). The length comes from _filelength
 *          of the source as an unsigned count; while more than 50 bytes remain, 50 bytes go through
 *          game_BackupCopyBuffer_652ED0, then the remainder. Both files are closed and @p srcPath is
 *          removed. fread / fwrite results are ignored.
 */
void __cdecl game_BackupFile_4DB1DF(char *srcPath, char *dstPath);
/**
 * @brief Load the player list, or the active player's settings.
 */
void __cdecl game_LoadAllPlayers_4DB2DF(void);
/**
 * @brief Builds the disk-slot order of the loaded profiles from their sortOrder.
 * @param order Out: int[11] of disk slot numbers, -1 = unused.
 * @details Clears order[0..10] to -1. For each loaded profile p (0..count-1) the target position starts
 *          at p.sortOrder (+0x5C) and probes forward while it is below count and taken; if the probe
 *          ends at exactly 11 it restarts at sortOrder-1 and probes backward. The disk slot (p.slotId)
 *          is written at that position without a further check, so a sortOrder >= count lands on its
 *          own index and can overwrite an earlier profile with the same sortOrder. Finally the non -1
 *          entries are compacted to the front (vacated cells set back to -1 only when scanIndex >
 *          writeIndex after the copy).
 */
void __cdecl game_SortProfiles_4DB616(int *order);
/**
 * @brief Reads one Player_NN.sav / .bak settings file into a profile entry.
 * @param profileIndex Index into game_PlayerProfiles_703970 (not the disk slot).
 * @param fileName File path.
 * @return 0 on success, 1 on failure.
 * @details File layout (1000 bytes, little-endian, no checksum): see the file header. Each part is read
 *          with fread(ptr, 1, size); a zero return marks failure but the remaining reads still run, so
 *          a short file leaves partially overwritten data. A version mismatch skips the payload. On
 *          failure with a non-zero version word the "Nonexistant or Invalid RoguePC settings file" +
 *          "Found version %d.%d, expecting version 1.15" lines are logged; a missing or empty file logs
 *          nothing. On success "Found valid data ... Version %d.%d" is logged.
 */
char __cdecl game_LoadPlayer_4DB751(int profileIndex, char *fileName);
/**
 * @brief Writes one profile entry plus the current settings to a .sav file.
 * @param profileIndex Index into game_PlayerProfiles_703970; also the new sortOrder.
 * @param fileName Output path (opened "wb").
 * @return 0 on success, 1 on failure.
 * @details Layout as in game_LoadPlayer_4DB751: version 0x0001000F, name[20], sortOrder, saveData
 *          (0x44), game_ConfigData_7035E0 (0x388) = 1000 bytes. Before the sortOrder is written it is
 *          set to @p profileIndex, so the file remembers the profile's current list position. Every
 *          fwrite runs even after a failure. Logs "SavePlayer: Couldn't write file ..." on failure,
 *          otherwise "SavePlayer: Saved player %d, file ..., version 1.15."
 */
char __cdecl game_SavePlayer_4DB8C4(int profileIndex, char *fileName);
/**
 * @brief Write the high-score table file.
 */
int __cdecl game_SaveHighScores_4DBA0B(void);
/**
 * @brief Read the high-score table file.
 */
int __cdecl game_LoadHighScores_4DBAD0(void);
/**
 * @brief FCode GetVDEVICE: the cached "VDEVICE" registry string.
 */
char *__cdecl game_GetVDEVICE_4DBB95(void);
/**
 * @brief FCode builtin TestVolume: applies one volume and optionally previews it.
 * @param volumeType Audio config index (0..2).
 * @param level Volume (byte).
 * @param playTestSound Non-zero plays the preview.
 * @return Result of the last snd call, else 0.
 * @details GAMECFG_MUSIC_VOLUME: snd_SetVolume_593414(level, 0, setMusic=1, setSfx=0); no preview.
 *          GAMECFG_EFFECTS_VOLUME: snd_SetVolume_593414(level, 0, 0, 1); with playTestSound keys sounds
 *          35 and 12 (velocity 100, pan 0x40). GAMECFG_VOICE_VOLUME:
 *          speech_SetUserVolume_48B3CC(level); with playTestSound speech_PlayConditional_48B44B(cue 116
 *          "May the Force be with you", level, 0.0f, SPEECH_FLAG_PREEMPT). Other values do nothing. The
 *          stored volume itself is written by SetConfig.
 */
char __cdecl game_TestVolume_4DBBC5(enum game_config_audio volumeType, uint8_t level, int playTestSound);
/**
 * @brief FCode GetNumResModes: number of offered display modes.
 */
int __cdecl game_GetNumResModes_4DBC42(void);
/**
 * @brief FCode builtin GetResModeInfo: label and mode index of the Nth enabled mode.
 * @param index Zero-based index among the enabled modes.
 * @param outLabel Out: label text, or NULL.
 * @param outModeIndex Out: gfx mode index, or NULL.
 * @return Always 0.
 * @details Walks gfx_DisplayModeTable_603520 (12-byte rows width/height/modeIndex, ends at width 0) and
 *          counts rows whose bit (1 << modeIndex) is set in game_OfferedResModeMask_7035CC (built by
 *          game_InitFettDefaults_4DA876). For the (index+1)th match writes "%d x %d" (width, height) to
 *          @p outLabel and modeIndex to @p outModeIndex (each skipped when NULL). No match leaves both
 *          untouched.
 */
int __cdecl game_GetResModeInfo_4DBC4C(int index, char *outLabel, int *outModeIndex);
/**
 * @brief FCode builtin GetCheatName: stored code text of the Nth active cheat.
 * @param index Zero-based index among the active cheats.
 * @param outName Out: name buffer (at least 11 bytes).
 * @return Always 0.
 * @details Scans cheat slots 0..34 counting set bits of game_CheatFlags_704248 and stops once the count
 *          exceeds @p index (or after slot 34); copies game_ConfigData_7035E0.cheatNames[slot] of the
 *          last scanned slot into @p outName with strcpy. With fewer active cheats it copies slot 34;
 *          with a negative @p index it reads the 11 bytes before cheatNames[0] (the address is formed
 *          from the start of the block, so the read stays inside the object).
 */
int __cdecl game_GetCheatName_4DBCFF(int index, char *outName);
/**
 * @brief FCode builtin AddCheat: activates a passcode and stores its text.
 * @param cheatStr Passcode text (10 chars, '-' padded).
 * @return TRUE when game_ActivateCheat_4291E0 returned non-zero (slot matched).
 * @details game_ActivateCheat_4291E0(code, mode 0, &outIsPersistent); then, when
 *          game_GetCheatIndex_4294EB finds the slot (< 35), strncpy copies the code up to the first '-'
 *          (or 10 chars) into game_ConfigData_7035E0.cheatNames[slot]; strncpy adds no terminator when
 *          the copy fills nameLength bytes.
 */
int __cdecl game_AddCheat_4DBD78(char *cheatStr);
/**
 * @brief FCode builtin RemoveCheat: deactivates a passcode and clears its text.
 * @param cheatStr Passcode text, up to 11 chars.
 * @return TRUE when game_ActivateCheat_4291E0 returned non-zero (slot matched).
 * @details Copies the code into a 12-byte stack buffer (strcpy, unbounded) and pads it with '-' up to
 *          10 characters (the padding overwrites the terminator; only the first 10 bytes are hashed).
 *          Calls game_ActivateCheat_4291E0(buf, mode 1, &outIsPersistent) and, when
 *          game_GetCheatIndex_4294EB finds the slot, sets cheatNames[slot][0] = 0.
 */
int __cdecl game_RemoveCheat_4DBE0F(char *cheatStr);
/**
 * @brief CPU >= 200 MHz with a Glide device selected (no callers).
 */
bool __cdecl game_IsFastGlideSystem_4DBEA7(void);

/* ------------------------------------------------------------------ */
/*  GetGameData / SetGameData (GAME vtable slots 6 / 7, game_module.c). */
/* ------------------------------------------------------------------ */

/**
 * @brief GAME slot 6 -- FCode GetGameData(category, index1, index2, index3, &out): read one
 *        configuration value, a factory default, or run a player query.
 * @param category game_config_category.
 * @param index1 GET_DEFAULT: category of the default; otherwise row / field or player operation.
 * @param index2 GET_DEFAULT: row / field; otherwise column or player index.
 * @param index3 GET_DEFAULT: column; PLAYER: player-data field; else unused.
 * @param outValue Receives the value (not written on the paths listed above).
 * @return 0.
 */
int __cdecl game_QueryConfig_4DCA88(enum game_config_category category, int index1, int index2, int index3, int *outValue);
/**
 * @brief GAME slot 7 -- FCode SetGameData(category, index1, index2, index3, value): store one
 *        configuration value, run a player operation or save the current player; then apply the
 *        configuration.
 * @param category game_config_category.
 * @param index1 Row / field, or player operation for PLAYER.
 * @param index2 Column, or player index for PLAYER.
 * @param index3 Player-data field for PLAYER; otherwise unused.
 * @param value Integer value (low word for the CONTROL categories) or, for PLAYER, a char * string.
 * @return 0.
 */
int __cdecl game_SetConfig_4DCF42(enum game_config_category category, int index1, int index2, int index3, void *value);

#ifdef __cplusplus
}
#endif
