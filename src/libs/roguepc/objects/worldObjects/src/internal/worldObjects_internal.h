/**
 * @file worldObjects_internal.h
 * @brief Internal declarations for the worldObjects module: the _assert
 *        mapping, the cross-module globals it reads and writes, the per-type
 *        message handlers it dispatches to, the model / anim / shadow /
 *        texture-anim loader callees, and the module's own string constants.
 */

#pragma once

#include <windows.h>   /* BOOL (object_HasModel_4705EB return type) */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "gsys/log.h"            /* gsys_ReportFatalAssert */
#include "math/types.h"
#include "message/message.h"
#include "object/object.h"
#include "shadows/shadows.h"     /* shadows_EnsureMaterialLoaded_487710 */
#include "game/level_state.h"    /* enum game_level_id (header-only use) */
#include "l3d/l3d.h"
#include "animSystem/animSystem.h"  /* animSystem_FindOrLoadAnim_45D183 */
#include "worldObjects/worldObjects.h"
#include "worldObjects/worldObjects_types.h"

/* ------------------------------------------------------------------ */
/*  Assertion                                                         */
/* ------------------------------------------------------------------ */

/**
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside the original condition and execution continues after it.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Cross-module globals                                              */
/* ------------------------------------------------------------------ */

/** Loaded level placement data (l3d). */
extern struct l3d_LevelData *l3d_LevelData_704040;
/** Current level id (enum game_level_id); this module reads it as a dword. */
extern int                  game_levelId_704264;
/** Mission byte registers; [0..5] reset to 1 at level model load. */
extern uint8_t              mission_ByteRegs_7041C0[8];
/** Walker texture-animation timer pairs: trooper, rebel pilot, civilian, blackguard. */
extern struct stormTrooper_animSet stormTrooper_animSet_7041B0[4];
/** Game-system flags [1..128] (mission). */
extern uint8_t              mission_GameSystemFlags_70547F[129];
/** Mission counters [1..128] (mission). */
extern int                  mission_Counters_70525C[129];

/* worldObjects-owned globals (defined in worldObjects_load.c). */
extern float                worldObjects_walkerTint_600CC0[3];
extern signed char          worldObjects_typeLoaded_64C408[83];
extern char                 worldObjects_defaultPathPrefix_64C45C[4];

/* ------------------------------------------------------------------ */
/*  Per-type message handlers (owned by their object modules).        */
/*  l3d_ObjectMessageHandler_4CC0FC is declared by l3d/l3d.h.         */
/* ------------------------------------------------------------------ */

int __cdecl atat_HandleMessage_48D0B2(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl atpt_HandleMessage_4906CF(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl atst_HandleMessage_492BC0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl attackCraft_HandleMessage_495570(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl convoy_MessageCallback_49882F(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl genericDestroyable_HandleMessage_49B430(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl genericVehicle_HandleMessage_49C5F0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl gunTurret_HandleMessage_49D9A0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl nonDestructibles_HandleMessage_4A0630(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl objGenerator_HandleMessage_4A0BC0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl powerGenerator_HandleMessage_4A10E0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl probeDroid_HandleMessage_4A2FD0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl radarDish_HandleMessage_4A4DC0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl shield_HandleLevelMessage_4A6020(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl shuttle_HandleMessage_4A7A20(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl soundBoxes_HandleMessage_4AA290(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl stormTrooper_HandleMessage_4AAAA0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl tankdroid_HandleMessage_4AC490(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl technologyItem_HandleMessage_4ADF40(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl tieFighter_HandleMessage_4AE850(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl train_HandleMessage_4B0C10(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl wingmen_HandleMessage_4B5AC0(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl worldDevastator_HandleMessage_4B8FA2(struct message_object *self, enum message_event_type eventType, void *data);
int __cdecl yachts_HandleMessage_4C19D0(struct message_object *self, enum message_event_type eventType, void *data);

/* ------------------------------------------------------------------ */
/*  Loader callees.                                                   */
/* ------------------------------------------------------------------ */

/* object_LoadModel_46FA6C / object_HasModel_4705EB: object/object.h.
 * shadows_EnsureMaterialLoaded_487710: shadows/shadows.h. */

/* animSystem_FindOrLoadAnim_45D183: animSystem/animSystem.h. */
/** Load the shield palette (shield.lib). The result is not used here. */
struct shield_palette_entry *__cdecl shield_LoadPalette_4A79E2(void);
/** Load a texture animation; returns its timer id (texAnim.lib). */
uint16_t __cdecl texAnim_LoadAnimation_48C617(char *materialName, char *resourcePath);
/** Set speed and flags of a texture animation (texAnim.lib). */
void __cdecl texAnim_SetAnimParams_48C451(uint16_t index, float speed, uint16_t flags);

/* ------------------------------------------------------------------ */
/*  Module rdata string constants (owned by WorldObjects.c).          */
/* ------------------------------------------------------------------ */

/* Asset-path prefixes. */
extern char IMP_STUFF_PATH_600CCC[];
extern char IMP_STUFF_PATH_600CE4[];
extern char IMP_STUFF_PATH_600CFC[];
extern char IMP_STUFF_PATH_600D14[];
extern char IMP_STUFF_PATH_600D28[];
extern char IMP_STUFF_PATH_600D4C[];
extern char IMP_STUFF_PATH_600D64[];
extern char IMP_STUFF_PATH_600DB8[];
extern char IMP_STUFF_PATH_600DCC[];
extern char IMP_STUFF_PATH_600DFC[];
extern char IMP_STUFF_PATH_600E10[];
extern char IMP_STUFF_PATH_600E24[];
extern char IMP_STUFF_PATH_600E88[];
extern char IMP_STUFF_PATH_600EA0[];
extern char IMP_STUFF_PATH_600EB4[];
extern char IMP_STUFF_PATH_600F10[];
extern char IMP_STUFF_PATH_600F6C[];
extern char IMP_STUFF_PATH_600F94[];
extern char IMP_STUFF_PATH_600FA8[];
extern char IMP_STUFF_PATH_600FBC[];
extern char IMP_STUFF_PATH_600FD0[];
extern char IMP_STUFF_PATH_60100C[];
extern char IMP_STUFF_PATH_6010C0[];
extern char IMP_STUFF_PATH_6010F0[];
extern char IMP_STUFF_PATH_601140[];
extern char IMP_STUFF_PATH_6011E8[];
extern char IMP_STUFF_PATH_6012DC[];
extern char GNRC_STUFF_PATH_600D88[];
extern char GNRC_STUFF_PATH_600DA0[];
extern char GNRC_STUFF_PATH_600E54[];
extern char GNRC_STUFF_PATH_600EE0[];
extern char GNRC_STUFF_PATH_600F28[];
extern char GNRC_STUFF_PATH_600F80[];
extern char GNRC_STUFF_PATH_601290[];
extern char REB_STUFF_PATH_600DE4[];
extern char REB_STUFF_PATH_600E3C[];
extern char REB_STUFF_PATH_600ECC[];
extern char REB_STUFF_PATH_600EF8[];
extern char REB_STUFF_PATH_601068[];
extern char REB_STUFF_PATH_601158[];
extern char REB_STUFF_PATH_60116C[];
extern char REB_STUFF_PATH_601248[];

/* Walk / anim asset paths. */
extern char IMP_STUFF_ATAT_WALK_PATH_600FE4[];
extern char IMP_STUFF_ATAT_DIE_PATH_600FF8[];
extern char IMP_STUFF_ATST_WALK_PATH_601028[];
extern char IMP_STUFF_ATST_START_PATH_60103C[];
extern char IMP_STUFF_ATST_STOP_PATH_601054[];
extern char REB_STUFF_ATPT_WALK_PATH_601080[];
extern char REB_STUFF_ATPT_START_PATH_601094[];
extern char REB_STUFF_ATPT_STOP_PATH_6010AC[];
extern char IMP_STUFF_WRLD_DVFX_PATH_600E74[];
extern char IMP_STUFF_LPLATFORMLO_PATH_600F40[];
extern char IMP_STUFF_LPLATFORM_PATH_600F58[];
extern char GNRC_STUFF_LAMPS_PATH_6011D4[];

/* Model names. */
extern char TIEFIGHTER_600CD8[];
extern char TIEINTER_600CF0[];
extern char TIEBOMBER_600D08[];
extern char TIE_D_600D20[];
extern char GUN_TURRETL_600D34[];
extern char GUN_TURRET_600D40[];
extern char PRBDROID_600D58[];
extern char MIS_TURRET_600D70[];
extern char MIS_TURRETL_600D7C[];
extern char DESTBUILD_600D94[];
extern char RADARDISH_600DAC[];
extern char SHUTTLE_600DC4[];
extern char TANKDROID_600DD8[];
extern char R_TRANSP_600DF0[];
extern char CARGO01_600E08[];
extern char ASSBOAT_600E1C[];
extern char WSKIMMER_600E30[];
extern char R_COMBAT_600E48[];
extern char SHIELD_H_600E60[];
extern char SHIELD_600E6C[];
extern char WRLD_DVSTR_600E94[];
extern char TROOPER_600EAC[];
extern char BSOLDIER_600EC0[];
extern char R_PILOT_600ED8[];
extern char CIVILIAN_600EEC[];
extern char R_TURRET_600F04[];
extern char TAL_TURRET_600F1C[];
extern char CLOUDCAR_600F34[];
extern char PWRGEN_600F78[];
extern char POWERUP_600F8C[];
extern char RAPTOR_600FA0[];
extern char HVYSHUT_600FB4[];
extern char BOSSHUT_600FC8[];
extern char ATAT_600FDC[];
extern char ATST_HI_601018[];
extern char ATST_601020[];
extern char ATPT_I_HI_601074[];
extern char MEGATURRET_6010E4[];
extern char G5TURRET_6010CC[];
extern char DSTURRET_6010D8[];
extern char TRAIN_6010FC[];
extern char TRAIN_PIL_60114C[];
extern char R_TRAIN_601164[];
extern char R_TR_PIL_601178[];
extern char WMXWNG_601184[];
extern char WMYWNG_60118C[];
extern char WMAWNG_601194[];
extern char WMVWNG_60119C[];
extern char WMSPDR_6011A4[];
extern char WMFALC_6011AC[];
extern char TIE_6011B4[];
extern char T16_6011B8[];

/* Texture-anim key names. */
extern char ST_RUN_60120C[];
extern char ST_SHT_601224[];
extern char RP_RUN_60126C[];
extern char CIV_RUN_6012B8[];
extern char IBU_RUN_601300[];

/* Assertion message + file-path constants. */
extern char ZERO_60113C[];
extern char WORLD_OBJECTS_C_601104[];
extern char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60135C[];
extern char WORLD_OBJECTS_C_601324[];
extern char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6013D0[];
extern char WORLD_OBJECTS_C_601398[];
extern char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60144C[];
extern char WORLD_OBJECTS_C_601414[];
extern char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6014C0[];
extern char WORLD_OBJECTS_C_601488[];
extern char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_60153C[];
extern char WORLD_OBJECTS_C_601504[];
extern char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_6015B0[];
extern char WORLD_OBJECTS_C_601578[];
extern char FLAG_GT_ZERO_AND_FLAG_LTEQ_MAX_GAME_FLAGS_60162C[];
extern char WORLD_OBJECTS_C_6015F4[];
extern char STATE_EQ_0_OR_STATE_EQ_1_60168C[];
extern char WORLD_OBJECTS_C_601654[];
extern char COUNTER_GT_ZERO_AND_COUNTER_LTEQ_MAX_GAME_COUNTERS_6016E4[];
extern char WORLD_OBJECTS_C_6016AC[];
extern char COUNTER2_GT_ZERO_AND_COUNTER2_LTEQ_MAX_GAME_COUNTERS_60174C[];
extern char WORLD_OBJECTS_C_601714[];
extern char P_VALIDATEFLAG_GT_ZERO_AND_P_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_6017B8[];
extern char WORLD_OBJECTS_C_601780[];
extern char P_VALIDATECOUNTER_GT_ZERO_AND_P_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_60182C[];
extern char WORLD_OBJECTS_C_6017F4[];
extern char PARAM_MODCOUNT_GT_0_AND_PARAM_MODCOUNT_LTEQ_MAX_GAME_COUNTERS_6018A8[];
extern char WORLD_OBJECTS_C_601870[];
extern char PARAM_SETFLAG_GT_0_AND_PARAM_SETFLAG_LTEQ_MAX_GAME_FLAGS_601920[];
extern char WORLD_OBJECTS_C_6018E8[];
extern char PARAM_SETFLAG_TO_EQ_0_OR_PARAM_SETFLAG_TO_EQ_1_601994[];
extern char WORLD_OBJECTS_C_60195C[];
