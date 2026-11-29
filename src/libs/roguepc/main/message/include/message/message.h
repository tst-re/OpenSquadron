/**
 * @file message.h
 * @brief Inter-object messaging system: node pool, object pool, omem
 *        slot allocators, subscriptions, category iteration, and
 *        transform-following follower objects.
 *
 * Reimplementation of the binary's message.c module. The system owns a
 * 2048-slot node pool (group-linked doubly-linked lists), a 192-slot
 * message_object pool, two omem (object-memory) free-list allocators
 * (128-byte and 256-byte variable blocks), per-object subscriptions /
 * groups, category iteration, and follower objects that track a
 * target's transform.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "math/types.h"

/* Forward-declared incomplete types: message only stores / passes these
 * pointers, never dereferencing their internals. They become complete
 * when the object / aiSys modules are reimplemented. */
struct object_simple_instance;
struct object_instance_hdr;
struct aiSys_AiVars;

/* ------------------------------------------------------------------ */
/*  Enums                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Event codes dispatched to a message_object's callback.
 *
 * Plain ordinal codes, NOT bit flags. Dispatch compares the whole value:
 * message_PingTarget_46D80A passes it straight to message_object::callback,
 * and every callback switches on the bare value. No mask test exists anywhere
 * in the binary. Codes 0x0 and 0xD are unused; 0x1000 is the only value above
 * 0xF.
 */
enum message_event_type
{
    MSG_EVENT_INIT               = 0x1,
    MSG_EVENT_DESTROY            = 0x2,
    MSG_EVENT_TICK               = 0x3,
    MSG_EVENT_RENDER             = 0x4,
    MSG_EVENT_HIT                = 0x5,
    /** Hull collision: shove the receiver away from the sender. Payload is a
     *  uint16 sender message id (0xFFFF = none); receivers normalize
     *  (self.pos - senderPos) and feed it to aiMovement_RequestStrafeOffset.
     *  probeDroid instead enters its death state. */
    MSG_EVENT_COLLISION_SHOVE    = 0x6,
    /** Unreachable in this build: no call site pushes 0x7, yet 20 dispatchers
     *  carry a case for it that relays to ai_RelayEvent7AsHit_403C00 (which
     *  re-emits MSG_EVENT_HIT). Kept numeric -- the sender's intent cannot be
     *  recovered without a sender. */
    MSG_EVENT_7                  = 0x7,
    MSG_EVENT_INIT_FLOAT         = 0x8,
    /** Tagged command event: the payload byte at +0x18 selects the command
     *  (1 = path switch, 5 = speed change, 6/7 = AI pings, 8 = faction,
     *  0xA = debris flag). */
    MSG_EVENT_COMMAND            = 0x9,
    /** Post-spawn projectile parameter block. Payload word 0 is a sub-opcode:
     *  0 = bind lock-on target, 1/3 = damage scale + speed, 4 = miss timeout,
     *  5 = mark destroyed, 6 = splash radius. Consumed by
     *  wpnMissile_MissileHandler_4C6630 and weapons_BombHandler_4C56D3. */
    MSG_EVENT_PROJECTILE_COMMAND = 0xA,
    MSG_EVENT_QUERY_HP           = 0xB,
    MSG_EVENT_RESPAWN            = 0xC,
    /** Owner -> attached FX part: rebuild the part's world matrix from the
     *  owner's transform plus offset and, when the payload carries a render
     *  list head, frustum-cull and link the part into it. */
    MSG_EVENT_PART_DRAW          = 0xE,
    /** Attached FX part -> owner: the part expired. The owner matches the
     *  payload's sender id against its child slots, clears the slot to 0xFFFF
     *  and records the reported world position. Inverse of
     *  MSG_EVENT_PART_DRAW. */
    MSG_EVENT_PART_EXPIRED       = 0xF,
    /** Receiver-defined private opcode. Unlike the dense 0x1..0xF protocol
     *  codes, 0x1000 carries no engine-wide meaning: each object type defines
     *  its own contract for the payload.
     *    - tileLight_HandleMessage_4D40E1 takes a parameter block whose flag
     *      word selects which fields to apply (position + radius, colour ramp,
     *      table indices), and self-dispatches it from its own INIT case.
     *    - particle_HandleEmitterMessage_473545 writes its private
     *      particle_emitter_vars pointer back through the payload, i.e. uses
     *      the code as a vars getter.
     *  Do not give this a domain-specific name: it is only meaningful
     *  together with the receiver. */
    MSG_EVENT_PRIVATE            = 0x1000,
};

/**
 * @brief Per-object flag word; drives omem pool selection and the
 *        deferred-destroy mechanism.
 */
enum message_FlagWord
{
    MSG_OMEM_SMALL       = 0x1,
    MSG_OMEM_SKIP        = 0x4,
    MSG_DESTROY_DEFERRED = 0x8,
    MSG_NOT_TARGETABLE   = 0x10, /* set on death and by craft_EnterStuckState_412B6D: the object cannot be picked as a target */
    MSG_INIT_VIA_ARGS    = 0x20,
    MSG_FACTION_MASK     = 0xC0,
    MSG_NO_AUTO_TARGET   = 0x100,
    MSG_LASER_PHASE_MASK = 0x600,
};

/* ------------------------------------------------------------------ */
/*  Structs                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief One node in the message node pool. Doubly-linked via 16-bit
 *        indices into message_node_pool::nodes (0xFFFF = nil).
 */
struct message_node
{
    struct message_object *message;
    uint16_t nextIndex;
    uint16_t prevIndex;
};
_Static_assert(sizeof(struct message_node) == 8, "message_node must be 8 bytes");

/**
 * @brief A message-system object: callback, vars buffer, transform
 *        pointer, group memberships.
 *
 * Not packed -- the binary declares this outside the node/object/free
 * pool pack region.
 */
struct message_object
{
    int (__cdecl *callback)(struct message_object *, enum message_event_type, void *);
    void *vars;
    math_vec3 *positionPtr;
    struct object_simple_instance *target;
    struct aiSys_AiVars *aiVars;
    /* Binary stores flagWord as a 2-byte WORD at offset 0x14 (see
     * message_NewObject_46DB96 @0x46DC1E: `mov word ptr [edx+0x14], ax`).
     * The decompiler typed it as a 4-byte `enum message_FlagWord`, which over-sizes the
     * struct to 64 B; the real object stride is 0x3C = 60 B (pool malloc 0x2D00
     * / 192, `imul eax,eax,0x3C` in message_InitObjectPool_46D9C8). The extra
     * 4 B made &message_ObjectPool_64B238[i] overrun the pool -> garbage obj
     * -> AV in message_NewObject during heavy FX/debris spawning. */
    uint16_t flagWord;
    uint16_t Id;
    uint8_t omemSlotIdx;
    /** Sort key of every chain this object joins (descending: higher values
     *  are dispatched first and evicted last). Compared as a signed byte. */
    uint8_t priority;
    /** Dispatch nesting depth; non-zero while a callback of this object is
     *  running (destruction is deferred until it returns to zero). */
    uint8_t dispatchDepth;
    /** Number of valid entries in nodeIds. */
    uint8_t nodeCount;
    /** Pool nodes this object occupies (at most 16). */
    uint16_t nodeIds[16];
};
_Static_assert(sizeof(struct message_object) == 60, "message_object must be 60 bytes");

#pragma pack(push, 1)
/**
 * @brief The 2048-slot node pool. Packed (binary layout).
 */
struct message_node_pool
{
    struct message_node nodes[2048];
};
_Static_assert(sizeof(struct message_node_pool) == 16384, "message_node_pool must be 16384 bytes");

/**
 * @brief The 192-slot message_object pool. Packed (binary layout).
 */
struct message_object_pool
{
    struct message_object objects[192];
};
_Static_assert(sizeof(struct message_object_pool) == 11520, "message_object_pool must be 11520 bytes");

/**
 * @brief Free-list stack of message_object pointers. Packed (binary
 *        layout).
 */
struct message_free_objects
{
    struct message_object *items[192];
};
_Static_assert(sizeof(struct message_free_objects) == 768, "message_free_objects must be 768 bytes");
#pragma pack(pop)

/**
 * @brief Object-memory chunk: a 64-slot free stack plus 8192 bytes of
 *        variable-block storage (32x 256-B or 64x 128-B slots).
 */
struct message_omem
{
    char freeSlotTop;
    uint8_t freeSlotIds[64];
    uint8_t pad65[3];
    struct message_omem *prev;
    struct message_omem *next;
    uint8_t storage[8192];
};
_Static_assert(sizeof(struct message_omem) == 8268, "message_omem must be 8268 bytes");

/**
 * @brief INIT-event payload passed to a follower object's callback.
 */
struct message_follower_init
{
    uint16_t mode;
    uint16_t targetId;
    const math_pose *srcXform;
    const math_vec3 *localOffset;
    struct object_instance_hdr *target;
    int anchorIdx;
    uint16_t flags;
    uint16_t _pad22;
};
_Static_assert(sizeof(struct message_follower_init) == 24, "message_follower_init must be 24 bytes");

/**
 * @brief Follower object's vars-buffer overlay (128 B from the small
 *        omem pool). Holds the tracked world transform plus the
 *        relative / anchor / offset data driving each tick.
 */
struct message_follower_vars
{
    math_vec3 worldPos;
    math_vec3 worldAxisX;
    math_vec3 worldAxisY;
    math_vec3 velocity;
    math_matrix4x3 relativeXform;
    math_vec3 localOffset;
    uint16_t targetId;
    uint16_t subHandle;
    struct object_instance_hdr *targetObj;
    uint16_t anchorIdx;
    int16_t mode;
    uint16_t flags;
    uint16_t _pad122;
    int _pad124;
};
_Static_assert(sizeof(struct message_follower_vars) == 128, "message_follower_vars must be 128 bytes");

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

extern uint16_t                     message_NextNodeIndex_64B228;
extern struct message_free_objects *message_FreeObjects_64B22C;
extern struct message_omem         *message_OmemPool256_64B230;
extern struct message_node_pool    *message_NodePool_64B234;
extern struct message_object       *message_ObjectPool_64B238;
extern struct message_omem         *message_OmemPool128_64B23C;
extern int                          message_FreeObjectsTop_704CD0;
extern uint16_t                     message_GroupIds_7071A0[32];

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate the 32 message group ids into message_GroupIds_7071A0 (unowned nodes; allocator
 *        result not checked).
 */
void __cdecl message_InitGroupIds_466160(void);
/**
 * @brief Allocate and initialize the message-node pool (2048 slots).
 * @details Reserves slot 0 as the "everyone" group head and slot 1 as a secondary system sentinel.
 *          NextNodeIndex is set to 2 (first allocatable slot).
 *          Called once at engine startup. Asserts on allocation failure.
 *
 * Original: message.c
 */
void __cdecl message_InitNodePool_46D250(void);
/**
 * @brief Release the message-node pool back to gsys and NULL the global pointer.
 */
void __cdecl message_FreeNodePool_46D342(void);
/**
 * @brief Pop a free node from the pool, optionally register it with an owner message_object.
 * @param obj Optional owner. Pass NULL for an untracked node.
 * @return New node index, or 0xFFFF if the pool is exhausted.
 *
 * Original: message.c
 */
uint16_t __cdecl message_AllocNode_46D35C(struct message_object *obj);
/**
 * @brief Subscribe a message_object to a chain rooted at groupId, sorted by message->priority priority
 *        (head = highest).
 * @param groupId Chain head node index. Asserts on 0xFFFF.
 * @param message Subscriber object. May be NULL to insert a bare placeholder node.
 * @return New node index, or 0xFFFF on pool exhaustion / membership full.
 */
uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message);
/**
 * @brief Detach a node from its chain and return it to the free list, removing it from obj->nodeIds[].
 * @param nodeIndex Node to release.
 * @param obj Owner whose membership tracking is updated.
 */
void __cdecl message_RemoveFromGroup_46D679(uint16_t nodeIndex, struct message_object *obj);
/**
 * @brief Walk a subscriber chain and dispatch an event to every live member by invoking obj->callback.
 * @param msgId Chain-head node index.
 * @param eventType Caller-defined event code forwarded to callbacks.
 * @param data Caller-defined payload forwarded to callbacks.
 * @details For each node with a non-NULL message_object, increments dispatchDepth (recursion guard),
 *          calls obj->callback(obj, eventType, data), then decrements dispatchDepth. Iteration stops if
 *          a callback returns 0. Members flagged for deferred destroy skip the callback and are
 *          destroyed when dispatchDepth returns to zero. Iteration also ends when a callback
 *          restructures the chain around its own node (its prev link changed and the remembered next
 *          node no longer points back).
 */
void __cdecl message_PingTarget_46D80A(uint16_t msgId, enum message_event_type eventType, void *data);
/**
 * @brief Allocate and initialize the 192-slot message_object pool.
 * @details Called once at engine startup after InitNodePool. Asserts on alloc failure.
 *
 * Original: message.c
 */
void __cdecl message_InitObjectPool_46D9C8(void);
/**
 * @brief Tear down the message_object pool and both omem pools.
 */
void __cdecl message_FreeObjectPool_46DA88(void);
/**
 * @brief Force-destroy one non-busy message_object to free a slot when the FreeObjects stack is
 *        exhausted.
 * @details Walks the "everyone" group's chain backwards from its tail sentinel (nodes[1].prevIndex) and
 *          destroys the first object whose dispatchDepth is zero.
 *
 * Original: message.c
 */
void __cdecl message_ReclaimOneObject_46DB18(void);
/**
 * @brief Allocate + register a new message_object with given callback and dispatch an initial
 *        MSG_EVENT_INIT ping.
 * @param callback Per-object dispatch fn; (obj, eventType, data).
 * @param initData Buffer passed to the initial event-1 ping.
 * @param flagWordInit Flag word stored at obj->flagWord.
 * @param priority Priority tag stored at obj->priority.
 * @return New object's Id; asserts NEQ NODE_NIL.
 */
uint16_t __cdecl message_NewObject_46DB96(int (__cdecl *callback)(struct message_object *self, enum message_event_type eventType, void *data),
                                          void *initData, enum message_FlagWord flagWordInit, uint8_t priority);
/**
 * @brief Bind a vars buffer to a freshly-created message_object by popping a slot from one of the two
 *        omem slot pools.
 * @param message Target object; flagWord bits 0x01 + 0x04 drive pool selection.
 * @details No-op if message->flagWord has MSG_OMEM_SKIP set. Otherwise selects the 128-byte slot pool
 *          (when MSG_OMEM_SMALL is set) or the 256-byte slot pool (default), allocating a fresh omem
 *          chunk if the chosen pool is empty, and keeps the pool list sorted by freeSlotTop.
 *
 * Original: message.c
 */
void __cdecl message_BindOmem_46DCCB(struct message_object *message);
/**
 * @brief NewObject variant that fires an event-8 INIT ping with a float-array payload (instead of
 *        event-1 with void* payload).
 * @param callback Per-object dispatch fn (same shape as NewObject).
 * @param initData Caller-owned float buffer; forwarded as event-8.
 * @param flagWordInit Flag word stored at obj->flagWord.
 * @param priority Priority tag stored at obj->priority.
 * @return New object's Id; asserts NEQ NODE_NIL.
 */
uint16_t __cdecl message_NewObjectFloatInit_46DF1C(int (__cdecl *callback)(struct message_object *, enum message_event_type, void *),
                                                   void *initData, enum message_FlagWord flagWordInit, uint8_t priority);
/**
 * @brief Destroy a message_object: fire event-2 (DESTROY), release vars, unlink all group memberships,
 *        push back onto the FreeObjects stack.
 * @param msgId Object Id to destroy. No-op if the slot is empty.
 * @details If the object is mid-dispatch (dispatchDepth > 0), destruction is DEFERRED: sets flagWord |=
 *          MSG_DESTROY_DEFERRED (0x08) and returns; PingTarget completes destruction once dispatchDepth
 *          returns to zero.
 *
 * Original: message.c
 */
void __cdecl message_DestroyObject_46E051(uint16_t msgId);
/**
 * @brief Release a message_object's vars buffer back to its source (omem slot pool or gsys heap) and
 *        clear the pool-selection bits in flagWord.
 * @param obj Target object. Normally invoked via DestroyObject.
 *
 * Original: message.c
 */
void __cdecl message_FreeObjectVars_46E263(struct message_object *obj);
/**
 * @brief Look up a message_object by its id (direct node-pool deref).
 * @param id message_object id, conventionally in [0, MAX_MESSAGE_NODES).
 * @return The message_object pointer at that slot.
 */
struct message_object *__cdecl message_GetById_46E422(uint16_t id);
/**
 * @brief Resolve a message_object id to its pose pointer.
 * @param id Message id (caller-validated, in [0, 2048)).
 * @return Pointer to the entity's math_pose, or NULL if the slot is empty.
 */
math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_FirstByCategory_46E464(uint16_t category, uint16_t *iterState);
/**
 * @brief Advance the 3-word iter cursor and return the next live subscriber's id.
 * @param iterState 3-word cursor populated by FirstByCategory.
 * @return Next subscriber's Id, or 0xFFFF if the chain is exhausted.
 */
uint16_t __cdecl message_NextByCategory_46E537(uint16_t *iterState);
/**
 * @brief Begin iterating a node chain, returning the transform of the first live subscriber that has
 *        one.
 * @param category Chain-head node index. 0xFFFF returns NULL.
 * @param iterState Optional 3-word cursor (NULL for single-shot).
 * @return Transform of the first subscriber that has one, or NULL.
 */
math_pose *__cdecl message_FirstPoseByCategory_46E69A(uint16_t category, uint16_t *iterState);
/**
 * @brief Advance a cursor created by message_FirstPoseByCategory_46E69A and return the next
 *        subscriber's transform.
 * @param iterState 3-word cursor, updated in place.
 * @return Transform of the next subscriber that has one, or NULL when the chain is exhausted or was
 *         modified under the cursor.
 */
math_pose *__cdecl message_NextPoseByCategory_46E76F(uint16_t *iterState);
/**
 * @brief Create a private dispatch channel for sending events directly to targetId.
 * @param selfId Conventionally the caller's own Id; currently unused by the body.
 * @param targetId Target message_object to subscribe to the new channel.
 * @return New channel handle, or 0xFFFF on failure.
 */
uint16_t __cdecl message_Subscribe_46E8D2(uint16_t selfId, uint16_t targetId);
/**
 * @brief Walk a subscription chain, removing every member from its owner and returning every node back
 *        to the free list.
 * @param msgId Subscription handle (from Subscribe) or chain head whose nodes should all be released.
 */
void __cdecl message_ReleaseSubscription_46E945(uint16_t msgId);
/**
 * @brief Resolve a subscription handle to the id of the object it points at.
 * @param handle Subscription handle, or 0xFFFF.
 * @return The subscribed object's Id, or 0xFFFF if the handle is nil or its chain is empty.
 * @details A handle returned by message_Subscribe_46E8D2 heads a private chain that holds one node for
 *          the subscribed object. When that object has been destroyed its node is unlinked and the
 *          result is 0xFFFF, so callers use this as a liveness test for a stored subscription.
 */
uint16_t __cdecl message_GetSubscriptionTarget_46EACF(uint16_t handle);
/**
 * @brief Return nodes[nodeIndex].nextIndex, passing 0xFFFF through.
 * @param nodeIndex Node index, or 0xFFFF (nil).
 * @return The node's next link, or 0xFFFF when nodeIndex is nil. No call site exists in the binary.
 */
uint16_t __cdecl message_GetNextNodeIndex_46EB29(uint16_t nodeIndex);
/**
 * @brief Spawn a follower object that tracks target via a fixed offset in target's local frame
 *        (follower mode 2).
 * @param targetId The message_object to follow.
 * @param localOffset Offset in target's local frame; dereferenced at INIT time.
 * @return New follower's Id, or 0xFFFF on failure.
 */
uint16_t __cdecl message_AttachFollowerOffset_46EB57(uint16_t targetId, math_vec3 *localOffset);
/**
 * @brief Per-event dispatch callback for follower-object attachments spawned by AttachFollowerRelative
 *        / Anchor / Offset.
 * @param obj Follower object (vars overlay = message_follower_vars).
 * @param eventType 1 / 2 / 3 (INIT / DESTROY / TICK).
 * @param data INIT payload (message_follower_init); ignored for event 2; float *dt for event 3.
 * @return Always 1 (continue dispatch).
 */
int __cdecl message_FollowerCallback_46EBDD(struct message_object *obj, enum message_event_type eventType,
                                            struct message_follower_init *data);
/**
 * @brief Spawn a follower object that tracks target via a cached relative-transform (follower mode 0).
 * @param targetId The message_object to follow.
 * @param spawnPose Initial world-space pose; the relative-xform is derived from this at INIT time.
 * @return New follower's Id, or 0xFFFF on failure.
 */
uint16_t __cdecl message_AttachFollowerRelative_46F10C(uint16_t targetId, const math_pose *spawnPose);
/**
 * @brief Spawn a follower object that tracks target via a named anchor on the target's model (follower
 *        mode 1).
 * @param targetId The message_object to follow.
 * @param anchorName Anchor identifier looked up on the target's model.
 * @param localOffset Optional componentwise offset; NULL for anchor position only.
 * @return New follower's Id, or 0xFFFF on failure.
 */
uint16_t __cdecl message_AttachFollowerAnchor_46F18B(uint16_t targetId, char *anchorName, math_vec3 *localOffset);

#ifdef __cplusplus
}
#endif
