#pragma once

/**
 * @file gameLoop.h
 * @brief Public API for gameLoop.lib -- the central per-frame in-mission
 *        game/mission loop hub.
 *
 * gameLoop owns the level-build (InitLevel) and the per-frame pause / death /
 * respawn / cutscene / countdown state-machine handlers that drive one flying
 * mission. As the mission hub it calls into nearly every gameplay module
 * (craft / entities / ai / world / camera / message / score / snd / speech /
 * songMgr / controller / object / l3d / hal / viewport); those callees are
 * resolved at the final EXE link.
 *
 * Original source file: GameLoop.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Values of mission_PauseFlag_704D28 (4-byte storage).
 *
 * gameLoop_RunMissionLoop_46A3E4 switches on it every frame: 0 ->
 * gameLoop_TickActivePlay_46AE36, 1 -> gameLoop_UpdateRespawnSequence_46B04A,
 * 3 -> gameLoop_CommitAdvanceAfterSpeech_46AF8A, 4 ->
 * gameLoop_CommitRestartAfterSpeech_46AF45, 5 -> gameLoop_null_46AFC8,
 * 6 -> gameLoop_TickExitCountdown_46AFCD; 7 has no per-frame handler.
 *
 * Original: enum mission_pause_state.
 */
enum mission_pause_state
{
    MISSION_PAUSE_NONE           = 0,   /**< Active play. */
    MISSION_PAUSE_RESPAWN        = 1,   /**< Death / respawn sequence. */
    MISSION_PAUSE_COMPLETE       = 3,   /**< Mission complete, waiting for speech. */
    MISSION_PAUSE_FAILED         = 4,   /**< Mission failed, waiting for speech. */
    MISSION_PAUSE_PAUSED         = 5,   /**< Pause menu. */
    MISSION_PAUSE_EXIT_COUNTDOWN = 6,   /**< Level-exit countdown. */
    MISSION_PAUSE_CUTSCENE       = 7,   /**< In-mission cutscene (letterbox) view. */
};

/**
 * @brief Bits of mission_ModeFlags_704D38: bit (1 << mode) requests mission
 *        mode @c mode, dispatched through game_MissionModeTable_5F8620.
 *
 * Original: enum mission_mode_flags (bitmask).
 */
enum mission_mode_flags
{
    MISSION_MODE_EXIT           = 0x1,    /**< Mode 0: gameLoop_BeginExitCountdown_46B141. */
    MISSION_MODE_PLAYER_DIED    = 0x2,    /**< Mode 1: gameLoop_HandleMissionEndEvent_46B3AC. */
    MISSION_MODE_FAILED         = 0x4,    /**< Mode 2: gameLoop_HandleMissionEndEvent_46B3AC. */
    MISSION_MODE_COMPLETE       = 0x8,    /**< Mode 3: gameLoop_HandleMissionEndEvent_46B3AC. */
    MISSION_MODE_PAUSE          = 0x10,   /**< Mode 4: gameLoop_EnterPause_46B1A4. */
    MISSION_MODE_UNPAUSE        = 0x20,   /**< Mode 5: gameLoop_LeavePause_46B2C5. */
    MISSION_MODE_CUTSCENE_BEGIN = 0x40,   /**< Mode 6: gameLoop_EnterCutsceneView_46B519. */
    MISSION_MODE_CUTSCENE_END   = 0x80,   /**< Mode 7: gameLoop_ResolveCutsceneEnd_46B6B3. */
    MISSION_MODE_MUSIC_EVENT    = 0x100,  /**< Mode 8: gameLoop_FadeMusicOnDeath_46B4E0. */
};

/**
 * @brief Seed the player's secondary weapon and clear the per-mission objective bits and run
 *        statistics.
 */
void gameLoop_ResetMissionObjectives_43AFED(void);

/**
 * @brief Snapshot the upgrade-unlock bits of the save flags at mission start.
 */
void gameLoop_CacheLoadSaveFlags_43BF08(void);

/**
 * @brief Reset the per-viewport craft slots and the camera toggle bytes.
 */
void gameLoop_ResetCameraState_469B70(void);

/**
 * @brief Build every in-mission subsystem for the selected level and spawn the world and player
 *        objects.
 *
 * Original: GameLoop.c
 */
void gameLoop_InitLevel_469FA0(void);

/**
 * @brief Run the in-mission frame loop until the mission requests exit.
 */
void __cdecl gameLoop_RunMissionLoop_46A3E4(void);

/**
 * @brief Tear down the mission: record the completion time, then shut down and free every per-level
 *        subsystem.
 */
void __cdecl gameLoop_ShutdownMission_46ADB5(void);

/**
 * @brief Pause-state-0 (active play) per-frame handler: poll the pause key.
 *
 * Original: GameLoop.c
 */
void gameLoop_TickActivePlay_46AE36(void);

/**
 * @brief Pause-state-4 per-frame handler: commit the mission-failed restart.
 *
 * Original: GameLoop.c
 */
void gameLoop_CommitRestartAfterSpeech_46AF45(void);

/**
 * @brief Pause-state-3 per-frame handler: commit the mission-complete advance.
 *
 * Original: GameLoop.c
 */
void gameLoop_CommitAdvanceAfterSpeech_46AF8A(void);

/**
 * @brief Empty per-frame handler for pause state 5 (paused).
 *
 * Original: GameLoop.c
 */
void gameLoop_null_46AFC8(void);

/**
 * @brief Pause-state-6 per-frame handler: tick the level-exit countdown.
 * @param dt Frame delta time in seconds.
 *
 * Original: GameLoop.c
 */
void __cdecl gameLoop_TickExitCountdown_46AFCD(float dt);

/**
 * @brief Pause-state-1 per-frame handler: drive the death/respawn sequence.
 * @param dt Frame delta time in seconds.
 *
 * Original: GameLoop.c
 */
void __cdecl gameLoop_UpdateRespawnSequence_46B04A(float dt);

/**
 * @brief Mission mode 0 handler (mode bit 0x01): begin the level-exit countdown.
 * @param modeCode Mode number from the table (unused).
 * @param dt Frame time in seconds (unused).
 * @return Always 1 (the caller clears the mode bit).
 */
int __cdecl gameLoop_BeginExitCountdown_46B141(int modeCode, float dt);

/**
 * @brief Mission mode 4 handler (mode bit 0x10): enter the pause state.
 * @param modeCode Mode number from the table (unused).
 * @param dt Frame time in seconds (unused).
 * @return Always 1 (the caller clears the mode bit).
 */
int __cdecl gameLoop_EnterPause_46B1A4(int modeCode, float dt);

/**
 * @brief Mission mode 5 handler (mode bit 0x20): leave the pause state.
 * @param modeCode Mode number from the table (unused).
 * @param dt Frame time in seconds (unused).
 * @return Always 1 (the caller clears the mode bit).
 */
int __cdecl gameLoop_LeavePause_46B2C5(int modeCode, float dt);

/**
 * @brief Mission-mode handler for modes 1-3: player craft destroyed, mission failed, mission complete.
 * @param modeCode Mode number from the table (1, 2 or 3).
 * @param dt Frame time in seconds (unused).
 * @return 0 when not in normal play (event deferred), else 1.
 */
int __cdecl gameLoop_HandleMissionEndEvent_46B3AC(int modeCode, float dt);

/**
 * @brief Mission-mode handler for mode 8: fade the music out during the respawn sequence.
 * @param modeCode Mode number from the table (unused).
 * @param dt Frame time in seconds (unused).
 * @return Always 1 (the caller clears the mode bit).
 */
int __cdecl gameLoop_FadeMusicOnDeath_46B4E0(int modeCode, float dt);

/**
 * @brief Mission-mode handler for mode 6: switch to the in-mission cutscene (letterbox) view.
 * @param modeCode Mode number from the table (unused).
 * @param dt Frame time in seconds (unused).
 * @return 0 when the pause state is neither 0 nor 7 (event deferred), else 1.
 */
int __cdecl gameLoop_EnterCutsceneView_46B519(int modeCode, float dt);

/**
 * @brief Mission-mode handler for mode 7: leave the in-mission cutscene view.
 * @param modeCode Mode number from the table (unused).
 * @param dt Frame time in seconds (unused).
 * @return Always 1 (the caller clears the mode bit).
 */
int __cdecl gameLoop_ResolveCutsceneEnd_46B6B3(int modeCode, float dt);

/**
 * @brief Compute the world centre and spawn the player craft and cockpit message objects for every
 *        active viewport.
 * @param craftIndices Selected craft index per viewport (one entry).
 *
 * Original: GameLoop.c
 */
void __cdecl gameLoop_SpawnPlayerCraft_46B8EE(int *craftIndices);

#ifdef __cplusplus
}
#endif
