#pragma once

/**
 * @file gameLoop_internal.h
 * @brief Module-private cross-module struct mirrors, external-callee
 *        declarations, cross-module data globals, and decompiler pseudocode
 *        compatibility shims for the gameLoop.lib translation unit.
 *
 * gameLoop.lib is the central in-mission loop hub: it builds the level
 * (gameLoop_InitLevel_469FA0) and runs the per-frame pause / death / respawn /
 * cutscene / exit-countdown state machine. Being the hub, it references a very
 * broad set of upper- and same-layer symbols (craft / cockpit / camera /
 * viewport / message / object / world / l3d / ai / aiSys / score / speech /
 * songMgr / soundBoxes / snd / hal / controller / subtitles / text / particle /
 * trails / sfx / weapons / app / glide). Callees and data globals come from the
 * owners' public headers where one exists (include paths only, no
 * ProjectReference); the rest are declared @c extern here. All resolve at the
 * final EXE link.
 *
 * The only strictly-lower foundation library gameLoop links against is math.lib
 * (math_SetIdentity_568550), consumed via math's public headers +
 * a ProjectReference.
 *
 * Original source file: GameLoop.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>

#include "math/types.h"
#include "aiSys/aiSys.h"
#include "math/matrix.h"

#include "animSystem/animSystem.h"   /* animSystem_InitAnimCache_45D0F0 */
#include "gameLoop/gameLoop.h"
#include "controller/controller.h"
#include "game/settings.h"   /* game_Volumes_704250 */
#include "game/level_state.h" /* game_level_state, mission_run_stats, game_PlayerCraftKind_704221 */
#include "craft/craft.h"
#include "cockpit/cockpit.h"
#include "camera/camera_types.h" /* camera_state, enum camera_type, hal_scene_view (object/object_types.h) */
#include "object/object.h"   /* object_LoadModel_46FA6C, object_HasModel_4705EB, ... */
#include "world/world.h"     /* world_hmap_703FA0, world_NodeId_704260, world_* API */
#include "hal/state.h"       /* hal_SetBorderClearGeometry_56E2C0, hal_ResetBorderClear_56E320, fog/dither */
#include "hal/debug_font.h"  /* hal_DrawDebugString_56F5C0 */
#include "songMgr/songMgr.h" /* songMgr_* */
#include "gsys/log.h"        /* gsys_ReportFatalAssert */
#include "message/message.h" /* message_*, MSG_OMEM_SKIP, MSG_EVENT_RESPAWN */
#include "score/score_types.h" /* score_hud_element_color */
#include "particle/particle.h" /* hal_object / hal_scene_node layouts, particle_Cleanup_47331C */
#include "hal/frame.h"       /* hal_frame_timing, hal_GetFrameTiming_56A0F0 */
#include "hal/scene.h"       /* hal_BeginFrame_56A210, hal_PresentFrame_56E7E0 */
#include "hal/command.h"     /* hal_EndCommandList_56E780, hal_BuildViewportCommands_56D110, hal_ClearCacheRef_56E960 */
#include "hal/surface.h"     /* hal_WaitForIdle_56E7C0 */
#include "math/misc.h"       /* math_BuildPoseFromMatrix4x3_46F44C */
#include "camera/camera.h"   /* camera_TickFrame_4645A1, camera_BuildRenderCommands_464604, ... */

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so each use
 * sits inside an if of the original condition and the code after it runs.
 */
#undef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/* MSG_OMEM_SKIP / MSG_EVENT_RESPAWN: message/message.h (via score_types.h). */

/* game_CheatFlags bits. */
#define CHEATF_SECRET_CRAFT     0x2
#define CHEATF_INFINITE_LIVES   0x400000

/* selectable player craft indices (into craftNames / craftCallbacks). */
#define CRAFT_VWING             0x3
#define CRAFT_TIE               0x6
#define CRAFT_KOELSCH           0x8

/* ================================================================== */
/*  Foundation struct mirrors (layout-faithful; not owned here)       */
/* ================================================================== */

/** @brief message_object event dispatcher signature (message_object::callback). */
typedef int(__cdecl *message_callback)(struct message_object *self, enum message_event_type eventType, void *data);

/** @brief 3D positional sound source (snd module). 0x44-byte embed. */
struct snd_3dSource
{
    struct snd_3dSource *next;
    struct snd_3dSource *prev;
    uint32_t             flags;
    math_vec3            pos;
    math_vec3            vel;
    float                maxDistance;
    float                volNear;
    float                volFar;
    float                falloffCurve;
    int32_t              voiceId;
    uint32_t             groupKey;
    int16_t              soundId;
    uint16_t             debounceTicks;
    float                fadeInGain;
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");
_Static_assert(offsetof(struct snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(struct snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(struct snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/**
 * @brief Per-viewport controller/player state (viewport module).
 * Storage: @ref world_CraftSlots_704D40.
 */
struct viewport_controller_state
{
    uint8_t            deviceActive;
    uint8_t            pad_001;
    uint16_t           playerCraftMsgId;
    struct craft_state cv;
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");

/* camera_state (0xF8) / hal_scene_view (0x5C) / hal_clip_region_list (8) come
 * from camera/camera_types.h, object/object_types.h and hal/types.h. */
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");
_Static_assert(offsetof(struct camera_state, targetMatrix) == 0x74, "camera_state.targetMatrix must be at +0x74");
_Static_assert(sizeof(struct hal_scene_view) == 92, "hal_scene_view must be 92 bytes");

/**
 * @brief Per-viewport render/view state (viewport module).
 * Storage: @ref viewport_States_705000. Kept as a local mirror: the
 * viewport module has no public header for it.
 *
 * The tail is the per-viewport render scratch used by
 * gameLoop_RunMissionLoop_46A3E4: the clip-region storage the clip list
 * points at, a scene node linked at the head of the view's scene list each
 * frame, and the HAL object that node renders.
 */
struct viewport_state
{
    uint8_t                     activeFlag;             /* +0x00 */
    uint8_t                     pad01[3];               /* +0x01 */
    struct camera_state        *activeCamera;           /* +0x04 */
    struct hal_scene_view          viewCamera;             /* +0x08 */
    void                       *renderListBackground;   /* +0x64 */
    void                       *renderListSecondary;    /* +0x68 */
    void                       *renderListCockpit;      /* +0x6C */
    void                       *renderListHud;          /* +0x70 */
    struct hal_clip_region_list clipRegionList;         /* +0x74 */
    struct hal_clip_rect        clipRegions[4];         /* +0x7C */
    struct hal_scene_node       scratchNode;            /* +0x9C */
    struct hal_object           scratchObject;          /* +0xE8 */
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");
_Static_assert(offsetof(struct viewport_state, clipRegionList) == 0x74, "viewport_state.clipRegionList at +0x74");
_Static_assert(offsetof(struct viewport_state, clipRegions) == 0x7C, "viewport_state.clipRegions at +0x7C");
_Static_assert(offsetof(struct viewport_state, scratchNode) == 0x9C, "viewport_state.scratchNode at +0x9C");
_Static_assert(offsetof(struct viewport_state, scratchObject) == 0xE8, "viewport_state.scratchObject at +0xE8");

/**
 * @brief MSG_EVENT_RENDER payload built by gameLoop_RunMissionLoop_46A3E4.
 *
 * Handlers receive a pointer to the whole block and read past the six
 * leading pointers (camera pose at +0x18, render bucket at +0x48), so it
 * is one object.
 *
 * Original: game_mission_render_payload.
 */
struct game_mission_render_payload
{
    struct hal_scene_view          *camera;                /* +0x00 */
    void                       **renderListBackground;  /* +0x04 */
    void                       **renderListSecondary;   /* +0x08 */
    void                       **renderListCockpit;     /* +0x0C */
    void                       **renderListHud;         /* +0x10 */
    struct hal_clip_region_list *clipRegionList;        /* +0x14 */
    math_pose                    cameraXform;           /* +0x18 */
    struct hal_object           *renderBucket;          /* +0x48 */
    int32_t                      field_4C;              /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 80, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, cameraXform) == 0x18, "render payload cameraXform at +0x18");
_Static_assert(offsetof(struct game_mission_render_payload, renderBucket) == 0x48, "render payload renderBucket at +0x48");

/**
 * @brief Mission-mode dispatch handler: (mode, dt) -> nonzero when finished.
 */
typedef int (__cdecl *game_mission_mode_handler)(int mode, float dt);

/**
 * @brief One record of the mission-mode dispatch table (0xFF mode ends it).
 *
 * Original: game_mission_mode_entry.
 */
struct game_mission_mode_entry
{
    uint8_t                   mode;     /* +0x00 */
    uint8_t                   pad[3];   /* +0x01 */
    game_mission_mode_handler handler;  /* +0x04 */
};
_Static_assert(sizeof(struct game_mission_mode_entry) == 8, "game_mission_mode_entry must be 8 bytes");

/** @brief Mission-mode dispatch table (9 records + 0xFF end). Original: 0x5F8620. */
extern struct game_mission_mode_entry game_MissionModeTable_5F8620[10];

/* game_level_state + mission_run_stats come from game/level_state.h. */
_Static_assert(offsetof(struct game_level_state, playerCraftKind) == 1, "game_level_state +0x01 (player craft kind)");
_Static_assert(offsetof(struct game_level_state, selectedDifficulty) == 2, "game_level_state +0x02 (difficulty)");
_Static_assert(offsetof(struct game_level_state, secondaryWeaponSel) == 3, "game_level_state +0x03 (secondary weapon selection)");

/* ================================================================== */
/*  Cross-module data globals (defined by other libs; extern here).   */
/*  Types follow the binary data export; owned by game / craft /      */
/*  mission / loadsave / score / camera / viewport / l3d / world /    */
/*  cockpit / render libs.                                            */
/* ================================================================== */

/* craft / game selection state (game.lib / craft.lib). */
/* 0x704222 is game_LevelState_704220.selectedDifficulty -- read through the
 * struct, not through a private mirror (see gameLoop_InitLevel). */
extern int      game_DifficultyIndex_705508;           /* 0x705508 */

/* mission objective / counter state (mission.lib). */
extern int      mission_Counters_70525C[129];           /* 0x70525C */
extern uint8_t  mission_GameSystemFlags_70547F[129];    /* 0x70547F */
extern float    mission_FloatRegs_704D00[8];            /* 0x704D00 */
extern int      mission_PauseFlag_704D28;               /* 0x704D28 enum mission_pause_state */
extern uint32_t mission_ModeFlags_704D38;               /* 0x704D38 enum mission_mode_flags */

/* load/save flags (loadsave.lib). */

/* camera toggles (camera.lib). */
extern uint8_t  camera_FreezeAll_7051F5;                /* 0x7051F5 */
extern uint8_t  camera_FreeLookEnableA_7051F6;          /* 0x7051F6 */
extern uint8_t  camera_PausedExceptBlend_704FED;        /* 0x704FED */

/* Write-only bytes: only zero stores (gameLoop_ResetCameraState_469B70,
 * gameLoop_InitLevel_469FA0); defined in gameLoop_globals.c. */
extern uint8_t  gameLoop_WriteOnlyFlag_7051F4;          /* 0x7051F4 */
extern uint8_t  gameLoop_WriteOnlyFlag_704FF6;          /* 0x704FF6 */
extern uint8_t  gameLoop_WriteOnlyFlag_705500;          /* 0x705500 */
extern uint8_t  gameLoop_WriteOnlyFlag_705130;          /* 0x705130 */
extern char    *camera_CutsceneCameraName_64AF08;       /* 0x64AF08 */
extern char    *camera_CableCamName_5F7834;             /* 0x5F7834 */
extern camera_state camera_Ring_705520[1][16];          /* 0x705520 */
extern math_vec3 hpr;                                   /* 0x??? (camera hpr scratch) */

/* game options / progression (game.lib). */
extern int      game_levelId_704264;                    /* 0x704264 (game_level_id) -- dword in the binary */
/* game_LevelState_704220 and the game_PlayerCraftKind_704221 alias
 * (+0x01) come from game/level_state.h. */
extern float    game_ElapsedSeconds_704268;             /* 0x704268 */

/* per-frame mission scratch (mission / render / score). */
extern int      game_MissionSettleFrames_704CE0;        /* 0x704CE0 */
extern float    game_MissionClockSeconds_704CDC;                             /* 0x704CDC */
extern uint32_t render_FrameCounter_704FE4;             /* 0x704FE4 */
extern unsigned int game_MissionFrameCounter_705504;                           /* 0x705504 */
extern uint8_t  gameLoop_PhaseStep_704D20;                         /* 0x704D20 */
extern float    gameLoop_PhaseTimer_704D30;                             /* 0x704D30 */
extern uint8_t  gameLoop_DeadPlayerSlot_704D34;          /* 0x704D34 */
extern uint8_t  gameLoop_PauseSetsBit100_704D2C;                             /* 0x704D2C */
extern char     gameLoop_DebugPosText_705200[92];       /* 0x705200 (debug position text) */
extern float    score_FadeAlpha_704CC0;                 /* 0x704CC0 */

/* world state (world.lib / l3d.lib). world_hmap_703FA0 (the 88-byte
 * heightmap descriptor whose +0x20/+0x24/+0x2C/+0x30 hold the level extents)
 * and world_NodeId_704260 come from world/world.h. */
extern uint32_t l3d_VisibilityFlags_704D24;             /* 0x704D24 */
extern math_vec3 l3d_AltCameraPos_704060;               /* 0x704060 */
extern math_vec3 gameLoop_WorldCenter_705460;           /* 0x705460 (world centre) */

/* addCraft / texAnim resource tables (cockpit tables: cockpit/cockpit.h). */
extern char    *craftNames_5F8670[9];                   /* 0x5F8670 */
extern message_callback craftCallbacks_5F8698[9];       /* 0x5F8698 */

/* viewport render/controller state arrays (viewport.lib / controller.lib). */
extern struct viewport_controller_state world_CraftSlots_704D40[1]; /* 0x704D40 */
extern struct viewport_state            viewport_States_705000[1]; /* 0x705000 */

/* ================================================================== */
/*  gameLoop-owned rodata (defined in gameLoop_globals.c)             */
/* ================================================================== */

extern char GAME_TXT_5F8708[];
extern char GAME_LOOP_C_5F8714[];
extern char WORLD_NODE_ID_NEQ_NODEL_NIL_5F8744[];
extern char PLAYER_STARTPOSITION_5F8760[];
extern char GAME_LOOP_C_5F8778[];
extern char PL_PARAM_NEQ_NULL_5F87A8[];
extern char GAME_LOOP_C_5F87D4[];
extern char CUT_SCENE_CAMERA_NAME_NEQ_NULL_5F8804[];
extern char PL_CRAFTS_5F8824[10];
extern char IMP_STUFF_5F8830[10];
extern char PL_CRAFTS_RMOBIL_PATH_5F8844[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link)           */
/* ================================================================== */

/* game */
uint8_t __cdecl game_GetCraftSecondaryCount_43BE72(uint8_t craftKind, uint8_t secondaryType);
int  __cdecl game_GetWorldMaxTiles_46CAF9(void);
void __cdecl game_PollDevHotkeys_475082(void);
bool __cdecl game_AdjustLODForFramerate_474DED(float frameTime);

/* message: message/message.h (via score/score_types.h). */

/* object: object/object.h. hal: hal/state.h + hal/debug_font.h. */

/* texAnim / audio / animSystem / aiSys / gameEvents / particle / shadows */
void __cdecl texAnim_AllocTable_48C380(int count);
void __cdecl texAnim_ResetPaletteCycles_48C8AA(void);
void __cdecl audio_Init_45D2B0(void);
char __cdecl gameEvents_Init_469C20(void);  /* gameEvents module, hosted in mission.lib */
void __cdecl particle_Init_4731E0(void);
void shadows_ResetMaterialCache_48882E(void);

/* text / subtitles */
void __cdecl text_Init_48CCF2(char *resourceName);
void __cdecl subtitles_Init_48BB70(void);
void __cdecl subtitles_SetPosition_48BC6E(int16_t xOffset, int16_t y);

/* camera */
void __cdecl camera_ResetDeepCopyInstances_461624(void);
void __cdecl camera_InitSubsystem_461711(void);
void __cdecl camera_BuildTransformFromPosHpr_45DB4F(camera_state *cam, math_vec3 *pos, math_vec3 *hpr);
void __cdecl audio_AddSndListener_45D380(void);
void __cdecl camera_SetupFromControlPoint_463D33(int viewport, char *cpName);
void __cdecl camera_RestartCameras_46444D(int viewport);
int  __cdecl camera_SpawnAtstCheatCraft_462421(int viewport);

/* weapons / l3d (world_*: world/world.h) */
void __cdecl weapons_InitModule_4C632F(void);
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);
void __cdecl l3d_CullForActiveCamera_4CBB8E(void);

#include "speech/speech.h"   /* speech_*, speech_MusicDuckActive_7041CE */

/* score / soundBoxes (songMgr_*: songMgr/songMgr.h) */
void __cdecl score_Init_47EECC(void);
void score_NotifyRespawn_47EF36(void);
struct score_hud_element_color;
void __cdecl score_StartScreenWipe_47EF53(const struct score_hud_element_color *color, float rate);
void __cdecl soundBoxes_BroadcastReset_4AAA7E(void);

/* snd / input / glide */
void __fastcall snd_SendCommand_5933DA(uint8_t targetValue, uint16_t durationQ, uint8_t slot);
void __fastcall snd_AuxRampSetLocked_593722(uint8_t targetValue, uint16_t durationQ, uint8_t slot);
uint8_t snd_IsInitialized_593DB0(void);
void input_StopAllActiveFFEffects_584E20(void);
char glide_sub_573D40(void);

/* aiSys / sfx / tileCache / trails / craft / viewport */
void __cdecl sfx_InitAll_4876F2(void);
/* 0x46A3D3 pushes 0x1000 to this empty hook (add esp, 4 after the call);
 * the callee ignores it. tileCache.h declares it (void). */
void __cdecl tileCache_OnLevelReady_4CF997(int unused);
void __cdecl tileCache_OnViewSwitch_4CF99C(void);
void __cdecl trails_FlushSpawnedFx_41E640(uint8_t slot);
void __cdecl weapons2_BackupSecondaryAmmo_421865(void);
void __cdecl weapons2_SoftResetSecondaryWeapons_421821(void);

/* app */
uint16_t app_GetYResolution_46CA85(void);
uint16_t app_GetXResolution_46CA7A(void);
char __cdecl app_SetLODLevel_4752AD(int level);

/* mission run loop / teardown callees without a reachable public header */
extern int      camera_SecondaryViewActive_7051F8;      /* 0x7051F8 (camera_state.c) */
void __cdecl worldWater_StepWaterAnim_4D92A3(float dt);
void __cdecl worldWater_StepAnimatedTextures_4D9B71(float dt);
char __cdecl gameEvents_Tick_469C51(float dt);          /* gameEvents module, hosted in mission.lib */
void __cdecl texAnim_Update_48C52A(float deltaTime);
void __cdecl texAnim_UpdatePaletteCycles_48C9B0(float dt);
void __cdecl texAnim_FreeTable_48C3EE(void);
void __cdecl audio_PublishListener_45D6FF(float dt);
void __cdecl audio_RemoveSndListener_45D431(void);
void __cdecl audio_WaitAndFree_45D440(void);
void __cdecl subtitles_Tick_48BE89(float deltaTime);
void __cdecl subtitles_PrepareForRender_48BD5C(struct hal_scene_view *camera);
void __cdecl subtitles_Shutdown_48BCEC(void);
void __cdecl weapons_ShutdownModule_4C64C8(void);
char __cdecl worldObjects_Shutdown_4C0CAF(void);
void __cdecl text_Shutdown_48CE2C(void);
void __cdecl l3d_FreeLevelData_4CBA16(void);
bool input_PollAll_586180(void);

#ifdef __cplusplus
}
#endif
