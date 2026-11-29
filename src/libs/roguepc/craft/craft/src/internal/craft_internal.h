#pragma once

/**
 * @file craft_internal.h
 * @brief Module-private declarations for craft.lib: CRT runtime shims,
 *        layout-faithful cross-module struct mirrors, craft-owned sub-structs,
 *        cross-module data-global externs, and external-callee prototypes.
 *
 * craft.lib is the flyable-craft base class (Tier-C hub). Strictly-lower
 * foundation libs it calls (math) are pulled in via math's public header +
 * a ProjectReference. Every other callee (game / viewport / message /
 * loadsave / snd / world / controller / camera / l3d / weapons / object /
 * input / mission / speech / trails / sfx* / pc* / explosions / shadows /
 * cockpit / speeder / towCable) is declared @c extern here and resolves at
 * the final EXE link -- craft carries no ProjectReference toward any same-
 * or higher-tier module (no graph inversion; camera / controller / radar /
 * score CALL craft).
 *
 * None of this is part of the public API; keep it out of include/craft/.
 *
 * Original source files: craft.c / craft_fx.c
 * (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "math/types.h"
#include "object/object_types.h"  /* object_part, object_instance_hdr, object_simple_instance, hal_scene_view */
#include "message/message.h"       /* message_object, message_event_type, message_* prototypes */
#include "ai/ai.h"
#include "math/vec.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/trig.h"
#include "math/misc.h"
#include "craft/craft.h"
#include "controller/controller.h"
#include "cockpit/cockpit.h"

#ifdef __cplusplus
extern "C" {
#endif

#define qmemcpy                 memcpy


/* decompiler word-extraction helpers (lvalue reinterpretation). Override the
 * Win32 SDK rvalue masks with the lvalue form the ports need. */
#ifdef LOWORD
#undef LOWORD
#endif
#define LOWORD(x)   (*((uint16_t *)&(x)))
#ifdef LOBYTE
#undef LOBYTE
#endif
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#ifdef LODWORD
#undef LODWORD
#endif
#define LODWORD(x)  (*((uint32_t *)&(x)))
#ifdef HIBYTE
#undef HIBYTE
#endif
#define HIBYTE(x)   (*((uint8_t *)&(x) + 1))
#ifdef HIWORD
#undef HIWORD
#endif
#define HIWORD(x)   (*((uint16_t *)&(x) + 1))
#ifdef BYTE1
#undef BYTE1
#endif
#define BYTE1(x)    (*((uint8_t *)&(x) + 1))
#ifndef SLODWORD
#define SLODWORD(x) (*((int32_t *)&(x)))
#endif
#ifndef SHIWORD
#define SHIWORD(x)  (*((int16_t *)&(x) + 1))
#endif
#ifndef NAN
#define NAN (0.0f / 0.0f)
#endif

/* ================================================================== */
/*  Enum-value shims (values only; enum bodies live in craft.h /       */
/*  the decomp headers).                                               */
/* ================================================================== */

/* game_player_craft_kind */
#define CRAFT_XWING        0
#define CRAFT_YWING        1
#define CRAFT_AWING        2
#define CRAFT_VWING        3
#define CRAFT_SNOWSPEEDER  4
#define CRAFT_FALCON       5
#define CRAFT_TIE          6
#define CRAFT_T16          7
#define CRAFT_KOELSCH      8

/* game_level_id: GAME_LV_* in game/level_state.h. */

/* camera_type / camera_state flag */
#define CAM_HANDOFF        0x4

/* craft_state_flags (craft_state.stateFlags) */
#define CRAFT_STATE_FLAG_ALIVE             0x1    /* plain flight; TickTrainingGrace writes exactly this value */
#define CRAFT_STATE_FLAG_OUT_OF_BOUNDS     0x2    /* outside the play area: auto-turn toward the world centre */
#define CRAFT_STATE_FLAG_TUMBLING          0x8    /* EnterStuckState: tumbling tick */
#define CRAFT_STATE_FLAG_POST_CRASH_SETTLE 0x10   /* StartDeathSequence: wreck settle tick */
#define CRAFT_STATE_FLAG_FINAL_EXPLOSION   0x20   /* EnterFinalExplosion: empty per-frame hook */
#define CRAFT_STATE_FLAG_TRAINING_GRACE    0x40   /* respawn grace, counted down by phaseTimer */
#define CRAFT_STATE_FLAG_NO_SHADOW         0x80   /* set by the death sequence; the craft drivers skip the shadow */
#define CRAFT_STATE_FLAG_HIDDEN            0x100  /* set by the death sequence; model, HUD and cockpit not drawn, engine sound muted */
#define CRAFT_STATE_FLAG_LANDING_LOOP      0x200  /* inverted-recovery loop of IntegrateFrame */

/* Speech id 652 (0x28C): "no line on this level". It is not a speech_cue
 * member; the level tables hold it where a level has no take of a line and
 * the speech helpers ignore it. */
#define CRAFT_SPEECH_NO_LINE         652

/* speech_QueueFlag: SPEECH_FLAG_* in speech/speech_cues.h */
#include "speech/speech.h"

/* game_CheatFlags bits */
#define CHEATF_SECRET_CRAFT          0x2
#define CHEATF_FALCON                0x4
/* game_CheatFlags_704248[1] bits (cheat slot 32 + bit) */
#define CHEATF1_FF_CONTROL           0x2    /* cheat 0x21 (CHEAT_FF_CONTROL) */
#define CHEATF1_FF_ENABLE            0x4    /* cheat 0x22 (CHEAT_FF_ENABLE) */

/* weapons_ProjectileType */
#define WPN_TYPE_BOMB_FAST            0x8
#define WPN_TYPE_MISSILE_FAST        0xA
#define WPN_TYPE_ION_CANNON         0xC
#define WPN_TYPE_PROTON_TORP     0xD
#define WPN_TYPE_CLUSTER_MISSILE     0xE

/* sfxImpact_shock_ring_type */
#define SHOCK_RING_BIG               0x1
#define SHOCK_RING_SPHERE_FIRE       0x2
#define SHOCK_RING_FLAG_PULSE        0x8000

/* CUE_* speech ids used directly in bodies */
#define CUE_CAN_YOU_HEAR_ME_ROGUE_SQUADRON_4  0x4
#define CUE_HANG_ON_BACK_THERE_258            0x102
#define CUE_HEY_249                           0xF9
#define CUE_I_VE_LOST_ARTOO_260               0x104
#define CUE_I_M_HIT_BUT_NOT_BAD_274           0x112
#define CUE_R2DIE_626                         0x272
#define CUE_AH_IF_HAN_SOLO_COULD_SEE_ME_NOW_305   0x131
#define CUE_CHEWIE_S_NOT_GONNA_BE_HAPPY_306       0x132
#define CUE_THOSE_QUAD_GUNS_PACK_A_PUNCH_307      0x133
#define CUE_CAN_T_FIRE_THE_S_FOILS_ARE_CLOSED_308 0x134
#define CUE_GP41L16_648                       0x288

/* ================================================================== */
/*  Cross-module struct mirror needed by craft-owned by-value members  */
/*  (must precede craft_engine_sound_vars, which embeds it by value).  */
/* ================================================================== */

/** @brief 3D positional audio source. Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    struct snd_3dSource *next;
    struct snd_3dSource *prev;
    uint32_t flags;
    math_vec3 pos;
    math_vec3 vel;
    float    maxDistance;
    float    volNear;
    float    volFar;
    float    falloffCurve;
    int      voiceId;
    uint32_t groupKey;
    int16_t  soundId;
    uint16_t debounceTicks;
    float    fadeInGain;
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(struct snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(struct snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(struct snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/* ================================================================== */
/*  craft-owned sub-structs (definitions used by globals + bodies)     */
/* ================================================================== */

/** @brief Per-craftType engine-sound tuning row. Original: craft_engine_sound_config. */
struct craft_engine_sound_config
{
    uint16_t sample_id;                          /* +0x00 looping engine sample */
    uint8_t  sndParamLo;                         /* +0x02 last snd_PlayOneShot3D_58A6E3 byte (0 in every row) */
    uint8_t  volume127;                          /* +0x03 3D source volume (0..127) */
    float    falloff;                            /* +0x04 3D falloff */
    float    maxDistance;                        /* +0x08 */
    float    pitchDistMin;                       /* +0x0C speed at pitch-bend 0 */
    float    pitchDistMax;                       /* +0x10 speed at full pitch-bend */
    uint16_t pitchBaseOffset;                    /* +0x14 pitch-wheel span over the speed range */
    uint16_t pitchRange;                         /* +0x16 pitch-wheel span over nose attitude */
};
_Static_assert(sizeof(struct craft_engine_sound_config) == 24, "craft_engine_sound_config must be 24 bytes");
_Static_assert(offsetof(struct craft_engine_sound_config, volume127) == 0x03, "craft_engine_sound_config.volume127 @ +0x03");
_Static_assert(offsetof(struct craft_engine_sound_config, falloff) == 0x04, "craft_engine_sound_config.falloff @ +0x04");
_Static_assert(offsetof(struct craft_engine_sound_config, pitchBaseOffset) == 0x14, "craft_engine_sound_config.pitchBaseOffset @ +0x14");

/** @brief Throttle / flight-model tuning cached per session by
 *  craft_ConfigureFlightModel_419F00. Original: craft_flight_model_tuning. */
struct craft_flight_model_tuning
{
    float neutralThrottle;                       /* +0x00 target inside the deadzone */
    float rangeAboveCenter;                      /* +0x04 maxThrottle - neutralThrottle */
    float minThrottle;                           /* +0x08 */
    float ffKickThresholdPos;                    /* +0x0C cv->speedAccelStep: throttle-up FF kick threshold */
    float axisDeadzoneNeg;                       /* +0x10 0.2f: reverse-side axis deadzone */
    float ffKickThresholdNeg;                    /* +0x14 cv->speedDecelStep: throttle-down FF kick threshold */
    float boostDecayStep;                        /* +0x18 twice the per-call decrease while the boost timer runs */
    float riseStep;                              /* +0x1C per-call increase toward a higher target */
    float axisDeadzonePos;                       /* +0x20 0.2f: forward-side axis deadzone */
    float rangeBelowCenter;                      /* +0x24 neutralThrottle - minThrottle */
    float accumulatorGain;                       /* +0x28 axis -> accumulator gain */
    float maxThrottle;                           /* +0x2C */
};
_Static_assert(sizeof(struct craft_flight_model_tuning) == 48, "craft_flight_model_tuning must be 48 bytes");
_Static_assert(offsetof(struct craft_flight_model_tuning, ffKickThresholdPos) == 0x0C, "craft_flight_model_tuning.ffKickThresholdPos @ +0x0C");
_Static_assert(offsetof(struct craft_flight_model_tuning, axisDeadzoneNeg) == 0x10, "craft_flight_model_tuning.axisDeadzoneNeg @ +0x10");
_Static_assert(offsetof(struct craft_flight_model_tuning, ffKickThresholdNeg) == 0x14, "craft_flight_model_tuning.ffKickThresholdNeg @ +0x14");
_Static_assert(offsetof(struct craft_flight_model_tuning, boostDecayStep) == 0x18, "craft_flight_model_tuning.boostDecayStep @ +0x18");
_Static_assert(offsetof(struct craft_flight_model_tuning, riseStep) == 0x1C, "craft_flight_model_tuning.riseStep @ +0x1C");
_Static_assert(offsetof(struct craft_flight_model_tuning, axisDeadzonePos) == 0x20, "craft_flight_model_tuning.axisDeadzonePos @ +0x20");
_Static_assert(offsetof(struct craft_flight_model_tuning, accumulatorGain) == 0x28, "craft_flight_model_tuning.accumulatorGain @ +0x28");

extern struct craft_flight_model_tuning craft_FlightModel_646150;
extern struct craft_engine_sound_config craft_EngineSoundConfig_5E9420[18];

/** @brief Engine-sound message-object vars block (obj->vars). Original: craft_engine_sound_vars. */
struct craft_engine_sound_vars
{
    uint16_t targetMsgId;
    uint16_t subscriptionMsgId;
    uint16_t craftType;
    uint8_t  field_6;
    uint8_t  _pad_7;
    struct snd_3dSource source;
    struct craft_engine_sound_config *config;
};
_Static_assert(sizeof(struct craft_engine_sound_vars) == 80, "craft_engine_sound_vars must be 80 bytes");

/* ================================================================== */
/*  message_PingTarget_46D80A payload structs                          */
/*  (must live here, not function-local, per project convention).      */
/* ================================================================== */

/** @brief MSG_EVENT_COMMAND payload sent to the wingmen group
 *  (message_GroupIds_7071A0[15]). The wingmen module owns the type
 *  (wingmen_HandleMessage_4B5AC0 switches on .command); craft only builds it
 *  in craft_HandleCollision_413AD6 with command 11 ("leader hit"), which the
 *  receiver turns into wingmen_PlayPilotChatter_4B7906(wman, 0, 5).
 *  Original: wingmen_command. */
struct wingmen_command
{
    uint8_t args[24];        /* +0x00 command arguments; command 11 reads none */
    uint8_t command;         /* +0x18 */
    uint8_t _pad19[3];
    int32_t shakeDirection;  /* +0x1C written by craft_HandleCollision_413AD6, read by no receiver */
};
_Static_assert(sizeof(struct wingmen_command) == 0x20, "wingmen_command must be 32 bytes");
_Static_assert(offsetof(struct wingmen_command, command) == 0x18, "wingmen_command.command @ +0x18");
_Static_assert(offsetof(struct wingmen_command, shakeDirection) == 0x1C, "wingmen_command.shakeDirection @ +0x1C");

/** @brief Shove-request payload of the MSG_EVENT_RENDER|MSG_EVENT_DESTROY
 *  message sent by craft_TickCollisionRaycast_415750: the sender id plus a
 *  byte flag the receiver sets once it has handled the shove. One
 *  contiguous 3-byte range. */
struct message_shove_payload
{
    uint16_t senderMsgId; /* +0x00 -- decomp a3 */
    uint8_t  handled;     /* +0x02 -- decomp a3_2 */
};
_Static_assert(sizeof(struct message_shove_payload) == 4, "message_shove_payload must be 4 bytes");
_Static_assert(offsetof(struct message_shove_payload, senderMsgId) == 0x0, "message_shove_payload.senderMsgId at +0x0");
_Static_assert(offsetof(struct message_shove_payload, handled) == 0x2, "message_shove_payload.handled at +0x2");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)      */
/* ================================================================== */

/** @brief Heightmap / target query result. Original: world_query_result. */
struct world_query_result
{
    math_vec3 position;
    math_vec3 normal;
    float    fraction;
    float    distance;
    float    targetVolume;
    const char *     hitPartRecord;
};
_Static_assert(sizeof(struct world_query_result) == 40, "world_query_result must be 40 bytes");

/** @brief Raycast result mirror (craft treats hit slot as world_query_result). */
struct world_raycast_result
{
    math_vec3 position;              /* +0x00 */
    math_vec3 normal;                /* +0x0C */
    float     fraction;              /* +0x18 */
    float     distance;              /* +0x1C */
};
_Static_assert(sizeof(struct world_raycast_result) == 32, "world_raycast_result must be 32 bytes");

/** @brief One craft-body collision hit record. Original: craft_collision_hit. */
struct craft_collision_hit
{
    uint8_t  isTerrain;
    uint8_t  anchorIndex;
    uint16_t targetMsgId;
    struct world_query_result hit;
};
_Static_assert(sizeof(struct craft_collision_hit) == 44, "craft_collision_hit must be 44 bytes");

/** @brief Gate record (flag id, counter id, counter threshold). Original: l3d_object_gate. */
struct l3d_object_gate
{
    int flagId;         /* decompiler l3d_object_gate: int (not u16) -- keeps size 12 B */
    int counterId;
    int counterThreshold;
};
_Static_assert(sizeof(struct l3d_object_gate) == 12, "l3d_object_gate must be 12 bytes");

struct l3d_object
{
    uint16_t type;                   /* +0x00 l3d_object_type */
    uint16_t field_2;
    uint16_t field_4;
    uint16_t objectId;
    int      field_8;
    void    *splinePath;
    math_vec3 spawnPosition;         /* +0x10 */
    math_vec3 spawnEulerXYZ;         /* +0x1C */
    math_vec3 scaleXYZ;              /* +0x28 */
    struct l3d_object_gate genGate;  /* +0x34 */
    void    *genSpawnExt;
    uint8_t  gap_44[28];
    struct l3d_object_gate gate;     /* +0x60 */
    void    *staticPlacementExt;
    int      shieldHardened;
    uint8_t  gap_74[20];
    void    *dynamicPlacementExt;
    int      wingmanType;
};
_Static_assert(sizeof(struct l3d_object) == 144, "l3d_object must be 144 bytes");
_Static_assert(offsetof(struct l3d_object, spawnPosition) == 0x10, "l3d_object.spawnPosition @ +0x10");
_Static_assert(offsetof(struct l3d_object, gate) == 0x60, "l3d_object.gate @ +0x60");

/** @brief l3d level container (craft reads objects[] / numObjects). Original: l3d_LevelData. */
struct l3d_LevelData
{
    int      numObjects;
    struct l3d_object **objects;
    char     pad08[8];
    int      numAuxObjects;
    void   **auxObjects;
    int      numGroups;
    void   **groups;
    char     pad20[16];
    int      numBoxes;
    void   **boxes;
    int      numSplines;
    void   **splines;
    char     pad40[4];
    void    *hashBuckets;
};
_Static_assert(sizeof(struct l3d_LevelData) == 72, "l3d_LevelData must be 72 bytes");

/** @brief Named player-start box (0x90). Overlays the l3d_object record: +0x00..+0x5F object header, water parameters, spawn limits. Original: l3d_player_start_box. */
struct l3d_player_start_box
{
    uint16_t type;                   /* +0x00 l3d_object_type */
    uint16_t kind;                   /* +0x02 */
    uint16_t index;                  /* +0x04 */
    uint16_t objectId;               /* +0x06 */
    uint32_t recordSize;             /* +0x08 */
    char    *name;                   /* +0x0C */
    math_vec3 spawnPosition;         /* +0x10 */
    math_vec3 spawnEulerXYZ;         /* +0x1C */
    math_vec3 scaleXYZ;              /* +0x28 */
    struct l3d_object_gate genGate;  /* +0x34 */
    void    *genSpawnExt;            /* +0x40 */
    uint32_t _unk44;                 /* +0x44 */
    uint32_t _unk48;                 /* +0x48 */
    uint32_t flags;                  /* +0x4C */
    uint32_t runtimeData;            /* +0x50 */
    uint32_t aiInitParamCache;       /* +0x54 */
    uint32_t ionShieldMax;           /* +0x58 */
    char    *instanceName;           /* +0x5C */
    int      waterHeight;            /* +0x60 */
    int      waterWaveAmplitude;     /* +0x64 */
    float    waterPhaseRateX;        /* +0x68 */
    float    waterPhaseRateZ;        /* +0x6C */
    int      _reserved_70[5];        /* +0x70 */
    float    spawnYFloor;            /* +0x84 */
    float    spawnYCeiling;          /* +0x88 */
    float    spawnXZMargin;          /* +0x8C */
};
_Static_assert(sizeof(struct l3d_player_start_box) == 0x90, "l3d_player_start_box must be 144 bytes");
_Static_assert(offsetof(struct l3d_player_start_box, spawnPosition)      == 0x10, "l3d_player_start_box.spawnPosition must be at +0x10");
_Static_assert(offsetof(struct l3d_player_start_box, genGate)            == 0x34, "l3d_player_start_box.genGate must be at +0x34");
_Static_assert(offsetof(struct l3d_player_start_box, instanceName)       == 0x5C, "l3d_player_start_box.instanceName must be at +0x5C");
_Static_assert(offsetof(struct l3d_player_start_box, waterHeight)        == 0x60, "l3d_player_start_box.waterHeight must be at +0x60");
_Static_assert(offsetof(struct l3d_player_start_box, waterWaveAmplitude) == 0x64, "l3d_player_start_box.waterWaveAmplitude must be at +0x64");
_Static_assert(offsetof(struct l3d_player_start_box, waterPhaseRateX)    == 0x68, "l3d_player_start_box.waterPhaseRateX must be at +0x68");
_Static_assert(offsetof(struct l3d_player_start_box, waterPhaseRateZ)    == 0x6C, "l3d_player_start_box.waterPhaseRateZ must be at +0x6C");
_Static_assert(offsetof(struct l3d_player_start_box, spawnYFloor)        == 0x84, "l3d_player_start_box.spawnYFloor must be at +0x84");
_Static_assert(offsetof(struct l3d_player_start_box, spawnYCeiling)      == 0x88, "l3d_player_start_box.spawnYCeiling must be at +0x88");
_Static_assert(offsetof(struct l3d_player_start_box, spawnXZMargin)      == 0x8C, "l3d_player_start_box.spawnXZMargin must be at +0x8C");

/** @brief Camera runtime record (craft reads pos/flagWord/type/subtype/matrix/transDst/orbitYawRate). Original: camera_state (248 B). */
struct camera_state
{
    uint16_t flagWord;               /* +0x00 */
    uint16_t type;                   /* +0x02 camera_type */
    uint16_t subtype;                /* +0x04 */
    uint16_t pad06;
    int      mode;                   /* +0x08 */
    int      viewport;               /* +0x0C */
    math_vec3 pos;                   /* +0x10 */
    math_vec3 hpr;                   /* +0x1C */
    math_matrix4x3 matrix;           /* +0x28 */
    math_vec3 targetOffset;
    math_vec3 targetOffsetDefault;
    math_matrix4x3 *matrixSrc;
    math_matrix4x3 *targetMatrix;
    math_vec3 targetVec;
    math_vec3 targetVecDefault;
    math_vec3 *altPos;
    float    prevTargetDist;
    float    dampingFactor;
    float    maxAccelFactor;
    float    defaultDamping;
    float    catchUpTimer;
    float    rollOverride;
    float    rollMultiplier;
    float    unknown_B0;
    float    losDebounceTimer;
    float    minTerrainClearance;
    struct camera_state *transSrc;
    struct camera_state *transDst;
    float    transProgress;
    float    transDuration;
    float    postTransTimer;
    float    yawAxisInput;
    float    yawAxisInputLimit;
    float    orbitYawRate;           /* +0x104 */
    float    orbitDistanceRate;
    float    pitchAxisInput;
    float    pitchAxisInputLimitMin;
    float    pitchAxisInputLimitMax;
    float    cycleTimer;
    char    *scriptedActionName;
    uint16_t targetId;
    uint16_t pad_F6;
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

/** @brief HUD render context passed to craft_RenderSecondaryWeaponHud. Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;
    void    *_unused4;
    void   **shadowList;
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/** @brief Per-viewport render/view state (craft reads activeFlag/activeCamera). Original: viewport_state. */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;
    struct hal_scene_view viewCamera;
    void    *renderListBackground;
    void    *renderListSecondary;
    void    *renderListCockpit;
    void    *renderListHud;
    uint8_t  clipRegionList[8];
    uint8_t  field_tail_rest[176];
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");

/** @brief Per-viewport controller/craft state (craft owns the cv slot). Original: viewport_controller_state. */
struct viewport_controller_state
{
    uint8_t  deviceActive;
    uint8_t  pad_001;
    uint16_t playerCraftMsgId;
    struct craft_state cv;
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");

/* ================================================================== */
/*  craft.lib private / internal prototypes (in craft.h already)      */
/* ================================================================== */

int __cdecl craft_EngineSoundHandler_414510(struct message_object *obj, uint16_t eventType,
                                            struct craft_engine_sound_initData *data);

/* ================================================================== */
/*  craft.lib string-literal / rodata constants (owned; craft_globals) */
/* ================================================================== */

extern char PLAYER_STARTPOSITION_5E9404[];

/* ================================================================== */
/*  Cross-module data globals (owning module unported / elsewhere;    */
/*  link-resolved at final EXE link).                                  */
/* ================================================================== */

/* game */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern int      game_DifficultyIndex_705508;

/* loadsave */

/* mission */
extern int      mission_PauseFlag_704D28;
extern uint32_t mission_ModeFlags_704D38;
extern int      mission_Counters_70525C[129];
extern uint8_t  mission_GameSystemFlags_70547F[129];
extern uint8_t  gameLoop_DeadPlayerSlot_704D34;   /* slot of the player craft that just died */

/* camera / viewport */
extern uint8_t  camera_PausedExceptBlend_704FED;
extern uint8_t  camera_FreeLookEnableB_7064A0;
extern void    *camera_QueryHeightAndNormalContext_7064A4;
extern struct camera_state camera_TransitionScratch_7064C0[1][2];
extern struct viewport_state            viewport_States_705000[1];
extern struct viewport_controller_state world_CraftSlots_704D40[1];

/* world
 *
 * 0x703FA0..0x703FF7 is ONE 88-byte heightmap descriptor object, defined once
 * in world.lib (world_globals.c: world_hmap_703FA0). The four level extents
 * craft reads live at its +0x20 / +0x24 / +0x2C / +0x30, so the legacy names
 * are field aliases, not separate globals. craft.vcxproj carries no world
 * include path, so the layout is mirrored here and guarded by the offsets.
 */
struct world_HMapCell;
struct world_HMapTCacheEntry;

/** @brief RGB float triple. Original: world_RGBColor. */
struct world_RGBColor { float r; float g; float b; };

/** @brief Terrain heightmap descriptor (88 B). Original: world_hmap. */
struct world_hmap
{
    uint16_t                     *words;             /* +0x00 */
    struct world_HMapCell        *cells;             /* +0x04 */
    uint16_t                     *omap;              /* +0x08 */
    struct world_HMapTCacheEntry *tcache;            /* +0x0C */
    float                         vScale;            /* +0x10 */
    float                         originXCached;     /* +0x14 */
    float                         vBias;             /* +0x18 */
    float                         originZCached;     /* +0x1C */
    float                         worldOriginX;      /* +0x20 */
    float                         worldMaxX;         /* +0x24 */
    float                         worldWidthM;       /* +0x28 */
    float                         worldOriginZ;      /* +0x2C */
    float                         worldMaxZ;         /* +0x30 */
    float                         worldHeightM;      /* +0x34 */
    uint16_t                      gridWidth;         /* +0x38 */
    uint16_t                      gridHeight;        /* +0x3A */
    struct world_RGBColor         ambientColor;      /* +0x3C */
    void                         *lightColorPtrs[4]; /* +0x48 */
};
_Static_assert(sizeof(struct world_hmap) == 0x58, "world_hmap must be 88 bytes");
_Static_assert(offsetof(struct world_hmap, worldOriginX) == 0x20, "world_hmap.worldOriginX must be at +0x20");
_Static_assert(offsetof(struct world_hmap, gridWidth)    == 0x38, "world_hmap.gridWidth must be at +0x38");
_Static_assert(offsetof(struct world_hmap, ambientColor) == 0x3C, "world_hmap.ambientColor must be at +0x3C");

extern struct world_hmap world_hmap_703FA0;
#define world_WorldOriginX_703FC0 (world_hmap_703FA0.worldOriginX)  /* 0x703FA0 + 0x20 */
#define world_WorldMaxX_703FC4    (world_hmap_703FA0.worldMaxX)     /* 0x703FA0 + 0x24 */
#define world_WorldOriginZ_703FCC (world_hmap_703FA0.worldOriginZ)  /* 0x703FA0 + 0x2C */
#define world_WorldMaxZ_703FD0    (world_hmap_703FA0.worldMaxZ)     /* 0x703FA0 + 0x30 */

/* l3d */
extern struct l3d_LevelData *l3d_LevelData_704040;
extern uint32_t l3d_VisibilityFlags_704D24;

/* message */
extern uint16_t message_GroupIds_7071A0[32];

/* input / craft-fx external state */
extern uint8_t  input_FFLocked_7ACFA8;
extern uint8_t  unk_645EB8[];           /* FF-effect descriptor table (12 B stride) */
extern math_vec3 gameLoop_WorldCenter_705460;  /* heightmap centre, written at player spawn */

/* ================================================================== */
/*  Strictly-lower foundation callees (math) -- ProjectReference'd.    */
/*  Declared in math public headers; listed here for reference only.   */
/* ================================================================== */
/* math_* prototypes come from "math/*.h" via craft.h include chain.  */

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref).   */
/* ================================================================== */


/* camera */
void __cdecl raytest_GetWorldBoundingCenter_466142(struct object_simple_instance *instance, math_vec3 *outCenter);
void __cdecl camera_InitForCraftType_462E52(int viewport, int craftType, struct math_pose *craftPose);
void __cdecl camera_SetupRandomOrbitCam_462EC7(struct craft_state *cv);
void __cdecl camera_SetupRandomScenicCam_46314F(struct craft_state *cv);
int  __cdecl raytest_TestSphereVsRay_464840(struct object_simple_instance *target, math_vec3 *sourcePos, math_vec3 *rayDir, struct world_query_result *outResult);


/* explosions */
void __cdecl explosions_SpawnFireBurstSized_4C300B(const math_vec3 *origin, float lifetime);

/* hal */
char __fastcall hal_FreeMaterial_5697E0(uint16_t materialIndex);

/* input (GENUINELY UNPORTED in part; resolves at final EXE link) */
int  __fastcall input_StartFFEffect_584C50(uint8_t joystickIndex, const uint16_t *effectDesc);
int  __fastcall input_StopFFKey_584D50(int keyCode);
int  __fastcall input_IsFFKeyActive_584DF0(int keyCode);

/* l3d */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
int   __cdecl l3d_RaycastSplineNodeList_4CC520(const float *origin, float t, uint16_t *splineNodeRefs);

/* message: prototypes come from message/message.h */

/* misc no-op */
void __cdecl nop_StubA_48AEEA(void);

/* object */
int __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name, int itemIdx, math_vec3 *dst, math_matrix4x3 *outMatrix, int useCallerMatrix);

/* pcCifr (force-feedback controller) -- GENUINELY UNPORTED; link-resolved */
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, signed int gainPct, signed int directionDeg, int durationMs, char rampFlags);
void __cdecl pcCifr_StopAllEffects_4DE423(void);
char __cdecl pcCifr_StopEffectById_4DE3AE(unsigned int effectId);
char __cdecl pcCifr_PatchEffectParams_4DE601(unsigned int effectId, int32_t coefficient);

/* sfxImpact -- GENUINELY UNPORTED; link-resolved */
void     __cdecl sfxImpact_BuildRandomDirVec_47F7D4(math_vec3 *outScaled, math_vec3 *outUnitDir, float scale, int pitchRangeDeg, int basePitchDeg, int yawDeg);
void     __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor);
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(math_vec3 *origin, math_vec3 *velocity, float spawnRate, float chunkScale, float lifetime);
uint16_t __cdecl sfxImpact_SpawnDebrisFireEmitter_47EFC0(uint16_t targetMsgId, math_pose *baseXform, float lifetime, float spawnRate, float scale);
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(int typeFlags, math_vec3 *origin, math_vec3 *upAxis, void *colorWord, float ffStrength, float ffRadius, float scaleZ, float lifetime);

/* sfxJens -- GENUINELY UNPORTED; link-resolved */
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance);
uint16_t __cdecl sfxJens_SpawnImpactStreakDefault_485508(math_vec3 *origin, int16_t parentMsgId, float baseSize, float peakSize, float lifetime);
void     __cdecl sfxJens_SpawnIonImpact_4844CE(math_vec3 *origin, int16_t targetMsgId, float intensity, char spawnTrail);
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float spawnRateMul, float gravity);
void     __cdecl sfxJens_SpawnWakeRateLimited_4869EB(int16_t targetMsgId, math_vec3 *xformOriginAndVel, float axisAmplitude, float yawDeg, float pitchDeg, float drift, float lifetime, math_vec3 *targetOffset, int emitterSize);
void     __cdecl sfxJens_SpawnWaterImpact_4830A1(math_vec3 *origin, float baseSize, float peakSize, float scaleY, float intensity, float duration);

/* shadows -- link-resolved */
uint16_t __cdecl shadows_SpawnStaticDecal_488456(math_pose *xform, float dimX, float dimY, uint16_t textureClass);

/* snd */
int      __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(unsigned int vidHandle, uint16_t pitch14);
int      __fastcall snd_GetVoiceId_58AE40(struct snd_3dSource *sourceSlot);
int      __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);
int      __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity, float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);
char     __fastcall snd_StopSource_58ADA8(struct snd_3dSource *sourceSlot);
char     __fastcall snd_Update3DSource_58A620(struct snd_3dSource *sourceHandle, const math_vec3 *position, const math_vec3 *velocity, uint8_t volume127);

/* speech: speech/speech.h (included above) */

/* speeder */
void speeder_OnOwnerDeath_41C71D(void);

/* towCable -- link-resolved */
int  towCable_IsIdleOrReleased_41E33C(void);

/* trails -- GENUINELY UNPORTED; link-resolved */
void __cdecl trails_StopSpawnedFx_41E749(uint8_t slot);

/* viewport */
uint16_t __cdecl world_GetPlayerCraftMsgId_4D9D7D(int viewportIdx);

/* weapons2 (secondary weapons; public prototypes in weapons2/weapons2.h) */
void __cdecl weapons2_TeardownSecondaryWeapons_42171B(void);

/* weapons */
uint16_t __cdecl weapons_SpawnProjectile_4C3D33(int weaponType, uint16_t sourceMsgId, const math_pose *xformPtr, const math_vec3 *modelScaleVec, int16_t enableLockOn, float velocityScalar, float powerScale);

/* world */
int      __cdecl world_IsWaterAt_4CA7E6(float worldX, float worldZ);
double   __cdecl world_QueryHeightAndNormalSmooth_4C8FB1(float worldX, float worldZ, void *ctx, float *outPosNormal);
float    __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, struct world_query_result *result);
int      __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);
int      __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx, void *result);

#ifdef __cplusplus
}
#endif
