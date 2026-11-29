#pragma once

/**
 * @file camera_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims used by the
 *        camera.lib translation units.
 *
 * None of this is part of the public API; keep it out of include/camera/.
 * The camera_* globals here are owned by camera.lib (definitions live in
 * camera_state.c). Cross-module globals (game / viewport / mission /
 * loadsave state) and not-yet-ported callees (world / craft / cockpit /
 * l3d / app / trails) are declared @c extern and resolved at final link --
 * see camera_pending_externs.c for the ones camera.lib defines itself
 * while their owning module is unported.
 *
 * Original source file: camera.c (RoguePC/src/main/camera.c)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>

#include "camera/camera.h"
#include "camera/camera_types.h"

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/misc.h"
#include "math/trig.h"

#include "object/object.h"
#include "object/object_types.h"
#include "object/hob.h"

#include "message/message.h"
#include "controller/controller.h"

#include "hal/command.h"
#include "hal/state.h"
#include "hal/backend.h"
#include "hal/types.h"

#include "gsys/log.h"          /* gsys_ReportFatalAssert */
#include "audio/audio.h"       /* audio_PublishEyePosition_45D89B */
#include "raytest/raytest.h"   /* raytest_TestSphereVsRay_464840 */
#include "craft/craft.h"
#include "cockpit/cockpit.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so every use
 * sits inside an if of the original condition and the code after it runs.
 */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/*
 * x87 compares. The original compares with fcom/fcomp, fnstsw ax and
 * test ah,<mask>. An unordered result (a NaN operand) sets C3, C2 and C0, so
 * a branch on C0 (mask 01h) or on C3 (mask 40h) is also taken for NaN, while
 * the plain C relational operators are false for NaN. These macros give the
 * original outcome; operands are evaluated more than once, so pass plain
 * values (a local, a field), never a call.
 */
/** test ah,01h branch taken: a < b or unordered. */
#define CAM_X87_LT_OR_UNORD(a, b)  (!((a) >= (b)))
/** test ah,41h branch taken: a <= b or unordered. */
#define CAM_X87_LE_OR_UNORD(a, b)  (!((a) > (b)))
/** test ah,40h branch taken: a == b or unordered. */
#define CAM_X87_EQ_OR_UNORD(a, b)  (!((a) < (b) || (a) > (b)))

/* Game-state constants (game.lib headers are not on camera's include path). */
#define CHEATF_AT_ST        0x8000  /* game_CheatFlags_704248 bit */
/* GAME_LV_*: enum game_level_id (game/level_state.h). */

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief 3D positional sound source (snd module). 0x40 bytes.
 *
 * Layout guard only (camera_state.c); craft_state.soundSource holds
 * one. camera.c never touches its fields.
 */
typedef struct snd_3dSource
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
} snd_3dSource;
_Static_assert(offsetof(snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

typedef struct craft_state craft_state;

/**
 * @brief Per-viewport controller/player state (viewport module).
 *
 * Original: world_PerCraftSlot. Storage: @ref world_CraftSlots_704D40
 * (stride 0x2A0). 0x29C-byte cv payload.
 */
typedef struct viewport_controller_state
{
    uint8_t     deviceActive;
    uint8_t     pad_001;
    uint16_t    playerCraftMsgId;  /* +0x02 message id of the player craft */
    craft_state cv;
} viewport_controller_state;

/**
 * @brief Per-viewport render/view state (viewport module).
 *
 * Storage: @ref viewport_States_705000. Mirrors the binary layout; the
 * trailing 176-byte region collects fields camera.c does not touch.
 */
typedef struct viewport_state
{
    uint8_t                 activeFlag;
    uint8_t                 pad01[3];
    camera_state           *activeCamera;
    hal_scene_view             viewCamera;
    void                   *renderListBackground;
    void                   *renderListSecondary;
    void                   *renderListCockpit;
    void                   *renderListHud;
    struct hal_clip_region_list clipRegionList;
    uint8_t                 field_tail_rest[176];
} viewport_state;

/**
 * @brief Shared header of a level object record (l3d module), prefix only.
 *
 * Original: l3d_object_def_header (108 bytes; the trailing l3d_object_cfg
 * at +0x34 is not read by camera.c and is left out). Returned by
 * l3d_FindBoxByName_4CBA48.
 */
typedef struct l3d_object_def_header
{
    uint16_t  typeCode;        /* +0x00 OBJTYPE_* (1 PLAYER_START, 2 RESTART_POINT, 0x26 CAMERA_POINT) */
    uint8_t   _pad_02[4];      /* +0x02 */
    uint16_t  spawnedMsgId;    /* +0x06 message id of the spawned object, 0xFFFF none */
    uint8_t   _pad_08[4];      /* +0x08 */
    char     *name;            /* +0x0C */
    math_vec3 spawnPosition;   /* +0x10 */
    math_vec3 spawnEulerXYZ;   /* +0x1C rotation about X, Y, Z in degrees */
    math_vec3 scaleXYZ;        /* +0x28 */
} l3d_object_def_header;
_Static_assert(offsetof(l3d_object_def_header, spawnedMsgId) == 0x06, "l3d_object_def_header.spawnedMsgId at +0x06");
_Static_assert(offsetof(l3d_object_def_header, spawnPosition) == 0x10, "l3d_object_def_header.spawnPosition at +0x10");

/**
 * @brief Level camera-point record (OBJTYPE_CAMERA_POINT). 0x6C bytes.
 *
 * Original: l3d_camera_point. The name offsets are relative to the record
 * start; a name starting with '-' means none.
 */
typedef struct l3d_camera_point
{
    l3d_object_def_header header;               /* +0x00 */
    uint8_t               _pad_34[0x2C];        /* +0x34 l3d_object_cfg (unread) */
    float                 duration;             /* +0x60 -> camera_state.cycleTimer */
    int32_t               targetNameOffset;     /* +0x64 look-at target record name */
    int32_t               nextActionNameOffset; /* +0x68 follow-up record name */
} l3d_camera_point;
_Static_assert(sizeof(l3d_camera_point) == 0x6C, "l3d_camera_point must be 0x6C bytes");
_Static_assert(offsetof(l3d_camera_point, duration) == 0x60, "l3d_camera_point.duration at +0x60");

/* ================================================================== */
/*  Assertion / log message string constants (camera.c rdata)         */
/* ================================================================== */

extern char ZERO_LTEQ_V_AND_V_LT_MAX_VIEWPORTS_AND_SRC_NEQ_NULL_AND_DST_NEQ_NULL_5F7874[];
extern char SRC_TYPE_NEQ_CAM_HAND_OFF_AND_DST_TYPE_NEQ_CAM_HAND_OFF_5F78E0[];
extern char CAM_NEQ_NULL_5F7948[];
extern char CAM_NEQ_NULL_AND_POS_NEQ_NULL_AND_HPR_NEQ_NULL_5F7980[];
extern char EYE_NEQ_NULL_5F79D8[];
extern char TARGET_NULL_5F7A10[];
extern char HPR_NEQ_NULL_5F7A4C[];
extern char RS_ABSLE_ROLL_180_5F7A84[];
extern char CAM_NEQ_NULL_5F7BB0[];
extern char MV_NEQ_NULL_AND_CAM_NEQ_NULL_5F7BE8[];
extern char CAM_TERAGET_MATRIX_NEQ_NULL_5F7C30[];
extern char CV_NEQ_NULL_5F7C78[];
extern char TABLE_NULL_5F7CD4[];
extern char ZERO_LTEQ_V_5F7D10[];
extern char V_LT_MAX_VIEWPORTS_5F7D44[];
extern char ZERO_LTEQ_NUM_5F7D84[];
extern char NUM_LT_MAX_CAMERAS_5F7DBC[];
extern char ZERO_LTEQ_V_AND_V_LT_MAX_VIEWPORTS_5F7DFC[];
extern char TYPE_LT_MAX_PLAYER_CRAFTS_5F7E48[];
extern char TARGET_ID_NODE_NIL_5F7E90[];
extern char OBJ_NOT_NULL_5F7ED4[];
extern char CP_NEQ_NULL_5F7F0C[];
extern char V_GTEQ_ZERO_5F7F44[];
extern char V_LT_MAX_VIEWPORTS_5F7F78[];
extern char GP_NEQ_NULL_5F7FB8[];
extern char IMP_STUFF_ATST_HI_PATH_5F7C84[];
extern char PL_CRAFTS_C_XWG_PATH_5F7C98[];

extern char CAMERA_C_5F7848[];
extern char CAMERA_C_5F78B4[];
extern char CAMERA_C_5F791C[];
extern char CAMERA_C_5F7954[];
extern char CAMERA_C_5F79AC[];
extern char CAMERA_C_5F79E4[];
extern char CAMERA_C_5F7A20[];
extern char CAMERA_C_5F7A58[];
extern char CAMERA_C_5F7B84[];
extern char CAMERA_C_5F7BBC[];
extern char CAMERA_C_5F7C04[];
extern char CAMERA_C_5F7C4C[];
extern char CAMERA_C_5F7CA8[];
extern char CAMERA_C_5F7CE4[];
extern char CAMERA_C_5F7D18[];
extern char CAMERA_C_5F7D58[];
extern char CAMERA_C_5F7D90[];
extern char CAMERA_C_5F7DD0[];
extern char CAMERA_C_5F7E1C[];
extern char CAMERA_C_5F7E64[];
extern char CAMERA_C_5F7EA8[];
extern char CAMERA_C_5F7EE0[];
extern char CAMERA_C_5F7F18[];
extern char CAMERA_C_5F7F4C[];
extern char CAMERA_C_5F7F8C[];

extern char CAMERA_POSITION_01_609244[];
extern char CAMERA_01_609274[];
extern char CAMERA_02_609280[];
extern char CAMERA_03_60928C[];
extern char CAMERA_04_6092B0[];
extern char CAMERA_05_6092BC[];
extern char CAMERA_06_6092C8[];
extern char CAMERA_GVT_BLDG_609304[];
extern char CAMERA_SOLO_NEW_609320[];
extern char CAMERA_HL_SHUTTLE_609330[];
extern char CAMERA_SHUTTLE_01_609478[];
extern char CAMERA_GEN_60958C[];
extern char CAMERA_AT_ST_6096A0[];
extern char CAMERA_01_60972C[];
extern char CAMERA_WIN_609844[];
extern char CAMERA_WIN_609850[];
extern char CAMERA_WIN_60985C[];
extern char CAMERA_LOSE_609868[];
extern char CAMERA_LOSE_609874[];
extern char CAMERA_LOSE_609880[];
extern char CAMERA_LOSE_60988C[];
extern char CAMERA_LOSE_609898[];
extern char CAMERA_FAIL_6098EC[];
extern char CAMERA_FAIL_6098F8[];
extern char CAMERA_WIN_CUT_1_609904[];
extern char CAMERA_ON_ATAT_609918[];
extern char CAMERA_ON_ROGUE_6099B0[];

/* ================================================================== */
/*  camera.lib-owned globals (definitions in camera_state.c)          */
/* ================================================================== */

extern camera_input_limits         camera_InputLimitsByType_5E8D98[9];
extern camera_DefaultViewportRects camera_DefaultViewportRects_5F5640[1];
extern camera_template             camera_TableCraft0_5F6910[16];
extern camera_template             camera_TableCraft1_5F6CD0[16];
extern camera_template             camera_TableCraft2_5F5650[16];
extern camera_template             camera_TableCraft3_5F7090[16];
extern camera_template             camera_TableCraft4_5F6190[16];
extern camera_template             camera_TableCraft5_5F5A10[16];
extern camera_template             camera_TableCraft6_5F5DD0[16];
extern camera_template             camera_TableCraft7_5F6550[16];
extern camera_template             camera_TableCraft8_5F7450[16];
extern camera_template            *camera_TablesByCraftType_5F7810[9];
extern char                       *camera_CableCamName_5F7834;
extern uint16_t                    camera_LastTargetMessageId_5F7838;

extern math_matrix4x3              camera_ScratchMatrix_64AE78;
extern uint8_t                     camera_SpectacleCamPending_64AEA8;
extern char                       *camera_CutsceneCameraName_64AF08;
extern uint8_t                     camera_PausedExceptBlend_704FED;
extern struct object_deepcopy_instance camera_DeepCopyInstances_705140[1][2];
extern uint8_t                     camera_FreezeAll_7051F5;
extern uint8_t                     camera_FreeLookEnableA_7051F6;
extern int                         camera_SecondaryViewActive_7051F8;
extern camera_state                camera_Ring_705520[1][16];
extern uint8_t                     camera_FreeLookEnableB_7064A0;
extern void                       *camera_QueryHeightAndNormalContext_7064A4;
extern viewport_state             *camera_AltViewportPtr_7064A8;
extern camera_state                camera_TransitionScratch_7064C0[1][4];

/* ================================================================== */
/*  Cross-module globals (defined by other libs; extern only here)    */
/* ================================================================== */

/* game.lib owns these game-state flags. */
extern int             game_levelId_704264;          /* 0x704264 */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern unsigned char   mission_PauseFlag_704D28;     /* 0x704D28 */

/* controller.lib defines these; extern here to avoid a duplicate symbol. */
extern int32_t         mission_ModeFlags_704D38;     /* 0x704D38 */

/* controller.lib publishes the smoothed-axis table. */
/* controller_DeviceSmoothedAxes_706920 declared in controller/controller.h */

/* object.lib owns the simple-instance pool free list. */
extern uint16_t        object_InstancePoolFreeListHead_7079E0; /* 0x7079E0 */
extern char            object_InstancePoolFreeList_707A00[128]; /* 0x707A00 */

/* message.lib publishes the message-group id table. */
/* message_GroupIds_7071A0 declared in message/message.h */

/* ================================================================== */
/*  Cross-module globals camera.lib defines (unported owner)          */
/*  -- storage lives in camera_pending_externs.c                      */
/* ================================================================== */

extern viewport_state             viewport_States_705000[1];    /* 0x705000 (viewport, unported) */
extern uint32_t                   l3d_VisibilityFlags_704D24;   /* 0x704D24 (l3d.lib) */

/* camera.c references world_CraftSlots_704D40 with camera's own
 * viewport_controller_state view; controller.lib provides the storage. */
extern viewport_controller_state  world_CraftSlots_704D40[1];    /* 0x704D40 (viewport; controller-provided) */

/* ================================================================== */
/*  Downward-layer callees (declared here; resolved at final link)    */
/* ================================================================== */

/* world module (world.lib) */
int __cdecl world_RaycastHeightmap_4C9973(math_vec3 *rayOrigin, math_vec3 *rayDir, void *ctx, world_query_result *result);
float __cdecl world_QueryHeightAndNormal_4C8BA0(float worldX, float worldZ, void *ctx, world_query_result *result);

/* craft module (unported) */
/* Parameterless, verified against the shipped image -- each reads only
 * globals and none touches a stack slot or an input register:
 *   0x004243FA  push ebp / mov ebp,esp / mov al,[0x707AE2] / pop ebp / ret
 *   0x0040E438  push ebp / mov ebp,esp / fld dword [0x645A40] / pop ebp / ret
 *   0x004243C7  xor eax,eax / mov al,[0x707AE0] / cmp eax,4 ...   / ret
 * All nine call sites in the image (0x40DEC1, 0x461082, 0x4763E7, 0x47B1E1,
 * 0x4610AD, 0x4763C7, 0x40DEB3, 0x4610BF, 0x4763D9) push nothing and clean
 * nothing. cockpit / radar / score / craft.h already declare them (void);
 * this header was the last one passing arguments. The middle one returns on
 * ST0 (`fld dword`), which is `double` in the canonical decompiler signature and in
 * cockpit.c's definition (cockpit.lib). */
uint8_t __cdecl weapons2_GetSecondaryWeaponAmmo_4243FA(void);
/* cockpit_GetDamageShakeTimer_40E438: declared by cockpit/cockpit.h */
_Bool __cdecl weapons2_IsBombSightActive_4243C7(void); /* returns bool (AL only) */
void __cdecl weapons2_TeardownSecondaryWeapons_42171B(void);


/* l3d module (l3d.lib); returns an l3d_object_def_header * (or a record that starts with one) */
void *__cdecl l3d_FindBoxByName_4CBA48(const char *name);

/* app module (unported) */
uint16_t __cdecl app_GetXResolution_46CA7A(void);
uint16_t __cdecl app_GetYResolution_46CA85(void);

/* trails module (unported) */
void __cdecl trails_FlushSpawnedFx_41E640(uint8_t slot);

/* rsmath module (address-taken callback) */
int __cdecl rsmath_HandleMessage_4783A7(struct message_object *obj, enum message_event_type ev, void *arg);

/* ================================================================== */
/*  Internal camera helpers (shared between TUs)                      */
/* ================================================================== */

/* (none beyond the public API) */

#ifdef __cplusplus
}
#endif
