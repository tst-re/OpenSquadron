/**
 * @file towCable.c
 * @brief Snowspeeder tow-cable mechanic: link pool init/shutdown, the
 *        fire / pay out / catch / release state machine, per-link segment
 *        matrix construction, lead-anchor sync, per-frame render pass, and
 *        the AT-AT leg wrap tracker.
 *
 * Original source file: towcable.c (D:\Scoundrel\Code\RoguePC\src\craft\).
 */

#include "internal/towCable_internal.h"

//----- (0041D560) --------------------------------------------------------
void towCable_InitFleet_41D560(void)
{
    unsigned int slot;
    struct hob_object *cableModel;

    towCable_FleetPtr_7080F8 = (struct tow_cable_fleet *)gsys_Malloc_5846F0(0x3480u, 0);
    if (!towCable_FleetPtr_7080F8)
        _assert(TC_INFO_NEQ_NULL_5E9F0C, TOWCABLE_C_5E9EDC, 131);
    object_LoadModel_46FA6C(GNRC_STUFF_TOW_CABLE_PATH_5E9F1C, 0, 0, 0);
    cableModel = object_LookupSimpleModel_47136C(CABLE_5E9F34);
    if (!cableModel)
        _assert(OPNEQNULL_5E9F6C, TOWCABLE_C_5E9F3C, 135);
    for (slot = 0; slot < 60; ++slot)
        object_AllocSimpleInstance_470B6F(cableModel, &towCable_FleetPtr_7080F8->instances[slot].inst);
    towCable_State_708100.fireSerial = 0;
}

//----- (0041D61F) --------------------------------------------------------
void towCable_ResetState_41D61F(void)
{
    towCable_State_708100.state = TOWCABLE_IDLE;
}

//----- (0041D634) --------------------------------------------------------
void __cdecl towCable_FireCable_41D634(
        const math_pose *xform,
        math_vec3 *targetPos,
        uint8_t *wrapState)
{
    if (targetPos)
    {
        towCable_State_708100.targetPos = *targetPos;
        towCable_State_708100.hasTargetPos = 1;
    }
    else
    {
        towCable_State_708100.hasTargetPos = 0;
    }
    towCable_State_708100.state = TOWCABLE_FIRED;
    qmemcpy(&towCable_State_708100.xform, xform, sizeof(towCable_State_708100.xform));
    towCable_State_708100.activeSlot = 0;
    towCable_State_708100.segmentCount = 0;
    *wrapState = 0;
    wrapState[1] = 0;
    ++towCable_State_708100.fireSerial;
}

//----- (0041D6B6) --------------------------------------------------------
unsigned int towCable_GetFireSerial_41D6B6(void)
{
    return towCable_State_708100.fireSerial;
}

//----- (0041D6C0) --------------------------------------------------------
void __cdecl towCable_TickFrame_41D6C0(math_vec3 *cableHead, struct atat_leg_anchor_set *anchors, float dt)
{
    long double headDistRaw;
    long double slotDistRaw;
    double segGroundY;
    double leadGroundY;
    int newerSlotRaw;
    int newerSlot;
    char anyAirborne;
    int pullSlot;
    int fallSlot;
    int relaxSlot;
    math_vec3 bestDelta;
    float headDist;
    float slotDist;
    float anchorDist;
    float linkLength;
    float bestDist;
    int anchorIdx;
    float segGroundYf;
    float leadGroundYf;
    int pullIdx;
    int relaxIdx;
    int fallIdx;
    float pullScale;
    char isFalling;
    float pullStep;
    math_vec3 dir;

    /* The original leaves bestDelta uninitialised (it carries over between
     * links when no anchor is nearer than 1000); zeroed here. */
    bestDelta.x = 0.0f; bestDelta.y = 0.0f; bestDelta.z = 0.0f;
    anyAirborne = 0;
    relaxIdx = 0;
    isFalling = 0;

    switch (towCable_State_708100.state)
    {
        case TOWCABLE_FIRED:
            if (towCable_State_708100.hasTargetPos)
                towCable_State_708100.hasTargetPos = towCable_AlwaysReturnZero_41E127(
                    &towCable_State_708100.xform.position,
                    &towCable_State_708100.targetPos,
                    dt);
            dir.x = towCable_State_708100.xform.position.x - cableHead->x;
            dir.y = towCable_State_708100.xform.position.y - cableHead->y;
            dir.z = towCable_State_708100.xform.position.z - cableHead->z;
            headDistRaw = math_Vec3Length_568A50(&dir);
            headDist = (float)headDistRaw;
            /* fcomp on the unrounded length; skips on == 0 OR NaN. */
            if (!(headDistRaw == towCable_ZeroLength_5BF764) && !isnan(headDistRaw))
            {
                dir.x = dir.x / headDist;
                dir.y = dir.y / headDist;
                dir.z = dir.z / headDist;
                /* link 0 spans cableHead -> firing point */
                towCable_BuildSegmentBasis_41DF87(
                    &towCable_State_708100,
                    towCable_FleetPtr_7080F8->instances,
                    &dir,
                    headDist,
                    cableHead);
                towCable_FleetPtr_7080F8->instances[0].position = *cableHead;
                towCable_FleetPtr_7080F8->instances[0].fallSpeed = 0.0f;
                towCable_FleetPtr_7080F8->instances[0].grounded = 0;
                towCable_FleetPtr_7080F8->instances[0].isActive = 1;
                towCable_State_708100.segmentCount = 1;
                towCable_State_708100.state = TOWCABLE_PAYING_OUT;
            }
            return;
        case TOWCABLE_PAYING_OUT:
            if (towCable_State_708100.hasTargetPos)
                towCable_State_708100.hasTargetPos = towCable_AlwaysReturnZero_41E127(
                    &towCable_FleetPtr_7080F8->instances[0].position,
                    &towCable_State_708100.targetPos,
                    dt);
            dir.x = towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].position.x - cableHead->x;
            dir.y = towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].position.y - cableHead->y;
            dir.z = towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].position.z - cableHead->z;
            slotDistRaw = math_Vec3Length_568A50(&dir);
            slotDist = (float)slotDistRaw;
            /* skips on == 0 OR NaN */
            if (!(slotDistRaw == towCable_ZeroLength_5BF764) && !isnan(slotDistRaw))
            {
                towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].isActive = 1;
                dir.x = dir.x / slotDist;
                dir.y = dir.y / slotDist;
                dir.z = dir.z / slotDist;
            }
            if (towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].isActive)
            {
                towCable_BuildSegmentBasis_41DF87(
                    &towCable_State_708100,
                    &towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot],
                    &dir,
                    slotDist,
                    cableHead);
                /* NaN does not advance */
                if (slotDist >= towCable_LinkLength_5BF768)
                {
                    towCable_State_708100.activeSlot = (towCable_State_708100.activeSlot + 1) % 60;
                    if (towCable_State_708100.segmentCount < 0x3Cu)
                        ++towCable_State_708100.segmentCount;
                    towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].position = *cableHead;
                    towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].fallSpeed = 0.0f;
                    towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].grounded = 0;
                    towCable_FleetPtr_7080F8->instances[towCable_State_708100.activeSlot].isActive = 0;
                }
            }
            goto LABEL_16;
        case TOWCABLE_CAUGHT:
LABEL_16:
            if (!anchors)
                return;
            pullStep = dt * towCable_WrapPullSpeed_5BF76C;
            /* pull links 2.. toward the nearest leg anchor */
            for (pullIdx = 2; pullIdx < towCable_State_708100.segmentCount; ++pullIdx)
            {
                pullSlot = towCable_State_708100.activeSlot
                         - pullIdx
                         + (towCable_State_708100.activeSlot - pullIdx < 0 ? 0x3C : 0);
                if (towCable_FleetPtr_7080F8->instances[pullSlot].isActive)
                {
                    bestDist = 1000.0f;
                    for (anchorIdx = 0; anchorIdx < 4; ++anchorIdx)
                    {
                        dir.x = anchors[anchorIdx].anchors[0].x - towCable_FleetPtr_7080F8->instances[pullSlot].position.x;
                        dir.y = anchors[anchorIdx].anchors[0].y - towCable_FleetPtr_7080F8->instances[pullSlot].position.y;
                        dir.z = anchors[anchorIdx].anchors[0].z - towCable_FleetPtr_7080F8->instances[pullSlot].position.z;
                        anchorDist = (float)math_Vec3Length_568A50(&dir);
                        /* replace only when bestDist > anchorDist (NaN keeps the old best);
                         * the copies are integer moves */
                        if (bestDist > anchorDist)
                        {
                            memcpy(&bestDist, &anchorDist, sizeof(bestDist));
                            memcpy(&bestDelta, &dir, sizeof(bestDelta));
                        }
                    }
                    if (bestDist > towCable_WrapMinAnchorDist_5BF770)
                    {
                        pullScale = pullStep / bestDist;
                        towCable_FleetPtr_7080F8->instances[pullSlot].position.x = bestDelta.x * pullScale
                                                                                 + towCable_FleetPtr_7080F8->instances[pullSlot].position.x;
                        towCable_FleetPtr_7080F8->instances[pullSlot].position.y = bestDelta.y * pullScale
                                                                                 + towCable_FleetPtr_7080F8->instances[pullSlot].position.y;
                        towCable_FleetPtr_7080F8->instances[pullSlot].position.z = bestDelta.z * pullScale
                                                                                 + towCable_FleetPtr_7080F8->instances[pullSlot].position.z;
                    }
                }
            }
            relaxIdx = 1;
            towCable_SyncLeadAnchor_41E03B(&towCable_State_708100);
            isFalling = 0;
LABEL_39:
            /* relaxation pass: link i points at link i-1 (link 0 at leadAnchor) */
            anyAirborne = 0;
            while (relaxIdx < towCable_State_708100.segmentCount)
            {
                relaxSlot = towCable_State_708100.activeSlot
                          - relaxIdx
                          + (towCable_State_708100.activeSlot - relaxIdx < 0 ? 0x3C : 0);
                if (towCable_FleetPtr_7080F8->instances[relaxSlot].isActive)
                {
                    if (relaxIdx)
                    {
                        newerSlotRaw = towCable_State_708100.activeSlot - (relaxIdx - 1);
                        newerSlot = newerSlotRaw + (newerSlotRaw < 0 ? 0x3C : 0);
                        dir.x = towCable_FleetPtr_7080F8->instances[newerSlot].position.x
                              - towCable_FleetPtr_7080F8->instances[relaxSlot].position.x;
                        dir.y = towCable_FleetPtr_7080F8->instances[newerSlot].position.y
                              - towCable_FleetPtr_7080F8->instances[relaxSlot].position.y;
                        dir.z = towCable_FleetPtr_7080F8->instances[newerSlot].position.z
                              - towCable_FleetPtr_7080F8->instances[relaxSlot].position.z;
                    }
                    else
                    {
                        dir.x = towCable_State_708100.leadAnchor.x - towCable_FleetPtr_7080F8->instances[relaxSlot].position.x;
                        dir.y = towCable_State_708100.leadAnchor.y - towCable_FleetPtr_7080F8->instances[relaxSlot].position.y;
                        dir.z = towCable_State_708100.leadAnchor.z - towCable_FleetPtr_7080F8->instances[relaxSlot].position.z;
                    }
                    anyAirborne |= towCable_FleetPtr_7080F8->instances[relaxSlot].grounded == 0;
                    linkLength = (float)math_Vec3Normalize_568A80(&dir);
                    towCable_BuildSegmentBasis_41DF87(
                        &towCable_State_708100,
                        &towCable_FleetPtr_7080F8->instances[relaxSlot],
                        &dir,
                        linkLength,
                        &towCable_FleetPtr_7080F8->instances[relaxSlot].position);
                }
                ++relaxIdx;
            }
            /* state 4 only: every active link grounded -> idle */
            if (!anyAirborne && isFalling)
                towCable_State_708100.state = TOWCABLE_IDLE;
            return;
        case TOWCABLE_RELEASED:
            /* links fall; +Y is down */
            for (fallIdx = 0; fallIdx < towCable_State_708100.segmentCount; ++fallIdx)
            {
                fallSlot = towCable_State_708100.activeSlot
                         - fallIdx
                         + (towCable_State_708100.activeSlot - fallIdx < 0 ? 0x3C : 0);
                if (towCable_FleetPtr_7080F8->instances[fallSlot].isActive)
                {
                    towCable_FleetPtr_7080F8->instances[fallSlot].position.y = towCable_FleetPtr_7080F8->instances[fallSlot].fallSpeed
                                                                             * dt
                                                                             + towCable_FleetPtr_7080F8->instances[fallSlot].position.y;
                    towCable_FleetPtr_7080F8->instances[fallSlot].fallSpeed = towCable_FallGravity_5BF774 * dt
                                                                            + towCable_FleetPtr_7080F8->instances[fallSlot].fallSpeed;
                    segGroundY = world_QueryHeightAndNormal_4C8BA0(
                                     towCable_FleetPtr_7080F8->instances[fallSlot].position.x,
                                     towCable_FleetPtr_7080F8->instances[fallSlot].position.z,
                                     &camera_QueryHeightAndNormalContext_7064A4,
                                     0);
                    /* clamp when ground < y OR NaN; the store is an integer move */
                    if (!(segGroundY >= towCable_FleetPtr_7080F8->instances[fallSlot].position.y))
                    {
                        segGroundYf = (float)segGroundY;
                        memcpy(&towCable_FleetPtr_7080F8->instances[fallSlot].position.y, &segGroundYf, sizeof(float));
                        towCable_FleetPtr_7080F8->instances[fallSlot].grounded = 1;
                    }
                }
            }
            towCable_State_708100.leadAnchor.y = towCable_State_708100.leadAnchorFallSpeed * dt + towCable_State_708100.leadAnchor.y;
            towCable_State_708100.leadAnchorFallSpeed = towCable_FallGravity_5BF774 * dt + towCable_State_708100.leadAnchorFallSpeed;
            leadGroundY = world_QueryHeightAndNormal_4C8BA0(
                              towCable_State_708100.leadAnchor.x,
                              towCable_State_708100.leadAnchor.z,
                              &camera_QueryHeightAndNormalContext_7064A4,
                              0);
            /* clamp when ground < y OR NaN */
            if (!(leadGroundY >= towCable_State_708100.leadAnchor.y))
            {
                leadGroundYf = (float)leadGroundY;
                memcpy(&towCable_State_708100.leadAnchor.y, &leadGroundYf, sizeof(float));
            }
            relaxIdx = 0;
            isFalling = 1;
            goto LABEL_39;
        default:
            return;
    }
}

//----- (0041DF87) --------------------------------------------------------
void __cdecl towCable_BuildSegmentBasis_41DF87(
        struct tow_cable_state_record *st,
        struct tow_cable_instance *segment,
        math_vec3 *forwardDir,
        float segLength,
        math_vec3 *origin)
{
    math_matrix4x3 basis;
    math_matrix4x3 scale;
    math_vec3 axisX;
    math_vec3 axisY;

    (void)st;

    memcpy(&basis.m[9], origin, sizeof(math_vec3));
    memcpy(&basis.m[2], &forwardDir->x, sizeof(float));
    memcpy(&basis.m[5], &forwardDir->y, sizeof(float));
    memcpy(&basis.m[8], &forwardDir->z, sizeof(float));
    math_Vec3Cross_568B20(&axisX, &towCable_WorldAxisY_5E9ED0, forwardDir);
    math_Vec3Normalize_568A80(&axisX);
    memcpy(&basis.m[0], &axisX.x, sizeof(float));
    memcpy(&basis.m[3], &axisX.y, sizeof(float));
    memcpy(&basis.m[6], &axisX.z, sizeof(float));
    math_Vec3Cross_568B20(&axisY, forwardDir, &axisX);
    memcpy(&basis.m[1], &axisY.x, sizeof(float));
    memcpy(&basis.m[4], &axisY.y, sizeof(float));
    memcpy(&basis.m[7], &axisY.z, sizeof(float));
    math_SetScaleMatrix_568670(&scale, 0.00039999999f, 0.00039999999f, segLength);
    math_MultiplyMatrix4x3_5682E0(&basis, &scale, &segment->basis);
}

//----- (0041E03B) --------------------------------------------------------
void __cdecl towCable_SyncLeadAnchor_41E03B(struct tow_cable_state_record *st)
{
    if (towCable_FleetPtr_7080F8->instances[st->activeSlot].isActive)
    {
        st->leadAnchor.x = towCable_FleetPtr_7080F8->instances[st->activeSlot].position.x
                         + towCable_FleetPtr_7080F8->instances[st->activeSlot].basis.m[2];
        st->leadAnchor.y = towCable_FleetPtr_7080F8->instances[st->activeSlot].position.y
                         + towCable_FleetPtr_7080F8->instances[st->activeSlot].basis.m[5];
        st->leadAnchor.z = towCable_FleetPtr_7080F8->instances[st->activeSlot].position.z
                         + towCable_FleetPtr_7080F8->instances[st->activeSlot].basis.m[8];
    }
    else
    {
        st->leadAnchor.z = 0.0f;
        st->leadAnchor.y = 0.0f;
        st->leadAnchor.x = 0.0f;
    }
}

//----- (0041E127) --------------------------------------------------------
uint8_t __cdecl towCable_AlwaysReturnZero_41E127(math_vec3 *fromPos, math_vec3 *targetPos, float dt)
{
    (void)fromPos;
    (void)targetPos;
    (void)dt;
    return 0;
}

//----- (0041E12E) --------------------------------------------------------
void __cdecl towCable_RenderSegments_41E12E(struct view_render_context *renderCtx)
{
    long double scaleRaw;
    int slot;
    int i;
    math_matrix4x3 scaleMat;
    math_vec3 toCamera;
    float meshScale;
    struct tow_cable_instance *seg;
    math_vec3 boundsCenter;

    if (towCable_State_708100.state)
    {
        for (i = 0; i < towCable_State_708100.segmentCount; ++i)
        {
            slot = towCable_State_708100.activeSlot - i + (towCable_State_708100.activeSlot - i < 0 ? 0x3C : 0);
            if (towCable_FleetPtr_7080F8->instances[slot].isActive)
            {
                seg = &towCable_FleetPtr_7080F8->instances[slot];
                toCamera.x = seg->position.x - viewport_States_705000[0].activeCamera->pos.x;
                toCamera.y = seg->position.y - viewport_States_705000[0].activeCamera->pos.y;
                toCamera.z = seg->position.z - viewport_States_705000[0].activeCamera->pos.z;
                scaleRaw = ((long double)math_Vec3Length_568A50(&toCamera) - towCable_RenderDistBase_5BF778)
                         * towCable_RenderScaleMul_5BF77C;
                meshScale = (float)scaleRaw;
                /* unrounded compare: less than 1.0 or NaN -> 1.0 */
                if (scaleRaw >= towCable_RenderMinScale_5BF780)
                {
                    /* stored float, ordered greater */
                    if (meshScale > towCable_RenderMaxScale_5BF784)
                        meshScale = 15.0f;
                }
                else
                {
                    meshScale = 1.0f;
                }
                boundsCenter.x = seg->basis.m[6] * towCable_RenderBoundsOffset_5BF788 + seg->position.x;
                boundsCenter.y = seg->basis.m[7] * towCable_RenderBoundsOffset_5BF788 + seg->position.y;
                boundsCenter.z = seg->basis.m[8] * towCable_RenderBoundsOffset_5BF788 + seg->position.z;
                math_SetScaleMatrix_568670(&scaleMat, meshScale, meshScale, 1.0f);
                math_MultiplyMatrix4x3_5682E0(&seg->basis, &scaleMat, &seg->inst.part0.matrix);
                object_QueueIfVisible_4715B2(renderCtx->camera, &seg->inst.header, &boundsCenter, 0.33000001f);
            }
        }
    }
}

//----- (0041E2C3) --------------------------------------------------------
void towCable_ReleaseCable_41E2C3(void)
{
    towCable_State_708100.state = TOWCABLE_RELEASED;
    towCable_SyncLeadAnchor_41E03B(&towCable_State_708100);
    towCable_State_708100.leadAnchorFallSpeed = 0.0f;
}

//----- (0041E2EE) --------------------------------------------------------
void towCable_MarkCaught_41E2EE(void)
{
    towCable_State_708100.state = TOWCABLE_CAUGHT;
    towCable_SyncLeadAnchor_41E03B(&towCable_State_708100);
    towCable_State_708100.leadAnchorFallSpeed = 0.0f;
}

//----- (0041E319) --------------------------------------------------------
void __cdecl towCable_OnTargetToppled_41E319(unsigned int fireSerial)
{
    if (towCable_State_708100.state == TOWCABLE_CAUGHT && towCable_State_708100.fireSerial == fireSerial)
        towCable_State_708100.state = TOWCABLE_RELEASED;
}

//----- (0041E33C) --------------------------------------------------------
int towCable_IsIdleOrReleased_41E33C(void)
{
    return !towCable_State_708100.state || towCable_State_708100.state == TOWCABLE_RELEASED;
}

//----- (0041E377) --------------------------------------------------------
int __cdecl towCable_TrackLegWrap_41E377(
        math_vec3 *position,
        uint8_t *wrapState,
        struct atat_leg_anchor_set *legAnchors,
        float maxRange,
        uint8_t *lapCount)
{
    long double distRaw;
    uint8_t prevIdxBack;
    uint8_t nextIdxFwd;
    uint8_t prevIdx;
    uint8_t nextIdx;
    uint8_t wrapDir;
    float dist;
    float bestDist;
    uint8_t legIdx;
    math_vec3 toLeg;
    uint8_t bestIdx;

    /* The original leaves bestIdx uninitialised when no leg beats 1000. */
    bestIdx = 0;

    bestDist = 1000.0f;
    for (legIdx = 0; legIdx < 4u; ++legIdx)
    {
        toLeg.x = legAnchors[legIdx].anchors[0].x - position->x;
        toLeg.y = legAnchors[legIdx].anchors[0].y - position->y;
        toLeg.z = legAnchors[legIdx].anchors[0].z - position->z;
        distRaw = math_Vec3Length_568A50(&toLeg);
        /* taken when distRaw < bestDist OR unordered; the copy is an integer move */
        if (!(distRaw >= bestDist))
        {
            dist = (float)distRaw;
            memcpy(&bestDist, &dist, sizeof(bestDist));
            bestIdx = legIdx;
        }
    }
    if (bestDist > maxRange)
        return 0;
    if (bestIdx == wrapState[1])
        return 1;
    wrapDir = *wrapState;
    if (!*wrapState)
    {
        if (wrapState[1] == 3)
            nextIdx = 0;
        else
            nextIdx = wrapState[1] + 1;
        if (bestIdx == nextIdx)
        {
            wrapState[1] = bestIdx;
            *wrapState = 1;
            return 1;
        }
        if (wrapState[1])
            prevIdx = wrapState[1] - 1;
        else
            prevIdx = 3;
        if (bestIdx == prevIdx)
        {
            wrapState[1] = bestIdx;
            *wrapState = 2;
            return 1;
        }
        return 0;
    }
    if (wrapDir != 1)
    {
        if (wrapDir == 2)
        {
            prevIdxBack = wrapState[1] ? wrapState[1] - 1 : 3;
            if (bestIdx == prevIdxBack)
            {
                if (prevIdxBack == 3)
                    ++*lapCount;
                wrapState[1] = prevIdxBack;
                return 1;
            }
        }
        return 0;
    }
    if (wrapState[1] == 3)
        nextIdxFwd = 0;
    else
        nextIdxFwd = wrapState[1] + 1;
    if (bestIdx != nextIdxFwd)
        return 0;
    if (!nextIdxFwd)
        ++*lapCount;
    wrapState[1] = nextIdxFwd;
    return 1;
}

//----- (0041E5F0) --------------------------------------------------------
void towCable_Shutdown_41E5F0(void)
{
    unsigned int slot;

    for (slot = 0; slot < 0x3C; ++slot)
        object_DisposeInstance_4710E0(&towCable_FleetPtr_7080F8->instances[slot].inst.header);
    gsys_free_584960(towCable_FleetPtr_7080F8);
}
