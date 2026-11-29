#pragma once

/**
 * @file speeder_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        speeder.lib translation unit.
 *
 * speeder.lib is the Snowspeeder (T-47 airspeeder) flyable-craft driver:
 * session setup, per-tick flight + secondary (tow-cable) driver, wing-flap
 * matrix composition, primary-laser fire + auto-aim, message dispatcher, and
 * the owner-death cable-release hook.
 *
 * It uses math.lib heavily (matrix build / rotate / translate / scale, vec3
 * dot / cross / normalize, quaternion build + rotate, acos) via math's public
 * headers + a ProjectReference. Every other callee -- craft (MUTUAL: craft
 * calls speeder_OnOwnerDeath, so no reverse ProjectReference), towCable, atat,
 * weapons2 (canonical headers, include path only), camera, controller,
 * weapons, object, message, snd, pcCifr, shadows, gsys, world, trails, l3d,
 * loadsave, game (declared @c extern here) -- resolves at the final EXE link.
 *
 * Original source file: speeder.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/trig.h"

#include "speeder/speeder.h"
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "gsys/log.h"
#include "object/object_types.h"
#include "message/message.h"
#include "atat/atat.h"
#include "towCable/towCable.h"
#include "weapons2/weapons2.h"
/* Event-code parameter of existing handlers is still uint16_t; call sites cast to the canonical callback type. */
typedef int (__cdecl *osq_message_callback_cast)(struct message_object *, enum message_event_type, void *);

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Engine enum / flag constants (only the ones referenced)           */
/* ================================================================== */

/** @brief message_event_type values. */
#define MSG_EVENT_INIT              0x1u
#define MSG_EVENT_DESTROY           0x2u
#define MSG_EVENT_TICK              0x3u
#define MSG_EVENT_RENDER            0x4u
#define MSG_EVENT_HIT               0x5u
#define MSG_EVENT_COMMAND 0x9u
#define MSG_EVENT_RESPAWN           0xCu

/** @brief message_NewObject flag-word (small object memory).
 *  0x1, NOT 0x0 -- the shipped image pushes 1 at every call site that uses it
 *  (0x004C2D65, 0x004C3025, 0x00485040, 0x004257DC, 0x004257F4).
 *  message_BindOmem_46DCCB picks the omem pool from this bit: set = the
 *  128-byte pool, clear = the 256-byte one, so 0x0 made the engine-sound and
 *  glow-emitter objects drain the wrong pool. speeder was the last of ten
 *  modules carrying the wrong value. */
#define MSG_OMEM_SMALL              0x1

/** @brief game_CheatFlags bits. */
#define CHEATF_EXPERT               0x40
#define CHEATF_UNK_29               0x20000000

/* GAME_LV_CALAMARI (tow-cable speech-index selector): enum game_level_id, game/level_state.h. */

#include "speech/speech.h"   /* speech_QueueFlag bits */

/** @brief weapons_ProjectileType: basic laser. */
#define WPN_TYPE_LASER_BASIC        0

/* ================================================================== */
/*  Foundation struct mirrors (HOB scene-graph + object pool)         */
/* ================================================================== */

struct hob_face_header;


/* ================================================================== */
/*  message_PingTarget_46D80A payload structs                          */
/*  (must live here, not function-local, per project convention).      */
/* ================================================================== */

/** @brief MSG_EVENT_COMMAND payload exchanged between the speeder and the
 *  AT-AT (28 B, command byte at +0x18). Tags: 12 = cable attached,
 *  13 = cable released, 14 = AT-AT caught ({word msgObjectId at +0, fire
 *  serial dword at +4}); the speeder handles an incoming tag 14 by passing
 *  slots[1] to towCable_OnTargetToppled_41E319. */
struct speeder_towcable_ping
{
    int32_t slots[6]; /* +0x00 tag 14: slots[0] low word = msgObjectId, slots[1] = fire serial */
    uint8_t tag;      /* +0x18 command byte */
    uint8_t _pad[3];
};
_Static_assert(sizeof(struct speeder_towcable_ping) == 28, "speeder_towcable_ping must be 28 bytes");
_Static_assert(offsetof(struct speeder_towcable_ping, tag) == 0x18, "speeder_towcable_ping.tag");

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */


/** @brief 3D positional audio source. Original: snd_3dSource (68 B). */
struct snd_3dSource
{
    uint8_t opaque[68];
};
_Static_assert(sizeof(struct snd_3dSource) == 68, "snd_3dSource must be 68 bytes");


/** @brief Camera runtime record (speeder reads ->subtype). Original: camera_state. */
struct camera_state
{
    uint16_t flagWord;               /* +0x00 */
    uint16_t type;                   /* +0x02 */
    uint16_t subtype;                /* +0x04 */
    uint16_t pad06;
    uint8_t  tail[0xF0];             /* +0x08 .. +0xF8 */
};
_Static_assert(sizeof(struct camera_state) == 248, "camera_state must be 248 bytes");

/** @brief Per-viewport render/view state (speeder reads activeCamera). Original: viewport_state. */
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

/** @brief Per-viewport controller/craft state. Original: viewport_controller_state. */
struct viewport_controller_state
{
    uint8_t  deviceActive;
    uint8_t  pad_001;
    uint16_t playerCraftMsgId;
    struct craft_state cv;
};
_Static_assert(sizeof(struct viewport_controller_state) == 672, "viewport_controller_state must be 672 bytes");

/** @brief HUD render context passed to craft_RenderSecondaryWeaponHud. Original: view_render_context. */
struct view_render_context
{
    struct hal_scene_view *camera;
    void    *_unused4;
    void   **shadowList;
};
_Static_assert(sizeof(struct view_render_context) == 12, "view_render_context must be 12 bytes");

/** @brief Trail emitter descriptor (speeder passes &speeder_TrailDescriptor). Original: trail_emit_descriptor. */
struct trail_emit_descriptor
{
    uint8_t  count;
    uint8_t  pad01[3];
    void    *entries;                /* trail_emit_entry* */
};
_Static_assert(sizeof(struct trail_emit_descriptor) == 8, "trail_emit_descriptor must be 8 bytes");

/* ================================================================== */
/*  speeder-owned per-craft vars (288 B; message_object::vars)         */
/* ================================================================== */

/** @brief Snowspeeder per-craft session state. Original: speeder_vars (struct 1273). */
struct speeder_vars
{
    int      cv_slot;                /* +0x00 */
    float    brakeAccumL;            /* +0x04 */
    float    brakeAccumR;            /* +0x08 */
    struct object_part *flap_a_part; /* +0x0C */
    struct object_part *flap_b_part; /* +0x10 */
    struct object_part *flap_c_part; /* +0x14 */
    struct object_part *flap_d_part; /* +0x18 */
    struct hob_node *flap_a_node;    /* +0x1C */
    struct hob_node *flap_b_node;    /* +0x20 */
    struct hob_node *flap_c_node;    /* +0x24 */
    struct hob_node *flap_d_node;    /* +0x28 */
    uint8_t  fired_flag;             /* +0x2C tow cable is out */
    uint8_t  linked_flag;            /* +0x2D cable attached to an AT-AT leg */
    uint8_t  lapCueSaid;             /* +0x2E lap-2 speech cue already said */
    uint8_t  cableShotsLeft;         /* +0x2F 0xFF = unlimited; decremented per attach; 0 blocks firing */
    struct atat_leg_anchor_set atatLegQuery[4]; /* +0x30 4 * 48 B, filled by atat_FindClosestLegAnchor_48CE80 */
    uint16_t atatTargetLegId;        /* +0xF0 message id of the targeted AT-AT, 0xFFFF = none */
    uint16_t _pad_F2;                /* +0xF2 */
    int      atatBestAnchorIdx;      /* +0xF4 */
    float    cableTimer;             /* +0xF8 time spent at 3+ laps */
    math_vec3 lockedFiringPos;       /* +0xFC craft position when the cable attached */
    uint8_t  cableWrapState[2];      /* +0x108 */
    uint8_t  cableLapCount;          /* +0x10A */
    char     _pad_10B[1];            /* +0x10B */
    uint16_t target_msg_id;          /* +0x10C laser auto-aim target, 0xFFFF = none */
    uint16_t _pad_10E;               /* +0x10E */
    math_vec3 target_pos;            /* +0x110 */
    uint8_t  secondaryFireLatched;   /* +0x11C event-14 press-edge latch */
    char     _pad_11D[3];            /* +0x11D */
};
_Static_assert(sizeof(struct speeder_vars) == 288, "speeder_vars must be 288 bytes");
_Static_assert(offsetof(struct speeder_vars, flap_a_part) == 0x0C, "speeder_vars.flap_a_part");
_Static_assert(offsetof(struct speeder_vars, flap_a_node) == 0x1C, "speeder_vars.flap_a_node");
_Static_assert(offsetof(struct speeder_vars, fired_flag) == 0x2C, "speeder_vars.fired_flag");
_Static_assert(offsetof(struct speeder_vars, cableShotsLeft) == 0x2F, "speeder_vars.cableShotsLeft");
_Static_assert(offsetof(struct speeder_vars, atatLegQuery) == 0x30, "speeder_vars.atatLegQuery");
_Static_assert(offsetof(struct speeder_vars, atatTargetLegId) == 0xF0, "speeder_vars.atatTargetLegId");
_Static_assert(offsetof(struct speeder_vars, atatBestAnchorIdx) == 0xF4, "speeder_vars.atatBestAnchorIdx");
_Static_assert(offsetof(struct speeder_vars, cableTimer) == 0xF8, "speeder_vars.cableTimer");
_Static_assert(offsetof(struct speeder_vars, lockedFiringPos) == 0xFC, "speeder_vars.lockedFiringPos");
_Static_assert(offsetof(struct speeder_vars, cableWrapState) == 0x108, "speeder_vars.cableWrapState");
_Static_assert(offsetof(struct speeder_vars, cableLapCount) == 0x10A, "speeder_vars.cableLapCount");
_Static_assert(offsetof(struct speeder_vars, target_msg_id) == 0x10C, "speeder_vars.target_msg_id");
_Static_assert(offsetof(struct speeder_vars, target_pos) == 0x110, "speeder_vars.target_pos");
_Static_assert(offsetof(struct speeder_vars, secondaryFireLatched) == 0x11C, "speeder_vars.secondaryFireLatched");

/* ================================================================== */
/*  Cross-module data globals (owning module unported / elsewhere;    */
/*  link-resolved at final EXE link).                                 */
/* ================================================================== */

/* viewport tables (craft cluster). */
extern struct viewport_controller_state world_CraftSlots_704D40[1];
extern struct viewport_state            viewport_States_705000[1];

/* game / camera / craft / loadsave / l3d globals. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern uint8_t  camera_SpectacleCamPending_64AEA8;
extern float    craft_SpeechCooldown_645F68;
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint16_t message_GroupIds_7071A0[32];

/* speeder-owned runtime globals + trail descriptor (speeder_globals.c). */
extern struct speeder_vars *speeder_ActiveVars_646190;
extern struct trail_emit_descriptor speeder_TrailDescriptor_646198;

/* speeder-owned string / rodata constants (speeder_globals.c). */
extern char BOTRNS_L_5E9BF8[];
extern char BOTRNS_R_5E9C48[];
extern char UPTRNS_L_5E9C98[];
extern char UPTRNS_R_5E9CE8[];
extern char aAb[];
extern char aAb_0[];
extern char aAb_1[];
extern char aAb_2[];
extern char SCND_5E9D48[];
extern char SCND_5E9D50[];
extern char SNOWSPEEDER_5E9D94[];
extern math_vec3 speeder_LaserSpawnScale_5E9BD0;
extern math_vec3 speeder_CockpitMuzzleOffsetA_5E9BE0;
extern math_vec3 speeder_CockpitMuzzleOffsetB_5E9BEC;
extern float speeder_HalfPi_5BF70C;
extern float speeder_RadToDeg_5BF728;
extern float speeder_LaserAimDamping_5BF72C;
extern char SPEEDER_C_5E9C04[];
extern char SPEEDER_C_5E9C54[];
extern char SPEEDER_C_5E9CA4[];
extern char SPEEDER_C_5E9CF4[];
extern char SPEEDER_C_5E9D58[];
extern char SPEEDER_C_5E9DA0[];
extern char SV_FLAP_A_NEQ_NULL_5E9C34[];
extern char SV_FLAP_B_NEQ_NULL_5E9C84[];
extern char SV_FLAP_C_NEQ_NULL_5E9CD4[];
extern char SV_FLAP_D_NEQ_NULL_5E9D24[];
extern char SV_NEQ_NULL_5E9D88[];
extern char CV_INST_NEQ_NULL_5E9DD0[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* object */
struct object_part *__cdecl object_FindPartByName_471C50(struct object_instance_hdr *instance,
                                                         const char *name, struct hob_node **outScenePtr);
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
int  __cdecl object_QueueIfVisible_4715B2(void *camera, struct object_instance_hdr *header,
                                          math_vec3 *point, float radius);
void __cdecl object_ReleasePoolSlot_471C01(struct object_instance_hdr *instance);
int  __cdecl object_GetAnchorTransform_471F3F(struct object_simple_instance *instance, const char *name,
                                              int itemIdx, math_vec3 *dst, math_matrix4x3 *outMatrix,
                                              int useCallerMatrix);

/* craft: prototypes in craft/craft.h. weapons2: weapons2/weapons2.h. */

/* camera */
void __cdecl camera_TickFollowInterpForAnchor_46127B(int viewport, float defaultDist, float targetDist,
                                                     math_matrix4x3 *anchor, float accelScale, float dt);
void __cdecl camera_SetupForMessageTarget_463AA8(int viewport, uint16_t targetId);
void __cdecl camera_UpdateTargetCamLead_4638EB(int viewport, float dt);
void __cdecl camera_TriggerCableCam_463A47(int viewport);
void __cdecl camera_SetActiveByIndex_45DE4D(int viewport, int camIdx, char inheritPose);

/* weapons */
uint16_t __cdecl weapons_SpawnProjectile_4C3D33(int weaponType, uint16_t sourceMsgId,
                                                const math_pose *xformPtr, const math_vec3 *modelScaleVec,
                                                int16_t enableLockOn, float velocityScalar, float powerScale);

/* message */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
void __cdecl message_DestroyObject_46E051(uint16_t msgId);

/* snd */
int __fastcall snd_PlayOneShot3D_58A6E3(struct snd_3dSource *callerSlot, math_vec3 *position, math_vec3 *velocity,
                                        float maxDist_f32, float falloff_f32, int sourceFlags, int16_t soundId,
                                        uint8_t minVol127, uint8_t maxVol127);
int __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);

/* pcCifr */
char __cdecl pcCifr_PlayEffect_4DE1DD(unsigned int effectId, int gainPct, int directionDeg, int durationMs, char rampFlags);
char __cdecl pcCifr_LoadEffectSet_4DE0E0(int effectSetId);

/* shadows */
struct hal_scene_node;
struct hal_scene_view;
struct shadows_state;
struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass);
void __cdecl shadows_TickAndProject_487B58(struct hal_scene_node **chainHead, struct hal_scene_view *camera, math_pose *xform, struct shadows_state *self);

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

/* world */
int __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIndex);

/* trails -- craft-cluster peer; extern only (trails.lib). */
void __cdecl trails_BindDescriptor_41E8E7(struct craft_state *cv, uint8_t slot, void *descriptor);
void __cdecl trails_FreeBuffers_41EE5A(uint8_t slot);
void __cdecl trails_ResetSlot_41E852(uint8_t slot);
void __cdecl trails_TickFrame_41EF0D(uint8_t slot, float dt);

/* towCable: towCable/towCable.h. atat: atat/atat.h. Both link-resolved (no ProjectReference). */

#ifdef __cplusplus
}
#endif
