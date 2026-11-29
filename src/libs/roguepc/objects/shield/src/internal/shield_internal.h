#pragma once

/**
 * @file shield_internal.h
 * @brief Module-private state, shield-owned struct definitions, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        shield.lib translation unit.
 *
 * shield.lib is the deflector-shield FX entity: a 4-slot color animator that
 * walks the compiled shield mesh, evaluates per-slot spatial envelopes, and
 * writes a packed colour (memory byte order R, G, B, A) into every vertex
 * colour slot. Two message handlers (level-spawned and parent-attached) drive
 * an up -> drop-begin -> drop-sweep -> fadeout state machine and hit-reaction
 * slot allocation. It owns the per-spawn shield_state (heap-allocated via
 * gsys_Malloc on INIT).
 *
 * It uses math.lib via math's public headers + a ProjectReference. The object,
 * message, l3d and explosions public headers supply the shared struct layouts
 * and callee prototypes (header-only use, no ProjectReference); snd and gsys
 * callees are declared @c extern here. Everything resolves at the final EXE
 * link.
 *
 * NOTE: the SHIELD_H_600E60 / SHIELD_600E6C model-name strings are owned by
 * worldObjects.lib (they name the preloaded HOB); shield_LoadPalette_4A79E2
 * belongs to Shield.c and is defined in shield.c.
 *
 * Original source file: Shield.c (D:\Scoundrel\Code\RoguePC\src\Objects\).
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/misc.h"

#include "object/object_types.h"   /* hal_object, hob_object, hob_face_*, object_*, hal_scene_view */
#include "object/object.h"         /* object_LookupAndAllocInstance, object_DisposeInstance, object_IsVisible */
#include "object/hob.h"            /* hob_vertex */
#include "message/message.h"       /* message_object, message_event_type, message_* callees */
#include "l3d/l3d.h"               /* l3d_object, l3d_InsertObjectIntoGrid, l3d_IsActiveCameraInRangeOf */
#include "explosions/explosions.h" /* explosions_RGBA, explosions_SpawnIonFlashLarge */
#include "camera/camera_types.h"   /* world_query_result (HIT impactOrigin) */
#include "data/data.h"             /* data_LoadRawDataDefault_469116 */

#include "shield/shield.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

#define qmemcpy(d, s, n) memcpy((d), (s), (n))

/** @brief gsys.lib: report a failed assertion (the original _assert continues). */
void gsys_ReportFatalAssert(const char *expr, const char *file, unsigned line);

/* Original _assert(msg, file, line); it can return, so execution continues. */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  decompiler pseudocode byte / dword lvalue shims (#undef then redefine)   */
/* ================================================================== */

#undef LOBYTE
#undef LODWORD
#define LOBYTE(x)   (*((uint8_t *)&(x)))
#define LODWORD(x)  (*((int32_t *)&(x)))

/* ================================================================== */
/*  shield_state_machine                                              */
/* ================================================================== */

/**
 * @brief shield_state.stateMachine values (byte at +0x17C).
 *
 * SHIELD_STATE_UP         shield up / idle; the only state that reacts to hits
 *                         (level variant) and the only one in which DESTROY
 *                         puts the level record back into the l3d grid.
 * SHIELD_STATE_DROP_BEGIN one-shot start of the drop; retries every tick until
 *                         a free anim slot is available.
 * SHIELD_STATE_DROP_SWEEP ring sweep (the ring slot's falloff follows animTimer).
 * SHIELD_STATE_FADEOUT    waits until all four slots are empty, then destroys
 *                         the object.
 */
#define SHIELD_STATE_UP          0
#define SHIELD_STATE_DROP_BEGIN  1
#define SHIELD_STATE_DROP_SWEEP  2
#define SHIELD_STATE_FADEOUT     3

/* ================================================================== */
/*  l3d_object fields read by Shield.c                                */
/* ================================================================== */

/**
 * @brief Shield drop gates stored in l3d_object.gap_74 (+0x74..+0x83).
 *
 * The public l3d_object keeps this range opaque; Shield.c reads it as four
 * dwords. The level handler leaves SHIELD_STATE_UP when either gate fires.
 */
struct shield_def_down_gate
{
    int shieldDownCounterId;    /* +0x74 mission_Counters index, 0 = no gate */
    int shieldDownCounterMin;   /* +0x78 gate fires when (signed) Counters[id] >= this */
    int shieldDownFlagId;       /* +0x7C mission_GameSystemFlags index, 0 = no gate */
    int shieldDownFlagValue;    /* +0x80 gate fires when the flag byte (zero-extended) == this */
};
_Static_assert(sizeof(struct shield_def_down_gate) == 16, "shield_def_down_gate must be 16 bytes");
_Static_assert(offsetof(struct l3d_object, gap_74) == 0x74, "l3d_object.gap_74 at +0x74");
_Static_assert(sizeof(((struct l3d_object *)0)->gap_74) >= sizeof(struct shield_def_down_gate),
               "l3d_object.gap_74 must cover shield_def_down_gate");
_Static_assert(offsetof(struct l3d_object, objectId) == 0x06, "l3d_object.objectId at +0x06");
_Static_assert(offsetof(struct l3d_object, spawnPosition) == 0x10, "l3d_object.spawnPosition at +0x10");
_Static_assert(offsetof(struct l3d_object, scaleXYZ) == 0x28, "l3d_object.scaleXYZ at +0x28");
_Static_assert(offsetof(struct l3d_object, staticPlacementExt) == 0x6C, "l3d_object.staticPlacementExt at +0x6C");
_Static_assert(offsetof(struct l3d_object, shieldHardened) == 0x70, "l3d_object.shieldHardened at +0x70");

/** @brief Drop-gate view of a shield level record. */
#define SHIELD_DEF_DOWN_GATE(def)  ((const struct shield_def_down_gate *)(def)->gap_74)

/* ================================================================== */
/*  shield-owned state + palette                                      */
/* ================================================================== */

/** @brief Color-pair palette entry (start + end RGB). Original: shield_palette_entry. */
struct shield_palette_entry
{
    uint8_t startR;
    uint8_t startG;
    uint8_t startB;
    uint8_t _pad03;
    uint8_t endR;
    uint8_t endG;
    uint8_t endB;
    uint8_t _pad07;
};
_Static_assert(sizeof(struct shield_palette_entry) == 8, "shield_palette_entry must be 8 bytes");

/** @brief One of four color-envelope animation slots. Original: shield_anim_slot. */
struct shield_anim_slot
{
    uint8_t  r;
    uint8_t  g;
    uint8_t  b;
    uint8_t  a;
    float    dr;
    float    dg;
    float    db;
    float    alphaPulseOut;
    float    falloffThreshold;
    int16_t  axisX;
    int16_t  axisY;
    int16_t  axisZ;
    int16_t  _reserved1E;
    uint16_t stateMask;          /* 0 = free; 1 active, 2 azimuth mode, 4 band mode */
    int16_t  _reserved22;
    float    rotRateX;
    float    rotRateY;
    float    rotRateZ;
    float    animPhase;
    float    animSpeed;
    float    amplitude;
};
_Static_assert(sizeof(struct shield_anim_slot) == 60, "shield_anim_slot must be 60 bytes");

/** @brief Per-instance color animator. Original: shield_animator. */
struct shield_animator
{
    uint32_t **items;            /* ilist: per vertex a NULL-terminated run of colour-dword pointers */
    struct hal_object *cmesh;    /* compiled shield mesh */
    struct shield_anim_slot slot[4];
};
_Static_assert(sizeof(struct shield_animator) == 248, "shield_animator must be 248 bytes");
_Static_assert(offsetof(struct hal_object, flags) == 0x0C, "hal_object.flags at +0x0C");
_Static_assert(offsetof(struct hal_object, vertexCount) == 0x14, "hal_object.vertexCount at +0x14");
_Static_assert(offsetof(struct hal_object, meshGroupList) == 0x20, "hal_object.meshGroupList at +0x20");
_Static_assert(offsetof(struct hal_object, vertexBuffer) == 0x24, "hal_object.vertexBuffer at +0x24");

/** @brief Per-instance runtime state (0x180 B). Original: shield_state. */
struct shield_state
{
    struct object_simple_instance *inst;
    struct l3d_object *def;      /* level record (level variant only) */
    math_pose xform;
    struct shield_animator animator;
    float    animTimer;
    uint32_t _reserved134;
    float    boundingRadiusScaled;
    math_vec3 scale;
    math_matrix4x3 attachmentMatrix;
    uint16_t attachObjectId;
    int16_t  cameraInactivityCtr;
    uint8_t  stateMachine;       /* SHIELD_STATE_* */
    uint8_t  _pad17D[3];
};
_Static_assert(sizeof(struct shield_state) == 384, "shield_state must be 384 bytes");
_Static_assert(offsetof(struct shield_state, animator) == 0x38, "shield_state.animator at +0x38");
_Static_assert(offsetof(struct shield_state, animTimer) == 0x130, "shield_state.animTimer at +0x130");
_Static_assert(offsetof(struct shield_state, cameraInactivityCtr) == 0x17A, "shield_state.cameraInactivityCtr at +0x17A");
_Static_assert(offsetof(struct shield_state, stateMachine) == 0x17C, "shield_state.stateMachine at +0x17C");

/**
 * @brief MSG_EVENT_HIT payload of both shield handlers (12 B).
 *        Original: damage_event (no public header; same layout as the
 *        private copies in ai / aiMovement).
 */
struct shield_damage_event
{
    uint16_t projectileMsgId;                /* +0x00 destroyed after the reaction unless 0xFFFF */
    uint16_t senderTargetMsgId;              /* +0x02 */
    uint16_t weaponClass;                    /* +0x04 */
    uint16_t damageAmount;                   /* +0x06 */
    struct world_query_result *impactOrigin; /* +0x08 position at +0x00, normal at +0x0C */
};
_Static_assert(sizeof(struct shield_damage_event) == 12, "shield_damage_event must be 12 bytes");
_Static_assert(offsetof(struct shield_damage_event, weaponClass) == 0x04, "shield_damage_event.weaponClass at +0x04");
_Static_assert(offsetof(struct shield_damage_event, impactOrigin) == 0x08, "shield_damage_event.impactOrigin at +0x08");

/**
 * @brief INIT payload of shield_HandleAttachedMessage_4A7327 (68 B).
 *        Original: shield_attachDef. Same layout as worldDevastator_wshld_init.
 */
struct shield_attachDef
{
    math_pose   localXform;      /* +0x00 initial world pose of the panel */
    math_vec3   scale;           /* +0x30 */
    uint16_t    attachObjectId;  /* +0x3C parent message object id */
    uint16_t    _pad3E;
    const char *typeName;        /* +0x40 HOB model name */
};
_Static_assert(sizeof(struct shield_attachDef) == 68, "shield_attachDef must be 68 bytes");
_Static_assert(offsetof(struct shield_attachDef, scale) == 0x30, "shield_attachDef.scale at +0x30");
_Static_assert(offsetof(struct shield_attachDef, attachObjectId) == 0x3C, "shield_attachDef.attachObjectId at +0x3C");
_Static_assert(offsetof(struct shield_attachDef, typeName) == 0x40, "shield_attachDef.typeName at +0x40");

/* ================================================================== */
/*  Cross-module data globals (link-resolved at final EXE link).      */
/* ================================================================== */

extern uint8_t  mission_GameSystemFlags_70547F[129];
extern int      mission_Counters_70525C[129];

/* shield-owned rodata (shield_globals.c). */
extern float shield_HitFalloffThreshold_5FEBF4;
extern explosions_RGBA shield_TintDefault_5FEBF8;
extern explosions_RGBA shield_TintIon_5FEBFC;
extern struct shield_palette_entry *shield_Palette_64C3F4;
extern char SHIELD_C_5FEC00[];
extern char SHIELD_NEQ_NULL_5FEC30[];
extern char SHIELD_5FEC40[];
extern char SHIELD_C_5FEC48[];
extern char SHIELD_INST_NEQ_NULL_5FEC78[];
extern char SHIELD_C_5FEC90[];
extern char ILIST_NEQ_NULL_5FECC0[];
extern char SHIELD_C_5FECD0[];
extern char SHIELD_NEQ_NULL_5FED00[];
extern char SHIELD_C_5FED10[];
extern char SHIELD_INST_NEQ_NULL_5FED40[];
extern char SHIELD_PAL_5FED58[];
extern char SHIELD_C_5FED64[];
extern char SHIELD_COL_NEQ_NULL_5FED94[];

/* ================================================================== */
/*  Callees without an includable header (resolved at final EXE link) */
/* ================================================================== */

/** @brief Load the shield colour-pair palette. */
struct shield_palette_entry *__cdecl shield_LoadPalette_4A79E2(void);

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void __stdcall gsys_free_584960(void *ptr);

/* snd -- single-pointer callee handled via __fastcall (ABI-identical). */
int  __fastcall snd_PlayOneShot3D_58A6E3(void *callerSlot, math_vec3 *position,
                                         math_vec3 *velocity, float maxDist_f32, float falloff_f32,
                                         int sourceFlags, int16_t soundId, uint8_t minVol127, uint8_t maxVol127);

#ifdef __cplusplus
}
#endif
