#pragma once

/**
 * @file cockpit_internal.h
 * @brief Module-private types, cross-module struct mirrors, module globals and
 *        external-callee declarations of the cockpit.lib translation units.
 *
 * cockpit.lib is the player cockpit model. It is mutually coupled with craft /
 * camera / radar / score (each direction calls the other), so those -- plus
 * controller data / loadsave / world / object / viewport / gsys / message /
 * weapons2 / particle -- are declared @c extern here and resolve at the final
 * EXE link with no reverse ProjectReference. Only math.lib is pulled in via its
 * public headers and a ProjectReference; craft_state comes from craft/craft.h
 * and the controller globals from controller/controller.h.
 *
 * None of this is part of the public API; keep it out of include/cockpit/.
 *
 * Original source file: cockpit.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "cockpit/cockpit.h"
#include "controller/controller.h"
#include "craft/craft.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Message event enum (mirror)                                       */
/* ================================================================== */

/** @brief Message-object event type. Original: message_event_type.
 *  Mirror of the canonical declaration in message/message.h -- keep in sync.
 *  Plain ordinal codes, not bit flags. */
enum message_event_type
{
    MSG_EVENT_INIT               = 0x1,
    MSG_EVENT_DESTROY            = 0x2,
    MSG_EVENT_TICK               = 0x3,
    MSG_EVENT_RENDER             = 0x4,
    MSG_EVENT_HIT                = 0x5,
    MSG_EVENT_COLLISION_SHOVE    = 0x6,
    MSG_EVENT_7                  = 0x7,
    MSG_EVENT_INIT_FLOAT         = 0x8,
    MSG_EVENT_COMMAND            = 0x9,
    MSG_EVENT_PROJECTILE_COMMAND = 0xA,
    MSG_EVENT_QUERY_HP           = 0xB,
    MSG_EVENT_RESPAWN            = 0xC,
    MSG_EVENT_PART_DRAW          = 0xE,
    MSG_EVENT_PART_EXPIRED       = 0xF,
    MSG_EVENT_PRIVATE            = 0x1000,
};

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/** @brief Object instance header. Original: object_instance_hdr. */
struct object_instance_hdr
{
    void     *modelData;             /* +0x00 hob_object * */
    float    *lodDepths;             /* +0x04 float[4] LOD switch depths; NULL -> object defaults */
    uint16_t  flagWord;              /* +0x08 object_InstanceFlagWord */
    uint8_t   currentLod;            /* +0x0A */
    uint8_t   poolSlotIdx;           /* +0x0B */
};
_Static_assert(sizeof(struct object_instance_hdr) == 12, "object_instance_hdr must be 12 bytes");
_Static_assert(offsetof(struct object_instance_hdr, lodDepths) == 0x04, "object_instance_hdr.lodDepths @ +0x04");
_Static_assert(offsetof(struct object_instance_hdr, flagWord) == 0x08, "object_instance_hdr.flagWord @ +0x08");

/** @brief Object part (links / matrix touched). Original: object_part. */
struct object_part
{
    struct object_part *links[4];    /* +0x00 [0] next, [1] prev in a render list */
    void          *extras;           /* +0x10 hal_object * */
    uint32_t       unused14;         /* +0x14 */
    float          unused18;         /* +0x18 */
    math_matrix4x3 matrix;           /* +0x1C */
};
_Static_assert(sizeof(struct object_part) == 76, "object_part must be 76 bytes");
_Static_assert(offsetof(struct object_part, extras) == 0x10, "object_part.extras @ +0x10");
_Static_assert(offsetof(struct object_part, matrix) == 0x1C, "object_part.matrix @ +0x1C");

/** @brief HAL render object embedded in a simple instance (opaque here). Original: hal_object. */
struct hal_object
{
    uint8_t _opaque[68];
};
_Static_assert(sizeof(struct hal_object) == 68, "hal_object must be 68 bytes");

/** @brief Simple instance (header + part0 + extra0). Original: object_simple_instance. */
struct object_simple_instance
{
    struct object_instance_hdr header;   /* +0x00 */
    struct object_part         part0;    /* +0x0C */
    struct hal_object          extra0;   /* +0x58 */
};
_Static_assert(sizeof(struct object_simple_instance) == 156, "object_simple_instance must be 156 bytes");
_Static_assert(offsetof(struct object_simple_instance, part0) == 0x0C, "object_simple_instance.part0 @ +0x0C");
_Static_assert(offsetof(struct object_simple_instance, part0.matrix) == 0x28, "object_simple_instance.part0.matrix @ +0x28");
_Static_assert(offsetof(struct object_simple_instance, extra0) == 0x58, "object_simple_instance.extra0 @ +0x58");

/** @brief Mesh directory entry (mesh + name). Original: object_mesh_dir_entry. */
struct object_mesh_dir_entry
{
    void *meshPtr;                   /* +0x00 hob_meshdef0 * */
    char  name[7];                   /* +0x04 */
    char  _pad;                      /* +0x0B */
};
_Static_assert(sizeof(struct object_mesh_dir_entry) == 12, "object_mesh_dir_entry must be 12 bytes");

/** @brief Message-system object (callback / vars used). Original: message_object. */
struct message_object
{
    int (__cdecl *callback)(struct message_object *, enum message_event_type, void *); /* +0x00 */
    void *vars;                      /* +0x04 */
    math_vec3 *positionPtr;          /* +0x08 */
    struct object_simple_instance *target; /* +0x0C */
    void *aiVars;                    /* +0x10 */
    uint16_t flagWord;               /* +0x14 */
    uint16_t Id;                     /* +0x16 */
    uint8_t  omemSlotIdx;            /* +0x18 */
    uint8_t  priority;               /* +0x19 */
    uint8_t  dispatchDepth;          /* +0x1A */
    uint8_t  nodeCount;              /* +0x1B */
    uint16_t nodeIds[16];            /* +0x1C */
};
_Static_assert(sizeof(struct message_object) == 60, "message_object must be 60 bytes");
_Static_assert(offsetof(struct message_object, vars) == 0x04, "message_object.vars @ +0x04");

/** @brief HUD element colour (RGBA bytes). Original: score_hud_element_color. */
struct score_hud_element_color
{
    uint8_t R;
    uint8_t G;
    uint8_t B;
    uint8_t A;
};
_Static_assert(sizeof(struct score_hud_element_color) == 4, "score_hud_element_color must be 4 bytes");
_Static_assert(offsetof(struct score_hud_element_color, A) == 3, "score_hud_element_color.A @ +3");

/** @brief Single-quad HUD mesh bound by score.lib (filled by score_BindQuadFace_47A3AB).
 *         Original: score_craft_icon_mesh. */
struct score_craft_icon_mesh
{
    uint8_t  unused00[32];           /* +0x00 never accessed */
    uint32_t faceFlags;              /* +0x20 hob_face_header.flags */
    uint32_t faceLayoutWord;         /* +0x24 hob_face_header.layoutWord */
    uint32_t faceMaterialWord;       /* +0x28 hob_face_header reserved08 / materialIdx (high word) */
    int16_t  cornerIdxTL;            /* +0x2C */
    int16_t  cornerIdxTR;            /* +0x2E */
    int16_t  cornerIdxBR;            /* +0x30 */
    int16_t  cornerIdxBL;            /* +0x32 */
    int16_t  uvCorner[4][2];         /* +0x34 */
    struct score_hud_element_color color; /* +0x44 */
};
_Static_assert(sizeof(struct score_craft_icon_mesh) == 72, "score_craft_icon_mesh must be 72 bytes");
_Static_assert(offsetof(struct score_craft_icon_mesh, faceFlags) == 0x20, "score_craft_icon_mesh.faceFlags @ +0x20");
_Static_assert(offsetof(struct score_craft_icon_mesh, cornerIdxTL) == 0x2C, "score_craft_icon_mesh.cornerIdxTL @ +0x2C");
_Static_assert(offsetof(struct score_craft_icon_mesh, uvCorner) == 0x34, "score_craft_icon_mesh.uvCorner @ +0x34");
_Static_assert(offsetof(struct score_craft_icon_mesh, color) == 0x44, "score_craft_icon_mesh.color @ +0x44");

/**
 * @brief Camera state (cockpit reads ->subtype and writes ->targetOffset).
 *        Original: camera_state.
 */
struct camera_state
{
    uint16_t flagWord;
    uint16_t type;
    uint16_t subtype;
    uint16_t pad06;
    int      mode;
    int      viewport;
    math_vec3 pos;
    math_vec3 hpr;
    math_matrix4x3 matrix;
    math_vec3 targetOffset;
    math_vec3 targetOffsetDefault;
    void    *matrixSrc;
    void    *targetMatrix;
    math_vec3 targetVec;
    math_vec3 targetVecDefault;
    void    *altPos;
    float prevTargetDist;
    float dampingFactor;
    float maxAccelFactor;
    float defaultDamping;
    float catchUpTimer;
    float rollOverride;
    float rollMultiplier;
    float unknown_B0;
    float losDebounceTimer;
    float minTerrainClearance;
    struct camera_state *transSrc;
    struct camera_state *transDst;
    float transProgress;
    float transDuration;
    float postTransTimer;
    float yawAxisInput;
    float yawAxisInputLimit;
    float orbitYawRate;
    float orbitDistanceRate;
    float pitchAxisInput;
    float pitchAxisInputLimitMin;
    float pitchAxisInputLimitMax;
    float cycleTimer;
    char *scriptedActionName;
    uint16_t targetId;
    uint16_t pad_F6;
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");
_Static_assert(offsetof(struct camera_state, subtype) == 0x04, "camera_state.subtype @ +0x04");
_Static_assert(offsetof(struct camera_state, targetOffset) == 0x58, "camera_state.targetOffset @ +0x58");
_Static_assert(offsetof(struct camera_state, targetOffsetDefault) == 0x64, "camera_state.targetOffsetDefault @ +0x64");

#include "hal/view.h"           /* struct hal_scene_view */

/** @brief Viewport state (cockpit reads [slot].activeCamera). Original: viewport_state. */
struct viewport_state
{
    uint8_t  activeFlag;
    uint8_t  pad01[3];
    struct camera_state *activeCamera;
    struct hal_scene_view viewCamera;
    void *renderListBackground;
    void *renderListSecondary;
    void *renderListCockpit;
    void *renderListHud;
    uint8_t clipRegionList[8];
    uint8_t field_tail_rest[176];
};
_Static_assert(sizeof(struct viewport_state) == 300, "viewport_state must be 300 bytes");
_Static_assert(offsetof(struct viewport_state, activeCamera) == 0x04, "viewport_state.activeCamera @ +0x04");

/** @brief Viewport controller slot (device flags + player craft). Original: viewport_controller_state. */
struct viewport_controller_state
{
    uint8_t  deviceActive;
    uint8_t  pad_001;
    uint16_t playerCraftMsgId;
    struct craft_state cv;
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");
_Static_assert(offsetof(struct craft_state, pose) == 0x04, "craft_state.pose @ +0x04");
_Static_assert(offsetof(struct craft_state, worldSlot) == 0xB8, "craft_state.worldSlot @ +0xB8");
_Static_assert(offsetof(struct craft_state, stateFlags) == 0x180, "craft_state.stateFlags @ +0x180");
_Static_assert(offsetof(struct craft_state, matrixSlot) == 0x250, "craft_state.matrixSlot @ +0x250");
_Static_assert(offsetof(struct craft_state, cockpitMsgId) == 0x28E, "craft_state.cockpitMsgId @ +0x28E");

/**
 * @brief Payload of MSG_EVENT_RENDER (built by the mission render loop).
 *        Original: game_mission_render_payload.
 */
struct game_mission_render_payload
{
    struct hal_scene_view *camera;      /* +0x00 */
    void   **renderListBackground;   /* +0x04 */
    void   **renderListSecondary;    /* +0x08 */
    void   **renderListCockpit;      /* +0x0C list head of the cockpit pass */
    void   **renderListHud;          /* +0x10 */
    void    *clipRegionList;         /* +0x14 hal_clip_region_list * */
    math_pose cameraXform;           /* +0x18 */
    void    *renderBucket;           /* +0x48 hal_object * */
    int32_t  field_4C;               /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 80, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, renderListCockpit) == 0x0C,
               "game_mission_render_payload.renderListCockpit @ +0x0C");

/* ================================================================== */
/*  Module types                                                      */
/* ================================================================== */

/**
 * @brief One dashboard lamp entry of a per-craft list ("ckpg<n><r|g|w>");
 *        a NULL name terminates the list. Original: cockpit_mesh_entry.
 */
struct cockpit_mesh_entry
{
    const char *name;                /* +0x0 mesh name; name[5] selects the lamp colour */
    uint8_t     blinkPattern;        /* +0x4 row of cockpit_SlotPhaseDurations_5E8E60 (0..2), read as a byte */
    uint8_t     _pad5[3];            /* +0x5 zero */
};
typedef struct cockpit_mesh_entry cockpit_mesh_entry;
_Static_assert(sizeof(struct cockpit_mesh_entry) == 8, "cockpit_mesh_entry must be 8 bytes");
_Static_assert(offsetof(struct cockpit_mesh_entry, name) == 0x0, "cockpit_mesh_entry.name @ +0x0");
_Static_assert(offsetof(struct cockpit_mesh_entry, blinkPattern) == 0x4, "cockpit_mesh_entry.blinkPattern @ +0x4");
_Static_assert(offsetof(struct cockpit_mesh_entry, _pad5) == 0x5, "cockpit_mesh_entry._pad5 @ +0x5");

/** @brief Per-player cockpit runtime state (0x1E8 bytes, obj->vars). Original: cockpit_state. */
struct cockpit_state
{
    struct object_simple_instance *cockpitInstance; /* +0x000 cockpit model instance */
    int       worldSlot;             /* +0x004 world / viewport slot (INIT payload [0] via ftol) */
    math_vec3 swayOffset;            /* +0x008 x lateral (+-0.025), y vertical (+-0.015), z longitudinal */
    float     damageShakeTimer;      /* +0x014 drained only, never raised in the shipped game */
    struct score_craft_icon_mesh meshSlots[6]; /* +0x018 dashboard lamp quads */
    float     slotPhaseTimeLeft[6];  /* +0x1C8 time left in the current blink phase */
    uint8_t   slotCount;             /* +0x1E0 bound lamp quads */
    uint8_t   slotPhase[6];          /* +0x1E1 0 off, 1 fade-in, 2 on, 3 fade-out */
    uint8_t   _pad1E7;               /* +0x1E7 */
};
_Static_assert(sizeof(struct cockpit_state) == 0x1E8, "cockpit_state must be 0x1E8 bytes");
_Static_assert(offsetof(struct cockpit_state, cockpitInstance) == 0x000, "cockpit_state.cockpitInstance @ +0x000");
_Static_assert(offsetof(struct cockpit_state, worldSlot) == 0x004, "cockpit_state.worldSlot @ +0x004");
_Static_assert(offsetof(struct cockpit_state, swayOffset) == 0x008, "cockpit_state.swayOffset @ +0x008");
_Static_assert(offsetof(struct cockpit_state, damageShakeTimer) == 0x014, "cockpit_state.damageShakeTimer @ +0x014");
_Static_assert(offsetof(struct cockpit_state, meshSlots) == 0x018, "cockpit_state.meshSlots @ +0x018");
_Static_assert(offsetof(struct cockpit_state, slotPhaseTimeLeft) == 0x1C8, "cockpit_state.slotPhaseTimeLeft @ +0x1C8");
_Static_assert(offsetof(struct cockpit_state, slotCount) == 0x1E0, "cockpit_state.slotCount @ +0x1E0");
_Static_assert(offsetof(struct cockpit_state, slotPhase) == 0x1E1, "cockpit_state.slotPhase @ +0x1E1");
_Static_assert(offsetof(struct cockpit_state, _pad1E7) == 0x1E7, "cockpit_state._pad1E7 @ +0x1E7");

/* ================================================================== */
/*  CRT _ftol                                                         */
/* ================================================================== */

/** @brief The CRT _ftol conversion: x87 fistp qword with truncation, low dword kept. */
static __inline uint32_t cockpit_ftol_59E130(double x)
{
    return (uint32_t)(int64_t)x;
}

/* ================================================================== */
/*  Module-owned globals (defined in cockpit_globals.c)               */
/* ================================================================== */

/* .rdata constants read from memory by the bodies. */
extern const float  cockpit_FloatZero_5BF420;        /* 0.0f */
extern const float  cockpit_SwayStep_5BF424;         /* 0.005f (0x3BA3D70A) */
extern const float  cockpit_SwayXGainBoost_5BF428;   /* 1.3f */
extern const double cockpit_StickDeadzone_5BF430;    /* (double)0.1f */
extern const double cockpit_SwayXLimit_5BF438;       /* 0x3F99999990000000 */
extern const double cockpit_SwayYLimit_5BF440;       /* (double)0.015f */
extern const float  cockpit_SwayReturnStep_5BF448;   /* 0.00125f */
extern const float  cockpit_FloatOne_5BF44C;         /* 1.0f */
extern const float  cockpit_Float255_5BF450;         /* 255.0f */

/* .data tables. cockpit_PerCraftAssetKey_5E8D48 is declared in cockpit/cockpit.h. */
extern math_vec3 cockpit_PerCraftPositionBase_5E8CD8[9];
extern float     cockpit_PerCraftScale_5E8D70[9];
extern float     cockpit_PerCraftNearClipBase_5E8E08[9];
extern float     cockpit_PerCraftFarClipBase_5E8E30[9];
extern float     cockpit_NearClip_5E8E54;
extern float     cockpit_FarClip_5E8E58;
extern float     cockpit_SlotPhaseDurations_5E8E60[3][4];

extern cockpit_mesh_entry cockpit_MeshEntriesXwing_5E8E90[7];
extern cockpit_mesh_entry cockpit_MeshEntriesYwing_5E8EC8[7];
extern cockpit_mesh_entry cockpit_MeshEntriesAwing_5E8F00[7];
extern cockpit_mesh_entry cockpit_MeshEntriesVwing_5E8F38[7];
extern cockpit_mesh_entry cockpit_MeshEntriesSpeeder_5E8F70[6];
extern cockpit_mesh_entry cockpit_MeshEntriesFalcon_5E8FA0[6];
extern cockpit_mesh_entry cockpit_MeshEntriesTie_5E8FD0[6];
extern cockpit_mesh_entry cockpit_MeshEntriesT16_5E9000[7];
extern cockpit_mesh_entry cockpit_MeshEntriesKolsch_5E9038[7];

extern struct score_hud_element_color cockpit_LampColorWhite_5E9070;
extern struct score_hud_element_color cockpit_LampColorYellow_5E9074;
extern struct score_hud_element_color cockpit_LampColorRed_5E9078;
extern cockpit_mesh_entry *cockpit_MeshNameDispatch_5E9080[9];

/* .bss singletons. */
extern struct cockpit_state *cockpit_ActiveState_645A3C;
extern float cockpit_DamageShakeTimer_645A40;

/* Assertion expression + source-path constants (names kept as given). */
extern char COCKPIT_C_5E9288[];
extern char CKPT_NEQ_NULL_5E92B8[];
extern char COCKPIT_C_5E92C8[];
extern char CV_NEQ_NULL_5E92F8[];
extern char COCKPIT_C_5E9304[];
extern char CV_COCKPIT_INST_NEQ_NULL_5E9334[];

/* ================================================================== */
/*  Cross-module data globals (link-resolved)                         */
/* ================================================================== */

/* world / viewport tables. */
extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];

/* camera ring table + pause flag. */
extern struct camera_state camera_Ring_705520[1][16];
extern uint8_t camera_PausedExceptBlend_704FED;

/* loadsave per-player flags. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
/* loadsave_Flags_70423C bits read here (values of enum loadsave_flags in game/settings.h). */
#define COCKPIT_LSF_RELATIVE_CONTROLS 0x1u   /* LSF_RELATIVE_CONTROLS */
#define COCKPIT_LSF_COCKPIT           0x20u  /* LSF_COCKPIT: pause-menu COCKPIT option */

/* hal_object.flags bits set on the cockpit model (decompiler enum hal_object_flag). */
#define COCKPIT_HAL_OBJECT_FLAG_CACHE_COMMANDS 0x8u     /* build and reuse cached draw lists */
#define COCKPIT_HAL_OBJECT_FLAG_NO_FOG         0x10000u /* render without fog */

/* particle material list ([18] = "halo" sprite of part_spr). */
extern uint16_t *particle_MaterialList_704CC4;

/* message group id table. */
extern uint16_t message_GroupIds_7071A0[32];

/* ================================================================== */
/*  External callees (resolved at final EXE link)                     */
/* ================================================================== */

/**
 * @brief Engine assertion reporter (gsys.lib, gsys/log.h). Stands in for the
 *        CRT _assert(msg, file, line) calls of cockpit.c.
 */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
struct message_object *__cdecl message_GetById_46E422(uint16_t id);

/* gsys */
void *__stdcall gsys_Malloc_5846F0(uint32_t size, int flags);

/* world: selectedCraftIdx of a world slot (0..8). */
int __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);

/* object */
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
void __cdecl object_SetFlags_471D89(struct object_instance_hdr *instance, void *mesh, uint32_t setMask, uint32_t clearMask);
struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(struct object_instance_hdr *instance, const char *name);

/* score */
void __cdecl score_BindQuadFace_47A3AB(struct score_craft_icon_mesh *quad, struct object_mesh_dir_entry *meshEntry, char setFaceFlag2);
void __cdecl score_SetQuadFaceMaterial_47A664(struct score_craft_icon_mesh *quad, uint16_t materialIdx, struct score_hud_element_color *color);

/* weapons2 (the cockpit RENDER gate masks both returns to 8 bits) */
_Bool   __cdecl weapons2_IsBombSightActive_4243C7(void);
uint8_t __cdecl weapons2_GetSecondaryWeaponAmmo_4243FA(void);

#ifdef __cplusplus
}
#endif
