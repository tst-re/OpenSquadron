/**
 * @file hal_command_build.c
 * @brief Object, viewport and overlay command builders.
 *
 * Objects hold their geometry in hal_object.meshGroupList. The field stays
 * void * because the node type depends on the object flags: each reader casts
 * it to hob_face_chain_node, hal_sprite_node or hal_cmd_heightmap_data.
 *
 * Original source file: hal.c (0x56B4B0 .. 0x56D4B0).
 */

#include <stdint.h>
#include <string.h>

#include "math/matrix.h"

#include "hal/backend.h"       /* hal_NeedsAlphaBlend_56B460 */
#include "hal/command.h"
#include "hal/material.h"      /* hal_Materials_79AE80 */
#include "internal/hal_command_internal.h"
#include "internal/hal_lifecycle_internal.h"  /* hal_DisplayState, hal_RenderState */

/* ------------------------------------------------------------------ */
/*  hal_CacheObject_56B4B0                                             */
/* ------------------------------------------------------------------ */

char __fastcall hal_CacheObject_56B4B0(struct hal_object *object,
                                        struct math_matrix4x3 *worldMatrix,
                                        struct hal_scene_view *view) {
    unsigned int flags;
    struct math_matrix4x3 viewRelative;
    struct math_matrix4x3 worldInverse;

    if ((object->flags & 0x80000) != 0) {
        if (!view) {
            _assert("view!=NULL", "hal.c", 1037);
        }
        hal_SetObjectDistance_56BFF0(view, object->distance);
    }
    flags = object->flags;
    if ((flags & 0xC0000000) != 0) {
        return 0;
    }
    HAL_LOBYTE(flags) = (uint8_t)(flags & 0xE7 | 8);
    object->flags = flags;
    if (worldMatrix) {
        math_InvertMatrix4x3_568400(&worldInverse, worldMatrix);
        math_InvertMatrix4x3_568400(&viewRelative, &view->matrix);
        math_MultiplyMatrix4x3_5682E0(&viewRelative, worldMatrix, &viewRelative);
        hal_BuildStandardCommands_56B560(&viewRelative, &worldInverse, object, view, 0);
    } else {
        math_SetIdentity_568550(&viewRelative);
        hal_BuildStandardCommands_56B560(&viewRelative, 0, object, 0, 0);
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  hal_BuildObjectCommands_56C280                                     */
/* ------------------------------------------------------------------ */

char __fastcall hal_BuildObjectCommands_56C280(struct math_matrix4x3 *worldMatrix,
                                               struct math_matrix4x3 *localMatrix,
                                               struct hal_object *object,
                                               struct hal_scene_view *view) {
    int flags;

    if ((object->flags & 0x80000) != 0) {
        hal_SetObjectDistance_56BFF0(view, object->distance);
    }
    flags = (int)object->flags;
    if ((flags & 0x40000000) != 0) {
        return hal_BuildSpecialCommands_56C2F0(worldMatrix, object, view);
    }
    if (flags >= 0) {
        return hal_BuildStandardCommands_56B560(worldMatrix, localMatrix, object, view, 1);
    }
    return hal_BuildDeferredCommands_56CE40(worldMatrix, object, view);
}

/* ------------------------------------------------------------------ */
/*  hal_BuildOverlayCommands_56D4B0                                    */
/* ------------------------------------------------------------------ */

void __fastcall hal_BuildOverlayCommands_56D4B0(struct layer *overlayList,
                                                struct hal_scene_view *view,
                                                char pass) {
    struct layer *overlayLayer = overlayList;
    int viewportIndex;

    if (overlayList) {
        if (pass) {
            hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].overlayPass1Start =
                (int16_t)hal_OverlayCommandCount_73DD00;
        } else {
            hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].overlayPass0Start =
                (int16_t)hal_OverlayCommandCount_73DD00;
        }
        do {
            hal_EmitOverlayObject_56D580(overlayLayer, view);
            overlayLayer = overlayLayer->next;
        } while (overlayLayer);
        if (pass) {
            hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].overlayPass1End =
                (int16_t)hal_OverlayCommandCount_73DD00;
        } else {
            hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].overlayPass0End =
                (int16_t)hal_OverlayCommandCount_73DD00;
        }
    } else {
        viewportIndex = hal_ViewportCount_73D7BC;
        if (pass) {
            hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].overlayPass1Start = 0;
            hal_ViewportInfos_73DC00[viewportIndex].overlayPass1End = 0;
        } else {
            hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].overlayPass0Start = 0;
            hal_ViewportInfos_73DC00[viewportIndex].overlayPass0End = 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  hal_BuildStandardCommands_56B560                                   */
/* ------------------------------------------------------------------ */

char __fastcall hal_BuildStandardCommands_56B560(struct math_matrix4x3 *worldMatrix,
                                                 struct math_matrix4x3 *localMatrix,
                                                 struct hal_object *object,
                                                 struct hal_scene_view *view,
                                                 char addToSolidList) {
    struct hob_face_chain_node *chainNode;
    unsigned int faceCount;
    struct hob_face_header *face;
    unsigned int faceFlags;
    int materialSlot;
    int firstVertex;
    int floatVertexOfs;
    float *vertexBuffer;
    double depthYZ;
    double depthX;
    int16_t *fixedVerts;
    int fixedX;
    int16_t *fixedVertex;
    double fixedYScaled;
    int sortBucket;
    struct hal_bucket_entry *transEntry;
    int solidBucket;
    struct hal_bucket_entry *solidEntry;
    unsigned int chainFaceCount;
    struct hal_cmd_rendermode *solidCmd;
    unsigned int solidListNum;
    struct hal_transform_pair *transformSlot;
    unsigned int solidGroupIdx;
    char *modeEnd;
    char *data;
    char v32;
    char *v33;
    int bucketIdx;
    uintptr_t v35;
    struct hal_bucket_entry *bucketEntry;
    int materialIdx;
    int geomFlags;
    char *v39;
    char *v40;
    struct hal_command_block *transBlock;
    struct hal_cmd_rendermode *transCmd;
    int objectDepth;
    int transListNum;
    int transBucketSlot;
    int transEntryIdx;
    struct hal_trans_entry *prevHead;
    struct hal_trans_entry *newTransEntry;
    struct hal_transform_pair *transTransformSlot;
    char *v50;
    char *v51;
    char *v52;
    int lastMaterial;
    struct hal_bucket_entry *transBucketEntry;
    int transMaterialIdx;
    uintptr_t v56;
    unsigned int lastGeomFlags;
    int bucketsDone;
    char *v59;
    char *v60;
    char hasTransFaces;
    void *cmdPtr;
    struct hal_bucket_entry *entryCursor;
    void *chainOrBucketCursor;   /* chain node, then solid bucket cursor */
    int faceIdxOrLastState;      /* face index, last material, last geometry flags */
    int fildScratch;
    struct math_matrix4x3 *savedWorldMatrix;
    char hasSolidFaces;
    int *transHeadCursor;
    int sortIdx;

    (void)localMatrix;

    savedWorldMatrix = worldMatrix;
    hal_InitObjectBuffers_56BFA0(object);
    hasSolidFaces = 0;
    hasTransFaces = 0;
    entryCursor = (struct hal_bucket_entry *)hal_ResetBucketState_56BE90();
    chainOrBucketCursor = object->meshGroupList;
    chainNode = (struct hob_face_chain_node *)chainOrBucketCursor;
    if (!chainOrBucketCursor) {
        goto LABEL_65;
    }
    do {
        faceCount = chainNode->faceCount;
        face = chainNode->faceData;
        faceIdxOrLastState = 0;
        if (!faceCount) {
            goto LABEL_34;
        }
        do {
            faceFlags = face->flags;
            if ((face->flags & 0x100) != 0) {
                goto LABEL_32;
            }
            if ((faceFlags & 2) != 0) {
LABEL_9:
                hasTransFaces = 1;
                /* First vertex index of the face, zero-extended. */
                firstVertex = *((uint16_t *)&face->flags
                                + 2 * ((face->layoutWord >> 18) & 0x3F));
                if ((object->flags & 1) != 0) {
                    floatVertexOfs = 3 * firstVertex;
                    vertexBuffer = (float *)object->vertexBuffer;
                    depthYZ = (double)vertexBuffer[floatVertexOfs + 2] * worldMatrix->m[8]
                            + (double)vertexBuffer[floatVertexOfs + 1] * worldMatrix->m[7];
                    depthX = (double)worldMatrix->m[6] * vertexBuffer[floatVertexOfs];
                } else {
                    fixedVerts = (int16_t *)object->vertexBuffer;
                    fixedX = fixedVerts[4 * firstVertex];
                    fixedVertex = &fixedVerts[4 * firstVertex];
                    fildScratch = fixedX;
                    fixedYScaled = (double)fixedVertex[1];
                    fildScratch = fixedVertex[2];
                    depthYZ = (double)fildScratch * 0.00390625f * worldMatrix->m[8]
                            + fixedYScaled * 0.00390625f * worldMatrix->m[7];
                    depthX = (double)fixedX * 0.00390625f * worldMatrix->m[6];
                }
                /* ftol leaves a 64-bit result; only its low dword is kept. */
                sortBucket = (int)(int64_t)((depthYZ + depthX + worldMatrix->m[11])
                                            * 256.0f * 0.015625f);
                if (sortBucket >= 0) {
                    if (sortBucket >= 512) {
                        sortBucket = 511;
                    }
                } else {
                    sortBucket = 0;
                }
                if ((face->flags & 0x10) != 0 || (face->flags & 0x60) == 0x60) {
                    sortBucket |= 0x200;
                }
                transEntry = entryCursor++;
                transEntry->payload = face;
                if (hal_TransBucketTags_742D60[sortBucket] == hal_CurrentFrameTag_797E60) {
                    transEntry->next = (struct hal_bucket_entry *)(uintptr_t)
                                       hal_TransBucketEntries_741D60[sortBucket];
                } else {
                    transEntry->next = 0;
                    hal_TransBucketTags_742D60[sortBucket] = hal_CurrentFrameTag_797E60;
                }
                hal_TransBucketEntries_741D60[sortBucket] = (int)(uintptr_t)transEntry;
                goto LABEL_32;
            }
            hasSolidFaces = 1;
            materialSlot = face->materialIdx;
            if ((hal_Materials_79AE80[materialSlot].type & 1) != 0 && (faceFlags & 4) != 0) {
                if (!hal_RenderState_790818.alphaTestSupported
                    && hal_NeedsAlphaBlend_56B460(hal_Materials_79AE80[materialSlot].index))
                {
                    goto LABEL_9;
                }
                solidBucket = 2 * hal_Materials_79AE80[materialSlot].index + 2;
            } else {
                solidBucket = 0;
            }
            if ((face->flags & 0x10) != 0 || (face->flags & 0x60) == 0x60) {
                solidBucket |= 1u;
            }
            solidEntry = entryCursor++;
            solidEntry->payload = face;
            if (hal_SolidMaterialCache_747188[solidBucket] == hal_CurrentFrameTag_797E60) {
                solidEntry->next = hal_SolidBuckets_743180[solidBucket];
            } else {
                solidEntry->next = 0;
                hal_SolidMaterialCache_747188[solidBucket] = hal_CurrentFrameTag_797E60;
            }
            hal_SolidBuckets_743180[solidBucket] = solidEntry;
LABEL_32:
            chainFaceCount = ((struct hob_face_chain_node *)chainOrBucketCursor)->faceCount;
            /* Stride in dwords: bits 24..29 of the layout word. */
            face = (struct hob_face_header *)((char *)face
                                              + 4 * (HAL_HIBYTE(face->layoutWord) & 0x3F));
            ++faceIdxOrLastState;
        } while ((unsigned int)faceIdxOrLastState < chainFaceCount);
        chainNode = (struct hob_face_chain_node *)chainOrBucketCursor;
LABEL_34:
        chainNode = chainNode->next;
        chainOrBucketCursor = chainNode;
    } while (chainNode);

    if (!hasSolidFaces) {
LABEL_65:
        object->solidCmdList = 0;
        goto LABEL_66;
    }
    solidCmd = (struct hal_cmd_rendermode *)hal_AllocCommandBlock_569E70()->data;
    cmdPtr = solidCmd;
    hal_CommandBlockEnd_7ACE80 = (uintptr_t)solidCmd + 4095;
    object->solidCmdList = solidCmd;
    if (addToSolidList) {
        solidListNum = (unsigned int)hal_SolidListCount_743174;
        transformSlot = hal_TransformCursor_73D7C4;
        solidGroupIdx = (unsigned int)hal_SolidListCount_743174;
        hal_CommandGroups_73DD20[solidGroupIdx].commandList = (int)(uintptr_t)solidCmd;
        hal_CommandGroups_73DD20[solidGroupIdx].world = transformSlot;
        hal_CommandGroups_73DD20[solidGroupIdx].local = &transformSlot->local;
        hal_CommandGroups_73DD20[solidGroupIdx].object = object;
        hal_SolidListCount_743174 = (int)(solidListNum + 1);
        /* Tested after the increment; Ignore continues. */
        if (solidListNum + 1 >= 0x400) {
            _assert("hal_solidlist_num<MAX_SOLID_LISTS", "hal.c", 849);
        }
    }
    modeEnd = (char *)hal_EmitRenderMode_56A330(solidCmd, object->flags, view);
    cmdPtr = modeEnd;
    if ((uintptr_t)(modeEnd + 4) > hal_CommandBlockEnd_7ACE80) {
        *modeEnd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        modeEnd = hal_AllocCommandBlock_569E70()->data;
        cmdPtr = modeEnd;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(modeEnd + 4095);
    }
    ((struct hal_cmd_flag *)modeEnd)->header.id = HAL_CMD_LIGHTING_ENABLE;
    ((struct hal_cmd_flag *)cmdPtr)->value = (uint8_t)((object->flags & 0x100000) == 0);
    data = (char *)cmdPtr + 4;
    cmdPtr = data;
    if ((uintptr_t)(data + 20) > hal_CommandBlockEnd_7ACE80) {
        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        data = hal_AllocCommandBlock_569E70()->data;
        cmdPtr = data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
    }
    ((struct hal_cmd_vertex_set *)data)->header.id = HAL_CMD_VERTEX_BUFFERS;
    v32 = (char)(object->flags & 1);
    faceIdxOrLastState = -1;
    chainOrBucketCursor = hal_SolidBuckets_743180;
    ((struct hal_cmd_vertex_set *)cmdPtr)->isFloat = (uint8_t)v32;
    ((struct hal_cmd_vertex_set *)cmdPtr)->hasNormals = (uint8_t)((object->flags & 2) != 0);
    ((struct hal_cmd_vertex_set *)cmdPtr)->vertexBuffer = object->vertexBuffer;
    ((struct hal_cmd_vertex_set *)cmdPtr)->normalBuffer = object->normalBuffer;
    ((struct hal_cmd_vertex_set *)cmdPtr)->vertexCount = object->vertexCount;
    ((struct hal_cmd_vertex_set *)cmdPtr)->normalCount = object->normalCount;
    v33 = (char *)cmdPtr + 20;
    bucketIdx = 0;
    cmdPtr = (char *)cmdPtr + 20;
    do {
        if (hal_SolidMaterialCache_747188[bucketIdx] == hal_CurrentFrameTag_797E60) {
            v35 = (uintptr_t)(v33 + 4);
            bucketEntry = *(struct hal_bucket_entry **)chainOrBucketCursor;
            if ((bucketIdx & 1) != 0) {
                if (v35 > hal_CommandBlockEnd_7ACE80) {
                    *v33 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    v33 = hal_AllocCommandBlock_569E70()->data;
                    cmdPtr = v33;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v33 + 4095);
                }
                ((struct hal_cmd_flag *)v33)->header.id = HAL_CMD_MATERIAL_BATCH;
                ((struct hal_cmd_flag *)cmdPtr)->value = 1;
            } else {
                if (v35 > hal_CommandBlockEnd_7ACE80) {
                    *v33 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    v33 = hal_AllocCommandBlock_569E70()->data;
                    cmdPtr = v33;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v33 + 4095);
                }
                ((struct hal_cmd_flag *)v33)->header.id = HAL_CMD_MATERIAL_BATCH;
                ((struct hal_cmd_flag *)cmdPtr)->value = 0;
            }
            cmdPtr = (char *)cmdPtr + 4;
            materialIdx = ((struct hob_face_header *)bucketEntry->payload)->materialIdx;
            if (materialIdx != faceIdxOrLastState) {
                cmdPtr = hal_EmitMaterialCmd_56BEF0(cmdPtr, (uint16_t)materialIdx,
                                                    (int)object->flags,
                                                    (char)((bucketIdx & 0xFFFFFFFE) != 0 ? 0 : 4));
                faceIdxOrLastState = materialIdx;
            }
            geomFlags = (int)~((struct hob_face_header *)bucketEntry->payload)->flags;
            do {
                HAL_LOBYTE(geomFlags) = (uint8_t)hal_EmitGeometry_56A430(
                    &cmdPtr,
                    (unsigned int *)bucketEntry->payload,
                    object,
                    (char)geomFlags,
                    view);
                bucketEntry = bucketEntry->next;
            } while (bucketEntry);
            v33 = (char *)cmdPtr;
        }
        ++bucketIdx;
        chainOrBucketCursor = (struct hal_bucket_entry **)chainOrBucketCursor + 1;
        /* The original compares against hal_SolidMaterialCache_747188, which
         * follows this table in its image; the port's globals are not adjacent. */
    } while ((struct hal_bucket_entry **)chainOrBucketCursor
             < hal_SolidBuckets_743180 + 4098);
    if ((uintptr_t)(v33 + 4) > hal_CommandBlockEnd_7ACE80) {
        *v33 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        v33 = hal_AllocCommandBlock_569E70()->data;
        cmdPtr = v33;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v33 + 4095);
    }
    ((struct hal_cmd_flag *)v33)->header.id = HAL_CMD_CLEAR_SECONDARY_LIGHTS;
    v39 = (char *)cmdPtr + 4;
    cmdPtr = v39;
    if ((uintptr_t)(v39 + 4) > hal_CommandBlockEnd_7ACE80) {
        *v39 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        v39 = hal_AllocCommandBlock_569E70()->data;
        cmdPtr = v39;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v39 + 4095);
    }
    ((struct hal_cmd_flag *)v39)->header.id = HAL_CMD_LIGHTING_ENABLE;
    ((struct hal_cmd_flag *)cmdPtr)->value = 0;
    v40 = (char *)cmdPtr + 4;
    cmdPtr = v40;
    if ((uintptr_t)(v40 + 4) > hal_CommandBlockEnd_7ACE80) {
        *v40 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        v40 = hal_AllocCommandBlock_569E70()->data;
        cmdPtr = v40;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v40 + 4095);
    }
    *v40 = (char)HAL_CMD_END_OF_LIST;
    cmdPtr = (char *)cmdPtr + 4;

LABEL_66:
    if (hasTransFaces) {
        transBlock = hal_AllocCommandBlock_569E70();
        transCmd = (struct hal_cmd_rendermode *)transBlock->data;
        cmdPtr = transBlock->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&transBlock->data[4095];
        object->transCmdList = transBlock->data;
        if (addToSolidList) {
            /* ftol leaves a 64-bit result; only its low dword is kept. */
            objectDepth = (int)(int64_t)((double)savedWorldMatrix->m[11]
                                         * 256.0f * 0.001953125f);
            if (objectDepth >= 0) {
                if (objectDepth >= 64) {
                    objectDepth = 63;
                }
            } else {
                objectDepth = 0;
            }
            transListNum = hal_TransListCount_796654;
            transBucketSlot = objectDepth + 96 * hal_ViewportCount_73D7BC;
            transEntryIdx = hal_TransListCount_796654;
            prevHead = hal_TransBuckets_796660[transBucketSlot];
            newTransEntry = &hal_TransEntryPool_797E80[hal_TransListCount_796654];
            hal_TransBuckets_796660[transBucketSlot] = newTransEntry;
            transTransformSlot = hal_TransformCursor_73D7C4;
            newTransEntry->next = prevHead;
            hal_TransEntryPool_797E80[transEntryIdx].commandList = (int)(uintptr_t)transCmd;
            hal_TransEntryPool_797E80[transEntryIdx].world = transTransformSlot;
            hal_TransEntryPool_797E80[transEntryIdx].local = &transTransformSlot->local;
            hal_TransEntryPool_797E80[transEntryIdx].object = object;
            hal_TransEntryPool_797E80[transEntryIdx].noSolidPass = (uint8_t)(hasSolidFaces == 0);
            hal_TransListCount_796654 = transListNum + 1;
            /* Tested after the increment; Ignore continues. */
            if (transListNum + 1 >= 512) {
                _assert("hal_translist_num<MAX_TRANS_LISTS", "hal.c", 939);
            }
        }
        v50 = (char *)hal_EmitRenderMode_56A330(transCmd, object->flags, view);
        cmdPtr = v50;
        if ((uintptr_t)(v50 + 4) > hal_CommandBlockEnd_7ACE80) {
            *v50 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            v50 = hal_AllocCommandBlock_569E70()->data;
            cmdPtr = v50;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v50 + 4095);
        }
        ((struct hal_cmd_flag *)v50)->header.id = HAL_CMD_LIGHTING_ENABLE;
        ((struct hal_cmd_flag *)cmdPtr)->value = (uint8_t)((object->flags & 0x100000) == 0);
        v51 = (char *)cmdPtr + 4;
        cmdPtr = v51;
        if ((uintptr_t)(v51 + 20) > hal_CommandBlockEnd_7ACE80) {
            *v51 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            v51 = hal_AllocCommandBlock_569E70()->data;
            cmdPtr = v51;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v51 + 4095);
        }
        ((struct hal_cmd_vertex_set *)v51)->header.id = HAL_CMD_VERTEX_BUFFERS;
        sortIdx = 1023;
        transHeadCursor = &hal_TransBucketEntries_741D60[1023];
        ((struct hal_cmd_vertex_set *)cmdPtr)->isFloat = (uint8_t)(object->flags & 1);
        ((struct hal_cmd_vertex_set *)cmdPtr)->hasNormals = (uint8_t)((object->flags & 2) != 0);
        ((struct hal_cmd_vertex_set *)cmdPtr)->vertexBuffer = object->vertexBuffer;
        ((struct hal_cmd_vertex_set *)cmdPtr)->normalBuffer = object->normalBuffer;
        ((struct hal_cmd_vertex_set *)cmdPtr)->vertexCount = object->vertexCount;
        ((struct hal_cmd_vertex_set *)cmdPtr)->normalCount = object->normalCount;
        v52 = (char *)cmdPtr + 20;
        lastMaterial = -1;
        cmdPtr = (char *)cmdPtr + 20;
        do {
            if (hal_TransBucketTags_742D60[sortIdx] == hal_CurrentFrameTag_797E60) {
                transBucketEntry = (struct hal_bucket_entry *)(uintptr_t)*transHeadCursor;
                faceIdxOrLastState =
                    (int)~((struct hob_face_header *)transBucketEntry->payload)->flags;
                do {
                    transMaterialIdx =
                        ((struct hob_face_header *)transBucketEntry->payload)->materialIdx;
                    /* 0x08 and material on a material change, not per sort index. */
                    if (transMaterialIdx != lastMaterial) {
                        v56 = (uintptr_t)(v52 + 4);
                        if ((sortIdx & 0x200) != 0) {
                            if (v56 > hal_CommandBlockEnd_7ACE80) {
                                *v52 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                                v52 = hal_AllocCommandBlock_569E70()->data;
                                cmdPtr = v52;
                                hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v52 + 4095);
                            }
                            ((struct hal_cmd_flag *)v52)->header.id = HAL_CMD_MATERIAL_BATCH;
                            ((struct hal_cmd_flag *)cmdPtr)->value = 1;
                        } else {
                            if (v56 > hal_CommandBlockEnd_7ACE80) {
                                *v52 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                                v52 = hal_AllocCommandBlock_569E70()->data;
                                cmdPtr = v52;
                                hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v52 + 4095);
                            }
                            ((struct hal_cmd_flag *)v52)->header.id = HAL_CMD_MATERIAL_BATCH;
                            ((struct hal_cmd_flag *)cmdPtr)->value = 0;
                        }
                        cmdPtr = (char *)cmdPtr + 4;
                        lastMaterial = transMaterialIdx;
                        cmdPtr = hal_EmitTransMaterial_56BF40(
                            cmdPtr,
                            (uint16_t)transMaterialIdx,
                            (int)object->flags,
                            ~(uint8_t)((struct hob_face_header *)transBucketEntry->payload)->flags & 4);
                    }
                    lastGeomFlags = hal_EmitGeometry_56A430(&cmdPtr,
                                                            (unsigned int *)transBucketEntry->payload,
                                                            object,
                                                            (char)faceIdxOrLastState,
                                                            view);
                    transBucketEntry = transBucketEntry->next;
                    faceIdxOrLastState = (int)lastGeomFlags;
                    v52 = (char *)cmdPtr;
                } while (transBucketEntry);
            }
            bucketsDone = (int)(uintptr_t)(transHeadCursor - 1)
                        < (int)(uintptr_t)hal_TransBucketEntries_741D60;
            --sortIdx;
            --transHeadCursor;
        } while (!bucketsDone);
        if ((uintptr_t)(v52 + 4) > hal_CommandBlockEnd_7ACE80) {
            *v52 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            v52 = hal_AllocCommandBlock_569E70()->data;
            cmdPtr = v52;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v52 + 4095);
        }
        ((struct hal_cmd_flag *)v52)->header.id = HAL_CMD_CLEAR_SECONDARY_LIGHTS;
        v59 = (char *)cmdPtr + 4;
        cmdPtr = v59;
        if ((uintptr_t)(v59 + 4) > hal_CommandBlockEnd_7ACE80) {
            *v59 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            v59 = hal_AllocCommandBlock_569E70()->data;
            cmdPtr = v59;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v59 + 4095);
        }
        ((struct hal_cmd_flag *)v59)->header.id = HAL_CMD_LIGHTING_ENABLE;
        ((struct hal_cmd_flag *)cmdPtr)->value = 0;
        v60 = (char *)cmdPtr + 4;
        cmdPtr = v60;
        if ((uintptr_t)(v60 + 4) > hal_CommandBlockEnd_7ACE80) {
            *v60 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            v60 = hal_AllocCommandBlock_569E70()->data;
            cmdPtr = v60;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v60 + 4095);
        }
        *v60 = (char)HAL_CMD_END_OF_LIST;
        cmdPtr = (char *)cmdPtr + 4;
        hal_SetActiveBuffers_56A2C0();
        return 1;
    } else {
        object->transCmdList = 0;
        hal_SetActiveBuffers_56A2C0();
        return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  hal_BuildSpecialCommands_56C2F0                                    */
/* ------------------------------------------------------------------ */

char __fastcall hal_BuildSpecialCommands_56C2F0(struct math_matrix4x3 *worldMatrix,
                                                struct hal_object *object,
                                                struct hal_scene_view *view) {
    struct math_matrix4x3 *matrix;
    struct hal_bucket_entry *bucketPool;
    struct hal_sprite_node *sprite;
    struct hal_bucket_entry *linkCursor;
    int depthSlot;
    struct hal_bucket_entry *transLink;
    int solidKey;
    struct hal_bucket_entry *solidLink;
    struct hal_command_block *solidBlock;
    struct hal_cmd_rendermode *solidCmd;
    unsigned int groupIndex;
    unsigned int groupCount;
    char *solidBatchCmd;
    char *solidBackfaceCmd;
    int keyIter;
    char *solidCursor;
    struct hal_bucket_entry **solidBucketPtr;
    struct hal_sprite_node *headSprite;
    struct hal_cmd_vertex_set *solidQuadCursor;
    struct hal_command_block *transBlock;
    struct hal_cmd_rendermode *transCmd;
    int zSlab;
    struct hal_trans_entry **slabSlot;
    int transCountOld;
    struct hal_trans_entry *oldSlabHead;
    int transIndex;
    struct hal_trans_entry *transEntry;
    char *transBatchCmd;
    char *transBackfaceCmd;
    int *depthEntryPtr;
    void *transCursor;
    int lastMaterial;
    struct hal_bucket_entry *link;
    int materialIdx;
    char hasSolid;
    char hasTrans;
    int maxKey;
    int minKey;
    int minDepth;
    int maxDepth;
    int *depthEntrySaved;
    int depthIter;

    minKey = 0x7FFFFFFF;
    minDepth = 0x7FFFFFFF;
    matrix = worldMatrix;
    hasSolid = 0;
    hasTrans = 0;
    maxKey = (int)0x80000000;
    maxDepth = (int)0x80000000;
    bucketPool = (struct hal_bucket_entry *)hal_ResetBucketState_56BE90();
    sprite = (struct hal_sprite_node *)object->meshGroupList;
    linkCursor = bucketPool;
    if (!sprite) {
        goto LABEL_42;
    }
    while (1) {
        if ((sprite->flags & 0x100) != 0) {
            hasTrans = 1;
            /* ftol leaves a 64-bit result; only its low dword is kept. */
            depthSlot = (int)(int64_t)(((double)sprite->posZ * 0.00390625f * matrix->m[8]
                                        + (double)sprite->posY * 0.00390625f * matrix->m[7]
                                        + (double)sprite->posX * 0.00390625f * matrix->m[6]
                                        + matrix->m[11])
                                       * 256.0f * 0.015625f);
            if (depthSlot >= 0) {
                if (depthSlot >= 512) {
                    depthSlot = 511;
                }
            } else {
                depthSlot = 0;
            }
            if (minDepth > depthSlot) {
                minDepth = depthSlot;
            }
            if (maxDepth < depthSlot) {
                maxDepth = depthSlot;
            }
            transLink = linkCursor++;
            transLink->payload = sprite;
            if (hal_TransBucketTags_742D60[depthSlot] == hal_CurrentFrameTag_797E60) {
                transLink->next = (struct hal_bucket_entry *)(uintptr_t)
                                  hal_TransBucketEntries_741D60[depthSlot];
            } else {
                transLink->next = 0;
                hal_TransBucketTags_742D60[depthSlot] = hal_CurrentFrameTag_797E60;
            }
            hal_TransBucketEntries_741D60[depthSlot] = (int)(uintptr_t)transLink;
        } else {
            hasSolid = 1;
            solidKey = 2 * hal_Materials_79AE80[sprite->materialIdx].index + 2;
            if (minKey > solidKey) {
                minKey = 2 * hal_Materials_79AE80[sprite->materialIdx].index + 2;
            }
            if (maxKey < solidKey) {
                maxKey = 2 * hal_Materials_79AE80[sprite->materialIdx].index + 2;
            }
            solidLink = linkCursor++;
            solidLink->payload = sprite;
            if (hal_SolidMaterialCache_747188[solidKey] == hal_CurrentFrameTag_797E60) {
                solidLink->next = hal_SolidBuckets_743180[solidKey];
            } else {
                solidLink->next = 0;
                hal_SolidMaterialCache_747188[solidKey] = hal_CurrentFrameTag_797E60;
            }
            hal_SolidBuckets_743180[solidKey] = solidLink;
        }
        sprite = sprite->next;
        if (!sprite) {
            break;
        }
        matrix = worldMatrix;
    }
    if (!hasSolid) {
        matrix = worldMatrix;
LABEL_42:
        object->solidCmdList = 0;
        goto LABEL_43;
    }
    solidBlock = hal_AllocCommandBlock_569E70();
    solidCmd = (struct hal_cmd_rendermode *)solidBlock->data;
    hal_CommandBlockEnd_7ACE80 = (uintptr_t)&solidBlock->data[4095];
    object->solidCmdList = solidBlock->data;
    groupIndex = (unsigned int)hal_SolidListCount_743174;
    groupCount = (unsigned int)(hal_SolidListCount_743174 + 1);
    hal_CommandGroups_73DD20[groupIndex].commandList = (int)(uintptr_t)solidCmd;
    hal_CommandGroups_73DD20[groupIndex].world = 0;
    hal_CommandGroups_73DD20[groupIndex].local = 0;
    hal_CommandGroups_73DD20[groupIndex].object = object;
    hal_SolidListCount_743174 = (int)groupCount;
    if (groupCount >= 0x400) {
        _assert("hal_solidlist_num<MAX_SOLID_LISTS", "hal.c", 1378);
    }
    solidBatchCmd = (char *)hal_EmitRenderMode_56A330(solidCmd, object->flags, view);
    if ((uintptr_t)(solidBatchCmd + 4) > hal_CommandBlockEnd_7ACE80) {
        *solidBatchCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        solidBatchCmd = hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(solidBatchCmd + 4095);
    }
    ((struct hal_cmd_flag *)solidBatchCmd)->header.id = HAL_CMD_MATERIAL_BATCH;
    ((struct hal_cmd_flag *)solidBatchCmd)->value = 0;
    solidBackfaceCmd = solidBatchCmd + 4;
    if ((uintptr_t)(solidBackfaceCmd + 4) > hal_CommandBlockEnd_7ACE80) {
        *solidBackfaceCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        solidBackfaceCmd = hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(solidBackfaceCmd + 4095);
    }
    keyIter = minKey;
    ((struct hal_cmd_flag *)solidBackfaceCmd)->header.id = HAL_CMD_BACKFACE;
    ((struct hal_cmd_flag *)solidBackfaceCmd)->value = 0;
    solidCursor = solidBackfaceCmd + 4;
    if (minKey <= maxKey) {
        solidBucketPtr = &hal_SolidBuckets_743180[minKey];
        do {
            if (hal_SolidMaterialCache_747188[keyIter] == hal_CurrentFrameTag_797E60) {
                /* Only the chain head: other sprites with this key are dropped. */
                headSprite = (struct hal_sprite_node *)(*solidBucketPtr)->payload;
                solidQuadCursor = (struct hal_cmd_vertex_set *)hal_EmitMaterialCmd_56BEF0(
                    solidCursor,
                    headSprite->materialIdx,
                    (int)object->flags,
                    0);
                solidCursor = (char *)hal_EmitBillboardQuad_56C7E0(solidQuadCursor,
                                                                   headSprite, worldMatrix);
            }
            ++keyIter;
            ++solidBucketPtr;
        } while (keyIter <= maxKey);
    }
    if ((uintptr_t)(solidCursor + 4) > hal_CommandBlockEnd_7ACE80) {
        *solidCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        solidCursor = hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(solidCursor + 4095);
    }
    matrix = worldMatrix;
    *solidCursor = (char)HAL_CMD_END_OF_LIST;
LABEL_43:
    if (hasTrans) {
        transBlock = hal_AllocCommandBlock_569E70();
        transCmd = (struct hal_cmd_rendermode *)transBlock->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&transBlock->data[4095];
        object->transCmdList = transBlock->data;
        /* ftol leaves a 64-bit result; only its low dword is kept. */
        zSlab = (int)(int64_t)((double)matrix->m[11] * 256.0f * 0.001953125f);
        if (zSlab >= 0) {
            if (zSlab >= 64) {
                zSlab = 63;
            }
        } else {
            zSlab = 0;
        }
        slabSlot = &hal_TransBuckets_796660[96 * hal_ViewportCount_73D7BC] + zSlab;
        transCountOld = hal_TransListCount_796654;
        oldSlabHead = *slabSlot;
        transIndex = hal_TransListCount_796654;
        transEntry = &hal_TransEntryPool_797E80[hal_TransListCount_796654];
        *slabSlot = transEntry;
        transEntry->next = oldSlabHead;
        hal_TransEntryPool_797E80[transIndex].commandList = (int)(uintptr_t)transCmd;
        hal_TransEntryPool_797E80[transIndex].world = 0;
        hal_TransEntryPool_797E80[transIndex].local = 0;
        hal_TransEntryPool_797E80[transIndex].object = object;
        hal_TransEntryPool_797E80[transIndex].noSolidPass = (uint8_t)(hasSolid == 0);
        hal_TransListCount_796654 = transCountOld + 1;
        if (transCountOld + 1 >= 512) {
            _assert("hal_translist_num<MAX_TRANS_LISTS", "hal.c", 1421);
        }
        transBatchCmd = (char *)hal_EmitRenderMode_56A330(transCmd, object->flags, view);
        if ((uintptr_t)(transBatchCmd + 4) > hal_CommandBlockEnd_7ACE80) {
            *transBatchCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            transBatchCmd = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(transBatchCmd + 4095);
        }
        ((struct hal_cmd_flag *)transBatchCmd)->header.id = HAL_CMD_MATERIAL_BATCH;
        ((struct hal_cmd_flag *)transBatchCmd)->value = 0;
        transBackfaceCmd = transBatchCmd + 4;
        if ((uintptr_t)(transBackfaceCmd + 4) > hal_CommandBlockEnd_7ACE80) {
            *transBackfaceCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            transBackfaceCmd = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(transBackfaceCmd + 4095);
        }
        ((struct hal_cmd_flag *)transBackfaceCmd)->header.id = HAL_CMD_BACKFACE;
        ((struct hal_cmd_flag *)transBackfaceCmd)->value = 0;
        depthEntryPtr = &hal_TransBucketEntries_741D60[1023];
        transCursor = transBackfaceCmd + 4;
        lastMaterial = -1;
        depthIter = 1023;
        depthEntrySaved = &hal_TransBucketEntries_741D60[1023];
        do {
            if (hal_TransBucketTags_742D60[depthIter] == hal_CurrentFrameTag_797E60) {
                link = (struct hal_bucket_entry *)(uintptr_t)*depthEntryPtr;
                do {
                    materialIdx = ((struct hal_sprite_node *)link->payload)->materialIdx;
                    if ((uint16_t)materialIdx != lastMaterial) {
                        transCursor = hal_EmitTransMaterial_56BF40(transCursor,
                                                                   (uint16_t)materialIdx,
                                                                   (int)object->flags, 0);
                        lastMaterial = materialIdx;
                    }
                    transCursor = hal_EmitBillboardQuad_56C7E0(
                        (struct hal_cmd_vertex_set *)transCursor,
                        (struct hal_sprite_node *)link->payload,
                        worldMatrix);
                    link = link->next;
                } while (link);
                depthEntryPtr = depthEntrySaved;
            }
            --depthEntryPtr;
            --depthIter;
            depthEntrySaved = depthEntryPtr;
        } while ((int)(uintptr_t)depthEntryPtr >= (int)(uintptr_t)hal_TransBucketEntries_741D60);
        if ((uintptr_t)transCursor + 4 > hal_CommandBlockEnd_7ACE80) {
            *(char *)transCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            transCursor = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)transCursor + 4095;
        }
        *(char *)transCursor = (char)HAL_CMD_END_OF_LIST;
        return 1;
    } else {
        object->transCmdList = 0;
        return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  hal_BuildDeferredCommands_56CE40                                   */
/* ------------------------------------------------------------------ */

char __fastcall hal_BuildDeferredCommands_56CE40(struct math_matrix4x3 *worldMatrix,
                                                 struct hal_object *object,
                                                 struct hal_scene_view *view) {
    struct hal_object *obj;
    struct hal_command_block *block;
    struct hal_cmd_rendermode *cmd0;
    struct hal_transform_pair *transformSlot;
    unsigned int solidGroupIdx;
    unsigned int solidListNum;
    char *data;
    char *v10;
    struct hal_cmd_heightmap_data *tile;
    char *cmd;
    char hasUV;
    uint16_t materialIndex;
    struct hal_cmd_heightmap_data *tileCopyDst;
    uint16_t lastMaterial;

    (void)worldMatrix;

    obj = object;
    if (object->meshGroupList) {
        block = hal_AllocCommandBlock_569E70();
        cmd0 = (struct hal_cmd_rendermode *)block->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block->data[4095];
        obj->solidCmdList = block->data;
        transformSlot = hal_TransformCursor_73D7C4;
        solidGroupIdx = (unsigned int)hal_SolidListCount_743174;
        solidListNum = (unsigned int)(hal_SolidListCount_743174 + 1);
        hal_CommandGroups_73DD20[solidGroupIdx].commandList = (int)(uintptr_t)cmd0;
        hal_CommandGroups_73DD20[solidGroupIdx].world = transformSlot;
        hal_CommandGroups_73DD20[solidGroupIdx].local = 0;
        hal_CommandGroups_73DD20[solidGroupIdx].object = obj;
        hal_SolidListCount_743174 = (int)solidListNum;
        if (solidListNum >= 0x400) {
            _assert("hal_solidlist_num<MAX_SOLID_LISTS", "hal.c", 1491);
        }

        data = (char *)hal_EmitRenderMode_56A330(cmd0, obj->flags, view);
        if ((uintptr_t)(data + 4) > hal_CommandBlockEnd_7ACE80) {
            *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            data = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
        }
        ((struct hal_cmd_flag *)data)->header.id = HAL_CMD_MATERIAL_BATCH;
        ((struct hal_cmd_flag *)data)->value = 1;
        v10 = data + 4;
        if ((uintptr_t)(v10 + 4) > hal_CommandBlockEnd_7ACE80) {
            *v10 = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            v10 = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(v10 + 4095);
        }
        ((struct hal_cmd_flag *)v10)->header.id = HAL_CMD_BACKFACE;
        ((struct hal_cmd_flag *)v10)->value = 1;
        tile = (struct hal_cmd_heightmap_data *)obj->meshGroupList;
        cmd = v10 + 4;
        lastMaterial = 0xFFFF;
        if (tile) {
            hasUV = -1;
            do {
                materialIndex = tile->materialIndex;
                if (lastMaterial != materialIndex) {
                    hasUV = (char)(hal_Materials_79AE80[materialIndex].type & 1);
                    cmd = (char *)hal_EmitMaterialCmd_56BEF0(cmd, materialIndex,
                                                             (int)obj->flags,
                                                             hasUV != 0 ? 0 : 4);
                    lastMaterial = tile->materialIndex;
                }
                if ((uintptr_t)(cmd + 52) > hal_CommandBlockEnd_7ACE80) {
                    *cmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    cmd = hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmd + 4095);
                }
                tileCopyDst = &((struct hal_cmd_heightmap *)cmd)->data;
                ((struct hal_cmd_heightmap *)cmd)->header.id = HAL_CMD_HEIGHTMAP;
                ((struct hal_cmd_heightmap *)cmd)->hasUV = (uint8_t)hasUV;
                cmd += 52;
                memcpy(tileCopyDst, tile, sizeof(struct hal_cmd_heightmap_data));
                obj = object;
                ++hal_HeightmapTileCount_73D7B8;
                tile = (struct hal_cmd_heightmap_data *)tile->next;
            } while (tile);
        }
        if ((uintptr_t)(cmd + 4) > hal_CommandBlockEnd_7ACE80) {
            *cmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            cmd = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmd + 4095);
        }
        *cmd = (char)HAL_CMD_END_OF_LIST;
        obj->transCmdList = 0;
        return 1;
    } else {
        object->solidCmdList = 0;
        object->transCmdList = 0;
        return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  hal_BuildViewportCommands_56D110                                   */
/* ------------------------------------------------------------------ */

char __fastcall hal_BuildViewportCommands_56D110(struct hal_scene_view *view) {
    struct hal_command_block *firstBlock;
    int groupIndex;
    char *data;
    int groupSlot;
    struct hal_command_block *newBlock1;
    char *viewportCmd;
    struct hal_command_block *newBlock2;
    char *matrixCmd;
    struct hal_command_block *newBlock3;
    char *clipCmd;
    struct hal_command_block *newBlock4;
    int16_t clipLeft;
    int16_t clipTop;
    int16_t clipRight;
    int16_t clipBottom;
    int displayBottom;
    struct hal_light_node *lightSrc;
    char *lightCmd;
    struct hal_command_block *newBlock5;
    struct hal_command_block *newBlock6;
    int frameIdWrapped;
    float aspect;
    char traverseResult;
    struct hal_light_node *light;

    traverseResult = 1;
    hal_ClipLeft_743170  = (int16_t)(HAL_LOWORD(view->centerX)  - view->viewportWidth / 2);
    hal_ClipRight_743178 = (int16_t)(HAL_LOWORD(view->centerX)  + view->viewportWidth / 2 - 1);
    hal_ClipTop_74317A   = (int16_t)(hal_DisplayState_7907E0.backHeight
                                     + HAL_LOWORD(view->centerY) - view->viewportHeight / 2);
    hal_ClipBottom_74818C = (int16_t)(HAL_LOWORD(view->centerY) + view->viewportHeight / 2
                                      + hal_DisplayState_7907E0.backHeight - 1);

    firstBlock = hal_AllocCommandBlock_569E70();
    groupIndex = hal_SolidListCount_743174;
    data = firstBlock->data;
    groupSlot = hal_SolidListCount_743174;
    hal_CommandGroups_73DD20[groupSlot].commandList = (int)(uintptr_t)data;
    hal_CommandGroups_73DD20[groupSlot].world = 0;
    hal_CommandGroups_73DD20[groupSlot].local = 0;
    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
    hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].solidListStart = groupIndex;
    hal_SolidListCount_743174 = groupIndex + 1;

    if ((uintptr_t)(data + 4) > (uintptr_t)(data + 4095)) {
        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock1 = hal_AllocCommandBlock_569E70();
        data = newBlock1->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock1->data[4095];
    }
    ((struct hal_cmd_begin_group *)data)->id = HAL_CMD_FRAME_INIT;
    viewportCmd = data + 4;
    if ((uintptr_t)(viewportCmd + 20) > hal_CommandBlockEnd_7ACE80) {
        *viewportCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock2 = hal_AllocCommandBlock_569E70();
        viewportCmd = newBlock2->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock2->data[4095];
    }
    ((struct hal_cmd_viewport *)viewportCmd)->id = HAL_CMD_BILLBOARD_PARAMS;
    matrixCmd = viewportCmd + 20;
    ((struct hal_cmd_viewport *)viewportCmd)->centerX = (float)view->centerX;
    ((struct hal_cmd_viewport *)viewportCmd)->centerY =
        (float)(view->centerY + hal_DisplayState_7907E0.backHeight);
    ((struct hal_cmd_viewport *)viewportCmd)->width = (float)view->viewportWidth;
    ((struct hal_cmd_viewport *)viewportCmd)->height = (float)view->viewportHeight;

    aspect = (float)((double)hal_DisplayState_7907E0.totalHeight
                   / (double)hal_DisplayState_7907E0.width
                   * ((double)view->viewportWidth / (double)view->viewportHeight)
                   * (double)hal_DisplayState_7907E0.aspectRatio);
    math_BuildProjectionMatrix_568270(
        (struct math_matrix4x4 *)hal_TransformCursor_73D7C4,
        view->fov, aspect, view->nearClip, view->farClip);

    if ((uintptr_t)(matrixCmd + 8) > hal_CommandBlockEnd_7ACE80) {
        *matrixCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock3 = hal_AllocCommandBlock_569E70();
        matrixCmd = newBlock3->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock3->data[4095];
    }
    ((struct hal_cmd_transform *)matrixCmd)->header.id = HAL_CMD_SET_MATRIX;
    ((struct hal_cmd_transform *)matrixCmd)->matrix = hal_TransformCursor_73D7C4;
    clipCmd = matrixCmd + 8;
    /* The projection is a 64-byte matrix: 0x40, not one transform pair. */
    hal_TransformCursor_73D7C4 = (struct hal_transform_pair *)
                                 ((char *)hal_TransformCursor_73D7C4 + 64);

    if (hal_RenderState_790818.clearEnabled
        && (hal_RenderState_790818.clearDepthEnabled || hal_RenderState_790818.clearColorEnabled))
    {
        clipCmd = (char *)hal_EmitClearCommands_56DDA0(clipCmd,
                                                       (char)hal_RenderState_790818.clearColorEnabled,
                                                       (char)hal_RenderState_790818.clearDepthEnabled);
    }
    if (hal_NeedsBorderClear_6D0220) {
        hal_NeedsBorderClear_6D0220 = 0;
        clipCmd = (char *)hal_EmitBorderClearCommands_56DF80(clipCmd);
    }
    if ((uintptr_t)(clipCmd + 20) > hal_CommandBlockEnd_7ACE80) {
        *clipCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock4 = hal_AllocCommandBlock_569E70();
        clipCmd = newBlock4->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock4->data[4095];
    }
    ((struct hal_cmd_clip *)clipCmd)->header.id = HAL_CMD_CLIP_RECT;
    if (hal_ClipLeft_743170 >= 0) {
        clipLeft = hal_ClipLeft_743170;
    } else {
        clipLeft = 0;
    }
    ((struct hal_cmd_clip *)clipCmd)->left = (uint16_t)clipLeft;
    if (hal_ClipTop_74317A >= hal_DisplayState_7907E0.backHeight) {
        clipTop = hal_ClipTop_74317A;
    } else {
        clipTop = hal_DisplayState_7907E0.backHeight;
    }
    ((struct hal_cmd_clip *)clipCmd)->top = (uint16_t)clipTop;
    if (hal_ClipRight_743178 < hal_DisplayState_7907E0.width) {
        clipRight = hal_ClipRight_743178;
    } else {
        clipRight = (int16_t)(hal_DisplayState_7907E0.width - 1);
    }
    ((struct hal_cmd_clip *)clipCmd)->right = (uint16_t)clipRight;
    clipBottom = hal_ClipBottom_74818C;
    displayBottom = hal_DisplayState_7907E0.backHeight + hal_DisplayState_7907E0.height;
    if (hal_ClipBottom_74818C >= displayBottom) {
        clipBottom = (int16_t)(displayBottom - 1);
    }
    ((struct hal_cmd_clip *)clipCmd)->bottom = clipBottom;
    ((struct hal_cmd_clip *)clipCmd)->nearClip = view->nearClip;
    ((struct hal_cmd_clip *)clipCmd)->farClip = view->farClip;

    lightSrc = (struct hal_light_node *)view->lightList;
    lightCmd = clipCmd + 20;
    light = lightSrc;
    if (lightSrc) {
        while (1) {
            if ((uintptr_t)(lightCmd + 92) > hal_CommandBlockEnd_7ACE80) {
                *lightCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                newBlock5 = hal_AllocCommandBlock_569E70();
                lightCmd = newBlock5->data;
                hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock5->data[4095];
            }
            ((struct hal_cmd_light *)lightCmd)->header.id = HAL_CMD_LIGHT_NODE;
            ((struct hal_cmd_light *)lightCmd)->lightList = 1;
            memcpy(&((struct hal_cmd_light *)lightCmd)->data, lightSrc, 0x58u);
            lightCmd += 92;
            light = light->next;
            if (!light) {
                break;
            }
            lightSrc = light;
        }
    }
    if ((uintptr_t)(lightCmd + 4) > hal_CommandBlockEnd_7ACE80) {
        *lightCmd = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock6 = hal_AllocCommandBlock_569E70();
        lightCmd = newBlock6->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock6->data[4095];
    }
    *lightCmd = (char)HAL_CMD_END_OF_LIST;

    if (view->sceneRoot) {
        traverseResult = hal_TraverseSceneGraph_56D020(view->sceneRoot, &view->matrix, 0, view);
    }
    hal_ViewportInfos_73DC00[hal_ViewportCount_73D7BC].solidListEnd = hal_SolidListCount_743174;
    hal_BuildOverlayCommands_56D4B0(view->overlayPass0, view, 0);
    hal_BuildOverlayCommands_56D4B0(view->overlayPass1, view, 1);
    frameIdWrapped = (hal_CurrentFrameId_790814 == -1);
    ++hal_ViewportCount_73D7BC;
    ++hal_CurrentFrameId_790814;
    if (frameIdWrapped) {
        hal_CurrentFrameId_790814 = 1;
    }
    return traverseResult;
}
