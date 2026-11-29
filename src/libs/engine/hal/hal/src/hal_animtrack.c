/**
 * @file hal_animtrack.c
 * @brief HAL animation tracks: a 32-slot pool of keyframe tracks.
 *
 * The record stride is 20 bytes. The original indexes slots as
 * 0x6DE2D4 + 20 * slot with 1-based ids, so slot s is
 * hal_AnimTrackPool_6DE2E8[s - 1]. Slot 0 reaches the globals before the pool
 * in the original and bytes before the array here: only the unvalidated
 * hal_FreeAnimationTrack_583C00 can get there.
 *
 * Compare forms follow fcomp + test ah: test ah,41h treats NaN as not greater,
 * written !(x > y). All constants are m32.
 *
 * Original: hal.c (Star Wars: Rogue Squadron 3D, engine "Scoundrel").
 */

#include <stdint.h>

#include "hal/animtrack.h"

#include "gsys/memory.h"

#include "internal/hal_command_internal.h"

#include "math/types.h"
#include "math/quat.h"

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

const unsigned int      hal_AnimTrackPoolSize_5E2EE8 = 0x20;
struct hal_anim_track   hal_AnimTrackPool_6DE2E8[32];
struct math_matrix4x3 **hal_AnimTransformCursor_6DE568;

/* ------------------------------------------------------------------ */
/*  hal_ResetAnimTrackPool_583920                                      */
/* ------------------------------------------------------------------ */

char hal_ResetAnimTrackPool_583920(void) {
    int slotIdx;
    int slotIdxReg;
    int poolIdx;

    slotIdx = 0;
    if (hal_AnimTrackPoolSize_5E2EE8) {
        slotIdxReg = 0;
        do {
            poolIdx = slotIdxReg;
            ++slotIdx;
            hal_AnimTrackPool_6DE2E8[poolIdx].nodeTransforms = 0;
            hal_AnimTrackPool_6DE2E8[poolIdx].nodeCount = 0;
            hal_AnimTrackPool_6DE2E8[poolIdx].animData = 0;
            hal_AnimTrackPool_6DE2E8[poolIdx].active = 0;
            slotIdxReg = (uint16_t)slotIdx;
        } while ((uint16_t)slotIdx < hal_AnimTrackPoolSize_5E2EE8);
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  hal_AllocAnimationTrack_583960                                     */
/* ------------------------------------------------------------------ */

int __fastcall hal_AllocAnimationTrack_583960(struct math_matrix4x3 **nodeTransforms,
                                              struct hal_anim_data   *animData,
                                              int                     nodeCount) {
    int                      result;
    unsigned int             freeIdx;
    struct hal_anim_track   *pool;
    struct hal_anim_track   *track;
    unsigned int             chanIdx;
    struct hal_anim_channel *channel;
    int                      slot;

    result = 0;
    freeIdx = 0;
    if (hal_AnimTrackPoolSize_5E2EE8) {
        for (pool = hal_AnimTrackPool_6DE2E8; pool->active; ++pool) {
            if (++freeIdx >= hal_AnimTrackPoolSize_5E2EE8) {
                return result;
            }
        }
        slot = (int)freeIdx + 1;
        if (freeIdx == (unsigned int)-1) {
            return slot;
        }
        track = &hal_AnimTrackPool_6DE2E8[slot - 1];
        track->nodeTransforms = nodeTransforms;
        track->nodeCount = nodeCount;
        track->animData = animData;
        track->channels = (struct hal_anim_channel *)gsys_Malloc_5846F0(16 * animData->channelCount, 0);
        track->active = 1;
        track->ownsTransforms = 0;
        chanIdx = 0;
        if (!track->animData->channelCount) {
            return slot;
        }
        do {
            channel = &track->channels[chanIdx];
            channel->time = 0.0f;
            channel->duration = 1.0f;
            channel->enabled = 0;
            ++chanIdx;
            channel->keyState = (struct hal_anim_key_state *)gsys_Malloc_5846F0(8 * nodeCount, 0);
            channel->keyState[0].key = 0;
            channel->keyState[0].weight = 0.0f;
        } while (chanIdx < track->animData->channelCount);
        return slot;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_CreateSceneAnimTrack_583A70                                    */
/* ------------------------------------------------------------------ */

int __fastcall hal_CreateSceneAnimTrack_583A70(struct hal_scene_node *rootNode,
                                               struct hal_anim_data  *animData) {
    uint16_t                nodeCount;
    struct math_matrix4x3 **transforms;
    int                     result;

    nodeCount = animData->channels->nodeCount;
    transforms = (struct math_matrix4x3 **)gsys_Malloc_5846F0(4 * nodeCount, 0);
    hal_AnimTransformCursor_6DE568 = transforms;
    hal_CollectNodeTransforms_583AC0(rootNode);
    result = hal_AllocAnimationTrack_583960(transforms, animData, nodeCount);
    if (result) {
        hal_AnimTrackPool_6DE2E8[result - 1].ownsTransforms = 1;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_CollectNodeTransforms_583AC0                                   */
/* ------------------------------------------------------------------ */

void hal_CollectNodeTransforms_583AC0(struct hal_scene_node *node) {
    struct hal_scene_node *firstChild;

    do {
        *hal_AnimTransformCursor_6DE568++ = &node->localTransform;
        firstChild = node->firstChild;
        if (firstChild) {
            hal_CollectNodeTransforms_583AC0(firstChild);
        }
        node = node->nextSibling;
    } while (node);
}

/* ------------------------------------------------------------------ */
/*  hal_RelocateAnimData_583B00                                        */
/* ------------------------------------------------------------------ */

void hal_RelocateAnimData_583B00(struct hal_anim_data *animData) {
    struct hal_anim_data_channel *channelsOfs;
    unsigned int                  chanIdx;
    int                           chanOfs;
    struct hal_anim_data_channel *pNodes;
    unsigned int                  nodeIdx;
    struct hal_anim_data_channel *channels;
    int                           nodeOfs;
    struct hal_anim_data_node    *nodes;
    struct hal_anim_data_channel *pNodes2;
    struct hal_anim_data_channel *pNodes3;
    struct hal_anim_data_channel *pNodes4;
    struct hal_anim_data_channel *pNodes5;

    channelsOfs = animData->channels;
    if (channelsOfs) {
        chanIdx = 0;
        animData->channels = (struct hal_anim_data_channel *)((char *)channelsOfs + (uintptr_t)animData);
        if (animData->channelCount) {
            chanOfs = 0;
            do {
                pNodes = &animData->channels[chanOfs];
                if (pNodes->nodes) {
                    nodeIdx = 0;
                    pNodes->nodes = (struct hal_anim_data_node *)((char *)pNodes->nodes + (uintptr_t)animData);
                    channels = animData->channels;
                    if (channels[chanOfs].nodeCount) {
                        nodeOfs = 0;
                        do {
                            nodes = channels[chanOfs].nodes;
                            if (nodes[nodeOfs].keyTimes) {
                                channels[chanOfs].nodes[nodeOfs].keyTimes =
                                    (int16_t *)((char *)animData + (uintptr_t)nodes[nodeOfs].keyTimes);
                            }
                            pNodes2 = &animData->channels[chanOfs];
                            if (pNodes2->nodes[nodeOfs].pivot) {
                                pNodes2->nodes[nodeOfs].pivot =
                                    (int16_t *)((char *)pNodes2->nodes[nodeOfs].pivot + (uintptr_t)animData);
                            }
                            pNodes3 = &animData->channels[chanOfs];
                            if (pNodes3->nodes[nodeOfs].scale) {
                                pNodes3->nodes[nodeOfs].scale =
                                    (int16_t *)((char *)pNodes3->nodes[nodeOfs].scale + (uintptr_t)animData);
                            }
                            pNodes4 = &animData->channels[chanOfs];
                            if (pNodes4->nodes[nodeOfs].rotation) {
                                pNodes4->nodes[nodeOfs].rotation =
                                    (int16_t *)((char *)pNodes4->nodes[nodeOfs].rotation + (uintptr_t)animData);
                            }
                            pNodes5 = &animData->channels[chanOfs];
                            if (pNodes5->nodes[nodeOfs].translation) {
                                pNodes5->nodes[nodeOfs].translation =
                                    (int16_t *)((char *)pNodes5->nodes[nodeOfs].translation + (uintptr_t)animData);
                            }
                            channels = animData->channels;
                            ++nodeIdx;
                            ++nodeOfs;
                        } while (nodeIdx < channels[chanOfs].nodeCount);
                    }
                }
                ++chanIdx;
                ++chanOfs;
            } while (chanIdx < animData->channelCount);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_FreeAnimationTrack_583C00                                      */
/* ------------------------------------------------------------------ */

void __fastcall hal_FreeAnimationTrack_583C00(unsigned int slot) {
    struct hal_anim_track *track;
    unsigned int           chanIdx;

    track = &hal_AnimTrackPool_6DE2E8[slot - 1];
    chanIdx = 0;
    if (track->animData->channelCount) {
        do {
            gsys_free_584960(track->channels[chanIdx].keyState);
            ++chanIdx;
        } while (chanIdx < track->animData->channelCount);
    }
    gsys_free_584960(track->channels);
    if (track->ownsTransforms) {
        gsys_free_584960(track->nodeTransforms);
    }
    track->nodeTransforms = 0;
    track->nodeCount = 0;
    track->animData = 0;
    track->active = 0;
}

/* ------------------------------------------------------------------ */
/*  hal_EnableTrackChannel_583C80                                      */
/* ------------------------------------------------------------------ */

int __fastcall hal_EnableTrackChannel_583C80(unsigned int slot, int channelIdx) {
    if (!hal_IsTrackSlotActive_583CC0(slot)) {
        return 0;
    }
    hal_AnimTrackPool_6DE2E8[slot - 1].channels[channelIdx].enabled |= 1u;
    return channelIdx + (slot << 16);
}

/* ------------------------------------------------------------------ */
/*  hal_IsTrackSlotActive_583CC0                                       */
/* ------------------------------------------------------------------ */

bool __fastcall hal_IsTrackSlotActive_583CC0(unsigned int slot) {
    bool result;

    if (!slot) {
        return 0;
    }
    if (slot > hal_AnimTrackPoolSize_5E2EE8) {
        return 0;
    }
    result = 1;
    if (hal_AnimTrackPool_6DE2E8[slot - 1].active != 1) {
        return 0;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_DisableTrackChannel_583CE0                                     */
/* ------------------------------------------------------------------ */

void __fastcall hal_DisableTrackChannel_583CE0(unsigned int packedHandle) {
    uint16_t     channelIdx;
    unsigned int slotS;

    channelIdx = (uint16_t)packedHandle;
    slotS = packedHandle >> 16;
    if (hal_IsTrackSlotActive_583CC0(slotS)) {
        hal_AnimTrackPool_6DE2E8[slotS - 1].channels[channelIdx].enabled = 0;
    }
}

/* ------------------------------------------------------------------ */
/*  hal_SetTrackChannelTime_583D10                                     */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetTrackChannelTime_583D10(unsigned int slot, unsigned int channelIdx, float time) {
    int16_t                       timeFixed;
    struct hal_anim_track        *track;
    struct hal_anim_channel      *channel;
    struct hal_anim_data_channel *animChannel;
    struct hal_anim_data_node    *animNode;
    int                           hi;
    const int16_t                *keyTimes;
    int                           mid;
    int                           lo;
    int16_t                       midTime;
    bool                          timeBelowMid;
    int16_t                       midTime2;
    int                           key;
    unsigned int                  nodeIdx;

    timeFixed = (int16_t)(int32_t)(time * 4096.0f);
    track = &hal_AnimTrackPool_6DE2E8[slot - 1];
    channel = &track->channels[channelIdx];
    nodeIdx = 0;
    animChannel = &track->animData->channels[channelIdx];
    if (animChannel->nodeCount) {
        do {
            animNode = &animChannel->nodes[nodeIdx];
            hi = animNode->keyCount;
            if (animNode->keyCount) {
                keyTimes = animNode->keyTimes;
                mid = (hi + 1) >> 1;
                lo = 1;
                midTime = keyTimes[mid - 1];
                timeBelowMid = timeFixed < midTime;
                if (timeFixed != midTime) {
                    for (;;) {
                        if (timeBelowMid) {
                            hi = mid - 1;
                        } else {
                            lo = mid + 1;
                        }
                        if (lo >= hi) {
                            break;
                        }
                        mid = (hi + lo) >> 1;
                        midTime2 = keyTimes[mid - 1];
                        timeBelowMid = timeFixed < midTime2;
                        if (timeFixed == midTime2) {
                            goto LABEL_13;
                        }
                    }
                    mid = lo;
                    if (keyTimes[lo - 1] > timeFixed) {
                        mid = lo - 1;
                    }
                }
LABEL_13:
                key = mid - 1;
                channel->keyState[nodeIdx].key = key;
                if (key == animNode->keyCount - 1) {
                    channel->keyState[nodeIdx].weight = 0.0f;
                } else {
                    channel->keyState[nodeIdx].weight =
                        (float)((double)(timeFixed - animNode->keyTimes[key])
                                / (double)(animNode->keyTimes[key + 1] - animNode->keyTimes[key]));
                }
            } else {
                channel->keyState[nodeIdx].key = 0;
                channel->keyState[nodeIdx].weight = 0.0f;
            }
            ++nodeIdx;
        } while (nodeIdx < animChannel->nodeCount);
    }
    channel->time = time;
}

/* ------------------------------------------------------------------ */
/*  hal_SetTrackTime_583E90                                            */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetTrackTime_583E90(unsigned int slot, float time) {
    unsigned int           chanIdx;
    struct hal_anim_track *track;
    double                 clamped;
    float                  normTime;

    if (hal_IsTrackSlotActive_583CC0(slot)) {
        chanIdx = 0;
        track = &hal_AnimTrackPool_6DE2E8[slot - 1];
        if (track->animData->channelCount) {
            do {
                if (time >= 0.0f) {
                    if (!(time > track->channels[chanIdx].duration)) {
                        clamped = time;
                    } else {
                        clamped = track->channels[chanIdx].duration;
                    }
                } else {
                    clamped = 0.0f;
                }
                normTime = (float)(clamped / (double)track->channels[chanIdx].duration);
                hal_SetTrackChannelTime_583D10(slot, chanIdx++, normTime);
            } while (chanIdx < track->animData->channelCount);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_SetTrackDuration_583F20                                        */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetTrackDuration_583F20(unsigned int slot, float duration) {
    unsigned int           chanIdx;
    struct hal_anim_track *track;

    if (hal_IsTrackSlotActive_583CC0(slot)) {
        chanIdx = 0;
        track = &hal_AnimTrackPool_6DE2E8[slot - 1];
        if (track->animData->channelCount) {
            do {
                track->channels[chanIdx].duration = duration;
                ++chanIdx;
            } while (chanIdx < track->animData->channelCount);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_EvaluateTrackMatrices_583F70                                   */
/* ------------------------------------------------------------------ */

void __fastcall hal_EvaluateTrackMatrices_583F70(unsigned int slot) {
    struct hal_anim_track        *track;
    struct hal_anim_data_channel *animChannel;
    struct hal_anim_data_node    *animNode;
    struct hal_anim_channel      *channel;
    int                           key;
    struct math_matrix4x3        *out;
    int                           nextKey;
    int16_t                      *pivotNext;
    int16_t                      *pivotCur;
    double                        pivotZReg;
    int16_t                      *pivotConst;
    int16_t                      *scaleNext;
    int16_t                      *scaleCur;
    double                        scaleZReg;
    int16_t                      *scaleConst;
    int16_t                      *rotKeys;
    math_quat                    *rotation;
    uint8_t                       nodeFlags;
    int16_t                      *transKeys;
    int16_t                      *transNext;
    int16_t                      *transCur;
    double                        transX;
    double                        transZReg;
    double                        rot2Scaled;
    double                        rot5Scaled;
    double                        rot8Scaled;
    float                         transY;
    float                         tInv;
    float                         transZ;
    float                         t;
    float                         pivotY;
    float                         pivotX;
    float                         pivotZ;
    float                         scaleX;
    float                         scaleY;
    float                         scaleZ;
    unsigned int                  nodeIdx;
    unsigned int                  chanIdx;
    math_quat                     rotA;
    math_quat                     rotB;
    math_matrix4x3                m;
    math_quat                     rotLerp;

    if (hal_IsTrackSlotActive_583CC0(slot)) {
        track = &hal_AnimTrackPool_6DE2E8[slot - 1];
        chanIdx = 0;
        if (track->animData->channelCount) {
            do {
                channel = &track->channels[chanIdx];
                if (channel->enabled == 1) {
                    animChannel = &track->animData->channels[chanIdx];
                    nodeIdx = 0;
                    if (animChannel->nodeCount) {
                        for (;;) {
                            animNode = &animChannel->nodes[nodeIdx];
                            key = channel->keyState[nodeIdx].key;
                            out = track->nodeTransforms[nodeIdx];
                            nextKey = key;
                            if (key != animNode->keyCount - 1) {
                                nextKey = key + 1;
                            }
                            t = channel->keyState[nodeIdx].weight;
                            tInv = 1.0f - t;
                            if ((animNode->flags & 1) != 0) {
                                pivotNext = &animNode->pivot[3 * nextKey];
                                pivotCur = &animNode->pivot[3 * key];
                                pivotX = (float)(((double)*pivotNext * t + (double)*pivotCur * tInv) * 0.00390625f);
                                pivotY = (float)(((double)pivotCur[1] * tInv + (double)pivotNext[1] * t) * 0.00390625f);
                                pivotZReg = (double)pivotCur[2] * tInv + (double)pivotNext[2] * t;
                            } else {
                                pivotConst = animNode->pivot;
                                pivotX = (float)((double)*pivotConst * 0.00390625f);
                                pivotY = (float)((double)pivotConst[1] * 0.00390625f);
                                pivotZReg = (double)pivotConst[2];
                            }
                            pivotZ = (float)(pivotZReg * 0.00390625f);
                            if ((animNode->flags & 2) != 0) {
                                scaleNext = &animNode->scale[3 * nextKey];
                                scaleCur = &animNode->scale[3 * key];
                                scaleX = (float)(((double)*scaleNext * t + (double)*scaleCur * tInv) * 0.000244140625f);
                                scaleY = (float)(((double)scaleCur[1] * tInv + (double)scaleNext[1] * t) * 0.000244140625f);
                                scaleZReg = (double)scaleCur[2] * tInv + (double)scaleNext[2] * t;
                            } else {
                                scaleConst = animNode->scale;
                                scaleX = (float)((double)*scaleConst * 0.000244140625f);
                                scaleY = (float)((double)scaleConst[1] * 0.000244140625f);
                                scaleZReg = (double)scaleConst[2];
                            }
                            rotKeys = animNode->rotation;
                            scaleZ = (float)(scaleZReg * 0.000244140625f);
                            if ((animNode->flags & 4) != 0) {
                                rotA.x = (float)((double)rotKeys[4 * key] * 0.000244140625f);
                                rotA.y = (float)((double)rotKeys[4 * key + 1] * 0.000244140625f);
                                rotA.z = (float)((double)rotKeys[4 * key + 2] * 0.000244140625f);
                                rotA.w = (float)((double)rotKeys[4 * key + 3] * 0.000244140625f);
                                rotB.x = (float)((double)rotKeys[4 * nextKey] * 0.000244140625f);
                                rotB.y = (float)((double)rotKeys[4 * nextKey + 1] * 0.000244140625f);
                                rotB.z = (float)((double)rotKeys[4 * nextKey + 2] * 0.000244140625f);
                                rotB.w = (float)((double)rotKeys[4 * nextKey + 3] * 0.000244140625f);
                                math_QuatSlerp_568F60(&rotA, &rotB, t, &rotLerp);
                                rotation = &rotLerp;
                            } else {
                                rotA.x = (float)((double)*rotKeys * 0.000244140625f);
                                rotA.y = (float)((double)rotKeys[1] * 0.000244140625f);
                                rotA.z = (float)((double)rotKeys[2] * 0.000244140625f);
                                rotation = &rotA;
                                rotA.w = (float)((double)rotKeys[3] * 0.000244140625f);
                            }
                            math_QuatToMatrix_568E40(rotation, &m);
                            nodeFlags = animNode->flags;
                            transKeys = animNode->translation;
                            if ((nodeFlags & 8) != 0) {
                                transNext = &transKeys[3 * nextKey];
                                transCur = &transKeys[3 * key];
                                transX = ((double)*transNext * t + (double)*transCur * tInv) * 0.00390625f;
                                transY = (float)(((double)transCur[1] * tInv + (double)transNext[1] * t) * 0.00390625f);
                                transZReg = (double)transCur[2] * tInv + (double)transNext[2] * t;
                            } else {
                                transX = (double)*transKeys * 0.00390625f;
                                transY = (float)((double)transKeys[1] * 0.00390625f);
                                transZReg = (double)transKeys[2];
                            }
                            ++nodeIdx;
                            transZ = (float)(transZReg * 0.00390625f);
                            out->m[0] = m.m[0] * scaleX;
                            out->m[1] = m.m[1] * scaleY;
                            rot2Scaled = (double)m.m[2] * (double)scaleZ;
                            out->m[2] = (float)rot2Scaled;
                            out->m[9] = (float)(transX + (double)pivotX - (double)out->m[0] * (double)pivotX
                                                - (double)out->m[1] * (double)pivotY - rot2Scaled * (double)pivotZ);
                            out->m[3] = m.m[3] * scaleX;
                            out->m[4] = m.m[4] * scaleY;
                            rot5Scaled = (double)m.m[5] * (double)scaleZ;
                            out->m[5] = (float)rot5Scaled;
                            out->m[10] = (float)((double)transY + (double)pivotY - (double)out->m[3] * (double)pivotX
                                                 - (double)out->m[4] * (double)pivotY - rot5Scaled * (double)pivotZ);
                            out->m[6] = m.m[6] * scaleX;
                            out->m[7] = m.m[7] * scaleY;
                            rot8Scaled = (double)m.m[8] * (double)scaleZ;
                            out->m[8] = (float)rot8Scaled;
                            out->m[11] = (float)((double)transZ + (double)pivotZ - (double)out->m[6] * (double)pivotX
                                                 - (double)out->m[7] * (double)pivotY - rot8Scaled * (double)pivotZ);
                            if (nodeIdx >= animChannel->nodeCount) {
                                break;
                            }
                        }
                    }
                }
                ++chanIdx;
            } while (chanIdx < track->animData->channelCount);
        }
    }
}
