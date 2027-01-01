#pragma once

/**
 * @file snd_3d.h
 * @brief 3D positional audio (listeners, emitters, priority-queue KeyOn
 *        dispatch), MIDI CC broadcast helpers, aux ramps, AudioGroup
 *        instrument unregister, and the streaming-subsystem control
 *        surface.
 *
 * Structs mirror the original types. math_vec3 /
 * math_matrix4x3 are declared locally (identical layout to math/types.h)
 * so the snd lib stays self-contained -- it does not depend on math.lib.
 *
 * Original source file: snd.c (binary).
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Linear-algebra primitives (local mirror of math/types.h)           */
/* ------------------------------------------------------------------ */

#ifndef MATH_VEC3_DEFINED
#define MATH_VEC3_DEFINED
typedef struct math_vec3 {
    float x;
    float y;
    float z;
} math_vec3;
#endif

#ifndef MATH_MATRIX4X3_DEFINED
#define MATH_MATRIX4X3_DEFINED
typedef struct math_matrix4x3 {
    float m[12];
} math_matrix4x3;
#endif

/* ------------------------------------------------------------------ */
/*  3D source / listener / priority-queue records                      */
/* ------------------------------------------------------------------ */

/** @brief Flags of a 3D source that the caller sets. */
enum snd_3d_source_flag
{
    SND_3D_SOURCE_PRIORITY = 0x1,          /**< Competes with the other sources of its priority group. */
    SND_3D_SOURCE_PERSISTENT = 0x2,        /**< Starts again when it could not start or has ended. */
    SND_3D_SOURCE_SLEEP_WHEN_SILENT = 0x4, /**< Gives up its voice while it cannot be heard. */
    SND_3D_SOURCE_DOPPLER = 0x8,           /**< Has the Doppler effect. */
};

/**
 * Caller-owned 3D emitter slot (68 B), doubly linked into snd_3dSrcList_7DF124.
 *
 * flags low half = snd_3d_source_flag; high half = engine state (0x10000 linked,
 * 0x20000 key-on pending, 0x40000 kill, 0x80000 dormant, 0x100000 fade-in).
 */
typedef struct snd_3dSource {
    struct snd_3dSource *next; /* +0x00 */
    struct snd_3dSource *prev; /* +0x04 */
    unsigned int flags; /* +0x08 */
    math_vec3 pos; /* +0x0C */
    math_vec3 vel; /* +0x18 */
    float maxDistance; /* +0x24 */
    float volNear; /* +0x28 */
    float volFar; /* +0x2C */
    float falloffCurve; /* +0x30 */
    int voiceId; /* +0x34 */
    unsigned int groupKey; /* +0x38 priority group of the 3D priority buckets */
    int16_t soundId; /* +0x3C */
    uint16_t debounceTicks; /* +0x3E */
    float fadeInGain; /* +0x40 0 at queued key-on, +0.3 per tick while flag 0x100000 */
} snd_3dSource;
_Static_assert(sizeof(snd_3dSource) == 0x44, "snd_3dSource size");
_Static_assert(offsetof(snd_3dSource, next) == 0x00, "snd_3dSource.next");
_Static_assert(offsetof(snd_3dSource, prev) == 0x04, "snd_3dSource.prev");
_Static_assert(offsetof(snd_3dSource, flags) == 0x08, "snd_3dSource.flags");
_Static_assert(offsetof(snd_3dSource, pos) == 0x0C, "snd_3dSource.pos");
_Static_assert(offsetof(snd_3dSource, vel) == 0x18, "snd_3dSource.vel");
_Static_assert(offsetof(snd_3dSource, maxDistance) == 0x24, "snd_3dSource.maxDistance");
_Static_assert(offsetof(snd_3dSource, volNear) == 0x28, "snd_3dSource.volNear");
_Static_assert(offsetof(snd_3dSource, volFar) == 0x2C, "snd_3dSource.volFar");
_Static_assert(offsetof(snd_3dSource, falloffCurve) == 0x30, "snd_3dSource.falloffCurve");
_Static_assert(offsetof(snd_3dSource, voiceId) == 0x34, "snd_3dSource.voiceId");
_Static_assert(offsetof(snd_3dSource, groupKey) == 0x38, "snd_3dSource.groupKey");
_Static_assert(offsetof(snd_3dSource, soundId) == 0x3C, "snd_3dSource.soundId");
_Static_assert(offsetof(snd_3dSource, debounceTicks) == 0x3E, "snd_3dSource.debounceTicks");
_Static_assert(offsetof(snd_3dSource, fadeInGain) == 0x40, "snd_3dSource.fadeInGain");

/**
 * Caller-owned listener slot (136 B), linked into snd_ListenerList_7DF120.
 * negUp holds the negated caller up vector; side = cross(negUp, heading).
 */
typedef struct snd_Listener {
    struct snd_Listener *next; /* +0x00 */
    struct snd_Listener *prev; /* +0x04 */
    unsigned int flags; /* +0x08 bit 0 = Doppler for every source */
    math_vec3 pos; /* +0x0C */
    math_vec3 vel; /* +0x18 */
    math_vec3 heading; /* +0x24 */
    math_vec3 side; /* +0x30 */
    math_vec3 negUp; /* +0x3C */
    math_matrix4x3 worldToListener; /* +0x48 */
    float surroundFrontDepth; /* +0x78 */
    float surroundBackDepth; /* +0x7C */
    float dopplerSpeedOfSound; /* +0x80 */
    float masterVol; /* +0x84 */
} snd_Listener;
_Static_assert(sizeof(snd_Listener) == 0x88, "snd_Listener size");
_Static_assert(offsetof(snd_Listener, next) == 0x00, "snd_Listener.next");
_Static_assert(offsetof(snd_Listener, prev) == 0x04, "snd_Listener.prev");
_Static_assert(offsetof(snd_Listener, flags) == 0x08, "snd_Listener.flags");
_Static_assert(offsetof(snd_Listener, pos) == 0x0C, "snd_Listener.pos");
_Static_assert(offsetof(snd_Listener, vel) == 0x18, "snd_Listener.vel");
_Static_assert(offsetof(snd_Listener, heading) == 0x24, "snd_Listener.heading");
_Static_assert(offsetof(snd_Listener, side) == 0x30, "snd_Listener.side");
_Static_assert(offsetof(snd_Listener, negUp) == 0x3C, "snd_Listener.negUp");
_Static_assert(offsetof(snd_Listener, worldToListener) == 0x48, "snd_Listener.worldToListener");
_Static_assert(offsetof(snd_Listener, surroundFrontDepth) == 0x78, "snd_Listener.surroundFrontDepth");
_Static_assert(offsetof(snd_Listener, surroundBackDepth) == 0x7C, "snd_Listener.surroundBackDepth");
_Static_assert(offsetof(snd_Listener, dopplerSpeedOfSound) == 0x80, "snd_Listener.dopplerSpeedOfSound");
_Static_assert(offsetof(snd_Listener, masterVol) == 0x84, "snd_Listener.masterVol");

/** 28-byte full-snapshot pending KeyOn node (bucket.head chain). */
typedef struct snd_3dPendingKeyOn {
    struct snd_3dPendingKeyOn *next;
    float vol;
    float pan;
    float aux;
    float surround;
    float pitchScalar;
    snd_3dSource *source;
} snd_3dPendingKeyOn;

/** 12-byte debounce-reference node (bucket.cursor chain). */
typedef struct snd_3dPriorityNode {
    struct snd_3dPriorityNode *next;
    float vol;
    struct snd_3dSource *source;
} snd_3dPriorityNode;

/** Priority bucket (12 B): one per groupKey, pending key-ons + playing nodes. */
typedef struct snd_3dPriorityBucket {
    unsigned int groupKey; /* +0x00 */
    struct snd_3dPendingKeyOn *pendingHead; /* +0x04 loudest first */
    struct snd_3dPriorityNode *quietestPlaying; /* +0x08 quietest first */
} snd_3dPriorityBucket;
_Static_assert(sizeof(snd_3dPriorityBucket) == 0x0C, "snd_3dPriorityBucket size");
_Static_assert(offsetof(snd_3dPriorityBucket, groupKey) == 0x00, "snd_3dPriorityBucket.groupKey");
_Static_assert(offsetof(snd_3dPriorityBucket, pendingHead) == 0x04, "snd_3dPriorityBucket.pendingHead");
_Static_assert(offsetof(snd_3dPriorityBucket, quietestPlaying) == 0x08,
               "snd_3dPriorityBucket.quietestPlaying");

/* ------------------------------------------------------------------ */
/*  3D pools + list heads (defined in snd_3d.c)                        */
/* ------------------------------------------------------------------ */

extern snd_3dPriorityBucket snd_3dPriorityBuckets_6E0D98[32];
extern snd_3dPriorityNode snd_3dPriorityNodePool_6E0F18[32];
extern snd_3dPendingKeyOn snd_3dPendingKeyOnPool_6E10E8[32];
extern uint8_t snd_3dPriorityBucketCount_6E1098;
extern uint8_t snd_3dPriorityNodeNext_6E1468;
extern uint8_t snd_3dPendingKeyOnNext_6E1469;
extern snd_3dSource snd_DefaultSlot_6E10A0;

/* ------------------------------------------------------------------ */
/*  3D positional audio                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Update a tracked 3D source's position, velocity and near volume.
 * @param sourceHandle Tracked source slot.
 * @param position World position.
 * @param velocity World velocity (Doppler).
 * @param volume127 New near volume 0..127.
 * @return 1, or 0 when the sound system is not initialised.
 * @details Under the mixer lock: copies pos / vel, sets volNear = volume127 / 127 and lowers volFar to
 *          volNear when volFar > volNear. Flags are not touched.
 */
char __fastcall snd_Update3DSource_58A620(snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127);
/**
 * @brief Test whether a 3D source slot is linked in the source list.
 * @param sourceHandle Source slot.
 * @return 1 when initialised and flags & 0x10000, else 0. No lock.
 */
char __fastcall snd_IsSourceActive_58A6B8(snd_3dSource *sourceHandle);
/**
 * @brief Start a 3D sound whose priority group is its sound id.
 * @param callerSlot Tracked slot, or NULL for an immediate one-shot.
 * @param position World position.
 * @param velocity World velocity.
 * @param maxDistance Distance beyond which a listener contributes nothing.
 * @param falloffCurve 0 = linear, 1 = quadratic attenuation blend.
 * @param sourceFlags Low-half source flags.
 * @param soundId FX id for snd_KeyOnPage.
 * @param volNear127 Volume at distance 0, 0..127.
 * @param volFar127 Volume at maxDistance, 0..127.
 * @return Voice id for a NULL-slot dispatch, otherwise -1.
 * @details Forwards to snd_SetupSource_58A73B with groupKey = (u16)soundId | 0x80000000. A NULL slot is
 *          solved and keyed on at once through snd_DefaultSlot_6E10A0; a caller slot is linked and
 *          keyed on later by snd_UpdateSources_58B1A1.
 */
int __fastcall snd_PlayOneShot3D_58A6E3(snd_3dSource *callerSlot, const math_vec3 *position,
                                        const math_vec3 *velocity, float maxDistance,
                                        float falloffCurve, unsigned int sourceFlags,
                                        int16_t soundId, uint8_t volNear127, uint8_t volFar127);
/**
 * @brief Fill a 3D source slot and link it, or solve and key on a one-shot.
 * @param sourceSlot Caller slot or NULL.
 * @param pos World position.
 * @param vel World velocity.
 * @param maxDistance Audible range.
 * @param falloffCurve Attenuation curve blend.
 * @param flags Source flags.
 * @param soundId FX id.
 * @param groupKey Priority group key used by the 3D priority buckets.
 * @param volNear127 Near volume 0..127.
 * @param volFar127 Far volume 0..127.
 * @return Voice id (NULL slot, keyed on) or -1.
 * @details Under the mixer lock writes flags, pos, vel, maxDistance, soundId, volNear / volFar (byte /
 *          127), falloffCurve and groupKey. Caller slot: pushed on the head of snd_3dSrcList_7DF124 (no
 *          already-linked check), voiceId = -1, debounceTicks = 0, flags |= 0x30000, returns -1. NULL
 *          slot: uses snd_DefaultSlot_6E10A0, solves it, and on a non-zero volume keys it on with
 *          snd_KeyOnPageLocked_58EE59(soundId, 127, 0x40) and applies the 3D parameters.
 *
 * Original: snd.c
 */
int __fastcall snd_SetupSource_58A73B(snd_3dSource *sourceSlot, const math_vec3 *pos,
                                      const math_vec3 *vel, float maxDistance, float falloffCurve,
                                      unsigned int flags, int16_t soundId, unsigned int groupKey,
                                      uint8_t volNear127, uint8_t volFar127);
/**
 * @brief Solve volume, Doppler pitch, pan and surround of a source.
 * @param source Source slot.
 * @param outVol Summed volume.
 * @param outPitchwheel Doppler ratio (1.0 = none).
 * @param outPan Local x of the normalised direction.
 * @param outAux Local y of the normalised direction.
 * @param outSurround Front / back position -1..1.
 *
 * Original: snd.c
 */
void __fastcall snd_Solve3DSource_58A8F8(snd_3dSource *source, float *outVol, float *outPitchwheel,
                                         float *outPan, float *outAux, float *outSurround);
/**
 * @brief Send solved 3D parameters to a voice.
 * @param source Source with a valid voiceId.
 * @param vol01 Volume.
 * @param pan Pan -1..1.
 * @param aux Unused.
 * @param surround Surround -1..1.
 * @param pitchwheel Doppler ratio (1.0 -> 8192).
 * @details Every value is truncated toward zero (__ftol) and only the low byte reaches
 *          snd_ClampVol127_58AD18. Volume = vol01 * 127 (vol01 * fadeInGain * 127 while flag 0x100000),
 *          pan = (1 + pan) * 64, surround = (1 - surround) * 64, Doppler = pitchwheel * 8192 with the
 *          full 32-bit result clamped by snd_ClampPitch14_58AD37 (negative -> 0x3FFF). aux is not used.
 *
 * Original: snd.c
 */
void __fastcall snd_Apply3DParams_58AC42(snd_3dSource *source, float vol01, float pan, float aux,
                                         float surround, float pitchwheel);
/**
 * @brief Clamp a byte to 0..127.
 * @param v Low byte of an __ftol result.
 * @return v, or 127 when v > 127.
 *
 * Original: snd.c
 */
uint8_t __fastcall snd_ClampVol127_58AD18(uint8_t v);
/**
 * @brief Clamp a 32-bit value to 0..0x3FFF (unsigned compare, so negative __ftol results clamp to
 *        0x3FFF).
 * @param v Full __ftol result.
 * @return v (low 16 bits) or 0x3FFF.
 *
 * Original: snd.c
 */
uint16_t __fastcall snd_ClampPitch14_58AD37(unsigned int v);
/**
 * @brief Start a 3D sound in an explicit priority group.
 * @param callerSlot Tracked slot or NULL.
 * @param position World position.
 * @param velocity World velocity.
 * @param maxDistance Audible range.
 * @param falloffCurve Attenuation curve blend.
 * @param sourceFlags Source flags.
 * @param soundId FX id.
 * @param groupKey Priority group key.
 * @param volNear127 Near volume 0..127.
 * @param volFar127 Far volume 0..127.
 * @return As snd_SetupSource_58A73B; -1 when not initialised.
 * @details Same as snd_PlayOneShot3D_58A6E3 with groupKey = (u16)groupKey (zero-extended) instead of
 *          soundId | 0x80000000.
 */
int __fastcall snd_StartLoopSource3D_58AD55(snd_3dSource *callerSlot, const math_vec3 *position,
                                            const math_vec3 *velocity, float maxDistance,
                                            float falloffCurve, unsigned int sourceFlags,
                                            int16_t soundId, uint16_t groupKey, uint8_t volNear127,
                                            uint8_t volFar127);
/**
 * @brief Stop a tracked 3D source: lock, snd_UnlinkSource_58ADD6, unlock.
 * @param sourceSlot Linked source slot.
 * @return 1, or 0 when not initialised.
 */
char __fastcall snd_StopSource_58ADA8(snd_3dSource *sourceSlot);
/**
 * @brief Unlink a source from snd_3dSrcList_7DF124 and key off its voice.
 * @param sourceSlot Linked source slot.
 * @details Patches next / prev (head when prev == NULL), clears the engine state bits (flags &= 0xFFFF)
 *          and calls snd_BroadcastKeyOff_58F7E9 when voiceId != -1. voiceId itself is kept. Caller
 *          holds the mixer lock.
 *
 * Original: snd.c
 */
void __fastcall snd_UnlinkSource_58ADD6(snd_3dSource *sourceSlot);
/**
 * @brief Return the voice id of a linked source under the mixer lock.
 * @param sourceSlot Source slot.
 * @return voiceId when flags & 0x10000, else -1 (also when not initialised).
 */
int __fastcall snd_GetVoiceId_58AE40(snd_3dSource *sourceSlot);
/**
 * @brief Stop every linked 3D source.
 */
void snd_StopAllStreams_58AE85(void);

/**
 * @brief Update a listener's pose and master volume.
 * @param listener Linked listener.
 * @param pos World position.
 * @param vel World velocity.
 * @param heading Forward vector (local +z).
 * @param up Up vector; stored negated (local +y = -up).
 * @param vol127 Master volume 0..127.
 * @return 1, or 0 when not initialised.
 * @details Under the mixer lock copies pos / vel / heading, stores -up in negUp, rebuilds the transform
 *          and sets masterVol = vol127 / 127. Flags and the depth / Doppler constants are not touched.
 */
char __fastcall snd_UpdateListener_58AEB7(snd_Listener *listener, const math_vec3 *pos,
                                          const math_vec3 *vel, const math_vec3 *heading,
                                          const math_vec3 *up, uint8_t vol127);
/**
 * @brief Build the listener's world->listener matrix.
 * @param listener Listener with pos, heading and negUp filled in.
 * @details side = cross(negUp, heading); the local->world matrix has side, negUp and heading as columns
 *          (m[0,3,6], m[1,4,7], m[2,5,8]) and pos as translation; its inverse goes to worldToListener.
 *
 * Original: snd.c
 */
void __fastcall snd_BuildListenerTransform_58AF82(snd_Listener *listener);
/**
 * @brief Link a listener at the head of snd_ListenerList_7DF120 and set it up.
 * @param listener Caller storage, 136 bytes.
 * @param pos World position.
 * @param vel World velocity.
 * @param heading Forward vector.
 * @param up Up vector (stored negated).
 * @param surroundFrontDepth Local z giving surround +1.
 * @param surroundBackDepth Local -z giving surround -1.
 * @param dopplerSpeedOfSound Doppler reference speed.
 * @param initFlags Listener flags; bit 0 = Doppler for every source.
 * @param vol127 Master volume 0..127.
 * @return 1, or 0 when not initialised.
 * @details Under the mixer lock: link (no already-linked check), copy pos / vel / heading, store -up,
 *          store the surround depths and the Doppler speed, build the transform, flags = initFlags,
 *          masterVol = vol127 / 127. Every 3D source is solved against this list, so with no listener
 *          all 3D volumes are 0.
 */
char __fastcall snd_AddListener_58B021(snd_Listener *listener, const math_vec3 *pos,
                                       const math_vec3 *vel, const math_vec3 *heading,
                                       const math_vec3 *up, float surroundFrontDepth,
                                       float surroundBackDepth, float dopplerSpeedOfSound,
                                       unsigned int initFlags, uint8_t vol127);
/**
 * @brief Unlink a listener from snd_ListenerList_7DF120 under the mixer lock.
 * @param listener Linked listener.
 * @return 1, or 0 when not initialised.
 */
char __fastcall snd_RemoveListener_58B143(snd_Listener *listener);

/**
 * @brief Per-mix-tick 3D source state machine.
 */
void snd_UpdateSources_58B1A1(void);
/**
 * @brief Empty the per-tick 3D priority pools.
 *
 * Original: snd.c
 */
void snd_Reset3DPriorityCounters_58B466(void);
/**
 * @brief Record a playing source in its priority group, quietest first.
 * @param src Playing source.
 * @param vol Its solved volume this tick.
 * @details Finds or appends the bucket whose groupKey matches (no bucket-count check), walks
 *          quietestPlaying while node->vol <= vol (NaN continues) and inserts a node from
 *          snd_3dPriorityNodePool_6E0F18 before the first louder node. The node pool index is not
 *          bounds checked.
 *
 * Original: snd.c
 */
void __fastcall snd_3dQueueSource_58B480(snd_3dSource *src, float vol);
/**
 * @brief Queue a key-on request of a pending source in its priority group.
 * @param src Pending source.
 * @param vol Solved volume.
 * @param pan Solved pan.
 * @param aux Solved aux.
 * @param surround Solved surround.
 * @param pitchScalar Solved Doppler ratio.
 * @return 1 when queued, 0 when a pool is full.
 * @details Finds or appends the bucket (fails at 32 buckets) and fails at 32 pending nodes. With an
 *          empty list the node becomes the head; otherwise it walks while node->next and node->vol >=
 *          vol and inserts after that node, so a new entry never precedes the first one. Stores vol /
 *          pan / aux / surround / pitch and the source.
 */
char __fastcall snd_3dQueuePendingKeyOn_58B5D7(snd_3dSource *src, float vol, float pan, float aux,
                                               float surround, float pitchScalar);
/**
 * @brief Key on queued sources against the playing ones per group.
 *
 * Original: snd.c
 */
void snd_3dDispatchPendingKeyOns_58B7B6(void);

/* ------------------------------------------------------------------ */
/*  MIDI CC broadcast along a vid chain (snd_voice.c)                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Send CC 0x40 (pedal) to every voice of a vid (mixer-locked).
 * @param vidHandle Vid.
 * @param pedal7 Value.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastPedalLocked_58EF1F(unsigned int vidHandle, char pedal7);
/**
 * @brief Send CC 0x0A (pan) to every voice of a vid.
 * @param vidHandle Vid.
 * @param pan7 Pan.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastPan_58F005(unsigned int vidHandle, char pan7);
/**
 * @brief snd_BroadcastPan_58F005 under the mixer lock.
 * @param vidHandle Vid.
 * @param pan7 Pan.
 * @return Core result, or -1 when not initialised.
 */
int __fastcall snd_BroadcastPanLocked_58F0CC(unsigned int vidHandle, char pan7);
/**
 * @brief Send CC 0x83 (surround pan) to every voice of a vid.
 * @param vidHandle Vid.
 * @param value7 Surround pan.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastSurround_58F109(unsigned int vidHandle, char value7);
/**
 * @brief snd_BroadcastSurround_58F109 under the mixer lock.
 * @param vidHandle Vid.
 * @param span7 Surround pan.
 * @return Core result, or -1 when not initialised.
 */
int __fastcall snd_BroadcastSurroundLocked_58F1D0(unsigned int vidHandle, char span7);
/**
 * @brief Send the 14-bit CC pair 0x84 / 0x85 (Doppler) to every voice of a vid.
 * @param vidHandle Vid.
 * @param doppler14 Value; MSB = v >> 7, LSB = v & 0x7F.
 * @return 0 if any voice, else -1.
 * @details Fed by snd_Apply3DParams_58AC42.
 */
int __fastcall snd_BroadcastDoppler14_58F20D(unsigned int vidHandle, uint16_t doppler14);
/**
 * @brief snd_BroadcastDoppler14_58F20D under the mixer lock.
 * @param vidHandle Vid.
 * @param doppler14 Value.
 * @return Core result, or -1 when not initialised.
 */
int __fastcall snd_BroadcastDoppler14Locked_58F338(unsigned int vidHandle, uint16_t doppler14);
/**
 * @brief Send the 14-bit CC pair 0x80 / 0x81 (pitch bend) to every voice of a vid.
 * @param vidHandle Vid.
 * @param pitch14 Value; MSB = v >> 7, LSB = v & 0x7F.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastPitchWheel14_58F375(unsigned int vidHandle, uint16_t pitch14);
/**
 * @brief snd_BroadcastPitchWheel14_58F375 under the mixer lock.
 * @param vidHandle Vid.
 * @param pitch14 Value.
 * @return Core result, or -1 when not initialised.
 */
int __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(unsigned int vidHandle, uint16_t pitch14);
/**
 * @brief Send CC 0x01 = mod7 and CC 0x21 = 0 (modulation) to every voice of a vid (mixer-locked).
 * @param vidHandle Vid.
 * @param mod7 Modulation.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastModulationLocked_58F4DD(unsigned int vidHandle, char mod7);
/**
 * @brief Send CC 0x07 (volume) to every voice of a vid.
 * @param vidHandle Vid.
 * @param vol7 Volume.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastVolume_58F5FF(unsigned int vidHandle, char vol7);
/**
 * @brief snd_BroadcastVolume_58F5FF under the mixer lock.
 * @param vidHandle Vid.
 * @param vol7 Volume.
 * @return Core result, or -1 when not initialised.
 */
int __fastcall snd_BroadcastVolumeLocked_58F6C6(unsigned int vidHandle, char vol7);
/**
 * @brief Send CC 0x5B (reverb) to every voice of a vid (mixer-locked).
 * @param vidHandle Vid.
 * @param reverb7 Reverb send.
 * @return 0 if any voice, else -1.
 */
int __fastcall snd_BroadcastReverbLocked_58F703(unsigned int vidHandle, char reverb7);

/* ------------------------------------------------------------------ */
/*  Aux CC ramps                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Schedule an aux-send ramp on one slot or on a class of slots.
 * @param targetValue Target 0..127 (CL).
 * @param durationQ Ramp length; 0 is treated as 1 (DX).
 * @param slot Ramp slot or class key.
 * @details Class keys: 253 state 0, 254 state 1, 255 all 32 slots; any other slot (including 250..252)
 *          indexes the table directly. Writes auxTarget, auxStep and auxSlope only.
 */
void __fastcall snd_AuxRampSet_5934C9(uint8_t targetValue, uint16_t durationQ, uint8_t slot);
/**
 * @brief Locked wrapper around snd_AuxRampSet_5934C9 (no-op when the sound system is down).
 */
void __fastcall snd_AuxRampSetLocked_593722(uint8_t targetValue, uint16_t durationQ, uint8_t slot);

/* ------------------------------------------------------------------ */
/*  Init-state + timer                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Whether the sound system is initialised.
 * @return snd_Initialized_6E1940.
 */
uint8_t snd_IsInitialized_593DB0(void);
/**
 * @brief Pause or resume the mix output (app activation).
 * @param active Value stored by snd_SetOutputPaused_59878C (CL).
 */
void __fastcall snd_SetTimerActive_593DBA(char active);

/* ------------------------------------------------------------------ */
/*  AudioGroup instrument unregister (LIFO unload)                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Unregister the most recently loaded AudioGroup (LIFO, not by id).
 * @return 1 if a group was unloaded, 0 otherwise.
 * @details Do not call it for a snd_InitInstrument_596DB2 that returned 0: it would unload another group.
 */
char snd_UninitInstrument_596F38(void);
/* __thiscall in the binary (id list in ECX). */
/**
 * @brief Unregister every song page of an AudioGroup song page block.
 * @param songPageHeader Song page block (layout as in snd_AgRegisterSongPages_596CDC).
 */
void __fastcall snd_AgUnregisterSongPages_596D71(uint16_t *songPageHeader);
/**
 * @brief Unregister every program in a 0xFFFF-terminated id list.
 *
 * Original: snd.c
 */
void __fastcall snd_AgUnregisterPrograms_597001(uint16_t *idList);
/**
 * @brief Unregister every envelope in a 0xFFFF-terminated id list.
 *
 * Original: snd.c
 */
void __fastcall snd_AgUnregisterEnvelopes_597032(uint16_t *idList);
/**
 * @brief Unregister every keymap in a 0xFFFF-terminated id list.
 *
 * Original: snd.c
 */
void __fastcall snd_AgUnregisterKeymaps_597063(uint16_t *idList);
/**
 * @brief Unregister every layer table in a 0xFFFF-terminated id list.
 *
 * Original: snd.c
 */
void __fastcall snd_AgUnregisterLayers_597094(uint16_t *idList);
/**
 * @brief Unregister every sample in a 0xFFFF-terminated id list.
 *
 * Original: snd.c
 */
void __fastcall snd_AgUnregisterSampleTables_5970C5(uint16_t *idList);

/* ------------------------------------------------------------------ */
/*  Streaming subsystem control surface                                */
/* ------------------------------------------------------------------ */

extern void *snd_StreamSemaphore_702AE8; /* HANDLE */

/* The stream-manager functions (snd_IsSoundActive_59D527 .. snd_StreamCloseSemaphore_59DBF4)
 * are declared in snd/snd_stream.h. */

#ifdef __cplusplus
}
#endif
