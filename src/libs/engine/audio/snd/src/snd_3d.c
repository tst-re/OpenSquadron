/**
 * @file snd_3d.c
 * @brief 3D positional audio: emitter sources, listeners, the per-tick
 *        source solve (distance / pan / Doppler) and the priority-group
 *        key-on dispatch, plus the 3D list reset.
 *
 * Address cluster 0x58A620..0x58B98F.
 *
 * Floating-point expressions are written in double so that each chain
 * matches the original x87 evaluation (one rounding at every float store).
 * The original tests a float against 0.0 with the C3 flag, so a NaN counts
 * as zero there; SND_X87_IS_ZERO reproduces that test.
 *
 * Original source file: snd.c (binary).
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_registry.h" /* snd_LockMixer_598530 / snd_UnlockMixer_59855B */
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_types.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

/* x87 `fcomp 0.0; test ah, 40h`: true for +-0.0 and for NaN. */
#define SND_X87_IS_ZERO(v) (!((v) < 0.0f || (v) > 0.0f))

/*
 * Load-image note: the zero-initialised globals below whose EXE virtual
 * addresses are at or past the .data section's raw-data end (0x645C00) are
 * zero-filled by the loader at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */

/* Priority groups of one mix tick; 32 buckets, 32 playing nodes, 32 pending key-ons. */
snd_3dPriorityBucket snd_3dPriorityBuckets_6E0D98[32];

snd_3dPriorityNode snd_3dPriorityNodePool_6E0F18[32];

/* Per-tick pool indices; reset to 0 by snd_Reset3DPriorityCounters_58B466. */
uint8_t snd_3dPriorityBucketCount_6E1098 = 0;

/* Source slot used by snd_SetupSource_58A73B for a NULL (fire-and-forget) slot. */
snd_3dSource snd_DefaultSlot_6E10A0;

snd_3dPendingKeyOn snd_3dPendingKeyOnPool_6E10E8[32];

uint8_t snd_3dPriorityNodeNext_6E1468 = 0;

uint8_t snd_3dPendingKeyOnNext_6E1469 = 0;

uint8_t snd_Initialized_6E1940;

/* 3D listener + source list heads (snd_Reset3dLists_58B971 clears them at init). */
snd_Listener *snd_ListenerList_7DF120 = NULL;

snd_3dSource *snd_3dSrcList_7DF124 = NULL;

char __fastcall snd_Update3DSource_58A620(snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127) {
    if (!snd_Initialized_6E1940)
        return 0;
    snd_LockMixer_598530();
    sourceHandle->pos = *position;
    sourceHandle->vel = *velocity;
    sourceHandle->volNear = (float)(volume127 / 127.0);
    if (sourceHandle->volFar > sourceHandle->volNear)
        sourceHandle->volFar = sourceHandle->volNear;
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_IsSourceActive_58A6B8(snd_3dSource *sourceHandle) {
    return snd_Initialized_6E1940 && (sourceHandle->flags & 0x10000) != 0;
}

int __fastcall snd_PlayOneShot3D_58A6E3(snd_3dSource *callerSlot, const math_vec3 *position,
                                        const math_vec3 *velocity, float maxDistance,
                                        float falloffCurve, unsigned int sourceFlags,
                                        int16_t soundId, uint8_t volNear127, uint8_t volFar127) {
    if (!snd_Initialized_6E1940)
        return -1;
    return snd_SetupSource_58A73B(callerSlot, position, velocity, maxDistance, falloffCurve,
                                  sourceFlags, soundId, (uint16_t)soundId | 0x80000000u,
                                  volNear127, volFar127);
}

int __fastcall snd_SetupSource_58A73B(snd_3dSource *sourceSlot, const math_vec3 *pos,
                                      const math_vec3 *vel, float maxDistance, float falloffCurve,
                                      unsigned int flags, int16_t soundId, unsigned int groupKey,
                                      uint8_t volNear127, uint8_t volFar127) {
    int voiceId;
    snd_3dSource *slot;
    float pitchwheel;
    snd_3dSource *source;
    float surround;
    float aux;
    float pan;
    float vol01;

    snd_LockMixer_598530();
    if (sourceSlot) {
        slot = sourceSlot;
    } else {
        slot = &snd_DefaultSlot_6E10A0;
    }
    source = slot;
    slot->flags = flags;
    source->pos = *pos;
    source->vel = *vel;
    source->maxDistance = maxDistance;
    source->soundId = soundId;
    source->volNear = (float)(volNear127 / 127.0);
    source->volFar = (float)(volFar127 / 127.0);
    source->falloffCurve = falloffCurve;
    source->groupKey = groupKey;
    if (sourceSlot) {
        source->next = snd_3dSrcList_7DF124;
        if (snd_3dSrcList_7DF124) {
            snd_3dSrcList_7DF124->prev = source;
        }
        source->prev = 0;
        snd_3dSrcList_7DF124 = source;
        source->voiceId = -1;
        source->debounceTicks = 0;
        source->flags |= 0x30000u;
        snd_UnlockMixer_59855B();
        return -1;
    }
    snd_Solve3DSource_58A8F8(source, &vol01, &pitchwheel, &pan, &aux, &surround);
    if (SND_X87_IS_ZERO(vol01) ||
        (voiceId = snd_KeyOnPageLocked_58EE59(source->soundId, 0x7Fu, 0x40u),
         source->voiceId = voiceId, source->voiceId == -1)) {
        snd_UnlockMixer_59855B();
        return -1;
    }
    snd_Apply3DParams_58AC42(source, vol01, pan, aux, surround, pitchwheel);
    snd_UnlockMixer_59855B();
    return source->voiceId;
}

void __fastcall snd_Solve3DSource_58A8F8(snd_3dSource *source, float *outVol, float *outPitchwheel,
                                         float *outPan, float *outAux, float *outSurround) {
    double relSpeedExt;
    double dopplerRatio;
    float relSpeedSq;
    float distNextSq;
    double surroundBack;
    double surroundFront;
    snd_Listener *listener;
    float relSpeed;
    float relVelX, relVelY, relVelZ;
    float distSq;
    float dx, dy, dz;
    float dxNext, dyNext, dzNext;
    float distRatio;
    float dist;
    float dt = 0.016666668f; /* 0x3C888889 */
    math_vec3 local;

    *outVol = 0.0f;
    *outPitchwheel = 1.0f;
    for (listener = snd_ListenerList_7DF120; listener; listener = listener->next) {
        dx = source->pos.x - listener->pos.x;
        dy = source->pos.y - listener->pos.y;
        dz = source->pos.z - listener->pos.z;
        distSq = (float)((double)dx * dx + (double)dy * dy + (double)dz * dz);
        dist = snd_FloatSqrt_598B3F(distSq);
        if (source->maxDistance >= dist) {
            distRatio = dist / source->maxDistance;
            *outVol = (float)((((double)source->volNear - source->volFar) *
                                   (1.0 - ((1.0 - source->falloffCurve) * distRatio +
                                           (double)distRatio * source->falloffCurve * distRatio)) +
                               source->volFar) *
                                  listener->masterVol +
                              *outVol);
            if ((source->flags & 0x80000) == 0) {
                if ((source->flags & 8) != 0 || (listener->flags & 1) != 0) {
                    relVelX = listener->vel.x - source->vel.x;
                    relVelY = listener->vel.y - source->vel.y;
                    relVelZ = listener->vel.z - source->vel.z;
                    relSpeedSq = (float)((double)relVelX * relVelX + (double)relVelY * relVelY +
                                         (double)relVelZ * relVelZ);
                    relSpeedExt = snd_FloatSqrt_598B3F(relSpeedSq);
                    relSpeed = (float)relSpeedExt;
                    if (relSpeedExt > 0.0) {
                        dxNext = (float)((double)dt * source->vel.x + source->pos.x -
                                         ((double)dt * listener->vel.x + listener->pos.x));
                        dyNext = (float)((double)dt * source->vel.y + source->pos.y -
                                         ((double)dt * listener->vel.y + listener->pos.y));
                        dzNext = (float)((double)dt * source->vel.z + source->pos.z -
                                         ((double)dt * listener->vel.z + listener->pos.z));
                        distNextSq = (float)((double)dxNext * dxNext + (double)dyNext * dyNext +
                                             (double)dzNext * dzNext);
                        if (snd_FloatSqrt_598B3F(distNextSq) >= dist) {
                            dopplerRatio = listener->dopplerSpeedOfSound /
                                           ((double)relSpeed + listener->dopplerSpeedOfSound);
                        } else {
                            dopplerRatio = listener->dopplerSpeedOfSound /
                                           ((double)listener->dopplerSpeedOfSound - relSpeed);
                        }
                        *outPitchwheel = (float)dopplerRatio;
                    }
                }
                snd_TransformPoint4x3_5987A0(&listener->worldToListener, &source->pos, &local);
                if (!(local.z >= 0.0f)) {
                    if (-listener->surroundBackDepth >= local.z) {
                        surroundBack = -1.0;
                    } else {
                        surroundBack = (double)local.z / listener->surroundBackDepth;
                    }
                    *outSurround = (float)surroundBack;
                } else {
                    if (!(listener->surroundFrontDepth > local.z)) {
                        surroundFront = 1.0;
                    } else {
                        surroundFront = (double)local.z / listener->surroundFrontDepth;
                    }
                    *outSurround = (float)surroundFront;
                }
                if (!SND_X87_IS_ZERO(local.x) || !SND_X87_IS_ZERO(local.y) ||
                    !SND_X87_IS_ZERO(local.z)) {
                    snd_Vec3Normalize_598849(&local);
                }
                *outPan = local.x;
                *outAux = local.y;
            }
        }
    }
}

void __fastcall snd_Apply3DParams_58AC42(snd_3dSource *source, float vol01, float pan, float aux,
                                         float surround, float pitchwheel) {
    uint8_t volByte;
    char vol7;
    uint8_t panByte;
    char pan7;
    uint8_t surroundByte;
    char surround7;
    unsigned int pitchRaw;
    uint16_t pitch14;
    int vidHandle;

    (void)aux;
    vidHandle = source->voiceId;
    if ((source->flags & 0x100000) != 0) {
        volByte = (uint8_t)(int32_t)((double)vol01 * source->fadeInGain * 127.0);
    } else {
        volByte = (uint8_t)(int32_t)((double)vol01 * 127.0);
    }
    vol7 = (char)snd_ClampVol127_58AD18(volByte);
    snd_BroadcastVolume_58F5FF((unsigned int)vidHandle, vol7);
    panByte = (uint8_t)(int32_t)((1.0 + pan) * 64.0);
    pan7 = (char)snd_ClampVol127_58AD18(panByte);
    snd_BroadcastPan_58F005((unsigned int)vidHandle, pan7);
    surroundByte = (uint8_t)(int32_t)((1.0 - surround) * 64.0);
    surround7 = (char)snd_ClampVol127_58AD18(surroundByte);
    snd_BroadcastSurround_58F109((unsigned int)vidHandle, surround7);
    pitchRaw = (unsigned int)(int32_t)((double)pitchwheel * 8192.0);
    pitch14 = snd_ClampPitch14_58AD37(pitchRaw);
    snd_BroadcastDoppler14_58F20D((unsigned int)vidHandle, pitch14);
}

uint8_t __fastcall snd_ClampVol127_58AD18(uint8_t v) {
    if (v <= 0x7Fu) {
        return v;
    }
    return 127;
}

uint16_t __fastcall snd_ClampPitch14_58AD37(unsigned int v) {
    if (v <= 0x3FFFu) {
        return (uint16_t)v;
    }
    return 0x3FFF;
}

int __fastcall snd_StartLoopSource3D_58AD55(snd_3dSource *callerSlot, const math_vec3 *position,
                                            const math_vec3 *velocity, float maxDistance,
                                            float falloffCurve, unsigned int sourceFlags,
                                            int16_t soundId, uint16_t groupKey, uint8_t volNear127,
                                            uint8_t volFar127) {
    if (!snd_Initialized_6E1940)
        return -1;
    return snd_SetupSource_58A73B(callerSlot, position, velocity, maxDistance, falloffCurve,
                                  sourceFlags, soundId, groupKey, volNear127, volFar127);
}

char __fastcall snd_StopSource_58ADA8(snd_3dSource *sourceSlot) {
    if (!snd_Initialized_6E1940)
        return 0;
    snd_LockMixer_598530();
    snd_UnlinkSource_58ADD6(sourceSlot);
    snd_UnlockMixer_59855B();
    return 1;
}

void __fastcall snd_UnlinkSource_58ADD6(snd_3dSource *sourceSlot) {
    if (sourceSlot->next) {
        sourceSlot->next->prev = sourceSlot->prev;
    }
    if (sourceSlot->prev) {
        sourceSlot->prev->next = sourceSlot->next;
    } else {
        snd_3dSrcList_7DF124 = sourceSlot->next;
    }
    sourceSlot->flags &= 0xFFFFu;
    if (sourceSlot->voiceId != -1) {
        snd_BroadcastKeyOff_58F7E9((unsigned int)sourceSlot->voiceId);
    }
}

int __fastcall snd_GetVoiceId_58AE40(snd_3dSource *sourceSlot) {
    int voiceId = -1;
    if (snd_Initialized_6E1940) {
        snd_LockMixer_598530();
        if ((sourceSlot->flags & 0x10000) != 0) {
            voiceId = sourceSlot->voiceId;
        }
        snd_UnlockMixer_59855B();
    }
    return voiceId;
}

void snd_StopAllStreams_58AE85(void) {
    snd_3dSource *next;
    snd_3dSource *sourceSlot;
    for (sourceSlot = snd_3dSrcList_7DF124; sourceSlot; sourceSlot = next) {
        next = sourceSlot->next;
        snd_StopSource_58ADA8(sourceSlot);
    }
}

char __fastcall snd_UpdateListener_58AEB7(snd_Listener *listener, const math_vec3 *pos,
                                          const math_vec3 *vel, const math_vec3 *heading,
                                          const math_vec3 *up, uint8_t vol127) {
    if (!snd_Initialized_6E1940) {
        return 0;
    }
    snd_LockMixer_598530();
    listener->pos = *pos;
    listener->vel = *vel;
    listener->heading = *heading;
    listener->negUp.x = -up->x;
    listener->negUp.y = -up->y;
    listener->negUp.z = -up->z;
    snd_BuildListenerTransform_58AF82(listener);
    listener->masterVol = (float)(vol127 / 127.0);
    snd_UnlockMixer_59855B();
    return 1;
}

void __fastcall snd_BuildListenerTransform_58AF82(snd_Listener *listener) {
    math_matrix4x3 inMatrix;

    snd_Vec3Cross_5988B9(&listener->side, &listener->negUp, &listener->heading);
    inMatrix.m[0] = listener->side.x;
    inMatrix.m[3] = listener->side.y;
    inMatrix.m[6] = listener->side.z;
    inMatrix.m[1] = listener->negUp.x;
    inMatrix.m[4] = listener->negUp.y;
    inMatrix.m[7] = listener->negUp.z;
    inMatrix.m[2] = listener->heading.x;
    inMatrix.m[5] = listener->heading.y;
    inMatrix.m[8] = listener->heading.z;
    inMatrix.m[9] = listener->pos.x;
    inMatrix.m[10] = listener->pos.y;
    inMatrix.m[11] = listener->pos.z;
    snd_InvertMatrix4x3_598926(&listener->worldToListener, &inMatrix);
}

char __fastcall snd_AddListener_58B021(snd_Listener *listener, const math_vec3 *pos,
                                       const math_vec3 *vel, const math_vec3 *heading,
                                       const math_vec3 *up, float surroundFrontDepth,
                                       float surroundBackDepth, float dopplerSpeedOfSound,
                                       unsigned int initFlags, uint8_t vol127) {
    if (!snd_Initialized_6E1940) {
        return 0;
    }
    snd_LockMixer_598530();
    listener->next = snd_ListenerList_7DF120;
    if (snd_ListenerList_7DF120) {
        snd_ListenerList_7DF120->prev = listener;
    }
    listener->prev = 0;
    snd_ListenerList_7DF120 = listener;
    listener->pos = *pos;
    listener->vel = *vel;
    listener->heading = *heading;
    listener->negUp.x = -up->x;
    listener->negUp.y = -up->y;
    listener->negUp.z = -up->z;
    listener->surroundFrontDepth = surroundFrontDepth;
    listener->surroundBackDepth = surroundBackDepth;
    listener->dopplerSpeedOfSound = dopplerSpeedOfSound;
    snd_BuildListenerTransform_58AF82(listener);
    listener->flags = initFlags;
    listener->masterVol = (float)(vol127 / 127.0);
    snd_UnlockMixer_59855B();
    return 1;
}

char __fastcall snd_RemoveListener_58B143(snd_Listener *listener) {
    if (!snd_Initialized_6E1940) {
        return 0;
    }
    snd_LockMixer_598530();
    if (listener->next) {
        listener->next->prev = listener->prev;
    }
    if (listener->prev) {
        listener->prev->next = listener->next;
    } else {
        snd_ListenerList_7DF120 = listener->next;
    }
    snd_UnlockMixer_59855B();
    return 1;
}

void snd_UpdateSources_58B1A1(void) {
    int keyOnVid;
    int validVid;
    unsigned int newFlags;
    snd_3dSource *next;
    snd_3dSource *src;
    /*
     * Function-scope solve outputs: a source without flags & 0x20001 reuses
     * the previous source's values. The original leaves them unset before the
     * first solve; here they start at 0.
     */
    float pitchwheel = 0.0f;
    float vol = 0.0f;
    float surround = 0.0f;
    float aux = 0.0f;
    float pan = 0.0f;

    snd_Reset3DPriorityCounters_58B466();
    for (src = snd_3dSrcList_7DF124; src; src = next) {
        next = src->next;
        if ((src->flags & 0x40000) != 0) {
            snd_UnlinkSource_58ADD6(src);
            continue;
        }
        if ((src->flags & 0x20001) != 0) {
            snd_Solve3DSource_58A8F8(src, &vol, &pitchwheel, &pan, &aux, &surround);
        }
        if ((src->flags & 0x80000) != 0) {
            if (!SND_X87_IS_ZERO(vol)) {
                src->flags &= ~0x80000u;
                src->flags |= 0x20000u;
            }
        } else {
            if ((src->flags & 0x20000) != 0) {
                if (SND_X87_IS_ZERO(vol) && (src->flags & 4) != 0) {
                    src->flags |= 0x80000u;
                    src->flags &= ~0x20000u;
                } else if ((src->flags & 1) != 0) {
                    if (snd_3dQueuePendingKeyOn_58B5D7(src, vol, pan, aux, surround, pitchwheel)) {
                        continue;
                    }
                } else {
                    keyOnVid = snd_KeyOnPage_58ED9E(src->soundId, 0x7Fu, 0x40u);
                    src->voiceId = keyOnVid;
                    if (src->voiceId == -1) {
                        if ((src->flags & 2) != 0) {
                            continue;
                        }
                        src->flags |= 0x40000u;
                        src->flags &= ~0x20000u;
                    }
                }
            } else {
                validVid = snd_ValidateVid_58EE9C((unsigned int)src->voiceId);
                src->voiceId = validVid;
                if (src->voiceId == -1) {
                    if ((src->flags & 2) != 0) {
                        newFlags = src->flags | 0x20000;
                    } else {
                        newFlags = src->flags | 0x40000;
                    }
                    src->flags = newFlags;
                }
            }
            if (src->voiceId != -1) {
                if ((src->flags & 1) != 0) {
                    snd_3dQueueSource_58B480(src, vol);
                }
                if (SND_X87_IS_ZERO(vol) && (src->flags & 4) != 0) {
                    src->flags |= 0x80000u;
                    snd_BroadcastKeyOff_58F7E9((unsigned int)src->voiceId);
                    src->voiceId = -1;
                } else {
                    snd_Apply3DParams_58AC42(src, vol, pan, aux, surround, pitchwheel);
                }
            }
            if ((src->flags & 0x100000) != 0) {
                src->fadeInGain = src->fadeInGain + 0.30000001f; /* 0x3E99999A */
                if (src->fadeInGain >= 1.0f) {
                    src->flags &= ~0x100000u;
                }
            }
        }
    }
    snd_3dDispatchPendingKeyOns_58B7B6();
}

void snd_Reset3DPriorityCounters_58B466(void) {
    snd_3dPriorityBucketCount_6E1098 = 0;
    snd_3dPendingKeyOnNext_6E1469 = 0;
    snd_3dPriorityNodeNext_6E1468 = 0;
}

void __fastcall snd_3dQueueSource_58B480(snd_3dSource *src, float vol) {
    snd_3dPriorityNode *prev;
    snd_3dPriorityNode *node;
    int bucketIdx;

    for (bucketIdx = 0; bucketIdx < snd_3dPriorityBucketCount_6E1098 &&
                        src->groupKey != snd_3dPriorityBuckets_6E0D98[bucketIdx].groupKey;
         ++bucketIdx) {
    }
    if (bucketIdx == snd_3dPriorityBucketCount_6E1098) {
        snd_3dPriorityBuckets_6E0D98[bucketIdx].pendingHead = 0;
        snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying = 0;
        snd_3dPriorityBuckets_6E0D98[bucketIdx].groupKey = src->groupKey;
        ++snd_3dPriorityBucketCount_6E1098;
    }
    prev = 0;
    for (node = snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying;
         node && !(node->vol > vol); node = node->next) {
        prev = node;
    }
    if (prev) {
        prev->next = &snd_3dPriorityNodePool_6E0F18[snd_3dPriorityNodeNext_6E1468];
    } else {
        snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying =
            &snd_3dPriorityNodePool_6E0F18[snd_3dPriorityNodeNext_6E1468];
    }
    snd_3dPriorityNodePool_6E0F18[snd_3dPriorityNodeNext_6E1468].next = node;
    snd_3dPriorityNodePool_6E0F18[snd_3dPriorityNodeNext_6E1468].source = src;
    snd_3dPriorityNodePool_6E0F18[snd_3dPriorityNodeNext_6E1468++].vol = vol;
}

char __fastcall snd_3dQueuePendingKeyOn_58B5D7(snd_3dSource *src, float vol, float pan, float aux,
                                               float surround, float pitchScalar) {
    snd_3dPendingKeyOn *node;
    int bucketIdx;

    for (bucketIdx = 0; bucketIdx < snd_3dPriorityBucketCount_6E1098 &&
                        src->groupKey != snd_3dPriorityBuckets_6E0D98[bucketIdx].groupKey;
         ++bucketIdx) {
    }
    if (bucketIdx == snd_3dPriorityBucketCount_6E1098) {
        if (snd_3dPriorityBucketCount_6E1098 == 32) {
            return 0;
        }
        snd_3dPriorityBuckets_6E0D98[bucketIdx].pendingHead = 0;
        snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying = 0;
        snd_3dPriorityBuckets_6E0D98[bucketIdx].groupKey = src->groupKey;
        ++snd_3dPriorityBucketCount_6E1098;
    }
    if (snd_3dPendingKeyOnNext_6E1469 == 32) {
        return 0;
    }
    node = snd_3dPriorityBuckets_6E0D98[bucketIdx].pendingHead;
    if (node) {
        while (node->next && node->vol >= vol) {
            node = node->next;
        }
        snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].next = node->next;
        node->next = &snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469];
    } else {
        snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].next =
            snd_3dPriorityBuckets_6E0D98[bucketIdx].pendingHead;
        snd_3dPriorityBuckets_6E0D98[bucketIdx].pendingHead =
            &snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469];
    }
    snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].source = src;
    snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].pitchScalar = pitchScalar;
    snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].pan = pan;
    snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].aux = aux;
    snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469].surround = surround;
    snd_3dPendingKeyOnPool_6E10E8[snd_3dPendingKeyOnNext_6E1469++].vol = vol;
    return 1;
}

void snd_3dDispatchPendingKeyOns_58B7B6(void) {
    double volDelta;
    snd_3dPendingKeyOn *pending;
    float volDeltaF;
    int bucketIdx;
    snd_3dSource *source;

    bucketIdx = 0;
next_bucket:
    if (bucketIdx < snd_3dPriorityBucketCount_6E1098) {
        for (pending = snd_3dPriorityBuckets_6E0D98[bucketIdx].pendingHead;; pending = pending->next) {
            if (!pending) {
                ++bucketIdx;
                goto next_bucket;
            }
            if (snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying) {
                volDelta = (double)pending->vol -
                           snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying->vol;
                if (!(volDelta > 0.08f)) { /* 0x3DA3D70A */
                    continue;
                }
                volDeltaF = (float)volDelta;
                if (volDeltaF > 0.15f) { /* 0x3E19999A */
                    pending->source->debounceTicks = 0;
                } else if (++pending->source->debounceTicks < 0x14u) {
                    continue;
                }
            }
            source = pending->source;
            source->voiceId = snd_KeyOnPage_58ED9E(source->soundId, 0x7Fu, 0x40u);
            if (source->voiceId == -1) {
                if ((source->flags & 2) == 0) {
                    source->flags |= 0x40000u;
                    source->flags &= ~0x20000u;
                }
            } else {
                source->flags |= 0x100000u;
                source->fadeInGain = 0.0f;
                snd_Apply3DParams_58AC42(source, pending->vol, pending->pan, pending->aux,
                                         pending->surround, pending->pitchScalar);
                source->flags &= ~0x20000u;
                if (snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying) {
                    snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying =
                        snd_3dPriorityBuckets_6E0D98[bucketIdx].quietestPlaying->next;
                }
            }
        }
    }
}

/** @brief Clear the 3D source and listener list heads. */
void snd_Reset3dLists_58B971(void) {
    snd_3dSrcList_7DF124 = 0;
    snd_ListenerList_7DF120 = 0;
}

/** @brief Empty function. */
void snd_null_58B98A(void) {
    ;
}
