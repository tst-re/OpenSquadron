/**
 * @file aiSys_types.h
 * @brief Full definitions of the types shared by the AI cluster (aiSys, ai,
 *        aiMovement): the AiVars block and its slab, the per-mode movement
 *        views, the spline definition, the targeting / behaviour sub-blocks,
 *        the level hook row and the AI message payloads.
 *
 * Layout and field names follow the original binary. Every struct is checked
 * with _Static_assert on its size and on the offset of every field.
 *
 * This header is for the three AI libraries. Libraries that only pass
 * aiSys_AiVars pointers, or keep their own partial layout mirror of it,
 * include aiSys/aiSys.h (forward declarations only) instead, since a full
 * definition here would clash with their mirror.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "math/types.h"       /* math_vec3, math_quat */
#include "view/view.h"        /* math_spline */
#include "message/message.h"  /* struct message_object */
#include "l3d/l3d.h"          /* struct l3d_object_gate, struct l3d_node_effect */
#include "l3d/l3d_defs.h"     /* struct ai_spline_follow_params */
#include "aiSys/aiSys.h"      /* aiSys_attach_init_fn */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct aiSys_SplineEventEntry       aiSys_SplineEventEntry;
typedef struct aiSys_SplineDef              aiSys_SplineDef;
typedef struct aiSys_SplineCursor           aiSys_SplineCursor;
typedef struct aiSys_SplineAttachment       aiSys_SplineAttachment;
typedef struct aiSys_SplineLink             aiSys_SplineLink;
typedef struct aiSys_ClearanceGrid          aiSys_ClearanceGrid;
typedef struct aiSys_MoveScratch            aiSys_MoveScratch;
typedef struct aiSys_MoveSplineView         aiSys_MoveSplineView;
typedef struct aiSys_MoveRoamView           aiSys_MoveRoamView;
typedef struct aiSys_MoveChaseView          aiSys_MoveChaseView;
typedef struct aiSys_MovePatrolView         aiSys_MovePatrolView;
typedef struct aiSys_CandidateListState     aiSys_CandidateListState;
typedef struct aiSys_AimLockState           aiSys_AimLockState;
typedef struct ai_behavior_callback_slot    ai_behavior_callback_slot;
typedef struct aiSys_AiVars                 aiSys_AiVars;
typedef struct aiSys_AiVarsSlab             aiSys_AiVarsSlab;
typedef struct aiSys_LevelFunctions         aiSys_LevelFunctions;
typedef struct ai_spline_follow_params      ai_spline_follow_params;
typedef struct ai_event7_relay_payload      ai_event7_relay_payload;
typedef struct aiMovement_spline_event_node aiMovement_spline_event_node;

/**
 * @brief Movement mode of an AI craft (aiSys_AiVars.movementState).
 *
 * One byte in the original; the field is declared uint8_t because a C enum
 * has int width. Original: aiMovement_state_machine.
 */
enum aiMovement_state_machine
{
    AIMOVE_INACTIVE      = 0x0,
    AIMOVE_SPLINE_FOLLOW = 0x1,
    AIMOVE_CHASE_POINT   = 0x2,
    AIMOVE_PATROL_BOX    = 0x3,
    AIMOVE_ROAM_ZONE     = 0x4,
};

/**
 * @brief Behaviour callback stored in ai_behavior_callback_slot.callback.
 *
 * Called as callback(self, (int)subCounter). Original: ai_behavior_callback_fn.
 */
typedef int (__cdecl *ai_behavior_callback_fn)(struct message_object *self, int subCounter);

_Static_assert(sizeof(math_vec3) == 12, "math_vec3 must be 12 bytes");
_Static_assert(sizeof(math_quat) == 16, "math_quat must be 16 bytes");
_Static_assert(sizeof(math_spline) == 12, "math_spline must be 12 bytes");
_Static_assert(sizeof(struct l3d_object_gate) == 12, "l3d_object_gate must be 12 bytes");
_Static_assert(sizeof(struct l3d_node_effect) == 16, "l3d_node_effect must be 16 bytes");
_Static_assert(offsetof(struct message_object, aiVars) == 0x10, "message_object.aiVars at +0x10");
_Static_assert(offsetof(struct message_object, Id) == 0x16, "message_object.Id at +0x16");

/**
 * @brief One event of a spline path definition: type, two float parameters and a string offset.
 *
 * 16 bytes. Original: aiSys_SplineEventEntry.
 */
struct aiSys_SplineEventEntry
{
    unsigned int type;                                         /* +0x000 */
    float param1;                                              /* +0x004 */
    float param2;                                              /* +0x008 */
    int stringOffset;                                          /* +0x00C */
};
_Static_assert(sizeof(struct aiSys_SplineEventEntry) == 16, "aiSys_SplineEventEntry must be 16 bytes");
_Static_assert(offsetof(struct aiSys_SplineEventEntry, type) == 0x0, "aiSys_SplineEventEntry.type at +0x0");
_Static_assert(offsetof(struct aiSys_SplineEventEntry, param1) == 0x4, "aiSys_SplineEventEntry.param1 at +0x4");
_Static_assert(offsetof(struct aiSys_SplineEventEntry, param2) == 0x8, "aiSys_SplineEventEntry.param2 at +0x8");
_Static_assert(offsetof(struct aiSys_SplineEventEntry, stringOffset) == 0xC, "aiSys_SplineEventEntry.stringOffset at +0xC");

/**
 * @brief One attachment of a spline path: the progress at which it fires and the
 * index of its link table entry (aiSys_SplineDef.attachments).
 *
 * 8 bytes. Original: aiSys_SplineAttachment.
 */
struct aiSys_SplineAttachment
{
    float distance;                                            /* +0x000, progress at which the attachment fires */
    uint16_t field4;                                           /* +0x004 */
    uint16_t linkIdx;                                          /* +0x006, index into the link table */
};
_Static_assert(sizeof(struct aiSys_SplineAttachment) == 8, "aiSys_SplineAttachment must be 8 bytes");
_Static_assert(offsetof(struct aiSys_SplineAttachment, distance) == 0x0, "aiSys_SplineAttachment.distance at +0x0");
_Static_assert(offsetof(struct aiSys_SplineAttachment, field4) == 0x4, "aiSys_SplineAttachment.field4 at +0x4");
_Static_assert(offsetof(struct aiSys_SplineAttachment, linkIdx) == 0x6, "aiSys_SplineAttachment.linkIdx at +0x6");

/**
 * @brief One link table entry of a spline path (at splineDef + 0xD4 + linkTableOffset):
 * object category and the level node it names.
 *
 * 4 bytes. Original: aiSys_SplineLink.
 */
struct aiSys_SplineLink
{
    uint16_t objectCategory;                                   /* +0x000, 7 = L3D_CAT_TYPE_SPHERE */
    uint16_t splineIdx;                                        /* +0x002, index into l3d_LevelData.splines */
};
_Static_assert(sizeof(struct aiSys_SplineLink) == 4, "aiSys_SplineLink must be 4 bytes");
_Static_assert(offsetof(struct aiSys_SplineLink, objectCategory) == 0x0, "aiSys_SplineLink.objectCategory at +0x0");
_Static_assert(offsetof(struct aiSys_SplineLink, splineIdx) == 0x2, "aiSys_SplineLink.splineIdx at +0x2");

/**
 * @brief Spline path definition read from the level data: origin, control points,
 * attachment list, end-of-path counter/flag effects, eight events and the link table offset.
 *
 * 260 bytes. Original: aiSys_SplineDef.
 */
struct aiSys_SplineDef
{
    uint8_t _pad0[16];                                         /* +0x000 */
    struct math_vec3 origin;                                   /* +0x010 */
    int nodeCount;                                             /* +0x01C */
    float *controlPoints;                                      /* +0x020 */
    float speedReference;                                      /* +0x024 */
    int attachmentCount;                                       /* +0x028 */
    struct aiSys_SplineAttachment *attachments;                /* +0x02C */
    uint8_t _pad30[16];                                        /* +0x030 */
    int endReachedCounterIdx;                                  /* +0x040 */
    int endReachedCounterDelta;                                /* +0x044 */
    int endReachedFlagIdx;                                     /* +0x048 */
    int endReachedFlagVal;                                     /* +0x04C */
    int bankDirFlag;                                           /* +0x050 */
    struct aiSys_SplineEventEntry events[8];                   /* +0x054 */
    uint8_t _padD4[4];                                         /* +0x0D4 */
    int linkTableOffset;                                       /* +0x0D8 */
    uint8_t _padDC[40];                                        /* +0x0DC */
};
_Static_assert(sizeof(struct aiSys_SplineDef) == 260, "aiSys_SplineDef must be 260 bytes");
_Static_assert(offsetof(struct aiSys_SplineDef, _pad0) == 0x0, "aiSys_SplineDef._pad0 at +0x0");
_Static_assert(offsetof(struct aiSys_SplineDef, origin) == 0x10, "aiSys_SplineDef.origin at +0x10");
_Static_assert(offsetof(struct aiSys_SplineDef, nodeCount) == 0x1C, "aiSys_SplineDef.nodeCount at +0x1C");
_Static_assert(offsetof(struct aiSys_SplineDef, controlPoints) == 0x20, "aiSys_SplineDef.controlPoints at +0x20");
_Static_assert(offsetof(struct aiSys_SplineDef, speedReference) == 0x24, "aiSys_SplineDef.speedReference at +0x24");
_Static_assert(offsetof(struct aiSys_SplineDef, attachmentCount) == 0x28, "aiSys_SplineDef.attachmentCount at +0x28");
_Static_assert(offsetof(struct aiSys_SplineDef, attachments) == 0x2C, "aiSys_SplineDef.attachments at +0x2C");
_Static_assert(offsetof(struct aiSys_SplineDef, _pad30) == 0x30, "aiSys_SplineDef._pad30 at +0x30");
_Static_assert(offsetof(struct aiSys_SplineDef, endReachedCounterIdx) == 0x40, "aiSys_SplineDef.endReachedCounterIdx at +0x40");
_Static_assert(offsetof(struct aiSys_SplineDef, endReachedCounterDelta) == 0x44, "aiSys_SplineDef.endReachedCounterDelta at +0x44");
_Static_assert(offsetof(struct aiSys_SplineDef, endReachedFlagIdx) == 0x48, "aiSys_SplineDef.endReachedFlagIdx at +0x48");
_Static_assert(offsetof(struct aiSys_SplineDef, endReachedFlagVal) == 0x4C, "aiSys_SplineDef.endReachedFlagVal at +0x4C");
_Static_assert(offsetof(struct aiSys_SplineDef, bankDirFlag) == 0x50, "aiSys_SplineDef.bankDirFlag at +0x50");
_Static_assert(offsetof(struct aiSys_SplineDef, events) == 0x54, "aiSys_SplineDef.events at +0x54");
_Static_assert(offsetof(struct aiSys_SplineDef, _padD4) == 0xD4, "aiSys_SplineDef._padD4 at +0xD4");
_Static_assert(offsetof(struct aiSys_SplineDef, linkTableOffset) == 0xD8, "aiSys_SplineDef.linkTableOffset at +0xD8");
_Static_assert(offsetof(struct aiSys_SplineDef, _padDC) == 0xDC, "aiSys_SplineDef._padDC at +0xDC");

/**
 * @brief Spline traversal cursor at the start of the spline-follow view: the spline being
 * followed, the current Euler angles and the terrain up axis.
 *
 * 36 bytes. Original: aiSys_SplineCursor.
 */
struct aiSys_SplineCursor
{
    struct math_spline spline;                                 /* +0x000 */
    math_vec3 eulerAngles;                                     /* +0x00C */
    math_vec3 terrainUpAxis;                                   /* +0x018 */
};
_Static_assert(sizeof(struct aiSys_SplineCursor) == 36, "aiSys_SplineCursor must be 36 bytes");
_Static_assert(offsetof(struct aiSys_SplineCursor, spline) == 0x0, "aiSys_SplineCursor.spline at +0x0");
_Static_assert(offsetof(struct aiSys_SplineCursor, eulerAngles) == 0xC, "aiSys_SplineCursor.eulerAngles at +0xC");
_Static_assert(offsetof(struct aiSys_SplineCursor, terrainUpAxis) == 0x18, "aiSys_SplineCursor.terrainUpAxis at +0x18");

/**
 * @brief Forward obstacle-clearance grid of the roam-zone mode: scan cone, scan
 * distance, threshold and a 7x3 grid of free distances (cell = distance * 255 / maxScanDistance,
 * 255 = clear). Row r is the yaw (r - 3) * cone / 3, column 0/1/2 the pitch +sweep / level / -sweep.
 *
 * 40 bytes. Original: aiSys_ClearanceGrid.
 */
struct aiSys_ClearanceGrid
{
    float coneFullAngleDeg;                                    /* +0x000 */
    float coneVerticalSweepDeg;                                /* +0x004 */
    float maxScanDistance;                                     /* +0x008 */
    float threshold;                                           /* +0x00C */
    uint8_t intensity[7][3];                                   /* +0x010 */
    uint8_t _pad25[3];                                         /* +0x025 */
};
_Static_assert(sizeof(struct aiSys_ClearanceGrid) == 40, "aiSys_ClearanceGrid must be 40 bytes");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, coneFullAngleDeg) == 0x0, "aiSys_ClearanceGrid.coneFullAngleDeg at +0x0");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, coneVerticalSweepDeg) == 0x4, "aiSys_ClearanceGrid.coneVerticalSweepDeg at +0x4");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, maxScanDistance) == 0x8, "aiSys_ClearanceGrid.maxScanDistance at +0x8");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, threshold) == 0xC, "aiSys_ClearanceGrid.threshold at +0xC");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, intensity) == 0x10, "aiSys_ClearanceGrid.intensity at +0x10");
_Static_assert(offsetof(struct aiSys_ClearanceGrid, _pad25) == 0x25, "aiSys_ClearanceGrid._pad25 at +0x25");

/**
 * @brief Sway state of the spline-follow view: amplitude ramp time, phase steps, bank
 * attenuation, sway A (vertical bob) and sway B (heading wobble) easing state, and the previous
 * motion vector (prevMoveX..Z) used by the lean.
 *
 * 76 bytes. Original: aiSys_MoveScratch.
 */
struct aiSys_MoveScratch
{
    float swayRampTime;                                        /* +0x000 */
    float swayAPhaseStep;                                      /* +0x004 */
    float swayBPhaseStep;                                      /* +0x008 */
    float swayBankAtten;                                       /* +0x00C */
    float swayAValue;                                          /* +0x010 */
    float swayATarget;                                         /* +0x014 */
    float swayATimer;                                          /* +0x018 */
    float swayAPhase;                                          /* +0x01C */
    float swayADelta;                                          /* +0x020 */
    float swayAStart;                                          /* +0x024 */
    float swayBHeadingDeg;                                     /* +0x028 */
    float swayBTarget;                                         /* +0x02C */
    float swayBTimer;                                          /* +0x030 */
    float swayBPhase;                                          /* +0x034 */
    float swayBDelta;                                          /* +0x038 */
    float swayBStart;                                          /* +0x03C */
    float prevMoveX;                                             /* +0x040 */
    float prevMoveY;                                             /* +0x044 */
    float prevMoveZ;                                             /* +0x048 */
};
_Static_assert(sizeof(struct aiSys_MoveScratch) == 76, "aiSys_MoveScratch must be 76 bytes");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayRampTime) == 0x0, "aiSys_MoveScratch.swayRampTime at +0x0");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayAPhaseStep) == 0x4, "aiSys_MoveScratch.swayAPhaseStep at +0x4");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBPhaseStep) == 0x8, "aiSys_MoveScratch.swayBPhaseStep at +0x8");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBankAtten) == 0xC, "aiSys_MoveScratch.swayBankAtten at +0xC");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayAValue) == 0x10, "aiSys_MoveScratch.swayAValue at +0x10");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayATarget) == 0x14, "aiSys_MoveScratch.swayATarget at +0x14");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayATimer) == 0x18, "aiSys_MoveScratch.swayATimer at +0x18");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayAPhase) == 0x1C, "aiSys_MoveScratch.swayAPhase at +0x1C");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayADelta) == 0x20, "aiSys_MoveScratch.swayADelta at +0x20");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayAStart) == 0x24, "aiSys_MoveScratch.swayAStart at +0x24");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBHeadingDeg) == 0x28, "aiSys_MoveScratch.swayBHeadingDeg at +0x28");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBTarget) == 0x2C, "aiSys_MoveScratch.swayBTarget at +0x2C");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBTimer) == 0x30, "aiSys_MoveScratch.swayBTimer at +0x30");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBPhase) == 0x34, "aiSys_MoveScratch.swayBPhase at +0x34");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBDelta) == 0x38, "aiSys_MoveScratch.swayBDelta at +0x38");
_Static_assert(offsetof(struct aiSys_MoveScratch, swayBStart) == 0x3C, "aiSys_MoveScratch.swayBStart at +0x3C");
_Static_assert(offsetof(struct aiSys_MoveScratch, prevMoveX) == 0x40, "aiSys_MoveScratch.prevMoveX at +0x40");
_Static_assert(offsetof(struct aiSys_MoveScratch, prevMoveY) == 0x44, "aiSys_MoveScratch.prevMoveY at +0x44");
_Static_assert(offsetof(struct aiSys_MoveScratch, prevMoveZ) == 0x48, "aiSys_MoveScratch.prevMoveZ at +0x48");

/**
 * @brief Meaning of the per-mode area aiSys_AiVars.moveView (+0x08..+0x10F) in spline-follow
 * mode. aiSys_AiVars embeds this view; the other modes cast the same bytes to
 * aiSys_MoveRoamView, aiSys_MoveChaseView or aiSys_MovePatrolView.
 *
 * 264 bytes. Original: aiSys_MoveSplineView.
 */
struct aiSys_MoveSplineView
{
    struct aiSys_SplineCursor splineCursor;                    /* +0x000 */
    struct aiSys_SplineDef *splineDef;                        /* +0x024 */
    struct aiSys_SplineDef *nextSplineDef;                    /* +0x028 */
    float progressRate;                                        /* +0x02C */
    float progress;                                            /* +0x030 */
    int eventCounter;                                          /* +0x034 */
    float groundClearance;                                     /* +0x038 */
    int attachmentIdx;                                         /* +0x03C */
    float nextAttachmentDist;                                  /* +0x040 */
    float bankGain;                                            /* +0x044 */
    float speed;                                               /* +0x048 */
    float rampStartSpeed;                                      /* +0x04C */
    float targetSpeed;                                         /* +0x050 */
    float speedDelta;                                          /* +0x054 */
    float rampPhase;                                           /* +0x058 */
    float rampRate;                                            /* +0x05C */
    float swayAmplitudeTarget;                                 /* +0x060 */
    float swayAmplitudeOverride;                               /* +0x064 */
    float swayAmplitude;                                       /* +0x068 */
    float swayAmplitudeRate;                                   /* +0x06C */
    struct aiSys_MoveScratch moveScratch;                      /* +0x070 */
    struct math_quat leanQuat;                                 /* +0x0BC */
    float leanLimitDeg;                                        /* +0x0CC */
    math_vec3 refPosition;                                     /* +0x0D0 */
    float followParamA;                                        /* +0x0DC */
    float followParamB;                                        /* +0x0E0 */
    float strafeHeadingDeg;                                    /* +0x0E4 */
    float strafeDistance;                                      /* +0x0E8 */
    float strafeTimer;                                         /* +0x0EC */
    float strafeRate;                                          /* +0x0F0 */
    float rollRate;                                            /* +0x0F4 */
    float rollPhase;                                           /* +0x0F8 */
    uint8_t pathSwitchFlagIdx;                                 /* +0x0FC */
    uint8_t pathSwitchFlagValue;                               /* +0x0FD */
    uint8_t pathSwitchCounterIdx;                              /* +0x0FE */
    uint8_t _pad107;                                           /* +0x0FF */
    int pathSwitchCounterThreshold;                            /* +0x100 */
    float pathSwitchDelay;                                     /* +0x104 */
};
_Static_assert(sizeof(struct aiSys_MoveSplineView) == 264, "aiSys_MoveSplineView must be 264 bytes");
_Static_assert(offsetof(struct aiSys_MoveSplineView, splineCursor) == 0x0, "aiSys_MoveSplineView.splineCursor at +0x0");
_Static_assert(offsetof(struct aiSys_MoveSplineView, splineDef) == 0x24, "aiSys_MoveSplineView.splineDef at +0x24");
_Static_assert(offsetof(struct aiSys_MoveSplineView, nextSplineDef) == 0x28, "aiSys_MoveSplineView.nextSplineDef at +0x28");
_Static_assert(offsetof(struct aiSys_MoveSplineView, progressRate) == 0x2C, "aiSys_MoveSplineView.progressRate at +0x2C");
_Static_assert(offsetof(struct aiSys_MoveSplineView, progress) == 0x30, "aiSys_MoveSplineView.progress at +0x30");
_Static_assert(offsetof(struct aiSys_MoveSplineView, eventCounter) == 0x34, "aiSys_MoveSplineView.eventCounter at +0x34");
_Static_assert(offsetof(struct aiSys_MoveSplineView, groundClearance) == 0x38, "aiSys_MoveSplineView.groundClearance at +0x38");
_Static_assert(offsetof(struct aiSys_MoveSplineView, attachmentIdx) == 0x3C, "aiSys_MoveSplineView.attachmentIdx at +0x3C");
_Static_assert(offsetof(struct aiSys_MoveSplineView, nextAttachmentDist) == 0x40, "aiSys_MoveSplineView.nextAttachmentDist at +0x40");
_Static_assert(offsetof(struct aiSys_MoveSplineView, bankGain) == 0x44, "aiSys_MoveSplineView.bankGain at +0x44");
_Static_assert(offsetof(struct aiSys_MoveSplineView, speed) == 0x48, "aiSys_MoveSplineView.speed at +0x48");
_Static_assert(offsetof(struct aiSys_MoveSplineView, rampStartSpeed) == 0x4C, "aiSys_MoveSplineView.rampStartSpeed at +0x4C");
_Static_assert(offsetof(struct aiSys_MoveSplineView, targetSpeed) == 0x50, "aiSys_MoveSplineView.targetSpeed at +0x50");
_Static_assert(offsetof(struct aiSys_MoveSplineView, speedDelta) == 0x54, "aiSys_MoveSplineView.speedDelta at +0x54");
_Static_assert(offsetof(struct aiSys_MoveSplineView, rampPhase) == 0x58, "aiSys_MoveSplineView.rampPhase at +0x58");
_Static_assert(offsetof(struct aiSys_MoveSplineView, rampRate) == 0x5C, "aiSys_MoveSplineView.rampRate at +0x5C");
_Static_assert(offsetof(struct aiSys_MoveSplineView, swayAmplitudeTarget) == 0x60, "aiSys_MoveSplineView.swayAmplitudeTarget at +0x60");
_Static_assert(offsetof(struct aiSys_MoveSplineView, swayAmplitudeOverride) == 0x64, "aiSys_MoveSplineView.swayAmplitudeOverride at +0x64");
_Static_assert(offsetof(struct aiSys_MoveSplineView, swayAmplitude) == 0x68, "aiSys_MoveSplineView.swayAmplitude at +0x68");
_Static_assert(offsetof(struct aiSys_MoveSplineView, swayAmplitudeRate) == 0x6C, "aiSys_MoveSplineView.swayAmplitudeRate at +0x6C");
_Static_assert(offsetof(struct aiSys_MoveSplineView, moveScratch) == 0x70, "aiSys_MoveSplineView.moveScratch at +0x70");
_Static_assert(offsetof(struct aiSys_MoveSplineView, leanQuat) == 0xBC, "aiSys_MoveSplineView.leanQuat at +0xBC");
_Static_assert(offsetof(struct aiSys_MoveSplineView, leanLimitDeg) == 0xCC, "aiSys_MoveSplineView.leanLimitDeg at +0xCC");
_Static_assert(offsetof(struct aiSys_MoveSplineView, refPosition) == 0xD0, "aiSys_MoveSplineView.refPosition at +0xD0");
_Static_assert(offsetof(struct aiSys_MoveSplineView, followParamA) == 0xDC, "aiSys_MoveSplineView.followParamA at +0xDC");
_Static_assert(offsetof(struct aiSys_MoveSplineView, followParamB) == 0xE0, "aiSys_MoveSplineView.followParamB at +0xE0");
_Static_assert(offsetof(struct aiSys_MoveSplineView, strafeHeadingDeg) == 0xE4, "aiSys_MoveSplineView.strafeHeadingDeg at +0xE4");
_Static_assert(offsetof(struct aiSys_MoveSplineView, strafeDistance) == 0xE8, "aiSys_MoveSplineView.strafeDistance at +0xE8");
_Static_assert(offsetof(struct aiSys_MoveSplineView, strafeTimer) == 0xEC, "aiSys_MoveSplineView.strafeTimer at +0xEC");
_Static_assert(offsetof(struct aiSys_MoveSplineView, strafeRate) == 0xF0, "aiSys_MoveSplineView.strafeRate at +0xF0");
_Static_assert(offsetof(struct aiSys_MoveSplineView, rollRate) == 0xF4, "aiSys_MoveSplineView.rollRate at +0xF4");
_Static_assert(offsetof(struct aiSys_MoveSplineView, rollPhase) == 0xF8, "aiSys_MoveSplineView.rollPhase at +0xF8");
_Static_assert(offsetof(struct aiSys_MoveSplineView, pathSwitchFlagIdx) == 0xFC, "aiSys_MoveSplineView.pathSwitchFlagIdx at +0xFC");
_Static_assert(offsetof(struct aiSys_MoveSplineView, pathSwitchFlagValue) == 0xFD, "aiSys_MoveSplineView.pathSwitchFlagValue at +0xFD");
_Static_assert(offsetof(struct aiSys_MoveSplineView, pathSwitchCounterIdx) == 0xFE, "aiSys_MoveSplineView.pathSwitchCounterIdx at +0xFE");
_Static_assert(offsetof(struct aiSys_MoveSplineView, _pad107) == 0xFF, "aiSys_MoveSplineView._pad107 at +0xFF");
_Static_assert(offsetof(struct aiSys_MoveSplineView, pathSwitchCounterThreshold) == 0x100, "aiSys_MoveSplineView.pathSwitchCounterThreshold at +0x100");
_Static_assert(offsetof(struct aiSys_MoveSplineView, pathSwitchDelay) == 0x104, "aiSys_MoveSplineView.pathSwitchDelay at +0x104");

/**
 * @brief Meaning of the per-mode area aiSys_AiVars.moveView in roam-zone mode (cast over
 * &aiVars->moveView).
 *
 * 264 bytes. Original: aiSys_MoveRoamView.
 */
struct aiSys_MoveRoamView
{
    float playerPosX;                                          /* +0x000 */
    float playerPosY;                                          /* +0x004 */
    float playerPosZ;                                          /* +0x008 */
    math_vec3 steerPoint;                                      /* +0x00C */
    float cruiseSpeed;                                         /* +0x018 */
    float maxTurnDeg;                                          /* +0x01C */
    float currentSpeed;                                        /* +0x020 */
    float turnRateDeg;                                         /* +0x024 */
    float playerDistance;                                      /* +0x028 */
    float avoidSpeed;                                          /* +0x02C */
    float pursuitSpeed;                                        /* +0x030 */
    float carefulness;                                         /* +0x034 */
    float aggression;                                          /* +0x038 */
    float rampTargetSpeed;                                     /* +0x03C */
    float rampTimeLeft;                                        /* +0x040 */
    float rampRate;                                            /* +0x044 */
    struct aiSys_ClearanceGrid clearanceGrid;                  /* +0x048 */
    float evadePointX;                                         /* +0x070 */
    float evadePointY;                                         /* +0x074 */
    float evadePointZ;                                         /* +0x078 */
    float evadeTime;                                           /* +0x07C */
    float evadePitchDeg;                                       /* +0x080 */
    float evadeYawDeg;                                         /* +0x084 */
    float evadeStartDistance;                                  /* +0x088 */
    float evadeRecheckTimer;                                   /* +0x08C */
    uint16_t evadeSameDirTicks;                                /* +0x090 */
    int16_t pendingDirTicks;                                   /* +0x092 */
    int8_t evadeDir;                                           /* +0x094 */
    int8_t pendingDir;                                         /* +0x095 */
    uint8_t evadeActive;                                       /* +0x096 */
    uint8_t _pad9F;                                            /* +0x097 */
    math_vec3 fallbackPosition;                                /* +0x098 */
    math_vec3 fallbackAxisX;                                   /* +0x0A4 */
    math_vec3 fallbackAxisY;                                   /* +0x0B0 */
    math_vec3 fallbackVelocity;                                /* +0x0BC */
    math_vec3 zoneCorner;                                      /* +0x0C8 */
    math_vec3 zoneCenter;                                      /* +0x0D4 */
    math_vec3 zoneSize;                                        /* +0x0E0 */
    int16_t zoneKind;                                          /* +0x0EC */
    uint8_t _padF6[2];                                         /* +0x0EE */
    uint16_t forwardHitMsgId;                                  /* +0x0F0 */
    int16_t returningToCenter;                                 /* +0x0F2 */
    float straightTime;                                        /* +0x0F4 */
    float lastSteerDistance;                                   /* +0x0F8 */
    float evadeTimeLeft;                                       /* +0x0FC */
    float closeRangeTimer;                                     /* +0x100 */
    uint8_t _pad10C[4];                                        /* +0x104 */
};
_Static_assert(sizeof(struct aiSys_MoveRoamView) == 264, "aiSys_MoveRoamView must be 264 bytes");
_Static_assert(offsetof(struct aiSys_MoveRoamView, playerPosX) == 0x0, "aiSys_MoveRoamView.playerPosX at +0x0");
_Static_assert(offsetof(struct aiSys_MoveRoamView, playerPosY) == 0x4, "aiSys_MoveRoamView.playerPosY at +0x4");
_Static_assert(offsetof(struct aiSys_MoveRoamView, playerPosZ) == 0x8, "aiSys_MoveRoamView.playerPosZ at +0x8");
_Static_assert(offsetof(struct aiSys_MoveRoamView, steerPoint) == 0xC, "aiSys_MoveRoamView.steerPoint at +0xC");
_Static_assert(offsetof(struct aiSys_MoveRoamView, cruiseSpeed) == 0x18, "aiSys_MoveRoamView.cruiseSpeed at +0x18");
_Static_assert(offsetof(struct aiSys_MoveRoamView, maxTurnDeg) == 0x1C, "aiSys_MoveRoamView.maxTurnDeg at +0x1C");
_Static_assert(offsetof(struct aiSys_MoveRoamView, currentSpeed) == 0x20, "aiSys_MoveRoamView.currentSpeed at +0x20");
_Static_assert(offsetof(struct aiSys_MoveRoamView, turnRateDeg) == 0x24, "aiSys_MoveRoamView.turnRateDeg at +0x24");
_Static_assert(offsetof(struct aiSys_MoveRoamView, playerDistance) == 0x28, "aiSys_MoveRoamView.playerDistance at +0x28");
_Static_assert(offsetof(struct aiSys_MoveRoamView, avoidSpeed) == 0x2C, "aiSys_MoveRoamView.avoidSpeed at +0x2C");
_Static_assert(offsetof(struct aiSys_MoveRoamView, pursuitSpeed) == 0x30, "aiSys_MoveRoamView.pursuitSpeed at +0x30");
_Static_assert(offsetof(struct aiSys_MoveRoamView, carefulness) == 0x34, "aiSys_MoveRoamView.carefulness at +0x34");
_Static_assert(offsetof(struct aiSys_MoveRoamView, aggression) == 0x38, "aiSys_MoveRoamView.aggression at +0x38");
_Static_assert(offsetof(struct aiSys_MoveRoamView, rampTargetSpeed) == 0x3C, "aiSys_MoveRoamView.rampTargetSpeed at +0x3C");
_Static_assert(offsetof(struct aiSys_MoveRoamView, rampTimeLeft) == 0x40, "aiSys_MoveRoamView.rampTimeLeft at +0x40");
_Static_assert(offsetof(struct aiSys_MoveRoamView, rampRate) == 0x44, "aiSys_MoveRoamView.rampRate at +0x44");
_Static_assert(offsetof(struct aiSys_MoveRoamView, clearanceGrid) == 0x48, "aiSys_MoveRoamView.clearanceGrid at +0x48");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadePointX) == 0x70, "aiSys_MoveRoamView.evadePointX at +0x70");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadePointY) == 0x74, "aiSys_MoveRoamView.evadePointY at +0x74");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadePointZ) == 0x78, "aiSys_MoveRoamView.evadePointZ at +0x78");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeTime) == 0x7C, "aiSys_MoveRoamView.evadeTime at +0x7C");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadePitchDeg) == 0x80, "aiSys_MoveRoamView.evadePitchDeg at +0x80");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeYawDeg) == 0x84, "aiSys_MoveRoamView.evadeYawDeg at +0x84");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeStartDistance) == 0x88, "aiSys_MoveRoamView.evadeStartDistance at +0x88");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeRecheckTimer) == 0x8C, "aiSys_MoveRoamView.evadeRecheckTimer at +0x8C");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeSameDirTicks) == 0x90, "aiSys_MoveRoamView.evadeSameDirTicks at +0x90");
_Static_assert(offsetof(struct aiSys_MoveRoamView, pendingDirTicks) == 0x92, "aiSys_MoveRoamView.pendingDirTicks at +0x92");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeDir) == 0x94, "aiSys_MoveRoamView.evadeDir at +0x94");
_Static_assert(offsetof(struct aiSys_MoveRoamView, pendingDir) == 0x95, "aiSys_MoveRoamView.pendingDir at +0x95");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeActive) == 0x96, "aiSys_MoveRoamView.evadeActive at +0x96");
_Static_assert(offsetof(struct aiSys_MoveRoamView, _pad9F) == 0x97, "aiSys_MoveRoamView._pad9F at +0x97");
_Static_assert(offsetof(struct aiSys_MoveRoamView, fallbackPosition) == 0x98, "aiSys_MoveRoamView.fallbackPosition at +0x98");
_Static_assert(offsetof(struct aiSys_MoveRoamView, fallbackAxisX) == 0xA4, "aiSys_MoveRoamView.fallbackAxisX at +0xA4");
_Static_assert(offsetof(struct aiSys_MoveRoamView, fallbackAxisY) == 0xB0, "aiSys_MoveRoamView.fallbackAxisY at +0xB0");
_Static_assert(offsetof(struct aiSys_MoveRoamView, fallbackVelocity) == 0xBC, "aiSys_MoveRoamView.fallbackVelocity at +0xBC");
_Static_assert(offsetof(struct aiSys_MoveRoamView, zoneCorner) == 0xC8, "aiSys_MoveRoamView.zoneCorner at +0xC8");
_Static_assert(offsetof(struct aiSys_MoveRoamView, zoneCenter) == 0xD4, "aiSys_MoveRoamView.zoneCenter at +0xD4");
_Static_assert(offsetof(struct aiSys_MoveRoamView, zoneSize) == 0xE0, "aiSys_MoveRoamView.zoneSize at +0xE0");
_Static_assert(offsetof(struct aiSys_MoveRoamView, zoneKind) == 0xEC, "aiSys_MoveRoamView.zoneKind at +0xEC");
_Static_assert(offsetof(struct aiSys_MoveRoamView, _padF6) == 0xEE, "aiSys_MoveRoamView._padF6 at +0xEE");
_Static_assert(offsetof(struct aiSys_MoveRoamView, forwardHitMsgId) == 0xF0, "aiSys_MoveRoamView.forwardHitMsgId at +0xF0");
_Static_assert(offsetof(struct aiSys_MoveRoamView, returningToCenter) == 0xF2, "aiSys_MoveRoamView.returningToCenter at +0xF2");
_Static_assert(offsetof(struct aiSys_MoveRoamView, straightTime) == 0xF4, "aiSys_MoveRoamView.straightTime at +0xF4");
_Static_assert(offsetof(struct aiSys_MoveRoamView, lastSteerDistance) == 0xF8, "aiSys_MoveRoamView.lastSteerDistance at +0xF8");
_Static_assert(offsetof(struct aiSys_MoveRoamView, evadeTimeLeft) == 0xFC, "aiSys_MoveRoamView.evadeTimeLeft at +0xFC");
_Static_assert(offsetof(struct aiSys_MoveRoamView, closeRangeTimer) == 0x100, "aiSys_MoveRoamView.closeRangeTimer at +0x100");
_Static_assert(offsetof(struct aiSys_MoveRoamView, _pad10C) == 0x104, "aiSys_MoveRoamView._pad10C at +0x104");

/**
 * @brief Meaning of the start of the per-mode area aiSys_AiVars.moveView in chase-point
 * mode (cast over &aiVars->moveView): wander inside the sphere of a kind-7 level node.
 *
 * 56 bytes. Original: aiSys_MoveChaseView.
 */
struct aiSys_MoveChaseView
{
    math_vec3 steerDir;                                        /* +0x000 */
    float turnRateBase;                                        /* +0x00C */
    float activeTurnRate;                                      /* +0x010 */
    float speed;                                               /* +0x014 */
    float wanderTimer;                                         /* +0x018 */
    float wanderAngleBase;                                     /* +0x01C */
    float wanderAngleSpread;                                   /* +0x020 */
    float wanderIntervalBase;                                  /* +0x024 */
    float wanderIntervalSpread;                                /* +0x028 */
    float wanderTurnRate;                                      /* +0x02C */
    struct l3d_spline_node *targetNode;                        /* +0x030 */
    uint8_t turning;                                           /* +0x034 */
    uint8_t turnDone;                                          /* +0x035 */
    uint8_t _pad36[2];                                         /* +0x036 */
};
_Static_assert(sizeof(struct aiSys_MoveChaseView) == 56, "aiSys_MoveChaseView must be 56 bytes");
_Static_assert(offsetof(struct aiSys_MoveChaseView, steerDir) == 0x0, "aiSys_MoveChaseView.steerDir at +0x0");
_Static_assert(offsetof(struct aiSys_MoveChaseView, turnRateBase) == 0xC, "aiSys_MoveChaseView.turnRateBase at +0xC");
_Static_assert(offsetof(struct aiSys_MoveChaseView, activeTurnRate) == 0x10, "aiSys_MoveChaseView.activeTurnRate at +0x10");
_Static_assert(offsetof(struct aiSys_MoveChaseView, speed) == 0x14, "aiSys_MoveChaseView.speed at +0x14");
_Static_assert(offsetof(struct aiSys_MoveChaseView, wanderTimer) == 0x18, "aiSys_MoveChaseView.wanderTimer at +0x18");
_Static_assert(offsetof(struct aiSys_MoveChaseView, wanderAngleBase) == 0x1C, "aiSys_MoveChaseView.wanderAngleBase at +0x1C");
_Static_assert(offsetof(struct aiSys_MoveChaseView, wanderAngleSpread) == 0x20, "aiSys_MoveChaseView.wanderAngleSpread at +0x20");
_Static_assert(offsetof(struct aiSys_MoveChaseView, wanderIntervalBase) == 0x24, "aiSys_MoveChaseView.wanderIntervalBase at +0x24");
_Static_assert(offsetof(struct aiSys_MoveChaseView, wanderIntervalSpread) == 0x28, "aiSys_MoveChaseView.wanderIntervalSpread at +0x28");
_Static_assert(offsetof(struct aiSys_MoveChaseView, wanderTurnRate) == 0x2C, "aiSys_MoveChaseView.wanderTurnRate at +0x2C");
_Static_assert(offsetof(struct aiSys_MoveChaseView, targetNode) == 0x30, "aiSys_MoveChaseView.targetNode at +0x30");
_Static_assert(offsetof(struct aiSys_MoveChaseView, turning) == 0x34, "aiSys_MoveChaseView.turning at +0x34");
_Static_assert(offsetof(struct aiSys_MoveChaseView, turnDone) == 0x35, "aiSys_MoveChaseView.turnDone at +0x35");
_Static_assert(offsetof(struct aiSys_MoveChaseView, _pad36) == 0x36, "aiSys_MoveChaseView._pad36 at +0x36");

/**
 * @brief Meaning of the start of the per-mode area aiSys_AiVars.moveView in patrol-box
 * mode (cast over &aiVars->moveView): wander inside a kind-6 level box (x/z extents).
 *
 * 56 bytes. Original: aiSys_MovePatrolView.
 */
struct aiSys_MovePatrolView
{
    math_vec3 steerDir;                                        /* +0x000 */
    float turnRateBase;                                        /* +0x00C */
    float activeTurnRate;                                      /* +0x010 */
    float speed;                                               /* +0x014 */
    float wanderTimer;                                         /* +0x018 */
    float wanderAngleBase;                                     /* +0x01C */
    float wanderAngleSpread;                                   /* +0x020 */
    float wanderIntervalBase;                                  /* +0x024 */
    float wanderIntervalSpread;                                /* +0x028 */
    float wanderTurnRate;                                      /* +0x02C */
    struct l3d_box_record *box;                                /* +0x030 */
    uint8_t turning;                                           /* +0x034 */
    uint8_t turnDone;                                          /* +0x035 */
    uint8_t _pad36[2];                                         /* +0x036 */
};
_Static_assert(sizeof(struct aiSys_MovePatrolView) == 56, "aiSys_MovePatrolView must be 56 bytes");
_Static_assert(offsetof(struct aiSys_MovePatrolView, steerDir) == 0x0, "aiSys_MovePatrolView.steerDir at +0x0");
_Static_assert(offsetof(struct aiSys_MovePatrolView, turnRateBase) == 0xC, "aiSys_MovePatrolView.turnRateBase at +0xC");
_Static_assert(offsetof(struct aiSys_MovePatrolView, activeTurnRate) == 0x10, "aiSys_MovePatrolView.activeTurnRate at +0x10");
_Static_assert(offsetof(struct aiSys_MovePatrolView, speed) == 0x14, "aiSys_MovePatrolView.speed at +0x14");
_Static_assert(offsetof(struct aiSys_MovePatrolView, wanderTimer) == 0x18, "aiSys_MovePatrolView.wanderTimer at +0x18");
_Static_assert(offsetof(struct aiSys_MovePatrolView, wanderAngleBase) == 0x1C, "aiSys_MovePatrolView.wanderAngleBase at +0x1C");
_Static_assert(offsetof(struct aiSys_MovePatrolView, wanderAngleSpread) == 0x20, "aiSys_MovePatrolView.wanderAngleSpread at +0x20");
_Static_assert(offsetof(struct aiSys_MovePatrolView, wanderIntervalBase) == 0x24, "aiSys_MovePatrolView.wanderIntervalBase at +0x24");
_Static_assert(offsetof(struct aiSys_MovePatrolView, wanderIntervalSpread) == 0x28, "aiSys_MovePatrolView.wanderIntervalSpread at +0x28");
_Static_assert(offsetof(struct aiSys_MovePatrolView, wanderTurnRate) == 0x2C, "aiSys_MovePatrolView.wanderTurnRate at +0x2C");
_Static_assert(offsetof(struct aiSys_MovePatrolView, box) == 0x30, "aiSys_MovePatrolView.box at +0x30");
_Static_assert(offsetof(struct aiSys_MovePatrolView, turning) == 0x34, "aiSys_MovePatrolView.turning at +0x34");
_Static_assert(offsetof(struct aiSys_MovePatrolView, turnDone) == 0x35, "aiSys_MovePatrolView.turnDone at +0x35");
_Static_assert(offsetof(struct aiSys_MovePatrolView, _pad36) == 0x36, "aiSys_MovePatrolView._pad36 at +0x36");

/**
 * @brief Target candidate list built by the AI ray / category searches: up to 8 ids with
 * their distances, the ray and the iteration state.
 *
 * 96 bytes. Original: aiSys_CandidateListState.
 */
struct aiSys_CandidateListState
{
    int16_t count;                                             /* +0x000 */
    uint16_t ids[8];                                           /* +0x002 */
    uint8_t _pad12[2];                                         /* +0x012 */
    float rayMaxDistance;                                      /* +0x014 */
    int16_t iterTerminated;                                    /* +0x018 */
    uint8_t _pad1A[2];                                         /* +0x01A */
    float lastHitFraction;                                     /* +0x01C */
    float distances[8];                                        /* +0x020 */
    uint16_t iterState[4];                                     /* +0x040 */
    math_vec3 rayDir;                                          /* +0x048 */
    math_vec3 rayOrigin;                                       /* +0x054 */
};
_Static_assert(sizeof(struct aiSys_CandidateListState) == 96, "aiSys_CandidateListState must be 96 bytes");
_Static_assert(offsetof(struct aiSys_CandidateListState, count) == 0x0, "aiSys_CandidateListState.count at +0x0");
_Static_assert(offsetof(struct aiSys_CandidateListState, ids) == 0x2, "aiSys_CandidateListState.ids at +0x2");
_Static_assert(offsetof(struct aiSys_CandidateListState, _pad12) == 0x12, "aiSys_CandidateListState._pad12 at +0x12");
_Static_assert(offsetof(struct aiSys_CandidateListState, rayMaxDistance) == 0x14, "aiSys_CandidateListState.rayMaxDistance at +0x14");
_Static_assert(offsetof(struct aiSys_CandidateListState, iterTerminated) == 0x18, "aiSys_CandidateListState.iterTerminated at +0x18");
_Static_assert(offsetof(struct aiSys_CandidateListState, _pad1A) == 0x1A, "aiSys_CandidateListState._pad1A at +0x1A");
_Static_assert(offsetof(struct aiSys_CandidateListState, lastHitFraction) == 0x1C, "aiSys_CandidateListState.lastHitFraction at +0x1C");
_Static_assert(offsetof(struct aiSys_CandidateListState, distances) == 0x20, "aiSys_CandidateListState.distances at +0x20");
_Static_assert(offsetof(struct aiSys_CandidateListState, iterState) == 0x40, "aiSys_CandidateListState.iterState at +0x40");
_Static_assert(offsetof(struct aiSys_CandidateListState, rayDir) == 0x48, "aiSys_CandidateListState.rayDir at +0x48");
_Static_assert(offsetof(struct aiSys_CandidateListState, rayOrigin) == 0x54, "aiSys_CandidateListState.rayOrigin at +0x54");

/**
 * @brief Aim-lock / targeting state embedded in aiSys_AiVars. targetPriorityA/B are signed
 * category indices (0..6, 6 = none).
 *
 * 36 bytes. Original: aiSys_AimLockState.
 */
struct aiSys_AimLockState
{
    float aimConeCosPrimary;                                   /* +0x000 */
    float aimRangePrimary;                                     /* +0x004 */
    float aimConeCosSecondary;                                 /* +0x008 */
    float aimRangeSecondary;                                   /* +0x00C */
    float cooldownTimer;                                       /* +0x010 */
    const char *currentTargetName;                             /* +0x014 */
    int8_t targetPriorityA;                                    /* +0x018 */
    int8_t targetPriorityB;                                    /* +0x019 */
    uint16_t currentTargetMsgId;                               /* +0x01A */
    uint16_t targetGroup;                                      /* +0x01C */
    uint16_t lockNodeId;                                       /* +0x01E, node index returned by message_AddToGroupSorted_46D459 */
    uint8_t activeFlag;                                        /* +0x020 */
    uint8_t enabledFlag;                                       /* +0x021 */
    uint8_t factionZeroTarget;                                 /* +0x022 */
    uint8_t retriggerFlag;                                     /* +0x023 */
};
_Static_assert(sizeof(struct aiSys_AimLockState) == 36, "aiSys_AimLockState must be 36 bytes");
_Static_assert(offsetof(struct aiSys_AimLockState, aimConeCosPrimary) == 0x0, "aiSys_AimLockState.aimConeCosPrimary at +0x0");
_Static_assert(offsetof(struct aiSys_AimLockState, aimRangePrimary) == 0x4, "aiSys_AimLockState.aimRangePrimary at +0x4");
_Static_assert(offsetof(struct aiSys_AimLockState, aimConeCosSecondary) == 0x8, "aiSys_AimLockState.aimConeCosSecondary at +0x8");
_Static_assert(offsetof(struct aiSys_AimLockState, aimRangeSecondary) == 0xC, "aiSys_AimLockState.aimRangeSecondary at +0xC");
_Static_assert(offsetof(struct aiSys_AimLockState, cooldownTimer) == 0x10, "aiSys_AimLockState.cooldownTimer at +0x10");
_Static_assert(offsetof(struct aiSys_AimLockState, currentTargetName) == 0x14, "aiSys_AimLockState.currentTargetName at +0x14");
_Static_assert(offsetof(struct aiSys_AimLockState, targetPriorityA) == 0x18, "aiSys_AimLockState.targetPriorityA at +0x18");
_Static_assert(offsetof(struct aiSys_AimLockState, targetPriorityB) == 0x19, "aiSys_AimLockState.targetPriorityB at +0x19");
_Static_assert(offsetof(struct aiSys_AimLockState, currentTargetMsgId) == 0x1A, "aiSys_AimLockState.currentTargetMsgId at +0x1A");
_Static_assert(offsetof(struct aiSys_AimLockState, targetGroup) == 0x1C, "aiSys_AimLockState.targetGroup at +0x1C");
_Static_assert(offsetof(struct aiSys_AimLockState, lockNodeId) == 0x1E, "aiSys_AimLockState.lockNodeId at +0x1E");
_Static_assert(offsetof(struct aiSys_AimLockState, activeFlag) == 0x20, "aiSys_AimLockState.activeFlag at +0x20");
_Static_assert(offsetof(struct aiSys_AimLockState, enabledFlag) == 0x21, "aiSys_AimLockState.enabledFlag at +0x21");
_Static_assert(offsetof(struct aiSys_AimLockState, factionZeroTarget) == 0x22, "aiSys_AimLockState.factionZeroTarget at +0x22");
_Static_assert(offsetof(struct aiSys_AimLockState, retriggerFlag) == 0x23, "aiSys_AimLockState.retriggerFlag at +0x23");

/**
 * @brief Timed behaviour callback slot (two per aiSys_AiVars). The callback is called as
 * callback(self, (int)subCounter).
 *
 * 44 bytes. Original: ai_behavior_callback_slot.
 */
struct ai_behavior_callback_slot
{
    float intervalBase;                                        /* +0x000 */
    float intervalAfterTrigger;                                /* +0x004 */
    float intervalJitterScale;                                 /* +0x008 */
    float cooldownTimer;                                       /* +0x00C */
    float subTimer;                                            /* +0x010 */
    float powerScale;                                          /* +0x014 */
    ai_behavior_callback_fn callback;                          /* +0x018 */
    int16_t maxCounter;                                        /* +0x01C */
    int16_t currentCounter;                                    /* +0x01E */
    float cachedRayDistance;                                   /* +0x020 */
    int16_t maxRange_x100;                                     /* +0x024 */
    int16_t scalar_x100;                                       /* +0x026 */
    int8_t subCounter;                                         /* +0x028 */
    uint8_t rayClippedByTerrain;                               /* +0x029 */
    int8_t angleEncoded;                                       /* +0x02A */
    uint8_t active;                                            /* +0x02B */
};
_Static_assert(sizeof(struct ai_behavior_callback_slot) == 44, "ai_behavior_callback_slot must be 44 bytes");
_Static_assert(offsetof(struct ai_behavior_callback_slot, intervalBase) == 0x0, "ai_behavior_callback_slot.intervalBase at +0x0");
_Static_assert(offsetof(struct ai_behavior_callback_slot, intervalAfterTrigger) == 0x4, "ai_behavior_callback_slot.intervalAfterTrigger at +0x4");
_Static_assert(offsetof(struct ai_behavior_callback_slot, intervalJitterScale) == 0x8, "ai_behavior_callback_slot.intervalJitterScale at +0x8");
_Static_assert(offsetof(struct ai_behavior_callback_slot, cooldownTimer) == 0xC, "ai_behavior_callback_slot.cooldownTimer at +0xC");
_Static_assert(offsetof(struct ai_behavior_callback_slot, subTimer) == 0x10, "ai_behavior_callback_slot.subTimer at +0x10");
_Static_assert(offsetof(struct ai_behavior_callback_slot, powerScale) == 0x14, "ai_behavior_callback_slot.powerScale at +0x14");
_Static_assert(offsetof(struct ai_behavior_callback_slot, callback) == 0x18, "ai_behavior_callback_slot.callback at +0x18");
_Static_assert(offsetof(struct ai_behavior_callback_slot, maxCounter) == 0x1C, "ai_behavior_callback_slot.maxCounter at +0x1C");
_Static_assert(offsetof(struct ai_behavior_callback_slot, currentCounter) == 0x1E, "ai_behavior_callback_slot.currentCounter at +0x1E");
_Static_assert(offsetof(struct ai_behavior_callback_slot, cachedRayDistance) == 0x20, "ai_behavior_callback_slot.cachedRayDistance at +0x20");
_Static_assert(offsetof(struct ai_behavior_callback_slot, maxRange_x100) == 0x24, "ai_behavior_callback_slot.maxRange_x100 at +0x24");
_Static_assert(offsetof(struct ai_behavior_callback_slot, scalar_x100) == 0x26, "ai_behavior_callback_slot.scalar_x100 at +0x26");
_Static_assert(offsetof(struct ai_behavior_callback_slot, subCounter) == 0x28, "ai_behavior_callback_slot.subCounter at +0x28");
_Static_assert(offsetof(struct ai_behavior_callback_slot, rayClippedByTerrain) == 0x29, "ai_behavior_callback_slot.rayClippedByTerrain at +0x29");
_Static_assert(offsetof(struct ai_behavior_callback_slot, angleEncoded) == 0x2A, "ai_behavior_callback_slot.angleEncoded at +0x2A");
_Static_assert(offsetof(struct ai_behavior_callback_slot, active) == 0x2B, "ai_behavior_callback_slot.active at +0x2B");

/**
 * @brief Per-craft AI state, 428 bytes (0x1AC). Bytes 0..5 belong to the slab allocator
 * (slab back pointer, run length, slot index). moveView is a per-mode area
 * (see aiSys_MoveSplineView). typeState points at the per-type state that
 * follows the block (&aiVars[1]). A run of these lives inside an
 * aiSys_AiVarsSlab.
 *
 * 428 bytes. Original: aiSys_AiVars.
 */
struct aiSys_AiVars
{
    struct aiSys_AiVarsSlab *slabBackPtr;                      /* +0x000 */
    uint8_t slotCount;                                         /* +0x004 */
    uint8_t slotIndexInSlab;                                   /* +0x005 */
    uint8_t _pad6[2];                                          /* +0x006 */
    struct aiSys_MoveSplineView moveView;                      /* +0x008 */
    uint16_t modeFlags272;                                     /* +0x110 */
    uint8_t movementState;                                     /* +0x112, enum aiMovement_state_machine */
    uint8_t _pad113;                                           /* +0x113 */
    struct aiSys_AimLockState aimLockState;                    /* +0x114 */
    struct ai_behavior_callback_slot behaviorCallbackPrimary312; /* +0x138 */
    struct ai_behavior_callback_slot behaviorCallbackSecondary356; /* +0x164 */
    unsigned int *hitPointsRef;                                /* +0x190, per-difficulty hit point array; forced-override mode stores the value itself */
    int maxHitPoints;                                          /* +0x194 */
    uint16_t craftMsgId;                                       /* +0x198 */
    int16_t faction;                                           /* +0x19A */
    int *lifeCounterDecPtr412;                                 /* +0x19C */
    int *lifeCounterIncPtr416;                                 /* +0x1A0 */
    uint8_t splineEndReached;                                  /* +0x1A4 */
    uint8_t destroyOnDeathFlag;                                /* +0x1A5 */
    uint8_t scriptedReleaseFlag;                               /* +0x1A6 */
    uint8_t forcedOverrideFlag423;                             /* +0x1A7 */
    void *typeState;                                           /* +0x1A8 */
};
_Static_assert(sizeof(struct aiSys_AiVars) == 428, "aiSys_AiVars must be 428 bytes");
_Static_assert(offsetof(struct aiSys_AiVars, slabBackPtr) == 0x0, "aiSys_AiVars.slabBackPtr at +0x0");
_Static_assert(offsetof(struct aiSys_AiVars, slotCount) == 0x4, "aiSys_AiVars.slotCount at +0x4");
_Static_assert(offsetof(struct aiSys_AiVars, slotIndexInSlab) == 0x5, "aiSys_AiVars.slotIndexInSlab at +0x5");
_Static_assert(offsetof(struct aiSys_AiVars, _pad6) == 0x6, "aiSys_AiVars._pad6 at +0x6");
_Static_assert(offsetof(struct aiSys_AiVars, moveView) == 0x8, "aiSys_AiVars.moveView at +0x8");
_Static_assert(offsetof(struct aiSys_AiVars, modeFlags272) == 0x110, "aiSys_AiVars.modeFlags272 at +0x110");
_Static_assert(offsetof(struct aiSys_AiVars, movementState) == 0x112, "aiSys_AiVars.movementState at +0x112");
_Static_assert(offsetof(struct aiSys_AiVars, _pad113) == 0x113, "aiSys_AiVars._pad113 at +0x113");
_Static_assert(offsetof(struct aiSys_AiVars, aimLockState) == 0x114, "aiSys_AiVars.aimLockState at +0x114");
_Static_assert(offsetof(struct aiSys_AiVars, behaviorCallbackPrimary312) == 0x138, "aiSys_AiVars.behaviorCallbackPrimary312 at +0x138");
_Static_assert(offsetof(struct aiSys_AiVars, behaviorCallbackSecondary356) == 0x164, "aiSys_AiVars.behaviorCallbackSecondary356 at +0x164");
_Static_assert(offsetof(struct aiSys_AiVars, hitPointsRef) == 0x190, "aiSys_AiVars.hitPointsRef at +0x190");
_Static_assert(offsetof(struct aiSys_AiVars, maxHitPoints) == 0x194, "aiSys_AiVars.maxHitPoints at +0x194");
_Static_assert(offsetof(struct aiSys_AiVars, craftMsgId) == 0x198, "aiSys_AiVars.craftMsgId at +0x198");
_Static_assert(offsetof(struct aiSys_AiVars, faction) == 0x19A, "aiSys_AiVars.faction at +0x19A");
_Static_assert(offsetof(struct aiSys_AiVars, lifeCounterDecPtr412) == 0x19C, "aiSys_AiVars.lifeCounterDecPtr412 at +0x19C");
_Static_assert(offsetof(struct aiSys_AiVars, lifeCounterIncPtr416) == 0x1A0, "aiSys_AiVars.lifeCounterIncPtr416 at +0x1A0");
_Static_assert(offsetof(struct aiSys_AiVars, splineEndReached) == 0x1A4, "aiSys_AiVars.splineEndReached at +0x1A4");
_Static_assert(offsetof(struct aiSys_AiVars, destroyOnDeathFlag) == 0x1A5, "aiSys_AiVars.destroyOnDeathFlag at +0x1A5");
_Static_assert(offsetof(struct aiSys_AiVars, scriptedReleaseFlag) == 0x1A6, "aiSys_AiVars.scriptedReleaseFlag at +0x1A6");
_Static_assert(offsetof(struct aiSys_AiVars, forcedOverrideFlag423) == 0x1A7, "aiSys_AiVars.forcedOverrideFlag423 at +0x1A7");
_Static_assert(offsetof(struct aiSys_AiVars, typeState) == 0x1A8, "aiSys_AiVars.typeState at +0x1A8");

/**
 * @brief Slab of four 428-byte AiVars slots: free count, per-slot free flags (1 = free),
 * list links and the slots.
 *
 * 1728 bytes. Original: aiSys_AiVarsSlab.
 */
struct aiSys_AiVarsSlab
{
    uint8_t freeSlotCount;                                     /* +0x000 */
    uint8_t slotFlags[4];                                      /* +0x001 */
    uint8_t _pad5[3];                                          /* +0x005 */
    struct aiSys_AiVarsSlab *prev;                             /* +0x008 */
    struct aiSys_AiVarsSlab *next;                             /* +0x00C */
    struct aiSys_AiVars slots[4];                              /* +0x010 */
};
_Static_assert(sizeof(struct aiSys_AiVarsSlab) == 1728, "aiSys_AiVarsSlab must be 1728 bytes");
_Static_assert(offsetof(struct aiSys_AiVarsSlab, freeSlotCount) == 0x0, "aiSys_AiVarsSlab.freeSlotCount at +0x0");
_Static_assert(offsetof(struct aiSys_AiVarsSlab, slotFlags) == 0x1, "aiSys_AiVarsSlab.slotFlags at +0x1");
_Static_assert(offsetof(struct aiSys_AiVarsSlab, _pad5) == 0x5, "aiSys_AiVarsSlab._pad5 at +0x5");
_Static_assert(offsetof(struct aiSys_AiVarsSlab, prev) == 0x8, "aiSys_AiVarsSlab.prev at +0x8");
_Static_assert(offsetof(struct aiSys_AiVarsSlab, next) == 0xC, "aiSys_AiVarsSlab.next at +0xC");
_Static_assert(offsetof(struct aiSys_AiVarsSlab, slots) == 0x10, "aiSys_AiVarsSlab.slots at +0x10");

/**
 * @brief Per-level lifecycle hook row of aiSys_LevelFunctions_5E8738. All four hooks are
 * __cdecl; Tick receives the step time.
 *
 * 16 bytes. Original: aiSys_LevelFunctions.
 */
struct aiSys_LevelFunctions
{
    int (__cdecl *Initialize)(void);                           /* +0x000 */
    int (__cdecl *Restart)(void);                              /* +0x004 */
    int (__cdecl *Finalize)(void);                             /* +0x008 */
    int (__cdecl *Tick)(float dt);                             /* +0x00C */
};
_Static_assert(sizeof(struct aiSys_LevelFunctions) == 16, "aiSys_LevelFunctions must be 16 bytes");
_Static_assert(offsetof(struct aiSys_LevelFunctions, Initialize) == 0x0, "aiSys_LevelFunctions.Initialize at +0x0");
_Static_assert(offsetof(struct aiSys_LevelFunctions, Restart) == 0x4, "aiSys_LevelFunctions.Restart at +0x4");
_Static_assert(offsetof(struct aiSys_LevelFunctions, Finalize) == 0x8, "aiSys_LevelFunctions.Finalize at +0x8");
_Static_assert(offsetof(struct aiSys_LevelFunctions, Tick) == 0xC, "aiSys_LevelFunctions.Tick at +0xC");

/**
 * @brief Payload of the MSG_EVENT_7 message that ai_RelayEvent7AsHit_403C00 relays as a hit.
 *
 * 12 bytes. Original: ai_event7_relay_payload.
 */
struct ai_event7_relay_payload
{
    uint16_t field_0;                                          /* +0x000 */
    uint16_t targetMsgId;                                      /* +0x002 */
    int kind;                                                  /* +0x004 */
    uint16_t *damageAmountPtr;                                 /* +0x008 */
};
_Static_assert(sizeof(struct ai_event7_relay_payload) == 12, "ai_event7_relay_payload must be 12 bytes");
_Static_assert(offsetof(struct ai_event7_relay_payload, field_0) == 0x0, "ai_event7_relay_payload.field_0 at +0x0");
_Static_assert(offsetof(struct ai_event7_relay_payload, targetMsgId) == 0x2, "ai_event7_relay_payload.targetMsgId at +0x2");
_Static_assert(offsetof(struct ai_event7_relay_payload, kind) == 0x4, "ai_event7_relay_payload.kind at +0x4");
_Static_assert(offsetof(struct ai_event7_relay_payload, damageAmountPtr) == 0x8, "ai_event7_relay_payload.damageAmountPtr at +0x8");

/**
 * @brief Level-data spline event node read by the spline event handler: header, name,
 * position, radius, gate, effect and six parameters.
 *
 * 92 bytes. Original: aiMovement_spline_event_node.
 */
struct aiMovement_spline_event_node
{
    uint16_t type;                                             /* +0x000 */
    uint16_t kind;                                             /* +0x002 */
    uint16_t index;                                            /* +0x004 */
    uint16_t runtimeId;                                        /* +0x006 */
    unsigned int recordSize;                                   /* +0x008 */
    char *name;                                                /* +0x00C */
    math_vec3 position;                                        /* +0x010 */
    float radius;                                              /* +0x01C */
    unsigned int flags;                                        /* +0x020 */
    unsigned int reserved24;                                   /* +0x024 */
    struct l3d_object_gate gate;                               /* +0x028 */
    struct l3d_node_effect effect;                             /* +0x034 */
    int params[6];                                             /* +0x044 */
};
_Static_assert(sizeof(struct aiMovement_spline_event_node) == 92, "aiMovement_spline_event_node must be 92 bytes");
_Static_assert(offsetof(struct aiMovement_spline_event_node, type) == 0x0, "aiMovement_spline_event_node.type at +0x0");
_Static_assert(offsetof(struct aiMovement_spline_event_node, kind) == 0x2, "aiMovement_spline_event_node.kind at +0x2");
_Static_assert(offsetof(struct aiMovement_spline_event_node, index) == 0x4, "aiMovement_spline_event_node.index at +0x4");
_Static_assert(offsetof(struct aiMovement_spline_event_node, runtimeId) == 0x6, "aiMovement_spline_event_node.runtimeId at +0x6");
_Static_assert(offsetof(struct aiMovement_spline_event_node, recordSize) == 0x8, "aiMovement_spline_event_node.recordSize at +0x8");
_Static_assert(offsetof(struct aiMovement_spline_event_node, name) == 0xC, "aiMovement_spline_event_node.name at +0xC");
_Static_assert(offsetof(struct aiMovement_spline_event_node, position) == 0x10, "aiMovement_spline_event_node.position at +0x10");
_Static_assert(offsetof(struct aiMovement_spline_event_node, radius) == 0x1C, "aiMovement_spline_event_node.radius at +0x1C");
_Static_assert(offsetof(struct aiMovement_spline_event_node, flags) == 0x20, "aiMovement_spline_event_node.flags at +0x20");
_Static_assert(offsetof(struct aiMovement_spline_event_node, reserved24) == 0x24, "aiMovement_spline_event_node.reserved24 at +0x24");
_Static_assert(offsetof(struct aiMovement_spline_event_node, gate) == 0x28, "aiMovement_spline_event_node.gate at +0x28");
_Static_assert(offsetof(struct aiMovement_spline_event_node, effect) == 0x34, "aiMovement_spline_event_node.effect at +0x34");
_Static_assert(offsetof(struct aiMovement_spline_event_node, params) == 0x44, "aiMovement_spline_event_node.params at +0x44");
#ifdef __cplusplus
}
#endif
