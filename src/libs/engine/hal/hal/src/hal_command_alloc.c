/**
 * @file hal_command_alloc.c
 * @brief Command block allocator, per-pass list linking, scene traversal and
 *        deferred chain release.
 *
 * Original source file: hal.c (0x569E70 .. 0x56E970 scatter).
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hal/command.h"
#include "hal/debug_font.h"
#include "internal/hal_command_internal.h"

/* ------------------------------------------------------------------ */
/*  Storage -- allocator-owned globals                                 */
/* ------------------------------------------------------------------ */

uintptr_t                        hal_CommandBlockEnd_7ACE80;
struct hal_command_block        *hal_VertexBuffers_743168[2];
struct hal_command_block        *hal_LastBlockCell_73D7D8;
struct hal_command_block       **hal_LastBlockCellPtr_743160;
struct hal_command_block       **hal_FirstBlockCellPtr_741D40;
void                            *hal_OldBlockLists_73D7E0[256];
int                              hal_OldBlockListCount_73D7C0;
void                            *hal_RenderCmdPtr_73D7C8;
void                            *hal_DrawListTail_73DBE0;

/* ------------------------------------------------------------------ */
/*  Pass linking                                                       */
/* ------------------------------------------------------------------ */

/** @brief Link the per-viewport command lists of one pass into the root chain. */
void __cdecl hal_EmitPassCommands_56E340(void) {
    char *cmdCursor;
    struct hal_viewport_info *vp;
    int overlayIdx;
    int *overlayCmd;
    unsigned int groupIdx;
    struct hal_command_group *group;
    char *groupCursor;
    int lowBucketsLeft;
    struct hal_trans_entry **lowBucket;
    struct hal_trans_entry *lowEntry;
    char *entryCursor;
    int overlayIdx1;
    int *overlayCmd1;
    struct hal_trans_entry **highBucket;
    int highBucketsLeft;
    struct hal_trans_entry *highEntry;
    int moreViewports;
    struct hal_trans_entry **vpBucketTop;
    unsigned int viewportIdx;

    cmdCursor = hal_AllocCommandBlock_569E70()->data;
    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
    if (hal_DrawListTail_73DBE0) {
        /* Jump over the 8 B reserved by the previous pass. */
        ((struct hal_cmd_call *)hal_DrawListTail_73DBE0)->header.id = HAL_CMD_JMP;
        ((struct hal_cmd_call *)hal_DrawListTail_73DBE0)->target = cmdCursor;
    } else {
        hal_RenderCmdPtr_73D7C8 = cmdCursor;
    }
    viewportIdx = 0;
    if (hal_ViewportCount_73D7BC) {
        vpBucketTop = &hal_TransBuckets_796660[95];
        vp = hal_ViewportInfos_73DC00;
        do {
            if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                cmdCursor = hal_AllocCommandBlock_569E70()->data;
                hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
            }
            ((struct hal_cmd_call *)cmdCursor)->header.id = HAL_CMD_CALL;
            ((struct hal_cmd_call *)cmdCursor)->target = (void *)(uintptr_t)
                hal_CommandGroups_73DD20[vp->solidListStart].commandList;
            cmdCursor += 8;
            overlayIdx = (uint16_t)vp->overlayPass0Start;
            if ((uint16_t)overlayIdx < (int)(uint16_t)vp->overlayPass0End) {
                overlayCmd = &hal_OverlayCommands_7481A0[overlayIdx];
                do {
                    if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                        *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        cmdCursor = hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                    }
                    ((struct hal_cmd_call *)cmdCursor)->header.id = HAL_CMD_CALL;
                    ((struct hal_cmd_call *)cmdCursor)->target = (void *)(uintptr_t)*overlayCmd;
                    cmdCursor += 8;
                    ++overlayIdx;
                    ++overlayCmd;
                } while (overlayIdx < (uint16_t)vp->overlayPass0End);
            }
            groupIdx = (unsigned int)vp->solidListStart + 1;
            if (groupIdx < (unsigned int)vp->solidListEnd) {
                group = &hal_CommandGroups_73DD20[groupIdx];
                do {
                    if (group->world) {
                        if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                            *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            cmdCursor = hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                        }
                        ((struct hal_cmd_transform *)cmdCursor)->header.id = HAL_CMD_MATRIX_MUL;
                        ((struct hal_cmd_transform *)cmdCursor)->matrix = group->world;
                    } else {
                        if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                            *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            cmdCursor = hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                        }
                        ((struct hal_cmd_transform *)cmdCursor)->header.id = HAL_CMD_MATRIX_MUL;
                        ((struct hal_cmd_transform *)cmdCursor)->matrix = &hal_IdentityMatrix_63B010;
                    }
                    groupCursor = cmdCursor + 8;
                    if (group->local) {
                        if ((uintptr_t)(groupCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                            *groupCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            groupCursor = hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(groupCursor + 4095);
                        }
                        ((struct hal_cmd_lightmatrix *)groupCursor)->header.id = HAL_CMD_SET_LIGHT_MATRIX;
                        ((struct hal_cmd_lightmatrix *)groupCursor)->matrix = group->local;
                        groupCursor = hal_EmitObjectLights_56E720(groupCursor + 8, group->object);
                    }
                    if ((uintptr_t)(groupCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                        *groupCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        groupCursor = hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(groupCursor + 4095);
                    }
                    ((struct hal_cmd_call *)groupCursor)->header.id = HAL_CMD_CALL;
                    ((struct hal_cmd_call *)groupCursor)->target = (void *)(uintptr_t)group->commandList;
                    cmdCursor = groupCursor + 8;
                    ++groupIdx;
                    ++group;
                } while (groupIdx < (unsigned int)vp->solidListEnd);
            }
            /* Buckets 63 down to 0: matrix + lights + list. */
            lowBucketsLeft = 64;
            lowBucket = vpBucketTop - 32;
            do {
                for (lowEntry = *lowBucket; lowEntry; cmdCursor = entryCursor + 8) {
                    if (lowEntry->world) {
                        if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                            *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            cmdCursor = hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                        }
                        ((struct hal_cmd_transform *)cmdCursor)->header.id = HAL_CMD_MATRIX_MUL;
                        ((struct hal_cmd_transform *)cmdCursor)->matrix = lowEntry->world;
                    } else {
                        if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                            *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            cmdCursor = hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                        }
                        ((struct hal_cmd_transform *)cmdCursor)->header.id = HAL_CMD_MATRIX_MUL;
                        ((struct hal_cmd_transform *)cmdCursor)->matrix = &hal_IdentityMatrix_63B010;
                    }
                    entryCursor = cmdCursor + 8;
                    if (lowEntry->local) {
                        if ((uintptr_t)(entryCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                            *entryCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            entryCursor = hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(entryCursor + 4095);
                        }
                        ((struct hal_cmd_lightmatrix *)entryCursor)->header.id = HAL_CMD_SET_LIGHT_MATRIX;
                        ((struct hal_cmd_lightmatrix *)entryCursor)->matrix = lowEntry->local;
                        entryCursor = hal_EmitObjectLights_56E720(entryCursor + 8, lowEntry->object);
                    }
                    if ((uintptr_t)(entryCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                        *entryCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        entryCursor = hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(entryCursor + 4095);
                    }
                    ((struct hal_cmd_call *)entryCursor)->header.id = HAL_CMD_CALL;
                    ((struct hal_cmd_call *)entryCursor)->target = (void *)(uintptr_t)lowEntry->commandList;
                    lowEntry = lowEntry->next;
                }
                --lowBucket;
                --lowBucketsLeft;
            } while (lowBucketsLeft);
            overlayIdx1 = (uint16_t)vp->overlayPass1Start;
            if ((uint16_t)overlayIdx1 < (int)(uint16_t)vp->overlayPass1End) {
                overlayCmd1 = &hal_OverlayCommands_7481A0[overlayIdx1];
                do {
                    if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                        *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        cmdCursor = hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                    }
                    ((struct hal_cmd_call *)cmdCursor)->header.id = HAL_CMD_CALL;
                    ((struct hal_cmd_call *)cmdCursor)->target = (void *)(uintptr_t)*overlayCmd1;
                    cmdCursor += 8;
                    ++overlayIdx1;
                    ++overlayCmd1;
                } while (overlayIdx1 < (uint16_t)vp->overlayPass1End);
            }
            /* Buckets 95 down to 64: list only. */
            highBucket = vpBucketTop;
            highBucketsLeft = 32;
            do {
                for (highEntry = *highBucket; highEntry; cmdCursor += 8) {
                    if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
                        *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        cmdCursor = hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
                    }
                    ((struct hal_cmd_call *)cmdCursor)->header.id = HAL_CMD_CALL;
                    ((struct hal_cmd_call *)cmdCursor)->target = (void *)(uintptr_t)highEntry->commandList;
                    highEntry = highEntry->next;
                }
                --highBucket;
                --highBucketsLeft;
            } while (highBucketsLeft);
            ++vp;
            moreViewports = (++viewportIdx < (unsigned int)hal_ViewportCount_73D7BC);
            vpBucketTop += 96;
        } while (moreViewports);
    }
    if ((uintptr_t)(cmdCursor + 8) > hal_CommandBlockEnd_7ACE80) {
        *cmdCursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        cmdCursor = hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cmdCursor + 4095);
    }
    /* No record here: 8 B stay reserved for the next pass or
     * hal_EndCommandList_56E780. */
    hal_DrawListTail_73DBE0 = cmdCursor;
}

/** @brief Copy an object's light list into opcode 0x50 records.
 *  Original: hal.c */
char *__fastcall hal_EmitObjectLights_56E720(char *cmdCursor, struct hal_object *object) {
    char *cursor;
    struct hal_light_node *light;
    struct hal_light_node *lightDst;

    cursor = cmdCursor;
    if ((object->flags & 4) != 0) {
        object = object->indirectObject;
    }
    for (light = (struct hal_light_node *)(uintptr_t)object->lightList; light; light = light->next) {
        if ((uintptr_t)(cursor + 92) > hal_CommandBlockEnd_7ACE80) {
            *cursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            cursor = hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cursor + 4095);
        }
        lightDst = &((struct hal_cmd_light *)cursor)->data;
        ((struct hal_cmd_light *)cursor)->header.id = HAL_CMD_LIGHT_NODE;
        ((struct hal_cmd_light *)cursor)->lightList = 0;
        cursor += 92;
        memcpy(lightDst, light, sizeof(struct hal_light_node));
    }
    return cursor;
}

/** @brief Queue an object's cached command blocks for deferred release and drop its cache flags (0x08,
 *  0x10). object->cachedBlocks is not nulled.
 *  Original: hal.c */
char __fastcall hal_UncacheObject_56E970(struct hal_object *object) {
    int listIndex;
    unsigned int flags;

    if ((unsigned int)hal_OldBlockListCount_73D7C0 >= 0x100) {
        _assert("hal_uncache_num<HAL_MAX_UNCACHE", "hal.c", 2598);
    }
    listIndex = hal_OldBlockListCount_73D7C0;
    hal_OldBlockLists_73D7E0[hal_OldBlockListCount_73D7C0] = object->cachedBlocks;
    hal_OldBlockListCount_73D7C0 = listIndex + 1;
    flags = object->flags;
    HAL_LOBYTE(flags) = (uint8_t)(flags & 0xE7);
    object->flags = flags;
    return 1;
}

/** @brief Walk one sibling chain of the scene graph and link its objects into the frame. */
char __fastcall hal_TraverseSceneGraph_56D020(struct hal_scene_node *node,
                                              struct math_matrix4x3 *parentMatrix,
                                              struct math_matrix4x3 *parentInverse,
                                              struct hal_scene_view *view) {
    char ok;
    struct math_matrix4x3 *p_localTransform;
    struct hal_object *object;
    char emitOk;
    struct hal_scene_node *firstChild;
    struct math_matrix4x3 inverse;
    struct math_matrix4x3 world;
    struct math_matrix4x3 nodeInverse;

    ok = 1;
    do {
        math_MultiplyMatrix4x3_5682E0(parentMatrix, &node->localTransform, &world);
        p_localTransform = &node->localTransform;
        if (parentInverse) {
            math_InvertMatrix4x3_568400(&nodeInverse, p_localTransform);
            math_MultiplyMatrix4x3_5682E0(&nodeInverse, parentInverse, &inverse);
        } else {
            math_InvertMatrix4x3_568400(&inverse, p_localTransform);
        }
        if (node->renderList) {
            memcpy(hal_TransformCursor_73D7C4, &world, 0x30u);
            memcpy(&hal_TransformCursor_73D7C4->local, &inverse,
                   sizeof(hal_TransformCursor_73D7C4->local));
            for (object = (struct hal_object *)node->renderList; object; ok = emitOk) {
                if (!ok) {
                    break;
                }
                emitOk = hal_EmitObjectCommands_56C020(&hal_TransformCursor_73D7C4->world,
                                                       &hal_TransformCursor_73D7C4->local,
                                                       object,
                                                       view);
                object = object->next;
            }
            ++hal_TransformCursor_73D7C4;
        }
        firstChild = node->firstChild;
        if (firstChild) {
            ok = hal_TraverseSceneGraph_56D020(firstChild, &world, &inverse, view);
        }
        node = node->nextSibling;
    } while (node && ok);
    return ok;
}

/* ------------------------------------------------------------------ */
/*  Allocator                                                          */
/* ------------------------------------------------------------------ */

struct hal_command_block *hal_AllocCommandBlock_569E70(void) {
    struct hal_command_block *result;
    struct hal_command_block *newBlock;
    struct hal_command_block *tail;

    result = (struct hal_command_block *)gsys_Malloc_5846F0(0x1008u, 0);
    newBlock = result;
    GSYS_REQUIRE(result != NULL,
                 "hal_AllocCommandBlock: command-block allocation failed");
    if (*hal_LastBlockCellPtr_743160) {
        (*hal_LastBlockCellPtr_743160)->next = result;
        tail = *hal_LastBlockCellPtr_743160;
        newBlock->next = 0;
        newBlock->prev = tail;
        result = newBlock;
    } else {
        result->next = 0;
        result->prev = 0;
        *hal_FirstBlockCellPtr_741D40 = result;
    }
    *hal_LastBlockCellPtr_743160 = newBlock;
    return result;
}

void __fastcall hal_FreeLinkedList_569EE0(void *head) {
    void *next;

    if (head) {
        do {
            next = *(void **)head;
            gsys_free_584960(head);
            head = next;
        } while (next);
    }
}

struct hal_command_block *__fastcall hal_CmdPtrToBlock_569F00(char *cmdPtr) {
    return (struct hal_command_block *)(cmdPtr - 8);
}

char __fastcall hal_ClearCacheRef_56E960(struct hal_object *self) {
    self->cacheFlags = 0;
    return 1;
}

char __cdecl hal_FlushPass_56E330(void) {
    hal_EmitPassCommands_56E340();
    hal_ClearFrameState_56A1C0();
    return 1;
}

char hal_EndCommandList_56E780(void) {
    char *cursor;

    hal_EmitPassCommands_56E340();
    cursor = (char *)hal_FlushDebugText_56F2D0(hal_DrawListTail_73DBE0);
    if ((uintptr_t)(cursor + 4) > hal_CommandBlockEnd_7ACE80) {
        *cursor = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        cursor = hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(cursor + 4095);
    }
    *cursor = (char)HAL_CMD_END_OF_LIST;
    return 1;
}

void __cdecl hal_FreeOldCommandBlocks_56E900(void) {
    unsigned int listCursor;
    void **listIdx;

    listCursor = 0;
    if (hal_OldBlockListCount_73D7C0) {
        listIdx = hal_OldBlockLists_73D7E0;
        do {
            hal_FreeLinkedList_569EE0(*listIdx);
            ++listCursor;
            ++listIdx;
        } while (listCursor < (unsigned int)hal_OldBlockListCount_73D7C0);
    }
}
