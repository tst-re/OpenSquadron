/**
 * @file particle_emitter.c
 * @brief Particle emitter message handler and per-particle spawn / tick.
 *
 * Port of the simulation functions of particle.c
 * (D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c): the emitter message
 * handler (HandleEmitterMessage), the free-list pop + initialisation of one
 * particle (SpawnSlot) and the per-frame walk of an emitter's particle list
 * (TickList).
 *
 * Floating point follows the binary's x87 code:
 *  - a value the binary keeps in ST0 across operations is computed in a
 *    double expression (or a double temporary) and rounded to float only
 *    where the binary stores it (fst/fstp to a float);
 *  - comparisons are written so that an unordered (NaN) operand takes the
 *    same branch as the binary's fcomp / fnstsw / test ah sequence.
 */

#include "internal/particle_internal.h"

int __cdecl particle_HandleEmitterMessage_473545(struct message_object *self,
                                                 enum message_event_type eventType,
                                                 void *data)
{
    uint16_t event;
    uint16_t targetId;
    double moveExt;
    math_matrix4x3 targetMatrix;
    math_pose *targetPose;
    float spawnLerp;
    float spawnIndex;
    math_vec3 moveDelta;
    particle_emitter_vars *emitterVars;
    math_vec3 spawnOffset;
    struct game_mission_render_payload *renderPayload;
    struct hal_scene_node **visibilityListHead;

    emitterVars = (particle_emitter_vars *)self->vars;
    event = (uint16_t)eventType;
    if ( event <= MSG_EVENT_PRIVATE )
    {
        if ( event == MSG_EVENT_PRIVATE )
        {
            *(particle_emitter_vars **)data = emitterVars;
        }
        else
        {
            switch ( event )
            {
                case MSG_EVENT_INIT:
                    emitterVars = (particle_emitter_vars *)gsys_Malloc_5846F0(0x14Cu, 0);
                    self->vars = emitterVars;
                    if ( !emitterVars )
                        gsys_ReportFatalAssert(VARS_NEQ_NULL_5F98CC, PARTICLE_C_5F989C, 220);
                    memcpy(emitterVars, data, 0x80u);
                    emitterVars->spawnAccum = 0.0f;
                    emitterVars->elapsedTime = 0.0f;
                    emitterVars->particleListHead = 0xFFFF;
                    emitterVars->actionList[0] = NULL;
                    emitterVars->targetSubId = 0xFFFF;
                    emitterVars->targetOffset.z = 0.0f;
                    emitterVars->targetOffset.y = 0.0f;
                    emitterVars->targetOffset.x = 0.0f;
                    emitterVars->velocityFromTarget.z = 0.0f;
                    emitterVars->velocityFromTarget.y = 0.0f;
                    emitterVars->velocityFromTarget.x = 0.0f;
                    emitterVars->burnoutFlag = 0;
                    emitterVars->sceneNode.firstChild = NULL;
                    emitterVars->sceneNode.field_08 = 0;
                    emitterVars->sceneNode.prev_scene_node = NULL;
                    emitterVars->sceneNode.nextSibling = NULL;
                    emitterVars->sceneNode.renderList = &emitterVars->halObject;
                    emitterVars->sceneNode.field_14 = 0;
                    emitterVars->halObject.indirectObject = NULL;
                    emitterVars->halObject.prev = NULL;
                    emitterVars->halObject.next = NULL;
                    emitterVars->halObject.lightList = 0;
                    emitterVars->halObject.normalCount = 0;
                    emitterVars->halObject.vertexCount = 0;
                    emitterVars->halObject.flags = emitterVars->init.halObjectFlags | 0x40000000u;
                    emitterVars->halObject.meshGroupList = NULL;
                    hal_ClearCacheRef_56E960(&emitterVars->halObject);
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                    break;
                case MSG_EVENT_DESTROY:
                    message_ReleaseSubscription_46E945(emitterVars->targetSubId);
                    if ( emitterVars->particleListHead != 0xFFFF )
                    {
                        /* A 10000 s tick expires every live particle. */
                        memset(&moveDelta, 0, sizeof(moveDelta));
                        particle_TickList_4742CB(emitterVars, 10000.0f, &moveDelta, NULL, NULL);
                        if ( emitterVars->particleListHead != 0xFFFF )
                            gsys_ReportFatalAssert(VARS_PARTICLES_EQ_NODE_NIL_5F990C, PARTICLE_C_5F98DC, 260);
                    }
                    break;
                case MSG_EVENT_TICK:
                    if ( emitterVars->burnoutFlag )
                    {
                        emitterVars->spawnAccum = 0.0f;
                        if ( emitterVars->particleListHead == 0xFFFF )
                            message_DestroyObject_46E051(self->Id);
                    }
                    else
                    {
                        emitterVars->spawnAccum = (float)(((double)(rand() % 100) * emitterVars->init.spawnRateRandom / 100.0
                                                           + emitterVars->init.spawnRate)
                                                          * *(float *)data
                                                          + emitterVars->spawnAccum);
                    }
                    emitterVars->elapsedTime = emitterVars->elapsedTime + *(float *)data;
                    break;
                case MSG_EVENT_RENDER:
                    renderPayload = (struct game_mission_render_payload *)data;
                    memset(&moveDelta, 0, sizeof(moveDelta));
                    if ( emitterVars->targetSubId != 0xFFFF && emitterVars->elapsedTime > 0.0f )
                    {
                        targetId = message_GetSubscriptionTarget_46EACF(emitterVars->targetSubId);
                        if ( targetId == 0xFFFF )
                        {
                            emitterVars->burnoutFlag = 1;
                        }
                        else
                        {
                            targetPose = message_GetPositionById_46E438(targetId);
                            math_BuildMatrix4x3FromPose_46F260(&targetMatrix, targetPose, 1.0f);
                            math_TransformPoint_568950(&targetMatrix, &emitterVars->targetOffset, &moveDelta);
                            /* move = target - pos is stored rounded; pos += move uses the
                             * unrounded difference. */
                            moveExt = (double)moveDelta.x - emitterVars->init.pos.x;
                            moveDelta.x = (float)moveExt;
                            emitterVars->init.pos.x = (float)(moveExt + emitterVars->init.pos.x);
                            moveExt = (double)moveDelta.y - emitterVars->init.pos.y;
                            moveDelta.y = (float)moveExt;
                            emitterVars->init.pos.y = (float)(moveExt + emitterVars->init.pos.y);
                            moveExt = (double)moveDelta.z - emitterVars->init.pos.z;
                            moveDelta.z = (float)moveExt;
                            emitterVars->init.pos.z = (float)(moveExt + emitterVars->init.pos.z);
                            emitterVars->velocityFromTarget.x =
                                (float)((double)moveDelta.x / emitterVars->elapsedTime * emitterVars->velocityScale);
                            emitterVars->velocityFromTarget.y =
                                (float)((double)moveDelta.y / emitterVars->elapsedTime * emitterVars->velocityScale);
                            emitterVars->velocityFromTarget.z =
                                (float)((double)moveDelta.z / emitterVars->elapsedTime * emitterVars->velocityScale);
                            if ( (emitterVars->init.flags & PARTICLE_FLAG_TRACK_TARGET_AXES) != 0
                              && emitterVars->spawnAccum > 1.0f )
                            {
                                emitterVars->init.axisX = targetPose->axisX;
                                math_Vec3Cross_568B20(&emitterVars->init.axisSide, &targetPose->axisX, &targetPose->axisY);
                            }
                        }
                    }
                    /* moveDelta = -(emitter move) / 4: live particles are shifted back by the
                     * quarter-scale move, spawn offsets interpolate along it. */
                    moveDelta.x = (float)(-(double)moveDelta.x / 4.0);
                    moveDelta.y = (float)(-(double)moveDelta.y / 4.0);
                    moveDelta.z = (float)(-(double)moveDelta.z / 4.0);
                    if ( emitterVars->spawnAccum >= 1.0f )
                    {
                        for ( spawnIndex = 1.0f; emitterVars->spawnAccum >= spawnIndex; spawnIndex = spawnIndex + 1.0f )
                        {
                            spawnLerp = (float)((double)spawnIndex / emitterVars->spawnAccum + -1.0);
                            spawnOffset.x = moveDelta.x * spawnLerp;
                            spawnOffset.y = moveDelta.y * spawnLerp;
                            spawnOffset.z = moveDelta.z * spawnLerp;
                            particle_SpawnSlot_473CA7(emitterVars,
                                                      &emitterVars->velocityFromTarget,
                                                      &emitterVars->particleListHead,
                                                      &spawnOffset);
                            if ( emitterVars->init.particleCountdown )
                            {
                                /* The countdown reaching 0 burns the emitter out. */
                                if ( !--emitterVars->init.particleCountdown )
                                {
                                    emitterVars->burnoutFlag = 1;
                                    break;
                                }
                            }
                        }
                        emitterVars->spawnAccum = (float)(emitterVars->spawnAccum - ((double)spawnIndex - 1.0));
                    }
                    emitterVars->init.spawnRate = (float)(emitterVars->init.spawnRate
                                                          - (double)emitterVars->init.spawnRateDecay * emitterVars->elapsedTime);
                    /* Burn out when spawnRate < 0 or unordered (NaN). */
                    if ( !(emitterVars->init.spawnRate >= 0.0f) )
                        emitterVars->burnoutFlag = 1;
                    emitterVars->halObject.meshGroupList = NULL;
                    particle_TickList_4742CB(emitterVars,
                                             emitterVars->elapsedTime,
                                             &moveDelta,
                                             (struct hal_sprite_node **)&emitterVars->halObject.meshGroupList,
                                             renderPayload);
                    emitterVars->elapsedTime = 0.0f;
                    if ( emitterVars->halObject.meshGroupList )
                    {
                        /* SetIdentityWithTranslation rewrites the whole matrix: the 0.25
                         * scale written first does not survive. */
                        math_SetScaleMatrix_568670(&emitterVars->sceneNode.localTransform, 0.25f, 0.25f, 0.25f);
                        math_SetIdentityWithTranslation_5685B0(&emitterVars->sceneNode.localTransform,
                                                               emitterVars->init.pos.x,
                                                               emitterVars->init.pos.y,
                                                               emitterVars->init.pos.z);
                        if ( view_IsVisibleInFrustum_569100(renderPayload->camera,
                                                            NULL,
                                                            &emitterVars->init.pos,
                                                            emitterVars->init.visRadius,
                                                            NULL) )
                        {
                            /* hal_scene_view +0x00 is the head of the camera's visibility list. */
                            visibilityListHead = (struct hal_scene_node **)renderPayload->camera;
                            emitterVars->sceneNode.nextSibling = *visibilityListHead;
                            if ( emitterVars->sceneNode.nextSibling )
                                emitterVars->sceneNode.nextSibling->prev_scene_node = &emitterVars->sceneNode.nextSibling;
                            emitterVars->sceneNode.prev_scene_node = NULL;
                            *visibilityListHead = &emitterVars->sceneNode;
                        }
                    }
                    break;
                default:
                    return 1;
            }
        }
    }
    return 1;
}

uint16_t __cdecl particle_SpawnSlot_473CA7(particle_emitter_vars *emitterVars, math_vec3 *baseVel,
                                           uint16_t *liveListHead, math_vec3 *spawnPos)
{
    double radialOffsetExt;
    float degrees;
    float frameRate;
    int lifetimeRandPct;
    particle_child_payload childInit;
    float speedScale;
    float radialOffset;
    math_quat yawQuat;
    math_quat pitchQuat;
    math_quat spreadQuat;
    math_vec3 axis;
    uint16_t slotIndex;
    particle_slot *slot;

    slotIndex = particle_FreeListHead_64B770;
    if ( particle_FreeListHead_64B770 == 0xFFFF )
        return 0xFFFF;
    if ( (emitterVars->init.flags & PARTICLE_FLAG_CHILD_OBJECTS) != 0 && message_FreeObjectsTop_704CD0 < 4 )
        return 0xFFFF;
    slot = &particle_Pool_64B79C[slotIndex];
    particle_FreeListHead_64B770 = slot->linkNext;
    if ( particle_FreeListHead_64B770 != 0xFFFF )
        particle_Pool_64B79C[particle_FreeListHead_64B770].linkPrev = 0xFFFF;
    if ( liveListHead )
    {
        slot->linkNext = *liveListHead;
        if ( slot->linkNext != 0xFFFF )
            particle_Pool_64B79C[slot->linkNext].linkPrev = slotIndex;
        slot->linkPrev = 0xFFFF;
        *liveListHead = slotIndex;
    }
    slot->flags = emitterVars->init.flags;
    /* Equal-or-unordered test: a NaN spawnDiscRadius takes the no-scatter branch. */
    if ( !(emitterVars->init.spawnDiscRadius < 0.0f || emitterVars->init.spawnDiscRadius > 0.0f) )
    {
        slot->pos = *spawnPos;
    }
    else
    {
        /* Radial scatter: axisX rotated about (axisX x axisSide) by rand()%360
         * degrees, scaled by (rand()%100) * spawnDiscRadius / 100. pos.x uses the
         * unrounded scale, pos.y / pos.z the float-rounded copy. */
        math_Vec3Cross_568B20(&axis, &emitterVars->init.axisX, &emitterVars->init.axisSide);
        degrees = (float)(rand() % 360);
        math_QuatFromAxisAngle_568C50(&pitchQuat, &axis, degrees);
        math_QuatRotateVector_568D90(&pitchQuat, &emitterVars->init.axisX, &axis);
        radialOffsetExt = (double)(rand() % 100) * emitterVars->init.spawnDiscRadius / 100.0;
        radialOffset = (float)radialOffsetExt;
        slot->pos.x = (float)(radialOffsetExt * axis.x + spawnPos->x);
        slot->pos.y = (float)((double)radialOffset * axis.y + spawnPos->y);
        slot->pos.z = (float)((double)radialOffset * axis.z + spawnPos->z);
    }
    if ( emitterVars->init.axisXSpreadDeg )
    {
        /* (uint16)rand() % range, remainder truncated to int16, minus range/2
         * (signed division, rounds toward zero). */
        degrees = (float)((int16_t)((int)(uint16_t)rand() % emitterVars->init.axisXSpreadDeg)
                          - emitterVars->init.axisXSpreadDeg / 2);
        math_QuatFromUnitAxisAngle_568CE0(&pitchQuat, &emitterVars->init.axisX, degrees);
    }
    else
    {
        math_QuatFromAxisIndex_568BB0(&pitchQuat, 0, 0.0f);
    }
    if ( emitterVars->init.axisSideSpreadDeg )
    {
        degrees = (float)((int16_t)((int)(uint16_t)rand() % emitterVars->init.axisSideSpreadDeg)
                          - emitterVars->init.axisSideSpreadDeg / 2);
        math_QuatFromUnitAxisAngle_568CE0(&yawQuat, &emitterVars->init.axisSide, degrees);
    }
    else
    {
        math_QuatFromAxisIndex_568BB0(&yawQuat, 0, 0.0f);
    }
    math_QuatMultiply_568D10(&pitchQuat, &yawQuat, &spreadQuat);
    /* Equal-or-unordered test: a NaN velRandomness takes the unscaled branch. */
    if ( !(emitterVars->init.velRandomness < 0.0f || emitterVars->init.velRandomness > 0.0f) )
    {
        math_QuatRotateVector_568D90(&spreadQuat, &emitterVars->init.baseVel, &slot->vel);
    }
    else
    {
        speedScale = (float)((double)(rand() % 100) * emitterVars->init.velRandomness / 100.0
                             + 1.0
                             - (double)emitterVars->init.velRandomness / 2.0);
        math_QuatRotateVector_568D90(&spreadQuat, &emitterVars->init.baseVel, &axis);
        slot->vel.x = axis.x * speedScale;
        slot->vel.y = axis.y * speedScale;
        slot->vel.z = axis.z * speedScale;
    }
    /* Only the x add is guarded; y and z dereference baseVel unconditionally
     * (the only caller always passes &velocityFromTarget). */
    if ( baseVel )
        slot->vel.x = slot->vel.x + baseVel->x;
    slot->vel.y = slot->vel.y + baseVel->y;
    slot->vel.z = slot->vel.z + baseVel->z;
    lifetimeRandPct = rand() % 100;
    slot->lifetime = (float)((double)lifetimeRandPct * emitterVars->init.particleLifetimeRand / 100.0
                             + emitterVars->init.particleLifetime);
    if ( (emitterVars->init.flags & PARTICLE_FLAG_CHILD_OBJECTS) != 0 )
    {
        /* The float lifetime is written over +0x28..+0x2B (spriteFrameRate and
         * colorFrameEnd); nothing reads it back. */
        memcpy(&slot->spriteFrameRate, &slot->lifetime, sizeof(float));
        childInit.emitter = emitterVars;
        childInit.slot = slot;
        childInit.dt = 0.0f;
        childInit.renderPayload = NULL;
        slot->spriteFrameEnd = message_NewObject_46DB96(
            emitterVars->init.childHandler,
            &childInit,
            (enum message_FlagWord)(((emitterVars->init.flags & PARTICLE_FLAG_CHILD_FLAGWORD_2) != 0) + 1),
            0xFu);
        slot->spriteFramePos = message_Subscribe_46E8D2(0xFFFFu, slot->spriteFrameEnd);
    }
    else
    {
        slot->sprite.flags = 0;
        if ( (emitterVars->init.flags & PARTICLE_FLAG_RANDOM_UV_FLIP) != 0 )
            slot->sprite.flags |= (uint16_t)(rand() & PARTICLE_SPRITE_UV_RANDOM_MASK);
        slot->spriteFrameArray = emitterVars->init.spriteFrameArray;
        if ( emitterVars->init.spriteFrameCount <= 1u )
        {
            slot->spriteFrameEnd = 256;
            slot->spriteFrameRate = 0;
        }
        else
        {
            slot->spriteFrameEnd = (uint16_t)(emitterVars->init.spriteFrameCount << 8);
            /* Rate (8.8 frames/s): init.spriteFrameRate (zero-extended) with flags
             * 0x10 / 0x20, else end / lifetime rounded to float; truncated. */
            if ( (emitterVars->init.flags & (PARTICLE_FLAG_HOLD_LAST_FRAME | PARTICLE_FLAG_FIXED_FRAME_RATE)) != 0 )
                frameRate = (float)emitterVars->init.spriteFrameRate;
            else
                frameRate = (float)((double)slot->spriteFrameEnd / slot->lifetime);
            slot->spriteFrameRate = (uint16_t)(int32_t)frameRate;
        }
        slot->spriteFramePos = 0;
        slot->sprite.materialIdx = *slot->spriteFrameArray;
        slot->colorPaletteArray = emitterVars->init.colorPaletteArray;
        if ( emitterVars->init.colorAnimFrameCount )
        {
            slot->colorFrameEnd = (uint16_t)(emitterVars->init.colorAnimFrameCount << 8);
            /* Rate truncated from the unrounded quotient. */
            slot->colorFrameRate = (uint16_t)(int32_t)((double)slot->colorFrameEnd / slot->lifetime);
            slot->sprite.flags |= HAL_SPRITE_VERTEX_COLOR;
            memcpy(&slot->sprite.color, &slot->colorPaletteArray[0], sizeof(slot->sprite.color));
        }
        else
        {
            slot->colorFrameEnd = 256;
            slot->colorFrameRate = 0;
        }
        slot->colorFramePos = 0;
        slot->sprite.height = (float)((double)emitterVars->init.baseSize / 256.0);
        slot->sprite.width = slot->sprite.height;
        if ( !emitterVars->init.endSize || emitterVars->init.endSize == emitterVars->init.baseSize )
        {
            slot->sizeRate = 0;
        }
        else
        {
            slot->sizeRate = (int16_t)(int32_t)((double)((int)emitterVars->init.endSize - (int)emitterVars->init.baseSize)
                                                / slot->lifetime);
        }
        if ( (emitterVars->init.flags & PARTICLE_FLAG_TRANSLUCENT) != 0 )
            slot->sprite.flags |= HAL_SPRITE_TRANSLUCENT;
    }
    return slotIndex;
}

void __cdecl particle_TickList_4742CB(particle_emitter_vars *emitterVars, float dt,
                                      math_vec3 *worldDelta,
                                      struct hal_sprite_node **renderListHead,
                                      struct game_mission_render_payload *renderPayload)
{
    double pullScaleExt;
    uint16_t cursorFrame;
    particle_child_payload childRender;
    float dvY;
    float dvX;
    float globalDvX;
    float globalDvY;
    float globalDvZ;
    uint16_t slotIndex;
    float distSq;
    uint16_t actionIdx;
    float dist;
    float drag;
    particle_action_block **actions;
    uint16_t nextIndex;
    particle_slot *slot;
    float dvZ;

    drag = emitterVars->init.drag;
    actions = emitterVars->actionList;
    dvZ = 0.0f;
    dvY = 0.0f;
    dvX = 0.0f;
    /* nextIndex first counts the local blocks; the local pass is skipped when
     * there is none. */
    nextIndex = 0;
    for ( slotIndex = 0; actions[slotIndex]; ++slotIndex )
    {
        if ( actions[slotIndex]->isLocal )
        {
            ++nextIndex;
        }
        else
        {
            dvX = dvX + actions[slotIndex]->accel.x;
            dvY = dvY + actions[slotIndex]->accel.y;
            dvZ = dvZ + actions[slotIndex]->accel.z;
        }
    }
    globalDvX = dvX * dt;
    globalDvY = dvY * dt;
    globalDvZ = dvZ * dt;
    if ( !nextIndex )
        actions = NULL;
    for ( slotIndex = emitterVars->particleListHead; slotIndex != 0xFFFF; slotIndex = nextIndex )
    {
        slot = &particle_Pool_64B79C[slotIndex];
        nextIndex = slot->linkNext;
        slot->lifetime = slot->lifetime - dt;
        /* Expire when lifetime < 0 or unordered (NaN), or, in child mode, when the
         * child's subscription target is gone. */
        if ( !(slot->lifetime >= 0.0f)
          || ((slot->flags & PARTICLE_FLAG_CHILD_OBJECTS) != 0
              && message_GetSubscriptionTarget_46EACF(slot->spriteFramePos) == 0xFFFF) )
        {
            if ( (slot->flags & PARTICLE_FLAG_CHILD_OBJECTS) != 0 )
            {
                if ( message_GetSubscriptionTarget_46EACF(slot->spriteFramePos) != 0xFFFF )
                    message_DestroyObject_46E051(slot->spriteFrameEnd);
                message_ReleaseSubscription_46E945(slot->spriteFramePos);
            }
            if ( slot->linkPrev == 0xFFFF )
            {
                emitterVars->particleListHead = nextIndex;
                if ( nextIndex != 0xFFFF )
                    particle_Pool_64B79C[nextIndex].linkPrev = 0xFFFF;
            }
            else
            {
                particle_Pool_64B79C[slot->linkPrev].linkNext = nextIndex;
                if ( nextIndex != 0xFFFF )
                    particle_Pool_64B79C[nextIndex].linkPrev = slot->linkPrev;
            }
            slot->linkNext = particle_FreeListHead_64B770;
            if ( particle_FreeListHead_64B770 != 0xFFFF )
                particle_Pool_64B79C[particle_FreeListHead_64B770].linkPrev = slotIndex;
            slot->linkPrev = 0xFFFF;
            particle_FreeListHead_64B770 = slotIndex;
        }
        else
        {
            dvX = globalDvX;
            dvY = globalDvY;
            dvZ = globalDvZ;
            if ( actions )
            {
                for ( actionIdx = 0; actions[actionIdx]; ++actionIdx )
                {
                    if ( actions[actionIdx]->isLocal )
                    {
                        /* distSq from (slot.pos + emitter pos) to the centre, rounded to float. */
                        distSq = (float)(((double)slot->pos.x + emitterVars->init.pos.x - actions[actionIdx]->center.x)
                                         * ((double)slot->pos.x + emitterVars->init.pos.x - actions[actionIdx]->center.x)
                                       + ((double)slot->pos.y + emitterVars->init.pos.y - actions[actionIdx]->center.y)
                                         * ((double)slot->pos.y + emitterVars->init.pos.y - actions[actionIdx]->center.y)
                                       + ((double)slot->pos.z + emitterVars->init.pos.z - actions[actionIdx]->center.z)
                                         * ((double)slot->pos.z + emitterVars->init.pos.z - actions[actionIdx]->center.z));
                        /* Inside when distSq < radiusSq or unordered (NaN). */
                        if ( !(distSq >= actions[actionIdx]->radiusSq) )
                        {
                            dist = (float)sqrt(distSq);
                            /* distSq now holds the falloff (1 - d^2/r^2) * dt. */
                            distSq = (float)((1.0 - (double)distSq / actions[actionIdx]->radiusSq) * dt);
                            pullScaleExt = (double)actions[actionIdx]->pullStrength * distSq / dist;
                            dist = (float)pullScaleExt;
                            /* The unrounded pull is tested: 0 or unordered (NaN) skips. */
                            if ( pullScaleExt < 0.0 || pullScaleExt > 0.0 )
                            {
                                dvX = (float)(((double)actions[actionIdx]->center.x - slot->pos.x - emitterVars->init.pos.x) * dist + dvX);
                                dvY = (float)(((double)actions[actionIdx]->center.y - slot->pos.y - emitterVars->init.pos.y) * dist + dvY);
                                dvZ = (float)(((double)actions[actionIdx]->center.z - slot->pos.z - emitterVars->init.pos.z) * dist + dvZ);
                            }
                            dvX = (float)((double)actions[actionIdx]->accel.x * distSq + dvX);
                            dvY = (float)((double)actions[actionIdx]->accel.y * distSq + dvY);
                            dvZ = (float)((double)actions[actionIdx]->accel.z * distSq + dvZ);
                        }
                    }
                }
            }
            slot->vel.x = slot->vel.x + dvX;
            dvX = slot->vel.x * dt;
            slot->vel.y = slot->vel.y + dvY;
            dvY = slot->vel.y * dt;
            slot->vel.z = slot->vel.z + dvZ;
            dvZ = slot->vel.z * dt;
            /* Equal-or-unordered test: drag 0 or NaN applies no drag. */
            if ( drag < 0.0f || drag > 0.0f )
            {
                dvX = (float)(dvX - (double)dvX * drag);
                dvY = (float)(dvY - (double)dvY * drag);
                dvZ = (float)(dvZ - (double)dvZ * drag);
            }
            slot->pos.x = (float)((double)dvX + worldDelta->x + slot->pos.x);
            slot->pos.y = (float)((double)dvY + worldDelta->y + slot->pos.y);
            slot->pos.z = (float)((double)dvZ + worldDelta->z + slot->pos.z);
            if ( (slot->flags & PARTICLE_FLAG_CHILD_OBJECTS) != 0 )
            {
                /* Child particles are driven by their own object and are not linked
                 * into the sprite list. */
                if ( message_GetSubscriptionTarget_46EACF(slot->spriteFramePos) != 0xFFFF )
                {
                    childRender.emitter = emitterVars;
                    childRender.slot = slot;
                    childRender.dt = dt;
                    childRender.renderPayload = renderPayload;
                    message_PingTarget_46D80A(slot->spriteFrameEnd, MSG_EVENT_RENDER, &childRender);
                }
            }
            else
            {
                /* posX/Y/Z = ftol(pos * 256 * 4) truncated to int16; HAL reads posX / 256,
                 * so the quarter-scale simulation is drawn at full scale. */
                slot->sprite.posX = (int16_t)(int32_t)((double)slot->pos.x * 256.0 * 4.0);
                slot->sprite.posY = (int16_t)(int32_t)((double)slot->pos.y * 256.0 * 4.0);
                slot->sprite.posZ = (int16_t)(int32_t)((double)slot->pos.z * 256.0 * 4.0);
                /* Sprite frame cursor (8.8): pos = ftol(pos + rate * dt) on the unrounded
                 * sum. On an integer-frame change: pos >= end clamps to the last frame
                 * (PARTICLE_FLAG_HOLD_LAST_FRAME, rate -> 0) or wraps by -end. */
                cursorFrame = slot->spriteFramePos & 0xFF00;
                slot->spriteFramePos = (uint16_t)(int32_t)((double)slot->spriteFramePos
                                                          + (double)slot->spriteFrameRate * dt);
                if ( (slot->spriteFramePos & 0xFF00) != cursorFrame )
                {
                    if ( slot->spriteFramePos >= slot->spriteFrameEnd )
                    {
                        if ( (slot->flags & PARTICLE_FLAG_HOLD_LAST_FRAME) != 0 )
                        {
                            slot->spriteFramePos = (uint16_t)(slot->spriteFrameEnd - 256);
                            slot->spriteFrameRate = 0;
                        }
                        else
                        {
                            slot->spriteFramePos = (uint16_t)(slot->spriteFramePos - slot->spriteFrameEnd);
                        }
                    }
                    slot->sprite.materialIdx = slot->spriteFrameArray[slot->spriteFramePos >> 8];
                }
                /* Colour cursor: same update without wrap or clamp; the palette entry is
                 * copied as a dword on an integer-frame change. */
                cursorFrame = slot->colorFramePos & 0xFF00;
                slot->colorFramePos = (uint16_t)(int32_t)((double)slot->colorFramePos
                                                         + (double)slot->colorFrameRate * dt);
                if ( (slot->colorFramePos & 0xFF00) != cursorFrame )
                    memcpy(&slot->sprite.color, &slot->colorPaletteArray[slot->colorFramePos >> 8],
                           sizeof(slot->sprite.color));
                slot->sprite.width = (float)((double)slot->sizeRate / 256.0 * dt + slot->sprite.width);
                /* Clamp when width < 1e-4 or unordered (NaN). */
                if ( !(slot->sprite.width >= 0.000099999997f) )
                    slot->sprite.width = 0.000099999997f;
                slot->sprite.height = slot->sprite.width;
                if ( renderListHead )
                {
                    slot->sprite.next = *renderListHead;
                    if ( slot->sprite.next )
                        slot->sprite.next->prev = &slot->sprite;
                    slot->sprite.prev = NULL;
                    *renderListHead = &slot->sprite;
                }
            }
        }
    }
}
