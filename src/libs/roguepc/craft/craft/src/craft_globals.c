/**
 * @file craft_globals.c
 * @brief Definitions of the craft.lib-owned globals and rodata string
 *        constants.
 *
 * Initial values transcribed verbatim from the decompiler data export
 * (Rogue Squadron.EXE_data.c). Uninitialised .bss floats that the export
 * lists as @c nan are defined with a quiet-NaN pattern so the binary image
 * matches; they are always re-seeded at runtime before first read.
 *
 * Original: craft.c / craft_fx.c rodata + bss.
 */

#include "internal/craft_internal.h"

/* Quiet-NaN float pattern (matches the decompiler `nan` bss placeholder). */
#ifndef CRAFT_NAN
#define CRAFT_NAN (0.0f / 0.0f)
#endif

/* -- rodata string constants ------------------------------------------ */
char PLAYER_STARTPOSITION_5E9404[] = "player_StartPosition";

/* -- craft-owned globals --------------------------------------------- */

uint16_t craft_TargetableCategories_5E8A00[8] = { 31u, 5u, 6u, 7u, 65535u, 0u, 0u, 0u };
/* speech_cue (4-byte enum) tables picked by craft_SayRandomCallout_41416D:
 * 271/272/273 "I'm hit", 275 "Ugh", 276 "Uuugh", 277 "Nfff". */
int      craft_RandomChatterIds_5E9350[6]     = { 271, 272, 273, 275, 276, 277 };
/* Calamari takes: 484 "I'm hit", 503 "Ah, they got my stabilizer",
 * 488 "I've got a problem here", 545 "Help me out here",
 * 494 "Rear shields down", 546 "I can't shake it". */
int      craft_CalamariChatterIds_5E9368[6]   = { 484, 503, 488, 545, 494, 546 };
int      craft_LastSpokenSpeechId_5E9380      = -1;
uint8_t  craft_CriticalDamageVoicePending_5E9384 = 1u;

int16_t  craft_OrphanedTuningTable_5E9388[62] = {
    250, 200, 300, 400, 100, 250, 250, 250, 1000, 250, 250, 4000, 2000, 0, 0, 0,
    20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 0, 0, 0,
    30, 10, 20, 30, 10, 20, 30, 20, 60, 20, 30, 300, 40, 0, 0, 0,
    20, 40, 30, 20, 40, 30, 20, 40, 10, 20, 20, 300, 20, 0
};

struct craft_engine_sound_config craft_EngineSoundConfig_5E9420[18] = {
    { 14u,  0u, 100u, 0.5f,                12.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 17u,  0u, 100u, 0.5f,                12.0f, 2.25f,  3.375f,  4096u, 4096u },
    { 15u,  0u,  90u, 0.5f,                12.0f, 3.0f,   5.625f,  4096u, 4096u },
    { 18u,  0u, 100u, 0.5f,                12.0f, 3.0f,   4.5f,    4096u, 4096u },
    { 19u,  0u,  90u, 0.5f,                12.0f, 2.625f, 3.5625f, 4096u, 4096u },
    { 46u,  0u, 120u, 0.6000000238418579f, 18.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 7u,   0u, 120u, 0.6000000238418579f, 14.0f, 2.625f, 3.75f,   0u,    1024u },
    { 50u,  0u,  90u, 0.6000000238418579f, 14.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 111u, 0u, 110u, 0.5f,                10.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 14u,  0u, 120u, 0.5f,                10.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 17u,  0u, 120u, 0.30000001192092896f, 10.0f, 2.25f, 3.375f,  4096u, 4096u },
    { 15u,  0u, 120u, 0.30000001192092896f, 10.0f, 3.0f,  5.625f,  4096u, 4096u },
    { 18u,  0u, 120u, 0.30000001192092896f, 10.0f, 3.0f,  4.5f,    4096u, 4096u },
    { 19u,  0u, 120u, 0.0f,                10.0f, 2.625f, 3.5625f, 4096u, 4096u },
    { 46u,  0u, 120u, 0.6000000238418579f, 12.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 7u,   0u, 120u, 0.6000000238418579f, 18.0f, 2.625f, 3.75f,   4096u, 2048u },
    { 50u,  0u,  90u, 0.6000000238418579f, 12.0f, 1.875f, 3.75f,   4096u, 4096u },
    { 14u,  0u, 120u, 0.5f,                10.0f, 1.875f, 3.75f,   4096u, 4096u }
};

math_vec3 craft_WorldUpVec3_5E9700 = { 0.0f, 1.0f, 0.0f };
uint16_t  craft_CollisionCategoryList_5E970C[2] = { 14u, 65535u };
/* Collision anchor names: five separate 4-byte aligned strings, pointed to
 * by craft_CollisionAnchorNames_5E9710 (top, bottom, left, right, front). */
char      ZT_5E9728[] = "zt";
char      ZB_5E972C[] = "zb";
char      ZL_5E9730[] = "zl";
char      ZR_5E9734[] = "zr";
char      ZF_5E9738[] = "zf";
char     *craft_CollisionAnchorNames_5E9710[5]  = { ZT_5E9728, ZB_5E972C, ZL_5E9730, ZR_5E9734, ZF_5E9738 };

uint16_t craft_FlightModelCraftType_5E9BC4 = 9;
uint8_t  craft_EngineFxDirty_5E9BC8        = 1u;

float craft_TerrainPitchBlend_645A48 = 0.0f;
float craft_PlayAreaMaxX_645A4C = 0.0f;
float craft_PlayAreaMaxZ_645A50 = 0.0f;
float craft_TerrainRollBlend_645C60 = 0.0f;
float craft_PlayAreaMaxY_645E70 = 0.0f;
float craft_PlayAreaMinX_645E74 = 0.0f;
float craft_PlayAreaMinZ_645E78 = 0.0f;
float craft_PlayAreaMinY_645E7C = 0.0f;

/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
int   craft_LevelSpeechTable_645E80[14] = { 0 };
char  craft_LevelSpeechSpokenFlags_645F58[14] = { 0 };
float craft_SpeechCooldown_645F68 = 0.0f;
uint8_t craft_SuppressStuckLinePreempt_645F6C = 0;
uint8_t craft_PitchAutoLevelFlag_645F70 = 0;
int   craft_HapticRampTimer_645F74 = 0;
struct craft_state *craft_FfPingTargetCv_645F78 = NULL;

struct craft_flight_model_tuning craft_FlightModel_646150 = { 0 };
float craft_BoostTimer_646180 = 0.0f;
float craft_LastFxThrottle_646184 = 0.0f;
char  craft_ThrottleLimitLatch_646188 = 0;
char  craft_EngineFfActive_64618C = 0;

/* 0x704223 is not a craft.lib global: it is game_LevelState_704220 + 3
 * (game_level_state.secondaryWeaponSel), written by game_RunFrontend_43C230 from
 * game_ResolveSecondaryWeapon_43D1BD and read back only by
 * gameLoop_ResetMissionObjectives_43AFED. Defining separate storage here split
 * the byte in two and left the mission secondary-weapon type permanently 0. */
/* craft_SecondaryWeaponType_704942, craft_SecondaryWeaponCount_704943: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */

int craft_ThrottleStepScale_708154 = 0;
int craft_LastThrottleInt_708158   = 0;

/* 0x645EB8: force-feedback effect descriptor table (12-byte stride records),
 * indexed by effect id in craft_TriggerForceFeedback_40E4FC.  The decompiler image
 * is a 160-byte all-0xFF block (pad_data_0541). */
uint8_t unk_645EB8[160] = { 0 };
