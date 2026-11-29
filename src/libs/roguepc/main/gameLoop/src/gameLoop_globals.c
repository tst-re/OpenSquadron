/**
 * @file gameLoop_globals.c
 * @brief gameLoop.lib-owned rodata: the mission-loop assertion source-file
 *        name constants, the assertion condition-message strings, and the
 *        craft/text resource-path literals referenced only by GameLoop.c.
 *
 * Faithful 1:1 port of the GameLoop.c string data
 * (D:\Scoundrel\Code\RoguePC\src\main\GameLoop.c). String values are byte-exact
 * from the decompiler data (master export).
 *
 * The reimpl-status manifest attributes zero non-string globals to gameLoop;
 * all runtime state (viewport / camera / mission / game / loadsave state) is
 * owned by other libs and declared @c extern in gameLoop_internal.h. These
 * string constants are referenced exclusively by GameLoop.c and no other lib
 * defines them, so gameLoop.lib owns them here.
 */

#include <assert.h>

#include "internal/gameLoop_internal.h"

/* Text-resource bank name passed to text_Init_48CCF2. */
char GAME_TXT_5F8708[] = "game_TXT";

/* Assertion source-file name (all three cite GameLoop.c). */
char GAME_LOOP_C_5F8714[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameLoop.c";
char GAME_LOOP_C_5F8778[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameLoop.c";
char GAME_LOOP_C_5F87D4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameLoop.c";

/* Assertion condition-message strings. */
char WORLD_NODE_ID_NEQ_NODEL_NIL_5F8744[] = "world_node_id != NODE_NIL";
char PL_PARAM_NEQ_NULL_5F87A8[]           = "pl_param != NULL";
char CUT_SCENE_CAMERA_NAME_NEQ_NULL_5F8804[] = "cut_scene_camera_name != NULL";

/* Level-node / craft-asset path literals. */
char PLAYER_STARTPOSITION_5F8760[]  = "player_StartPosition";
char PL_CRAFTS_5F8824[10]           = "pl_crafts";
char IMP_STUFF_5F8830[10]           = "imp_stuff";
char PL_CRAFTS_RMOBIL_PATH_5F8844[] = "pl_crafts/rmobil";

/* ------------------------------------------------------------------ *
 * Cross-module data globals whose primary consumer is GameLoop.c
 * (zero-filled scratch, world-centre vec3, craft tables) that no other
 * lib defines; GameLoop.c is the primary reader/writer, so gameLoop.lib
 * owns their single definition.
 * ------------------------------------------------------------------ */

/* Write-only bytes: gameLoop_ResetCameraState_469B70 and
 * gameLoop_InitLevel_469FA0 store 0 to them; nothing reads them. */
uint8_t gameLoop_WriteOnlyFlag_704FF6 = 0;
uint8_t gameLoop_WriteOnlyFlag_705130 = 0;
uint8_t gameLoop_WriteOnlyFlag_7051F4 = 0;
uint8_t gameLoop_WriteOnlyFlag_705500 = 0;

/* 0x704222 is not a gameLoop.lib global: it is
 * game_LevelState_704220.selectedDifficulty (+0x02), defined by game.lib.
 * gameLoop_InitLevel latches it into game_DifficultyIndex_705508. */

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
/* 0x704CE0 game_MissionSettleFrames_704CE0 is defined once in game.lib
 * (game_mission_infra_globals.c); gameLoop writes it through the
 * gameLoop_internal.h extern. */
/* 0x704CDC game_MissionClockSeconds_704CDC is defined once in game.lib
 * (game_mission_infra_globals.c, next to game_ElapsedSeconds_704268);
 * gameLoop_InitLevel_469FA0 zeroes it through the gameLoop_internal.h extern. */
/* 0x704D30: pause-state timer (respawn phase timer / exit countdown);
 * zero-filled .data tail (0x704D20..0x704D3F). */
float gameLoop_PhaseTimer_704D30 = 0.0f;
/* 0x705504 game_MissionFrameCounter_705504 is defined once in game.lib
 * (game_mission_infra_globals.c); gameLoop_InitLevel_469FA0 zeroes it through
 * the gameLoop_internal.h extern. */
/* 0x704D20: respawn / commit step byte (only [0] is used); zero-filled
 * .data tail (0x704D20..0x704D3F). */
uint8_t gameLoop_PhaseStep_704D20 = 0;
/* 0x704D34: world slot of the player whose craft died (byte; written by craft). */
uint8_t gameLoop_DeadPlayerSlot_704D34 = 0;
/* Written by the frame tick (gameLoop.c), read by score_scorecard.c. */
uint8_t gameLoop_PauseSetsBit100_704D2C = 0;   /* byte in the original (all xrefs are byte accesses) */
/* 0x705200: craft-position debug text (gameLoop_TickActivePlay_46AE36). */
char  gameLoop_DebugPosText_705200[92] = { 0 };
/* 0x705460: world-centre vec3, seeded at level start. */
math_vec3 gameLoop_WorldCenter_705460 = { 0.0f, 0.0f, 0.0f };
/* Shared camera heading/pitch/roll scratch vec3. */
math_vec3 hpr;
/* addCraft_KoelschResource_704258 (0x704258, Koelsch (Naboo) tint handed to
 * object_LoadModel_46FA6C for craft 8) is game_LevelState_704220.koelschResource
 * (game/level_state.h). */

/* 0x5F8620: mission-mode dispatch table walked by
 * gameLoop_RunMissionLoop_46A3E4. Nine 8-byte records {mode byte, handler},
 * ended by a 0xFF mode record. */
struct game_mission_mode_entry game_MissionModeTable_5F8620[10] = {
    { 4u,   { 0, 0, 0 }, gameLoop_EnterPause_46B1A4            },
    { 5u,   { 0, 0, 0 }, gameLoop_LeavePause_46B2C5            },
    { 6u,   { 0, 0, 0 }, gameLoop_EnterCutsceneView_46B519     },
    { 1u,   { 0, 0, 0 }, gameLoop_HandleMissionEndEvent_46B3AC },
    { 2u,   { 0, 0, 0 }, gameLoop_HandleMissionEndEvent_46B3AC },
    { 3u,   { 0, 0, 0 }, gameLoop_HandleMissionEndEvent_46B3AC },
    { 7u,   { 0, 0, 0 }, gameLoop_ResolveCutsceneEnd_46B6B3    },
    { 0u,   { 0, 0, 0 }, gameLoop_BeginExitCountdown_46B141    },
    { 8u,   { 0, 0, 0 }, gameLoop_FadeMusicOnDeath_46B4E0      },
    { 255u, { 0, 0, 0 }, NULL                                  },
};

/* 0x5F8670: craft short-name table (indexed by craft kind). */
char *craftNames_5F8670[9] = {
    "xwing", "ywing", "awing", "vwing", "snowspeeder",
    "falcon", "tieinter", "t16", "koelsch"
};

/* Per-craft message-handler entry points (defined in the flight-craft libs). */
extern int __cdecl xwing_HandleMessage_4255C7(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl ywing_HandleMessage_42685F(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl awing_HandleMessage_40D1A7(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl vwing_HandleMessage_420D83(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl speeder_HandleMessage_41C0B8(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl falcon_HandleMessage_41787F(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl interceptor_HandleMessage_41884F(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl naboo_HandleMessage_419A46(struct message_object *self, enum message_event_type eventType, void *data);
extern int __cdecl t16_HandleMessage_41D0A8(struct message_object *self, enum message_event_type eventType, void *data);

/* 0x5F8698: craft message-handler dispatch table (indexed by craft kind). */
message_callback craftCallbacks_5F8698[9] = {
    &xwing_HandleMessage_4255C7,
    &ywing_HandleMessage_42685F,
    &awing_HandleMessage_40D1A7,
    &vwing_HandleMessage_420D83,
    &speeder_HandleMessage_41C0B8,
    &falcon_HandleMessage_41787F,
    &interceptor_HandleMessage_41884F,
    &t16_HandleMessage_41D0A8,
    &naboo_HandleMessage_419A46
};

/* gameEvents_Init_469C20 is no longer stubbed here: the gameEvents module is
 * ported in full and lives in mission.lib (src/libs/mission/src/gameEvents.c).
 * gameLoop_internal.h keeps the declaration; the symbol resolves at EXE link. */
