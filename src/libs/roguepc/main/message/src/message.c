/**
 * @file message.c
 * @brief Inter-object messaging system implementation.
 *
 * Faithful reimplementation of the binary's message.c module: node pool
 * (2048 nodes in group-linked doubly-linked lists), object pool (192
 * message_objects), two omem free-list allocators (128-B and 256-B
 * variable blocks), per-object subscriptions / groups, category
 * iteration, and follower objects that track a target's transform.
 */

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "message/message.h"


#include "gsys/log.h"
#include "gsys/memory.h"
#include "math/matrix.h"
#include "math/misc.h"
#include "math/vec.h"

/* object.lib is fully ported (src/libs/object/src/object_query.c); resolved
 * at the final EXE link. */
int __cdecl object_GetAnchorTransformEx_47213F(struct object_instance_hdr *instance,
                                               const char *name,
                                               int itemIdx,
                                               int *anchorIdxRef,
                                               math_vec3 *dst,
                                               math_matrix4x3 *outMatrix,
                                               int useCallerMatrix);

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

uint16_t                     message_NextNodeIndex_64B228;
struct message_free_objects *message_FreeObjects_64B22C;
struct message_omem         *message_OmemPool256_64B230;
struct message_node_pool    *message_NodePool_64B234;
struct message_object       *message_ObjectPool_64B238;
struct message_omem         *message_OmemPool128_64B23C;
int                          message_FreeObjectsTop_704CD0;

/* Source path embedded in the original's assertion messages; the original
 * _assert (0x59DCF0) is replaced by gsys_ReportFatalAssert, which survives
 * Release builds. */
#define MESSAGE_SRC_FILE_ "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\message.c"
#define MESSAGE_REQUIRE(cond, expr, line)                                     \
    do {                                                                      \
        if (!(cond))                                                          \
            gsys_ReportFatalAssert((expr), MESSAGE_SRC_FILE_, (line));        \
    } while (0)


/**
 * @brief 32-slot button-message handle table @ 0x7071A0.
 *
 * Binary initialiser: all 0xFFFF (no node allocated). Relocated here
 * from controller's pro-tem set.
 */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
uint16_t message_GroupIds_7071A0[32] = { 0 };

/* ------------------------------------------------------------------ */
/*  Implementation                                                     */
/* ------------------------------------------------------------------ */

void __cdecl message_InitGroupIds_466160(void)
{
    int group;

    for (group = 0; group < 32; ++group)
        message_GroupIds_7071A0[group] = message_AllocNode_46D35C(NULL);
}

void __cdecl message_InitNodePool_46D250(void)
{
    int i;

    message_NodePool_64B234 = gsys_Malloc_5846F0(0x4000u, 0);
    if (!message_NodePool_64B234)
        MESSAGE_REQUIRE(message_NodePool_64B234 != NULL, "nodes_pool != NULL", 100);
    for (i = 0; i < 2048; ++i)
    {
        message_NodePool_64B234->nodes[i].message = 0;
        message_NodePool_64B234->nodes[i].prevIndex = (uint16_t)(i - 1);
        message_NodePool_64B234->nodes[i].nextIndex = (uint16_t)(i + 1);
    }
    message_NodePool_64B234->nodes[0].prevIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[0].nextIndex = 1;
    message_NodePool_64B234->nodes[1].prevIndex = 0;
    message_NodePool_64B234->nodes[1].nextIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[1].nextIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[1].prevIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[2].prevIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[2047].nextIndex = (uint16_t)-1;
    message_NextNodeIndex_64B228 = 2;
}

void __cdecl message_FreeNodePool_46D342(void)
{
    gsys_free_584960(message_NodePool_64B234);
    message_NodePool_64B234 = 0;
}

uint16_t __cdecl message_AllocNode_46D35C(struct message_object *obj)
{
    uint16_t index;

    index = message_NextNodeIndex_64B228;
    if (message_NextNodeIndex_64B228 == 0xFFFF)
        return (uint16_t)-1;
    message_NextNodeIndex_64B228 = message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].nextIndex;
    if (message_NextNodeIndex_64B228 != 0xFFFF)
        message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].prevIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[index].prevIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[index].nextIndex = (uint16_t)-1;
    message_NodePool_64B234->nodes[index].message = 0;
    if (obj)
    {
        if (obj->nodeCount >= 0x10u)
            MESSAGE_REQUIRE(obj->nodeCount < 0x10u, "obj->num_groups_member < MAX_GROUPS_MEMBER", 153);
        obj->nodeIds[obj->nodeCount++] = index;
    }
    return index;
}

uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message)
{
    int8_t priority;
    uint16_t i;
    uint16_t index;
    uint16_t v6;

    if (message && message->nodeCount >= 0x10u)
        return (uint16_t)-1;
    if (message)
        priority = (int8_t)message->priority;
    else
        priority = 0;
    if (groupId == 0xFFFF)
        MESSAGE_REQUIRE(groupId != 0xFFFF, "group_id != NODE_NIL", 173);
    index = message_NextNodeIndex_64B228;
    if (message_NextNodeIndex_64B228 == 0xFFFF)
        return (uint16_t)-1;
    message_NextNodeIndex_64B228 = message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].nextIndex;
    if (message_NextNodeIndex_64B228 != 0xFFFF)
        message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].prevIndex = (uint16_t)-1;
    v6 = groupId;
    for (i = groupId; i != 0xFFFF; i = message_NodePool_64B234->nodes[i].nextIndex)
    {
        if (message_NodePool_64B234->nodes[i].message)
        {
            if ((int8_t)message_NodePool_64B234->nodes[i].message->priority <= priority)
                break;
            v6 = i;
        }
    }
    message_NodePool_64B234->nodes[index].nextIndex = message_NodePool_64B234->nodes[v6].nextIndex;
    if (message_NodePool_64B234->nodes[index].nextIndex != 0xFFFF)
        message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[index].nextIndex].prevIndex = index;
    message_NodePool_64B234->nodes[index].prevIndex = v6;
    message_NodePool_64B234->nodes[v6].nextIndex = index;
    message_NodePool_64B234->nodes[index].message = message;
    if (message)
        message->nodeIds[message->nodeCount++] = index;
    return index;
}

void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj)
{
    int i;

    for (i = obj->nodeCount - 1; i >= 0; --i)
    {
        if (obj->nodeIds[i] == nodeIndex)
        {
            --obj->nodeCount;
            while (i < obj->nodeCount)
            {
                obj->nodeIds[i] = obj->nodeIds[i + 1];
                ++i;
            }
            if (message_NodePool_64B234->nodes[nodeIndex].nextIndex != 0xFFFF)
                message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[nodeIndex].nextIndex].prevIndex = message_NodePool_64B234->nodes[nodeIndex].prevIndex;
            if (message_NodePool_64B234->nodes[nodeIndex].prevIndex != 0xFFFF)
                message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[nodeIndex].prevIndex].nextIndex = message_NodePool_64B234->nodes[nodeIndex].nextIndex;
            message_NodePool_64B234->nodes[nodeIndex].nextIndex = message_NextNodeIndex_64B228;
            if (message_NextNodeIndex_64B228 != 0xFFFF)
                message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].prevIndex = nodeIndex;
            message_NodePool_64B234->nodes[nodeIndex].prevIndex = (uint16_t)-1;
            message_NextNodeIndex_64B228 = nodeIndex;
            return;
        }
    }
}


void __cdecl message_PingTarget_46D80A(uint16_t msgId, enum message_event_type eventType, void *data)
{
    uint16_t prevIndex;
    struct message_object *message;
    uint16_t nextIndex;
    nextIndex = (uint16_t)-1;
    while (msgId != 0xFFFF)
    {
        if (message_NodePool_64B234->nodes[msgId].message)
        {
            message = message_NodePool_64B234->nodes[msgId].message;
            ++message->dispatchDepth;
            if ((message->flagWord & 8) != 0)
            {
                nextIndex = message_NodePool_64B234->nodes[msgId].nextIndex;
            }
            else
            {
                prevIndex = message_NodePool_64B234->nodes[msgId].prevIndex;
                nextIndex = message_NodePool_64B234->nodes[msgId].nextIndex;
                if (message->callback(message, eventType, data))
                {
                    if (message_NodePool_64B234->nodes[msgId].prevIndex == prevIndex)
                    {
                        nextIndex = message_NodePool_64B234->nodes[msgId].nextIndex;
                    }
                    else if (nextIndex != 0xFFFF && message_NodePool_64B234->nodes[nextIndex].prevIndex != prevIndex)
                    {
                        nextIndex = (uint16_t)-1;
                    }
                }
                else
                {
                    nextIndex = (uint16_t)-1;
                }
            }
            if (!--message->dispatchDepth && (message->flagWord & 8) != 0)
                message_DestroyObject_46E051(msgId);
        }
        else
        {
            nextIndex = message_NodePool_64B234->nodes[msgId].nextIndex;
        }
        msgId = nextIndex;
    }

}

void __cdecl message_InitObjectPool_46D9C8(void)
{
    int i;

    message_ObjectPool_64B238 = gsys_Malloc_5846F0(0x2D00u, 0);
    if (!message_ObjectPool_64B238)
        MESSAGE_REQUIRE(message_ObjectPool_64B238 != NULL, "obj_pool != NULL", 354);
    message_FreeObjects_64B22C = gsys_Malloc_5846F0(0x300u, 0);
    if (!message_FreeObjects_64B22C)
        MESSAGE_REQUIRE(message_FreeObjects_64B22C != NULL, "free_obj != NULL", 356);
    for (i = 0; i < 192; ++i)
        message_FreeObjects_64B22C->items[i] = &message_ObjectPool_64B238[i];
    message_FreeObjectsTop_704CD0 = 191;
    message_OmemPool256_64B230 = 0;
    message_OmemPool128_64B23C = 0;
}

void __cdecl message_FreeObjectPool_46DA88(void)
{
    struct message_omem *pool1;
    struct message_omem *pool2;

    while (message_FreeObjectsTop_704CD0 < 191)
        message_ReclaimOneObject_46DB18();
    while (1)
    {
        pool1 = message_OmemPool128_64B23C;
        if (!message_OmemPool128_64B23C)
            break;
        message_OmemPool128_64B23C = message_OmemPool128_64B23C->next;
        gsys_free_584960(pool1);
    }
    while (1)
    {
        pool2 = message_OmemPool256_64B230;
        if (!message_OmemPool256_64B230)
            break;
        message_OmemPool256_64B230 = message_OmemPool256_64B230->next;
        gsys_free_584960(pool2);
    }
    gsys_free_584960(message_FreeObjects_64B22C);
    gsys_free_584960(message_ObjectPool_64B238);
    message_FreeObjects_64B22C = 0;
    message_ObjectPool_64B238 = 0;
}

void __cdecl message_ReclaimOneObject_46DB18(void)
{
    uint16_t msgId;

    for (msgId = message_NodePool_64B234->nodes[1].prevIndex;
         msgId != 0xFFFF;
         msgId = message_NodePool_64B234->nodes[msgId].prevIndex)
    {
        if (message_NodePool_64B234->nodes[msgId].message && !message_NodePool_64B234->nodes[msgId].message->dispatchDepth)
        {
            message_DestroyObject_46E051(msgId);
            return;
        }
    }
}

uint16_t __cdecl message_NewObject_46DB96(
        int (__cdecl *callback)(struct message_object *self, enum message_event_type eventType, void *data),
        void *initData,
        enum message_FlagWord flagWordInit,
        uint8_t priority)
{
    struct message_object *obj;

    if (message_FreeObjectsTop_704CD0 < 0)
    {
        message_ReclaimOneObject_46DB18();
        if (message_FreeObjectsTop_704CD0 < 0)
            MESSAGE_REQUIRE(message_FreeObjectsTop_704CD0 >= 0, "next_free_obj >= 0", 622);
    }
    obj = message_FreeObjects_64B22C->items[message_FreeObjectsTop_704CD0--];
    obj->vars = 0;
    obj->positionPtr = 0;
    obj->target = 0;
    obj->callback = callback;
    obj->aiVars = 0;
    obj->flagWord = flagWordInit;
    obj->nodeCount = 0;
    obj->dispatchDepth = 0;
    obj->priority = priority;
    obj->Id = message_AllocNode_46D35C(obj);
    if (obj->Id == 0xFFFF)
        MESSAGE_REQUIRE(obj->Id != 0xFFFF, "obj->id != NODE_NIL", 639);
    message_NodePool_64B234->nodes[obj->Id].message = obj;
    message_AddToGroupSorted_46D459(0, obj);
    message_BindOmem_46DCCB(obj);
    message_PingTarget_46D80A(obj->Id, MSG_EVENT_INIT, initData);
    return obj->Id;
}

void __cdecl message_BindOmem_46DCCB(struct message_object *message)
{
    uint8_t *v1;
    struct message_omem **_omem;
    struct message_omem *omem;
    int i;

    if ((message->flagWord & 4) == 0)
    {
        if ((message->flagWord & 1) != 0)
            _omem = &message_OmemPool128_64B23C;
        else
            _omem = &message_OmemPool256_64B230;
        omem = *_omem;
        if (!*_omem)
        {
            omem = gsys_Malloc_5846F0(0x204Cu, 0);
            if (!omem)
                MESSAGE_REQUIRE(omem != NULL, "omem != NULL", 423);
            omem->prev = 0;
            omem->next = 0;
            for (i = 0; i < 64; ++i)
                omem->freeSlotIds[i] = (uint8_t)i;
            omem->freeSlotTop = (message->flagWord & 1) != 0 ? 63 : 31;
            *_omem = omem;
        }
        message->omemSlotIdx = omem->freeSlotIds[omem->freeSlotTop];
        if ((message->flagWord & 1) != 0)
            v1 = &omem->storage[128 * omem->freeSlotIds[omem->freeSlotTop]];
        else
            v1 = &omem->storage[256 * omem->freeSlotIds[omem->freeSlotTop]];
        --omem->freeSlotTop;
        message->vars = v1;
        if (omem->freeSlotTop >= 0)
        {
            if (omem->prev && omem->prev->freeSlotTop > omem->freeSlotTop)
            {
                if (omem->next)
                    omem->next->prev = omem->prev;
                omem->prev->next = omem->next;
                omem->next = omem->prev;
                if (omem->prev->prev)
                    omem->prev->prev->next = omem;
                else
                    *_omem = omem;
                omem->prev = omem->prev->prev;
                omem->next->prev = omem;
            }
        }
        else
        {
            if (omem->prev)
                omem->prev->next = omem->next;
            else
                *_omem = omem->next;
            if (omem->next)
                omem->next->prev = omem->prev;
            omem->prev = 0;
            omem->next = 0;
        }
    }
}

uint16_t __cdecl message_NewObjectFloatInit_46DF1C(
        int (__cdecl *callback)(struct message_object *, enum message_event_type, void *),
        void *initData,
        enum message_FlagWord flagWordInit,
        uint8_t priority)
{
    struct message_object *obj;

    if (message_FreeObjectsTop_704CD0 < 0)
    {
        message_ReclaimOneObject_46DB18();
        if (message_FreeObjectsTop_704CD0 < 0)
            MESSAGE_REQUIRE(message_FreeObjectsTop_704CD0 >= 0, "next_free_obj >= 0", 670);
    }
    obj = message_FreeObjects_64B22C->items[message_FreeObjectsTop_704CD0--];
    obj->vars = 0;
    obj->positionPtr = 0;
    obj->target = 0;
    obj->callback = callback;
    obj->aiVars = 0;
    obj->flagWord = flagWordInit;
    obj->nodeCount = 0;
    obj->dispatchDepth = 0;
    obj->priority = priority;
    obj->Id = message_AllocNode_46D35C(obj);
    if (obj->Id == 0xFFFF)
        MESSAGE_REQUIRE(obj->Id != 0xFFFF, "obj->id != NODE_NIL", 687);
    message_NodePool_64B234->nodes[obj->Id].message = obj;
    message_AddToGroupSorted_46D459(0, obj);
    message_BindOmem_46DCCB(obj);
    message_PingTarget_46D80A(obj->Id, MSG_EVENT_INIT_FLOAT, initData);
    return obj->Id;
}

void __cdecl message_DestroyObject_46E051(uint16_t msgId)
{
    struct message_object *obj;
    int i;

    obj = message_NodePool_64B234->nodes[msgId].message;
    if (obj)
    {
        if (obj->dispatchDepth)
        {
            obj->flagWord = (enum message_FlagWord)(obj->flagWord | 8);
        }
        else
        {
            obj->positionPtr = 0;
            ++obj->dispatchDepth;
            if (obj->callback)
                obj->callback(obj, MSG_EVENT_DESTROY, 0);
            --obj->dispatchDepth;
            message_FreeObjectVars_46E263(obj);
            for (i = obj->nodeCount - 1; i >= 0; --i)
            {
                if (message_NodePool_64B234->nodes[obj->nodeIds[i]].nextIndex != 0xFFFF)
                    message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[obj->nodeIds[i]].nextIndex].prevIndex = message_NodePool_64B234->nodes[obj->nodeIds[i]].prevIndex;
                if (message_NodePool_64B234->nodes[obj->nodeIds[i]].prevIndex != 0xFFFF)
                    message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[obj->nodeIds[i]].prevIndex].nextIndex = message_NodePool_64B234->nodes[obj->nodeIds[i]].nextIndex;
                message_NodePool_64B234->nodes[obj->nodeIds[i]].nextIndex = message_NextNodeIndex_64B228;
                if (message_NextNodeIndex_64B228 != 0xFFFF)
                    message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].prevIndex = obj->nodeIds[i];
                message_NodePool_64B234->nodes[obj->nodeIds[i]].prevIndex = (uint16_t)-1;
                message_NextNodeIndex_64B228 = obj->nodeIds[i];
            }
            message_FreeObjects_64B22C->items[++message_FreeObjectsTop_704CD0] = obj;
        }
    }
}

void __cdecl message_FreeObjectVars_46E263(struct message_object *obj)
{
    int v1;
    struct message_omem **v2;
    struct message_omem *v3;

    if ((obj->flagWord & 4) != 0)
    {
        if (obj->vars)
            gsys_free_584960(obj->vars);
    }
    else
    {
        if ((obj->flagWord & 1) != 0)
            v2 = &message_OmemPool128_64B23C;
        else
            v2 = &message_OmemPool256_64B230;
        if ((obj->flagWord & 1) != 0)
            v1 = (obj->omemSlotIdx << 7) + 76;
        else
            v1 = (obj->omemSlotIdx << 8) + 76;
        v3 = (struct message_omem *)((char *)obj->vars - v1);
        v3->freeSlotIds[++v3->freeSlotTop] = obj->omemSlotIdx;
        if (v3->next || v3->prev || v3->freeSlotTop)
        {
            if (v3->next && v3->next->freeSlotTop < v3->freeSlotTop)
            {
                if (v3->prev)
                    v3->prev->next = v3->next;
                else
                    *v2 = v3->next;
                v3->next->prev = v3->prev;
                if (v3->next->next)
                    v3->next->next->prev = v3;
                v3->prev = v3->next;
                v3->next = v3->prev->next;
                v3->prev->next = v3;
            }
        }
        else
        {
            v3->next = *v2;
            if (v3->next)
                v3->next->prev = v3;
            *v2 = v3;
        }
        obj->vars = 0;
        obj->flagWord = (enum message_FlagWord)(obj->flagWord & 0xFFFCu);
    }
}

struct message_object *__cdecl message_GetById_46E422(uint16_t id)
{
    return message_NodePool_64B234->nodes[id].message;
}

math_pose *__cdecl message_GetPositionById_46E438(uint16_t id)
{
    struct message_object *message;

    message = message_NodePool_64B234->nodes[id].message;
    if (message)
        return (math_pose *)message->positionPtr;
    else
        return 0;
}

/**
 * @brief Begin iterating a message-node chain; return the first live
 *        subscriber's id.
 *
 * @param category  Chain-head node index. 0xFFFF returns -1.
 * @param iterState Optional 3-word cursor (NULL for single-shot).
 * @return First subscriber's Id, or 0xFFFF if chain is empty.
 *
 * Original: message_FirstByCategory_46E464 (message.c)
 */
uint16_t __cdecl message_FirstByCategory_46E464(uint16_t category, uint16_t *iterState)
{
    while (1)
    {
        if (category == 0xFFFF)
            return (uint16_t)-1;
        if (message_NodePool_64B234->nodes[category].message)
            break;
        category = message_NodePool_64B234->nodes[category].nextIndex;
    }
    if (iterState)
    {
        *iterState = category;
        iterState[1] = message_NodePool_64B234->nodes[category].nextIndex;
        if (iterState[1] == 0xFFFF)
            iterState[2] = (uint16_t)-1;
        else
            iterState[2] = message_NodePool_64B234->nodes[iterState[1]].nextIndex;
    }
    return message_NodePool_64B234->nodes[category].message->Id;
}

uint16_t __cdecl message_NextByCategory_46E537(uint16_t *iterState)
{
    uint16_t nextIndex;

    nextIndex = iterState[1];
    if (nextIndex != message_NodePool_64B234->nodes[*iterState].nextIndex
        && (nextIndex == 0xFFFF
            || iterState[2] != message_NodePool_64B234->nodes[nextIndex].nextIndex
            || (iterState[2] != 0xFFFF && nextIndex != message_NodePool_64B234->nodes[iterState[2]].prevIndex)))
    {
        return (uint16_t)-1;
    }
    while (1)
    {
        if (nextIndex == 0xFFFF)
            return (uint16_t)-1;
        if (message_NodePool_64B234->nodes[nextIndex].message)
            break;
        nextIndex = message_NodePool_64B234->nodes[nextIndex].nextIndex;
    }
    *iterState = nextIndex;
    iterState[1] = message_NodePool_64B234->nodes[nextIndex].nextIndex;
    if (iterState[1] == 0xFFFF)
        iterState[2] = (uint16_t)-1;
    else
        iterState[2] = message_NodePool_64B234->nodes[iterState[1]].nextIndex;
    return message_NodePool_64B234->nodes[nextIndex].message->Id;
}

math_pose *__cdecl message_FirstPoseByCategory_46E69A(uint16_t category, uint16_t *iterState)
{
    struct message_object *message;

    while (1)
    {
        if (category == 0xFFFF)
            return 0;
        message = message_NodePool_64B234->nodes[category].message;
        if (message)
        {
            if (message->positionPtr)
                break;
        }
        category = message_NodePool_64B234->nodes[category].nextIndex;
    }
    if (iterState)
    {
        *iterState = category;
        iterState[1] = message_NodePool_64B234->nodes[category].nextIndex;
        if (iterState[1] == 0xFFFF)
            iterState[2] = (uint16_t)-1;
        else
            iterState[2] = message_NodePool_64B234->nodes[iterState[1]].nextIndex;
    }
    return (math_pose *)message->positionPtr;
}

math_pose *__cdecl message_NextPoseByCategory_46E76F(uint16_t *iterState)
{
    struct message_object *message;
    uint16_t nextIndex;

    nextIndex = iterState[1];
    if (nextIndex != message_NodePool_64B234->nodes[*iterState].nextIndex
        && (nextIndex == 0xFFFF
            || iterState[2] != message_NodePool_64B234->nodes[nextIndex].nextIndex
            || (iterState[2] != 0xFFFF && nextIndex != message_NodePool_64B234->nodes[iterState[2]].prevIndex)))
    {
        return 0;
    }
    while (1)
    {
        if (nextIndex == 0xFFFF)
            return 0;
        message = message_NodePool_64B234->nodes[nextIndex].message;
        if (message)
        {
            if (message->positionPtr)
                break;
        }
        nextIndex = message_NodePool_64B234->nodes[nextIndex].nextIndex;
    }
    *iterState = nextIndex;
    iterState[1] = message_NodePool_64B234->nodes[nextIndex].nextIndex;
    if (iterState[1] == 0xFFFF)
        iterState[2] = (uint16_t)-1;
    else
        iterState[2] = message_NodePool_64B234->nodes[iterState[1]].nextIndex;
    return (math_pose *)message->positionPtr;
}

uint16_t __cdecl message_Subscribe_46E8D2(uint16_t selfId, uint16_t targetId)
{
    uint16_t node;
    uint16_t groupId;

    (void)selfId;
    groupId = (uint16_t)-1;
    if (targetId != 0xFFFF)
    {
        if (message_NodePool_64B234->nodes[targetId].message)
        {
            node = message_AllocNode_46D35C(0);
            groupId = node;
            if (node != 0xFFFF)
                message_AddToGroupSorted_46D459(node, message_NodePool_64B234->nodes[targetId].message);
        }
    }
    return groupId;
}

void __cdecl message_ReleaseSubscription_46E945(uint16_t msgId)
{
    uint16_t nextIndex;

    while (msgId != 0xFFFF)
    {
        nextIndex = message_NodePool_64B234->nodes[msgId].nextIndex;
        if (message_NodePool_64B234->nodes[msgId].message)
        {
            message_RemoveFromGroup_46D679(msgId, message_NodePool_64B234->nodes[msgId].message);
        }
        else
        {
            if (message_NodePool_64B234->nodes[msgId].nextIndex != 0xFFFF)
                message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[msgId].nextIndex].prevIndex = message_NodePool_64B234->nodes[msgId].prevIndex;
            if (message_NodePool_64B234->nodes[msgId].prevIndex != 0xFFFF)
                message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[msgId].prevIndex].nextIndex = message_NodePool_64B234->nodes[msgId].nextIndex;
            message_NodePool_64B234->nodes[msgId].nextIndex = message_NextNodeIndex_64B228;
            if (message_NextNodeIndex_64B228 != 0xFFFF)
                message_NodePool_64B234->nodes[message_NextNodeIndex_64B228].prevIndex = msgId;
            message_NodePool_64B234->nodes[msgId].prevIndex = (uint16_t)-1;
            message_NextNodeIndex_64B228 = msgId;
        }
        msgId = nextIndex;
    }
}

uint16_t __cdecl message_GetSubscriptionTarget_46EACF(uint16_t handle)
{
    if (handle == 0xFFFF || message_NodePool_64B234->nodes[handle].nextIndex == 0xFFFF)
        return (uint16_t)-1;
    else
        return message_NodePool_64B234->nodes[message_NodePool_64B234->nodes[handle].nextIndex].message->Id;
}

uint16_t __cdecl message_GetNextNodeIndex_46EB29(uint16_t nodeIndex)
{
    if (nodeIndex == 0xFFFF)
        return (uint16_t)-1;
    else
        return message_NodePool_64B234->nodes[nodeIndex].nextIndex;
}

uint16_t __cdecl message_AttachFollowerOffset_46EB57(uint16_t targetId, math_vec3 *localOffset)
{
    struct message_object *v2;
    float a3;
    struct message_follower_init initData;
    uint16_t message;

    initData.mode = 2;
    initData.localOffset = localOffset;
    initData.targetId = targetId;
    initData.flags = 0;
    initData.srcXform = 0;
    v2 = message_GetById_46E422(targetId);
    message = message_NewObject_46DB96(message_FollowerCallback_46EBDD, &initData, MSG_OMEM_SMALL, v2->priority + 1);
    if (message != 0xFFFF)
    {
        a3 = 0.033333335f;
        message_PingTarget_46D80A(message, MSG_EVENT_TICK, &a3);
    }
    return message;
}

int __cdecl message_FollowerCallback_46EBDD(
        struct message_object *obj,
        enum message_event_type eventType,
        struct message_follower_init *data)
{
    uint16_t subHandle;
    math_vec3 *targetAux;
    int tickMode;
    int initMode;
    math_pose *targetXformTick0;
    math_pose *targetXformTick2;
    math_matrix4x3 worldMatrix;
    math_matrix4x3 targetMatrixTick;
    int anchorQueryArgs[2];
    math_pose *targetXformInit;
    math_matrix4x3 targetMatrix;
    math_pose relativePose;
    math_matrix4x3 invTargetMatrix;
    struct message_follower_init *initArgs;
    math_vec3 posDelta;
    struct message_follower_vars *vars;

    vars = obj->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            initArgs = data;
            if (data->srcXform)
                memcpy(vars, initArgs->srcXform, 0x30u);
            vars->velocity.z = 0.0f;
            vars->velocity.y = 0.0f;
            vars->velocity.x = 0.0f;
            obj->positionPtr = &vars->worldPos;
            obj->target = 0;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[31], obj);
            vars->flags = initArgs->flags;
            vars->mode = (int16_t)initArgs->mode;
            vars->targetObj = initArgs->target;
            vars->anchorIdx = (uint16_t)initArgs->anchorIdx;
            vars->targetId = initArgs->targetId;
            initMode = vars->mode;
            if (vars->mode)
            {
                if (initMode == 1)
                {
                    if ((vars->flags & 1) != 0)
                        vars->localOffset = *initArgs->localOffset;
                }
                else if (initMode == 2)
                {
                    targetXformInit = message_GetPositionById_46E438(initArgs->targetId);
                    memcpy(vars, targetXformInit, 0x30u);
                    vars->localOffset = *initArgs->localOffset;
                }
            }
            else
            {
                targetXformInit = message_GetPositionById_46E438(initArgs->targetId);
                math_BuildMatrix4x3FromPose_46F260(&targetMatrix, targetXformInit, 1.0f);
                memset(&targetMatrix.m[9], 0, 12);
                math_InvertMatrix4x3_568400(&invTargetMatrix, &targetMatrix);
                posDelta.x = vars->worldPos.x - targetXformInit->position.x;
                posDelta.y = vars->worldPos.y - targetXformInit->position.y;
                posDelta.z = vars->worldPos.z - targetXformInit->position.z;
                math_TransformPoint_568950(&invTargetMatrix, &posDelta, &relativePose.position);
                math_TransformPoint_568950(&invTargetMatrix, &vars->worldAxisX, &relativePose.axisX);
                math_TransformPoint_568950(&invTargetMatrix, &vars->worldAxisY, &relativePose.axisY);
                math_BuildMatrix4x3FromPose_46F260(&vars->relativeXform, &relativePose, 1.0f);
            }
            subHandle = message_Subscribe_46E8D2(obj->Id, vars->targetId);
            vars->subHandle = subHandle;
            break;
        case MSG_EVENT_DESTROY:
            if (vars->subHandle != 0xFFFF)
                message_ReleaseSubscription_46E945(vars->subHandle);
            break;
        case MSG_EVENT_TICK:
            anchorQueryArgs[1] = *(int *)&data->mode;
            if (vars->subHandle == 0xFFFF || message_GetSubscriptionTarget_46EACF(vars->subHandle) != vars->targetId)
            {
                message_DestroyObject_46E051(obj->Id);
                return 1;
            }
            tickMode = vars->mode;
            if (vars->mode)
            {
                if (tickMode == 1)
                {
                    anchorQueryArgs[0] = vars->anchorIdx;
                    object_GetAnchorTransformEx_47213F(vars->targetObj, 0, 0, anchorQueryArgs, &vars->worldPos, 0, 0);
                    if ((vars->flags & 1) != 0)
                    {
                        vars->worldPos.x = vars->worldAxisX.x * vars->localOffset.x + vars->worldPos.x;
                        vars->worldPos.y = vars->worldAxisX.y * vars->localOffset.y + vars->worldPos.y;
                        vars->worldPos.z = vars->worldAxisX.z * vars->localOffset.z + vars->worldPos.z;
                    }
                    targetAux = &message_GetPositionById_46E438(vars->targetId)->velocity;
                    vars->velocity = *targetAux;
                }
                else if (tickMode == 2)
                {
                    targetXformTick2 = message_GetPositionById_46E438(vars->targetId);
                    math_BuildMatrix4x3FromPose_46F260(&targetMatrixTick, targetXformTick2, 1.0f);
                    math_TransformPoint_568950(&targetMatrixTick, &vars->localOffset, &vars->worldPos);
                    vars->worldAxisX = targetXformTick2->axisX;
                    vars->worldAxisY = targetXformTick2->axisY;
                    vars->velocity = targetXformTick2->velocity;
                }
            }
            else
            {
                targetXformTick0 = message_GetPositionById_46E438(vars->targetId);
                math_BuildMatrix4x3FromPose_46F260(&targetMatrixTick, targetXformTick0, 1.0f);
                math_MultiplyMatrix4x3_5682E0(&targetMatrixTick, &vars->relativeXform, &worldMatrix);
                math_BuildPoseFromMatrix4x3_46F44C((math_pose *)vars, &worldMatrix);
                vars->velocity = targetXformTick0->velocity;
            }
            break;
        default:
            break;
    }
    return 1;
}

uint16_t __cdecl message_AttachFollowerRelative_46F10C(
        uint16_t targetId,
        const math_pose *spawnPose)
{
    struct message_object *v2;
    int a3;
    struct message_follower_init initData;
    uint16_t message;

    initData.mode = 0;
    initData.srcXform = spawnPose;
    initData.targetId = targetId;
    initData.flags = 0;
    v2 = message_GetById_46E422(targetId);
    message = message_NewObject_46DB96(message_FollowerCallback_46EBDD, &initData, MSG_OMEM_SMALL, v2->priority + 1);
    if (message != 0xFFFF)
    {
        a3 = 1023969417;
        message_PingTarget_46D80A(message, MSG_EVENT_TICK, &a3);
    }
    return message;
}

uint16_t __cdecl message_AttachFollowerAnchor_46F18B(
        uint16_t targetId,
        char *anchorName,
        math_vec3 *localOffset)
{
    float a3;
    struct message_follower_init initData;
    struct message_object *message;
    uint16_t a1[2];
    int anchorIdxRef;
    math_vec3 dst[4];

    /* The binary lays the local block out as a contiguous
     * message_follower_init: initData[0..1] = mode/targetId, then v6
     * (srcXform), v7 (localOffset), target, v9 (anchorIdx), v10 (flags)
     * occupy the adjacent stack slots that FollowerCallback reads back
     * as the init payload. Reproduced here as a typed struct. */
    message = message_GetById_46E422(targetId);
    object_GetAnchorTransformEx_47213F((struct object_instance_hdr *)message->target, anchorName, 0, &anchorIdxRef, dst, 0, 0);
    initData.mode = 1;
    initData.targetId = targetId;
    initData.target = (struct object_instance_hdr *)message->target;
    initData.anchorIdx = anchorIdxRef;
    initData.srcXform = (const math_pose *)dst;
    if (localOffset)
    {
        initData.flags = 1;
        initData.localOffset = localOffset;
    }
    else
    {
        initData.flags = 0;
    }
    a1[0] = message_NewObject_46DB96(message_FollowerCallback_46EBDD, &initData, MSG_OMEM_SMALL, message->priority + 1);
    if (a1[0] != 0xFFFF)
    {
        a3 = 0.033333335f;
        message_PingTarget_46D80A(a1[0], MSG_EVENT_TICK, &a3);
    }
    return a1[0];
}
