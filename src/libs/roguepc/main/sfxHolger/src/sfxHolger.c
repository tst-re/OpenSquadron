/**
 * @file sfxHolger.c
 * @brief FX trail-streak message handler + spawner, and the craft glow-anchor
 *        bind / free / tick / render animation system, plus module init.
 *
 * Original source file: sfx_holger.c (D:\Scoundrel\Code\RoguePC\src\main\).
 */

#include "internal/sfxHolger_internal.h"

//----- (0048003F) --------------------------------------------------------
int __cdecl sfxHolger_HandleTrailMsg_48003F(struct message_object *obj, enum message_event_type eventType, void *data)
{
    struct sfxHolger_trail_vars *vars;           // [ebp-60h]
    struct sfxHolger_init_args *initArgs;
    struct hal_scene_view **dataMsg;                // [ebp-b8h] (RENDER payload: camera at *dataMsg)
    math_pose *parentPose;                       // [ebp-6ch]
    struct hal_vertex_int16 *ringVtx;            // [ebp-68h]
    struct sfxHolger_TrailSegment *quad;         // [ebp-5ch]
    struct object_simple_instance *parentInst;
    struct hal_scene_node **listHead;
    int segCount;                                // [ebp-74h]
    int ringSlot;                                // [ebp-70h]
    float fadeOrStep;                            // [ebp-64h]
    float radius;                                // [ebp-140h]
    uint16_t watchHandle;                        // [ebp-c0h]
    uint16_t vtxSlots;                           // [ebp-b4h]
    uint16_t uvU;                                // [ebp-b4h]
    int16_t uvStep;                              // [ebp-ch]
    int ownerMsgId;
    int prevSlot;
    float lerpT;                                 // [ebp-4ch]
    math_matrix4x3 poseMatrix;                   // [ebp-b0h]
    math_vec3 anchorRel;                         // [ebp-80h]
    math_vec3 sideVec;                           // [ebp-58h]
    /* STACK-ALIASING / undersized OUT buffer: the binary keeps ONE contiguous
     * 36-byte anchor-frame block at [ebp-44h]..[ebp-20h] and passes its base
     * to object_GetAnchorTransformEx_47213F, which always writes
     * (position, axis1, axis2) = 3 x math_vec3 = 36 bytes. The later quad-strip
     * arithmetic reuses the same slots as scratch, exactly as the binary does. */
    math_vec3 anchorFrame[3];                    // [ebp-44h]
    struct hal_vertex_int16 prevEdgeA;           // [ebp-8h]
    struct hal_vertex_int16 prevEdgeB;           // [ebp-14h]
    struct trails_rgba *colorCursor;             // [ebp-48h]

    vars = obj->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
            initArgs = (struct sfxHolger_init_args *)data;
            vars = gsys_Malloc_5846F0(0x2C8u, 0);
            obj->vars = vars;
            if (!vars)
                gsys_ReportFatalAssert(VARS_NEQ_NULL_5FAD30, SFX_HOLGER_C_5FAD00, 662);
            if (initArgs->orphan)
                watchHandle = (uint16_t)-1;
            else
                watchHandle = message_Subscribe_46E8D2(0xFFFFu, initArgs->parentMsgId);
            vars->parentWatchHandle = watchHandle;
            if (!initArgs->orphan && vars->parentWatchHandle == 0xFFFF)
                gsys_ReportFatalAssert(TRAIL_NEW_MSG_MSG_PARENT_CANT_DIE_OR_VARS_WATCH_GROUP_NEQ_NODE_NIL_5FAD70,
                                       SFX_HOLGER_C_5FAD40, 667);
            vars->parentMsgId = initArgs->parentMsgId;
            memcpy(&vars->templateState, &sfxHolger_TrailPrototype_64BA68, 0x20Cu);
            /* Re-thread the copied prototype's four self-pointers to this
             * instance's own buffers. */
            vars->templateState.node.renderList = &vars->templateState.object;
            vars->templateState.object.meshGroupList = &vars->templateState.groupNext;
            vars->templateState.object.vertexBuffer = vars->ringVertices;
            vars->templateState.cmdList = vars->templateState.segmentRing;
            if (initArgs->color)
            {
                memcpy(&vars->color, initArgs->color, sizeof(vars->color));
            }
            else
            {
                vars->color.b = 0xFF;                /* no colour: white, alpha 0x80 */
                vars->color.g = 0xFF;
                vars->color.r = 0xFF;
                vars->color.a = 0x80;
            }
            segCount = 0;
            quad = vars->templateState.segmentRing;
            while (segCount < 7)
            {
                quad->vertexColor[0] = vars->color;
                quad->vertexColor[1] = vars->color;
                quad->vertexColor[2] = vars->color;
                quad->vertexColor[3] = vars->color;
                ++quad;
                ++segCount;
            }
            /* Three consecutive flag bytes at 0x08/0x09/0x0A. targetDeadFlag
             * must start 0 -- TICK reads it as the parent-dead gate and
             * gsys_Malloc does not zero-initialise. */
            vars->activeFlag = 0;
            vars->targetDeadFlag = 0;
            vars->pendingFadeOut = 0;
            if (initArgs->trackColor)
                vars->colorTrack = initArgs->color;
            else
                vars->colorTrack = NULL;
            vars->writeIdx = 0;
            vars->tailLen = 6;
            memcpy(&vars->halfWidth, &initArgs->halfWidth, sizeof(float));
            vars->anchorIdx = initArgs->anchorIdx;
            vars->anchorItemIdx = initArgs->anchorItemIdx;
            if (initArgs->anchorOffset)
                memcpy(&vars->anchorOffset, initArgs->anchorOffset, sizeof(math_vec3));
            vars->subFrameAccum = 0.0f;
            vars->subFrameStep = (float)(210.0 / (double)initArgs->segmentPeriod);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], obj);
            ++sfxHolger_LiveInstanceCount_64BC7C;
            return 1;

        case MSG_EVENT_DESTROY:
            message_ReleaseSubscription_46E945(vars->parentWatchHandle);
            --sfxHolger_LiveInstanceCount_64BC7C;
            return 1;

        case MSG_EVENT_TICK:
            if (vars->targetDeadFlag
                || (vars->parentWatchHandle != 0xFFFF
                    && message_GetSubscriptionTarget_46EACF(vars->parentWatchHandle) == 0xFFFF))
            {
                if (!--vars->tailLen)
                {
                    message_DestroyObject_46E051(obj->Id);
                    return 1;
                }
            }
            else
            {
                vars->activeFlag = 1;
                vars->subFrameAccum = (float)((double)vars->subFrameStep * *(float *)data + vars->subFrameAccum);
                if (vars->pendingFadeOut)
                {
                    fadeOrStep = (float)((double)vars->pendingFadeOut * 2.0 * *(float *)data);
                    quad = vars->templateState.segmentRing;
                    /* Destroys when !(alpha > fade), i.e. also on NaN. */
                    if (!((float)vars->templateState.segmentRing[0].vertexColor[0].a > fadeOrStep))
                    {
                        message_DestroyObject_46E051(obj->Id);
                        return 1;
                    }
                    segCount = 7;
                    while (segCount > 0)
                    {
                        /* The fade decays the four vertex ALPHA BYTES (segment
                         * offsets 0x27 / 0x2B / 0x2F / 0x33), not the V texture
                         * coordinates. The destroy gate above reads the very
                         * byte this loop decays, so the trail is destroyed once
                         * quad 0 alpha is used up. Truncation toward zero
                         * matches crt_lib_ftol_59E130; a negative result wraps
                         * because the binary stores AL. */
                        quad->vertexColor[0].a = (uint8_t)(int32_t)((double)quad->vertexColor[0].a - fadeOrStep);
                        quad->vertexColor[1].a = (uint8_t)(int32_t)((double)quad->vertexColor[1].a - fadeOrStep);
                        quad->vertexColor[2].a = (uint8_t)(int32_t)((double)quad->vertexColor[2].a - fadeOrStep);
                        quad->vertexColor[3].a = (uint8_t)(int32_t)((double)quad->vertexColor[3].a - fadeOrStep);
                        --segCount;
                        ++quad;
                    }
                }
            }
            return 1;

        case MSG_EVENT_RENDER:
            dataMsg = (struct hal_scene_view **)data;
            if (vars->activeFlag
                && (vars->parentWatchHandle == 0xFFFF
                    || message_GetSubscriptionTarget_46EACF(vars->parentWatchHandle) != 0xFFFF))
            {
                if (vars->parentWatchHandle == 0xFFFF)
                    parentPose = message_GetPositionById_46E438(vars->parentMsgId);
                else
                    parentPose = message_GetPositionById_46E438(message_GetSubscriptionTarget_46EACF(vars->parentWatchHandle));
                if (parentPose)
                {
                    if (!vars->writeIdx)
                    {
                        memcpy(&vars->lastOrigin, &parentPose->position, sizeof(math_vec3));
                        math_SetIdentityWithTranslation_5685B0(&vars->templateState.node.localTransform,
                                                               vars->lastOrigin.x, vars->lastOrigin.y,
                                                               vars->lastOrigin.z);
                    }
                    if (vars->anchorIdx < 0)
                    {
                        /* side vector = normalize(axisX x (worldAnchor - cameraPos)), flipped so x <= 0 */
                        math_BuildMatrix4x3FromPose_46F260(&poseMatrix, parentPose, 1.0f);
                        math_TransformPoint_568950(&poseMatrix, &vars->anchorOffset, &anchorRel);
                        sideVec.x = anchorRel.x - viewport_States_705000[0].activeCamera->matrix.m[9];
                        sideVec.y = anchorRel.y - viewport_States_705000[0].activeCamera->matrix.m[10];
                        sideVec.z = anchorRel.z - viewport_States_705000[0].activeCamera->matrix.m[11];
                        math_Vec3Cross_568B20(&sideVec, &parentPose->axisX, &sideVec);
                        math_Vec3Normalize_568A80(&sideVec);
                        if (sideVec.x > 0.0f)
                        {
                            sideVec.x = -sideVec.x;
                            sideVec.y = -sideVec.y;
                            sideVec.z = -sideVec.z;
                        }
                    }
                    else
                    {
                        if (vars->parentWatchHandle == 0xFFFF)
                            parentInst = message_GetById_46E422(vars->parentMsgId)->target;
                        else
                            parentInst = message_GetById_46E422(
                                             message_GetSubscriptionTarget_46EACF(vars->parentWatchHandle))->target;
                        object_GetAnchorTransformEx_47213F(&parentInst->header, 0, vars->anchorItemIdx,
                                                           &vars->anchorIdx, anchorFrame, 0, 0);
                        /* side vector = axis1 x axis2 (not normalised, no flip) */
                        math_Vec3Cross_568B20(&sideVec, &anchorFrame[1], &anchorFrame[2]);
                        anchorRel = anchorFrame[0];
                    }
                    /* anchorRel = anchor - lastOrigin; the x87 keeps the unrounded
                     * difference for the squared-length sum (dx_ext * dx_float). */
                    {
                        double dx = (double)anchorRel.x - vars->lastOrigin.x;
                        double dy;
                        double dz;
                        double distSq;

                        anchorRel.x = (float)dx;
                        dy = (double)anchorRel.y - vars->lastOrigin.y;
                        anchorRel.y = (float)dy;
                        distSq = dx * anchorRel.x + dy * anchorRel.y;
                        dz = (double)anchorRel.z - vars->lastOrigin.z;
                        anchorRel.z = (float)dz;
                        if (distSq + dz * anchorRel.z > 4096.0)
                        {
                            /* Rebase: shift lastOrigin to the parent position and move
                             * every ring vertex by -(delta * 256). */
                            ringVtx = vars->ringVertices;
                            anchorFrame[0].x = (float)(((double)parentPose->position.x - vars->lastOrigin.x) * 256.0);
                            anchorFrame[0].y = (float)(((double)parentPose->position.y - vars->lastOrigin.y) * 256.0);
                            anchorFrame[0].z = (float)(((double)parentPose->position.z - vars->lastOrigin.z) * 256.0);
                            anchorRel.x = (float)((double)anchorRel.x - ((double)parentPose->position.x - vars->lastOrigin.x));
                            anchorRel.y = (float)((double)anchorRel.y - ((double)parentPose->position.y - vars->lastOrigin.y));
                            anchorRel.z = (float)((double)anchorRel.z - ((double)parentPose->position.z - vars->lastOrigin.z));
                            memcpy(&vars->lastOrigin, &parentPose->position, sizeof(math_vec3));
                            math_SetIdentityWithTranslation_5685B0(&vars->templateState.node.localTransform,
                                                                   vars->lastOrigin.x, vars->lastOrigin.y,
                                                                   vars->lastOrigin.z);
                            ringSlot = 16;               /* 16-vertex loop counter */
                            while (ringSlot > 0)
                            {
                                ringVtx->x = (int16_t)(int32_t)((double)ringVtx->x - anchorFrame[0].x);
                                ringVtx->y = (int16_t)(int32_t)((double)ringVtx->y - anchorFrame[0].y);
                                ringVtx->z = (int16_t)(int32_t)((double)ringVtx->z - anchorFrame[0].z);
                                --ringSlot;
                                ++ringVtx;
                            }
                        }
                    }
                    /* The unit side vector is scaled by halfWidth (vars+0x10), NOT by
                     * subFrameStep (vars+0x18, the temporal accumulation rate). */
                    sideVec.x = sideVec.x * vars->halfWidth;
                    sideVec.y = sideVec.y * vars->halfWidth;
                    sideVec.z = sideVec.z * vars->halfWidth;
                    if (vars->writeIdx)
                    {
                        if (vars->subFrameAccum > 1.0f)
                        {
                            /* Previous ring slot (writeIdx-1)%8 as two int16 vertices. */
                            prevSlot = (vars->writeIdx - 1) % 8;
                            prevEdgeA = vars->ringVertices[2 * prevSlot];
                            prevEdgeB = vars->ringVertices[2 * prevSlot + 1];
                            /* anchorFrame[1], [2] reused as scratch: per-edge delta from the previous slot. */
                            anchorFrame[1].x = (float)(((double)anchorRel.x - sideVec.x) * 256.0 - prevEdgeA.x);
                            anchorFrame[1].y = (float)(((double)anchorRel.y - sideVec.y) * 256.0 - prevEdgeA.y);
                            anchorFrame[1].z = (float)(((double)anchorRel.z - sideVec.z) * 256.0 - prevEdgeA.z);
                            anchorFrame[2].x = (float)(((double)anchorRel.x + sideVec.x) * 256.0 - prevEdgeB.x);
                            anchorFrame[2].y = (float)(((double)anchorRel.y + sideVec.y) * 256.0 - prevEdgeB.y);
                            anchorFrame[2].z = (float)(((double)anchorRel.z + sideVec.z) * 256.0 - prevEdgeB.z);
                            /* fadeOrStep is the sub-frame step counter i here. */
                            for (fadeOrStep = 1.0f; (double)vars->subFrameAccum - fadeOrStep > 0.0; fadeOrStep = fadeOrStep + 1.0f)
                            {
                                lerpT = (float)((double)fadeOrStep / vars->subFrameAccum);
                                ringVtx = &vars->ringVertices[2 * (abs32(vars->writeIdx) & 7)];
                                ringVtx[0].x = (int16_t)(int32_t)((double)prevEdgeA.x + (double)anchorFrame[1].x * lerpT);
                                ringVtx[0].y = (int16_t)(int32_t)((double)prevEdgeA.y + (double)anchorFrame[1].y * lerpT);
                                ringVtx[0].z = (int16_t)(int32_t)((double)prevEdgeA.z + (double)anchorFrame[1].z * lerpT);
                                ringVtx[1].x = (int16_t)(int32_t)((double)prevEdgeB.x + (double)anchorFrame[2].x * lerpT);
                                ringVtx[1].y = (int16_t)(int32_t)((double)prevEdgeB.y + (double)anchorFrame[2].y * lerpT);
                                ringVtx[1].z = (int16_t)(int32_t)((double)prevEdgeB.z + (double)anchorFrame[2].z * lerpT);
                                ++vars->writeIdx;
                            }
                            vars->subFrameAccum = (float)((double)vars->subFrameAccum - ((double)fadeOrStep - 1.0));
                        }
                    }
                    else
                    {
                        /* First sample writes slot 0 directly and resets the accumulator. */
                        ringVtx = vars->ringVertices;
                        ringVtx[0].x = (int16_t)(int32_t)(((double)anchorRel.x - sideVec.x) * 256.0);
                        ringVtx[0].y = (int16_t)(int32_t)(((double)anchorRel.y - sideVec.y) * 256.0);
                        ringVtx[0].z = (int16_t)(int32_t)(((double)anchorRel.z - sideVec.z) * 256.0);
                        ringVtx[1].x = (int16_t)(int32_t)(((double)anchorRel.x + sideVec.x) * 256.0);
                        ringVtx[1].y = (int16_t)(int32_t)(((double)anchorRel.y + sideVec.y) * 256.0);
                        ringVtx[1].z = (int16_t)(int32_t)(((double)anchorRel.z + sideVec.z) * 256.0);
                        vars->subFrameAccum = 0.0f;
                        ++vars->writeIdx;
                    }
                    if (vars->subFrameAccum > 0.0f)
                    {
                        /* Fractional remainder: provisional head slot at writeIdx % 8 (not counted in writeIdx). */
                        ringVtx = &vars->ringVertices[2 * (abs32(vars->writeIdx) & 7)];
                        ringVtx[0].x = (int16_t)(int32_t)(((double)anchorRel.x - sideVec.x) * 256.0);
                        ringVtx[0].y = (int16_t)(int32_t)(((double)anchorRel.y - sideVec.y) * 256.0);
                        ringVtx[0].z = (int16_t)(int32_t)(((double)anchorRel.z - sideVec.z) * 256.0);
                        ringVtx[1].x = (int16_t)(int32_t)(((double)anchorRel.x + sideVec.x) * 256.0);
                        ringVtx[1].y = (int16_t)(int32_t)(((double)anchorRel.y + sideVec.y) * 256.0);
                        ringVtx[1].z = (int16_t)(int32_t)(((double)anchorRel.z + sideVec.z) * 256.0);
                    }
                    vars->activeFlag = 0;
                }
            }
            if (vars->writeIdx > 1u || (vars->writeIdx && vars->subFrameAccum > 0.0f))
            {
                if (!(vars->subFrameAccum > 0.0f))
                {
                    segCount = vars->writeIdx - 1;
                    if (segCount > vars->tailLen)
                        segCount = vars->tailLen;
                    ringSlot = vars->writeIdx - (segCount + 1);
                    ringVtx = &vars->ringVertices[2 * ((vars->writeIdx - 1) % 8)];
                    vtxSlots = vars->writeIdx;
                    /* Vertex-slot clamp is 7 here and 8 in the other branch:
                     * object.vertexCount = 2*slots+2 can reach 18 > the 16 ring vertices. */
                    if (vtxSlots > 7u)
                        vtxSlots = 7;
                }
                else
                {
                    segCount = vars->writeIdx;
                    if (segCount > vars->tailLen + 1)
                        segCount = vars->tailLen + 1;
                    ringSlot = vars->writeIdx - segCount;
                    ringVtx = &vars->ringVertices[2 * (abs32(vars->writeIdx) & 7)];
                    vtxSlots = vars->writeIdx;
                    if (vtxSlots > 8u)
                        vtxSlots = 8;
                }
                ringSlot %= 8;
                /* anchorRel / sideVec reused: half the vector from the head slot to
                 * the oldest slot, and the bounding-sphere centre. */
                anchorRel.x = (float)((double)(vars->ringVertices[2 * ringSlot].x - ringVtx->x) / 512.0);
                anchorRel.y = (float)((double)(vars->ringVertices[2 * ringSlot].y - ringVtx->y) / 512.0);
                anchorRel.z = (float)((double)(vars->ringVertices[2 * ringSlot].z - ringVtx->z) / 512.0);
                sideVec.x = (float)((double)ringVtx->x / 256.0 + vars->lastOrigin.x + anchorRel.x);
                sideVec.y = (float)((double)ringVtx->y / 256.0 + vars->lastOrigin.y + anchorRel.y);
                sideVec.z = (float)((double)ringVtx->z / 256.0 + vars->lastOrigin.z + anchorRel.z);
                radius = (float)sqrt((double)anchorRel.x * anchorRel.x + (double)anchorRel.y * anchorRel.y
                                     + (double)anchorRel.z * anchorRel.z);
                if (view_IsVisibleInFrustum_569100(*dataMsg, 0, &sideVec, radius, 0))
                {
                    quad = vars->templateState.segmentRing;
                    colorCursor = vars->colorTrack;
                    vars->templateState.cmdCount = segCount;
                    vars->templateState.object.vertexCount = 2 * vtxSlots + 2;
                    uvU = 4096;
                    uvStep = (int16_t)(4096 / segCount);
                    while (segCount > 0)
                    {
                        /* quad = slot k vertices (2k, 2k+1) and slot k+1 vertices (2k'+1, 2k') */
                        quad->posIdxV0 = (uint16_t)(2 * ringSlot);
                        quad->posIdxV1 = (uint16_t)(2 * ringSlot + 1);
                        ringSlot = (ringSlot + 1) % 8;
                        quad->posIdxV3 = (uint16_t)(2 * ringSlot);
                        quad->posIdxV2 = (uint16_t)(2 * ringSlot + 1);
                        quad->uvV1u = uvU;
                        quad->uvV0u = uvU;
                        uvU = (uint16_t)(uvU - uvStep);
                        quad->uvV3u = uvU;
                        quad->uvV2u = uvU;
                        if (colorCursor)
                        {
                            /* Colour track: vertexColor[0],[1] (slot k edge) <- track[n];
                             * vertexColor[2],[3] (slot k+1 edge) <- track[n+1]; alpha untouched. */
                            quad->vertexColor[1].r = colorCursor->r;
                            quad->vertexColor[0].r = quad->vertexColor[1].r;
                            quad->vertexColor[1].g = colorCursor->g;
                            quad->vertexColor[0].g = quad->vertexColor[1].g;
                            quad->vertexColor[1].b = colorCursor->b;
                            quad->vertexColor[0].b = quad->vertexColor[1].b;
                            ++colorCursor;
                            quad->vertexColor[3].r = colorCursor->r;
                            quad->vertexColor[2].r = quad->vertexColor[3].r;
                            quad->vertexColor[3].g = colorCursor->g;
                            quad->vertexColor[2].g = quad->vertexColor[3].g;
                            quad->vertexColor[3].b = colorCursor->b;
                            quad->vertexColor[2].b = quad->vertexColor[3].b;
                        }
                        --segCount;
                        ++quad;
                    }
                    if (vars->parentWatchHandle == 0xFFFF)
                        ownerMsgId = vars->parentMsgId;
                    else
                        ownerMsgId = message_GetSubscriptionTarget_46EACF(vars->parentWatchHandle);
                    if (ownerMsgId != world_GetPlayerCraftMsgId_4D9D7D(0)
                        || ((viewport_CvStateFlags_704EC4 & 0x100) == 0
                            && viewport_States_705000[0].activeCamera->subtype != 3))
                    {
                        /* Skip the player's own craft trail while stateFlags bit 0x100 is set
                         * or the camera subtype is 3. Otherwise push the scene node at the front
                         * of camera->sceneRoot: node.next = head; head->prev = node;
                         * head = node; node.prev = 0. */
                        listHead = (struct hal_scene_node **)&(*dataMsg)->sceneRoot;
                        vars->templateState.node.nextSibling = *listHead;
                        if (vars->templateState.node.nextSibling)
                            vars->templateState.node.nextSibling->prev_scene_node = &vars->templateState.node.nextSibling;
                        *listHead = &vars->templateState.node;
                        vars->templateState.node.prev_scene_node = NULL;
                    }
                }
                else
                {
                    segCount = 0;
                }
            }
            return 1;

        case MSG_EVENT_RESPAWN:
            vars->pendingFadeOut = 0x80;
            return 1;

        default:
            return 1;
    }
}

//----- (00481277) --------------------------------------------------------
uint16_t __cdecl sfxHolger_SpawnTrail_481277(
        uint16_t parentMsgId,
        float halfWidth,
        int16_t segmentPeriod,
        const char *anchorName,
        uint8_t anchorItemIdx,
        struct trails_rgba *color,
        uint8_t orphan)
{
    /* The binary builds one contiguous 28-byte INIT payload and passes its base
     * as the message payload; anchorIdx doubles as the OUT slot of the anchor
     * lookup, which is why the lookup writes into the payload. */
    struct message_object *parent; // [ebp-50h]
    struct sfxHolger_init_args initData; // [ebp-4Ch]
    math_vec3 anchorFrame[4];      // [ebp-30h]

    parent = message_GetById_46E422(parentMsgId);
    if (!parent
        || !parent->target
        || !object_GetAnchorTransformEx_47213F(&parent->target->header, anchorName,
                                               anchorItemIdx, &initData.anchorIdx, anchorFrame, 0, 0))
    {
        return (uint16_t)-1;
    }
    initData.anchorItemIdx = anchorItemIdx;
    initData.parentMsgId = parentMsgId;
    initData.orphan = orphan;
    initData.trackColor = 0;
    initData.anchorOffset = NULL;
    initData.segmentPeriod = segmentPeriod;
    if (segmentPeriod < 1)
        initData.segmentPeriod = 1;
    memcpy(&initData.halfWidth, &halfWidth, sizeof(float));
    initData.color = color;
    return message_NewObject_46DB96(sfxHolger_HandleTrailMsg_48003F, &initData, MSG_OMEM_SKIP,
                                    (uint8_t)(parent->priority + 1));
}

//----- (00481352) --------------------------------------------------------
void __cdecl sfxHolger_DestroyTrail_481352(uint16_t trailMsgId)
{
    if (trailMsgId != 0xFFFF)
        message_PingTarget_46D80A(trailMsgId, MSG_EVENT_RESPAWN, 0);
}

//----- (00481377) --------------------------------------------------------
uint8_t __cdecl sfxHolger_BindGlowAnchor_481377(
        struct sfxHolger_glow_anim *animSub,
        struct object_simple_instance *inst,
        const char *anchorName,
        int glowType,
        int itemIdx,
        int randomPhase)
{
    int subGlowType;
    int anchorIdx;  // [ebp-8h] BYREF
    int itemCount;  // [ebp-4h]

    itemCount = object_GetAnchorItemCount_471E76(&inst->header, anchorName, (_DWORD *)&anchorIdx);
    if (itemCount <= 0)
    {
        animSub->typeAndFlags = (uint8_t)-1;
        return 0;
    }
    if ((itemCount <= 1 && (glowType & 0x80) == 0) || itemIdx >= 0)
    {
        if (animSub->typeAndFlags != 255 && (animSub->typeAndFlags & 0x80) != 0)
        {
            /* Root is already a multi-head (0x80): append into its sub-array, at most 12 entries. */
            if (animSub->anchorIdx >= 0xCu)
                return 0;
            animSub = &((struct sfxHolger_glow_anim *)animSub->sprite.next)[++animSub->anchorIdx - 1];
        }
        animSub->typeAndFlags = (uint8_t)glowType;
        animSub->phase = 0;
        animSub->phaseFrac = (int16_t)randomPhase;
        animSub->anchorIdx = (uint8_t)anchorIdx;
        animSub->itemIdx = itemIdx < 0 ? 0 : (uint8_t)itemIdx;
        animSub->glowCacheIdx = 0;
        animSub->sprite.flags = 0x301; /* HAL_SPRITE_ROTATE | HAL_SPRITE_TRANSLUCENT | HAL_SPRITE_VERTEX_COLOR */
        animSub->sprite.angle = 45.0f;
        animSub->sprite.anchorY = 0;
        animSub->sprite.anchorX = 0;
        /* GlowTypeSize is a float table; the binary copies it with integer moves (no FPU). */
        memcpy(&animSub->sprite.height, &sfxHolger_GlowTypeSize_5FA900[glowType & 0x1F], sizeof(float));
        memcpy(&animSub->sprite.width, &animSub->sprite.height, sizeof(float));
        animSub->sprite.color = sfxHolger_GlowTypeColor_5FA8B0[glowType & 0x1F];
        animSub->sprite.materialIdx = particle_MaterialList_704CC4[18];
        return 0;
    }
    if (animSub->typeAndFlags == 255)
    {
        animSub->typeAndFlags = 0x80;
        animSub->anchorIdx = 0;
        animSub->sprite.next = gsys_Malloc_5846F0(0x2A0u, 0);
        if (!animSub->sprite.next)
            gsys_ReportFatalAssert(GV_VARS_MORE_NEQ_NULL_5FADEC, SFX_HOLGER_C_5FADBC, 1187);
    }
    anchorIdx = 0; /* changes role: the item counter of the expansion loop */
    while (animSub->anchorIdx < 0xCu && anchorIdx < itemCount)
    {
        ((struct sfxHolger_glow_anim *)animSub->sprite.next)[animSub->anchorIdx].typeAndFlags = (uint8_t)-1;
        subGlowType = glowType;
        subGlowType = (subGlowType & ~0xFF) | (glowType & 0x7F);
        sfxHolger_BindGlowAnchor_481377(
            &((struct sfxHolger_glow_anim *)animSub->sprite.next)[animSub->anchorIdx],
            inst, anchorName, subGlowType, anchorIdx++, randomPhase);
        ++animSub->anchorIdx;
    }
    return 1;
}

//----- (004815A1) --------------------------------------------------------
uint8_t __cdecl sfxHolger_BindCraftGlows_4815A1(struct sfxHolger_glow_anim *animSub,
                                                struct object_simple_instance *inst)
{
    int anyMultiHead; // [ebp-8h]
    int phaseSeed;    // [ebp-4h]
    uint32_t bits;

    anyMultiHead = 0;
    phaseSeed = rand() & 0x7FF;
    animSub->typeAndFlags = (uint8_t)-1;
    bits = inst->header.modelData->sceneRoot->unused18;
    if ((bits & 0xFFFFF) != 0)
    {
        if ((bits & 1) != 0)
            anyMultiHead = sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE04, 0, -1, phaseSeed);
        if ((bits & 0x200) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE0C, 11, -1, phaseSeed);
        if ((bits & 0x20) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE14, 5, -1, phaseSeed);
        if ((bits & 0x4000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE1C, 15, -1, phaseSeed);
        if ((bits & 2) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAE24, 3, -1, phaseSeed);
        if ((bits & 0x400) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAE2C, 12, -1, phaseSeed);
        if ((bits & 4) != 0)
        {
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE34, 129, -1, phaseSeed);
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAE3C, 129, -1, phaseSeed);
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWC_5FAE44, 129, -1, phaseSeed);
        }
        if ((bits & 8) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE4C, 4, -1, phaseSeed);
        if ((bits & 0x10) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE54, 6, -1, phaseSeed);
        if ((bits & 0x40) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE5C, 7, -1, phaseSeed);
        if ((bits & 0x80) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAE64, 0, -1, phaseSeed);
        if ((bits & 0x100) != 0)
        {
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE6C, 138, -1, phaseSeed);
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAE74, 201, -1, phaseSeed);
        }
        if ((bits & 0x800) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE7C, 12, -1, phaseSeed);
        if ((bits & 0x1000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE84, 13, -1, phaseSeed);
        if ((bits & 0x2000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE8C, 14, -1, phaseSeed);
        if ((bits & 0x8000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAE94, 80, -1, phaseSeed);
        if ((bits & 0x10000) != 0)
        {
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAE9C, 2, -1, phaseSeed);
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAEA4, 12, -1, phaseSeed);
        }
        if ((bits & 0x20000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAEAC, 17, -1, phaseSeed);
        if ((bits & 0x40000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWA_5FAEB4, 18, -1, phaseSeed);
        if ((bits & 0x80000) != 0)
            anyMultiHead |= sfxHolger_BindGlowAnchor_481377(animSub, inst, GLWB_5FAEBC, 18, -1, phaseSeed);
        return anyMultiHead > 0; /* setnle; no caller reads the result */
    }
    return 0;
}

//----- (00481B7B) --------------------------------------------------------
void __cdecl sfxHolger_FreeGlowAnchor_481B7B(struct sfxHolger_glow_anim *animSub)
{
    int i; // [ebp-4h]

    if (animSub->typeAndFlags != 255)
    {
        if ((animSub->typeAndFlags & 0x80) != 0)
        {
            struct sfxHolger_glow_anim *sub = (struct sfxHolger_glow_anim *)animSub->sprite.next;
            for (i = 0; i < animSub->anchorIdx; ++i)
            {
                if (sub[i].glowCacheIdx)
                    sfxHolger_GlowFreeList_64BC80[sfxHolger_GlowFreeListCount_64BC74++] = sub[i].glowCacheIdx;
            }
            gsys_free_584960(animSub->sprite.next);
            animSub->typeAndFlags = (uint8_t)-1;
        }
        else if (animSub->glowCacheIdx)
        {
            sfxHolger_GlowFreeList_64BC80[sfxHolger_GlowFreeListCount_64BC74++] = animSub->glowCacheIdx;
        }
    }
}

//----- (00481C4E) --------------------------------------------------------
void __cdecl sfxHolger_TickGlowAnchor_481C4E(struct sfxHolger_glow_anim *animSub,
                                             struct object_simple_instance *inst, float dt)
{
    int i; // [ebp-4h]

    if ((animSub->typeAndFlags & 0x80) != 0)
    {
        struct sfxHolger_glow_anim *sub = (struct sfxHolger_glow_anim *)animSub->sprite.next;
        for (i = 0; i < animSub->anchorIdx; ++i)
            sfxHolger_TickGlowAnchor_481C4E(&sub[i], inst, dt);
    }
    else
    {
        animSub->phaseFrac = (int16_t)(int32_t)(
            (double)animSub->phaseFrac
            + (double)sfxHolger_PhaseStep_5FA818[animSub->typeAndFlags & 0x1F][animSub->phase] * dt);
        if (animSub->phaseFrac > 256)
        {
            animSub->phaseFrac = 0;
            animSub->phase = (animSub->phase + 1) & 3;
        }
    }
}

//----- (00481D18) --------------------------------------------------------
void __cdecl sfxHolger_RenderGlowAnchor_481D18(
        struct sfxHolger_glow_anim *animSub,
        struct object_instance_hdr *inst,
        struct game_mission_render_payload *renderCtx)
{
    double biased;
    int anchorIdxRef;          // [ebp-54h] BYREF
    math_vec3 viewDir;         // [ebp-50h]
    math_vec3 *anchorFrame;    // [ebp-44h]
    float intensity;           // [ebp-40h]
    math_vec3 camToAnchor;     // [ebp-3ch]
    math_vec3 localFrame[4];   // [ebp-30h]

    anchorIdxRef = animSub->anchorIdx;
    if ((animSub->typeAndFlags & 0x80) != 0)
    {
        struct sfxHolger_glow_anim *sub = (struct sfxHolger_glow_anim *)animSub->sprite.next;
        for (anchorIdxRef = 0; anchorIdxRef < animSub->anchorIdx; ++anchorIdxRef)
            sfxHolger_RenderGlowAnchor_481D18(&sub[anchorIdxRef], inst, renderCtx);
    }
    else
    {
        if (animSub->glowCacheIdx)
        {
            anchorFrame = sfxHolger_GlowCachePool_64BC78[animSub->glowCacheIdx];
        }
        else if ((inst->flagWord & 0x20) != 0 && sfxHolger_GlowFreeListCount_64BC74)
        {
            /* OBJ_INST_RETENTION_LOCK: take a pool slot and compute the frame once. */
            animSub->glowCacheIdx = sfxHolger_GlowFreeList_64BC80[--sfxHolger_GlowFreeListCount_64BC74];
            anchorFrame = sfxHolger_GlowCachePool_64BC78[animSub->glowCacheIdx];
            object_GetAnchorTransformEx_47213F(inst, 0, animSub->itemIdx, &anchorIdxRef, anchorFrame, 0, 0);
        }
        else
        {
            anchorFrame = localFrame;
            object_GetAnchorTransformEx_47213F(inst, 0, animSub->itemIdx, &anchorIdxRef, localFrame, 0, 0);
        }
        /* The anchor relative to the camera: payload cameraXform.position (+0x18). */
        camToAnchor.x = anchorFrame->x - renderCtx->cameraXform.position.x;
        camToAnchor.y = anchorFrame->y - renderCtx->cameraXform.position.y;
        camToAnchor.z = anchorFrame->z - renderCtx->cameraXform.position.z;
        math_Vec3NormalizeTo_568AC0(&viewDir, &camToAnchor);
        /* facing = -(anchor axis1 . view ray) */
        intensity = (float)-((double)anchorFrame[1].x * viewDir.x + (double)anchorFrame[1].y * viewDir.y
                             + (double)anchorFrame[1].z * viewDir.z);
        if ((animSub->typeAndFlags & 0x40) != 0)
            biased = (double)intensity + 0.95f;
        else
            biased = (double)intensity + 0.6f;
        intensity = (float)biased;
        if (intensity >= 0.0f)
        {
            if (intensity > 1.0f)
                intensity = 1.0f;
        }
        else
        {
            intensity = 0.0f; /* less OR NaN */
        }
        switch (animSub->phase)
        {
            case 1u:
                intensity = (float)((double)(256 - animSub->phaseFrac) / 256.0 * intensity);
                break;
            case 2u:
                intensity = 0.0f;
                break;
            case 3u:
                intensity = (float)((double)animSub->phaseFrac / 256.0 * intensity);
                break;
            default:
                break;
        }
        animSub->sprite.color.a = (uint8_t)(int32_t)(
            (double)sfxHolger_GlowTypeColor_5FA8B0[animSub->typeAndFlags & 0x1F].a * intensity);
        if (animSub->sprite.color.a >= 4u)
        {
            intensity = (float)((double)viewDir.x * renderCtx->cameraXform.axisX.x
                                + (double)viewDir.y * renderCtx->cameraXform.axisX.y
                                + (double)viewDir.z * renderCtx->cameraXform.axisX.z);
            animSub->sprite.angle = 180.0f * intensity;
            memcpy(&intensity, &sfxHolger_GlowTypeOffset_5FA950[animSub->typeAndFlags & 0x1F], sizeof(float));
            animSub->sprite.posX = (int16_t)(int32_t)(((double)camToAnchor.x - (double)viewDir.x * intensity) * 256.0);
            animSub->sprite.posY = (int16_t)(int32_t)(((double)camToAnchor.y - (double)viewDir.y * intensity) * 256.0);
            animSub->sprite.posZ = (int16_t)(int32_t)(((double)camToAnchor.z - (double)viewDir.z * intensity) * 256.0);
            /* Push the sprite (animSub + 8) at the head of renderBucket->meshGroupList. */
            animSub->sprite.next = (struct hal_sprite_node *)renderCtx->renderBucket->meshGroupList;
            if (animSub->sprite.next)
                animSub->sprite.next->prev = &animSub->sprite;
            animSub->sprite.prev = NULL;
            renderCtx->renderBucket->meshGroupList = &animSub->sprite;
        }
    }
}

//----- (00482082) --------------------------------------------------------
void sfxHolger_Init_482082(void)
{
    struct object_simple_instance *modelInst;
    uint16_t trailMaterialIdx; // [ebp-14h]
    int i;                     // [ebp-10h]
    int bindingIdx;            // [ebp-10h]
    int j;                     // [ebp-10h]
    struct sfxHolger_TrailSegment *segmentRing; // [ebp-ch]
    int allGlowBits;           // [ebp-4h]

    object_LoadModel_46FA6C(GNRC_STUFF_SFX_PATH_5FAEC4, 0, 0, 0);
    sfxHolger_TrailPrototype_64BA68.node.firstChild = NULL;
    sfxHolger_TrailPrototype_64BA68.node.field_08 = 0;
    sfxHolger_TrailPrototype_64BA68.node.prev_scene_node = NULL;
    sfxHolger_TrailPrototype_64BA68.node.nextSibling = NULL;
    sfxHolger_TrailPrototype_64BA68.node.renderList = &sfxHolger_TrailPrototype_64BA68.object;
    sfxHolger_TrailPrototype_64BA68.node.field_14 = 0;
    math_SetIdentity_568550(&sfxHolger_TrailPrototype_64BA68.node.localTransform);
    sfxHolger_TrailPrototype_64BA68.object.prev = NULL;
    sfxHolger_TrailPrototype_64BA68.object.next = NULL;
    sfxHolger_TrailPrototype_64BA68.object.indirectObject = NULL;
    sfxHolger_TrailPrototype_64BA68.object.flags = 0x100000;
    sfxHolger_TrailPrototype_64BA68.object.distance = 0.0f;
    sfxHolger_TrailPrototype_64BA68.object.lightList = 0;
    sfxHolger_TrailPrototype_64BA68.object.vertexCount = 0;
    sfxHolger_TrailPrototype_64BA68.object.normalCount = 0;
    sfxHolger_TrailPrototype_64BA68.object.meshGroupList = &sfxHolger_TrailPrototype_64BA68.groupNext;
    sfxHolger_TrailPrototype_64BA68.object.vertexBuffer = NULL;
    sfxHolger_TrailPrototype_64BA68.object.normalBuffer = NULL;
    hal_ClearCacheRef_56E960(&sfxHolger_TrailPrototype_64BA68.object); /* thiscall on the hal_object at prototype +0x4C */
    sfxHolger_TrailPrototype_64BA68.groupField94 = 0;
    sfxHolger_TrailPrototype_64BA68.groupNext = NULL;
    sfxHolger_TrailPrototype_64BA68.cmdList = sfxHolger_TrailPrototype_64BA68.segmentRing;
    sfxHolger_TrailPrototype_64BA68.cmdCount = 0;
    segmentRing = sfxHolger_TrailPrototype_64BA68.segmentRing;
    trailMaterialIdx = particle_MaterialList_704CC4[17];
    for (i = 0; i < 7; ++i)
    {
        segmentRing->halOpcode = 158;
        segmentRing->halHeader04 = 218927109;
        /* dword +8 cleared, then written as (material << 16): reserved08 = 0, spriteId = material 17 */
        *(uint32_t *)&segmentRing->reserved08 = 0;
        *(uint32_t *)&segmentRing->reserved08 = (uint32_t)trailMaterialIdx << 16;
        segmentRing->uvV1u = (uint16_t)(((7 - i) << 12) / 7);
        segmentRing->uvV0u = segmentRing->uvV1u;
        segmentRing->uvV3u = (uint16_t)(((7 - i - 1) << 12) / 7);
        segmentRing->uvV2u = segmentRing->uvV3u;
        segmentRing->uvV3v = 0;
        segmentRing->uvV0v = 0;
        segmentRing->uvV2v = 4096;
        segmentRing->uvV1v = 4096;
        segmentRing->vertexColor[0].r = 0xFF;
        segmentRing->vertexColor[0].g = 0xFF;
        segmentRing->vertexColor[0].b = 0xFF;
        segmentRing->vertexColor[0].a = 0xFF;
        segmentRing->vertexColor[1].r = 0xFF;
        segmentRing->vertexColor[1].g = 0xFF;
        segmentRing->vertexColor[1].b = 0xFF;
        segmentRing->vertexColor[1].a = 0xFF;
        segmentRing->vertexColor[2].r = 0xFF;
        segmentRing->vertexColor[2].g = 0xFF;
        segmentRing->vertexColor[2].b = 0xFF;
        segmentRing->vertexColor[2].a = 0xFF;
        segmentRing->vertexColor[3].r = 0xFF;
        segmentRing->vertexColor[3].g = 0xFF;
        segmentRing->vertexColor[3].b = 0xFF;
        segmentRing->vertexColor[3].a = 0xFF;
        ++segmentRing;
    }
    sfxHolger_LiveInstanceCount_64BC7C = 0;
    bindingIdx = 0;
    allGlowBits = 0;
    while (sfxHolger_ModelGlowBindings_5FA9A0[bindingIdx].modelKey)
    {
        if (object_HasModel_4705EB(sfxHolger_ModelGlowBindings_5FA9A0[bindingIdx].modelKey))
        {
            modelInst = object_LookupAndAllocInstance_4706D7(sfxHolger_ModelGlowBindings_5FA9A0[bindingIdx].modelKey);
            modelInst->header.modelData->sceneRoot->unused18 |= sfxHolger_ModelGlowBindings_5FA9A0[bindingIdx].glowBits;
            allGlowBits |= (int)sfxHolger_ModelGlowBindings_5FA9A0[bindingIdx].glowBits; /* accumulated but never read */
            object_DisposeInstance_4710E0(&modelInst->header);
        }
        ++bindingIdx;
    }
    (void)allGlowBits;
    /* if (1) in the original: the per-level switch on game_levelId is dead code, the pool always has 255 slots */
    sfxHolger_GlowFreeListCount_64BC74 = (uint8_t)-1;
    sfxHolger_GlowFreeList_64BC80 = gsys_Malloc_5846F0(sfxHolger_GlowFreeListCount_64BC74, 0);
    sfxHolger_GlowCachePool_64BC78 = gsys_Malloc_5846F0(48 * sfxHolger_GlowFreeListCount_64BC74, 0);
    /* slot 0 is in the free list but glowCacheIdx 0 means 'no slot': when popped it is lost until the next init */
    for (j = 0; j < sfxHolger_GlowFreeListCount_64BC74; ++j)
        sfxHolger_GlowFreeList_64BC80[j] = (uint8_t)j;
}
