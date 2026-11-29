/**
 * @file wpnMissile.c
 * @brief Homing / cluster missile projectile driver.
 *
 * Port of wpn_missile.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 * Signatures, control flow, and struct field order mirror the original binary.
 *
 * Float compares are written so that a NaN operand takes the same branch as
 * the x87 fcomp / fnstsw / test sequence of the binary (an unordered result
 * sets C0 and C3). Float values the binary moves through an integer register
 * are copied as raw 32-bit words (WPN_MISSILE_COPY_F32).
 */

#include "internal/wpnMissile_internal.h"

int __cdecl wpnMissile_MissileHandler_4C6630(struct message_object *self, uint16_t eventType, void *data)
{
    const struct weapons_ProjectileSpawnData *spawn;
    const math_pose *spawnXform;
    float noseOffset;
    uint16_t lightId;
    int playerMsgId;
    uint16_t trailId;
    struct message_object *lockCell;
    int sourceMsgId;
    float groundY;
    double diff;
    float diffF;
    float distSq;
    struct message_object *targetObj;
    int targetMsgId;
    double scaledHp;
    float scaledHpF;
    uint16_t alsoSkipId;
    int weaponType;
    math_vec3 burstVelocity;
    math_pose targetPose;
    struct damage_event hit;
    uint16_t hitId;
    struct world_query_result outResult;
    float dt;
    math_vec3 trailOffset;
    struct particle_color *trailColor;
    struct tileLight_SpawnInit light;
    struct weapons_ProjectileCommand *cmd;
    struct damage_event *hitIn;
    struct message_query_hp_payload *query;
    struct wpnMissile_Instance *inst;

    inst = (struct wpnMissile_Instance *)self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            spawn = (const struct weapons_ProjectileSpawnData *)data;
            /* The size test is constant-false (sizeof(MISSILE_VARS) > 128): a
             * small-pool slot always reports; the spawner uses the 256-byte pool. */
            if ( (self->flagWord & 1) != 0 )
                _assert(SIZEOF_MISSILE_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_601FF8, WPN_MISSILE_C_601FC4, 469);
            inst->renderInstance = object_LookupAndAllocInstance_4706D7(weapons_ModelName_601CE0[spawn->weaponType]);
            if ( !inst->renderInstance )
                _assert(MV_INST_NEQ_NULL_602058, WPN_MISSILE_C_602024, 472);
            inst->renderInstance->header.lodDepths = wpnMissile_LodDepths_601FB0;
            self->positionPtr = &inst->position;
            self->target = inst->renderInstance;
            spawnXform = spawn->xform;
            inst->scale = spawn->scale;
            inst->forward = spawnXform->axisX;
            inst->right = spawnXform->axisY;
            inst->velocity.x = spawnXform->axisX.x * spawn->speed;
            inst->velocity.y = spawnXform->axisX.y * spawn->speed;
            inst->velocity.z = spawnXform->axisX.z * spawn->speed;
            /* Spawn ahead of the muzzle by the model bounding radius (scaled)
             * plus one 1/30 s step of velocity. */
            noseOffset = (float)(sqrt(inst->renderInstance->header.modelData->boundingRadiusSquared) * inst->scale.z);
            inst->position.x = spawnXform->axisX.x * noseOffset + spawnXform->position.x + inst->velocity.x * 1.0f / 30.0f;
            inst->position.y = spawnXform->axisX.y * noseOffset + spawnXform->position.y + inst->velocity.y * 1.0f / 30.0f;
            inst->position.z = spawnXform->axisX.z * noseOffset + spawnXform->position.z + inst->velocity.z * 1.0f / 30.0f;
            inst->speed = (float)math_Vec3Length_568A50(&inst->velocity);
            inst->speedAccel = 0.0f;
            inst->hp = spawn->power;
            inst->sourceMsgId = spawn->sourceMsgId;
            inst->timeAlive = 0.0f;
            inst->homingDelay = 0.2f;
            inst->weaponType = (uint16_t)spawn->weaponType;
            inst->hasLockOnEnabled = 0;
            inst->hasLockOn = 0;
            inst->lockOnLinkId = (uint16_t)-1;
            inst->hasReachedActivationTime = 0;
            inst->trackingTimer = 0.0f;
            inst->trackingPeriod = 0.0f;
            inst->trackingMode = WPN_MISSILE_TRACK_TERRAIN_AVOID;
            if ( (int16_t)inst->weaponType == 14 )
            {
                inst->maxActiveTime = 0.2f;
                inst->isCluster = 1;
            }
            else
            {
                inst->maxActiveTime = 3.0f;
                inst->isCluster = 0;
            }
            if ( game_CutsceneActive_7041CF )
                inst->maxActiveTime = 0.8f;
            inst->hasReceivedDestroy = 0;
            inst->clusterFanoutFlag = 0;
            inst->maneuverFactor = 5.0f;
            inst->maxSpeed = 5.0f;
            inst->isPlayerTarget = 0;
            inst->warningBeepTimer = 0.0f;
            inst->flybySourceIdx = (uint8_t)-1;
            inst->warningToneActive = 0;
            /* Attached dynamic light. The binary guards this with a
             * constant-true test, so the tileLightId = 0xFFFF branch is dead. */
            light.position = inst->position;
            light.radius = 1.3f;
            light.palette = weapons_LightsPalette_704070;
            light.animFrameStart = weapons_LightPaletteBand_601CD0[(int16_t)inst->weaponType];
            light.animFrameEnd = weapons_LightPaletteBand_601CD0[(int16_t)inst->weaponType] + 16;
            light.animSpeed = 60.0f;
            light.updateFlags = 0x100;
            light.pad12 = 0;    /* the binary stores updateFlags as a dword */
            lightId = message_NewObject_46DB96((int (__cdecl *)(struct message_object *, enum message_event_type, void *))tileLight_HandleMessage_4D40E1, &light, 2u, self->priority + 10);
            inst->tileLightId = lightId;
            weaponType = (int16_t)inst->weaponType;
            switch ( weaponType )
            {
                case 10:
                    goto LABEL_14;
                case 13:
                    trailColor = particle_ColorPalette_704CC8 + 96;
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[3], self);
                    playerMsgId = spawn->sourceMsgId;
                    if ( playerMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) && world_GetCraftSelectedCraftIdx_4D9D56(0) == 8 )
                    {
                        trailColor = particle_ColorPalette_704CC8 + 104;
                        if ( inst->tileLightId != 0xFFFF )
                        {
                            light.palette = weapons_LightsPalette_704070;
                            light.animFrameStart = 48;
                            light.animFrameEnd = 64;
                            light.animSpeed = 60.0f;
                            light.updateFlags = 0x102;
                            light.pad12 = 0;
                            message_PingTarget_46D80A(inst->tileLightId, MSG_EVENT_PRIVATE, &light);
                        }
                    }
                    break;
                case 14:
LABEL_14:
                    trailColor = particle_ColorPalette_704CC8 + 80;
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[3], self);
                    break;
                default:
                    trailColor = particle_ColorPalette_704CC8 + 88;
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[4], self);
                    break;
            }
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            trailOffset.y = 0.0f;
            trailOffset.x = 0.0f;
            trailOffset.z = -0.1f;
            trailId = sfxImpact_SpawnImpactTrail_47FFA3(self->Id, 0.03f, 12, &trailOffset, (struct trails_rgba *)trailColor, 0, 1u);
            inst->smokeStreamId = trailId;
            return 1;
        case MSG_EVENT_DESTROY:
            if ( inst->tileLightId != 0xFFFF )
                message_DestroyObject_46E051(inst->tileLightId);
            wpnMissile_StopWarningTone_4C7657(inst);
            if ( inst->flybySourceIdx != 255 )
            {
                snd_StopSource_58ADA8(&wpnMissile_Sources_64C608[inst->flybySourceIdx]);
                wpnMissile_ChannelStack_64C718[wpnMissile_ChannelStackTop_64C600++] = inst->flybySourceIdx;
            }
            if ( inst->hasLockOn == 1
              && inst->lockOnLinkId != 0xFFFF
              && message_FirstByCategory_46E464(inst->lockOnLinkId, 0) != 0xFFFF )
            {
                lockCell = message_GetById_46E422(inst->lockOnCellId);
                message_RemoveFromGroup_46D679(inst->lockOnCellId, lockCell);
            }
            object_DisposeInstance_4710E0(&inst->renderInstance->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(const float *)data;
            inst->timeAlive = inst->timeAlive + dt;
            if ( inst->timeAlive >= inst->homingDelay && inst->hasLockOnEnabled == 1 )
                inst->hasLockOn = 1;
            if ( inst->hasReachedActivationTime )
            {
                wpnMissile_BurnoutFallStep_4C7CD0(inst, dt);
                goto LABEL_60;
            }
            if ( inst->timeAlive >= inst->maxActiveTime )
            {
                inst->hasReachedActivationTime = 1;
                inst->speedAccel = 0.0f;
                wpnMissile_StopWarningTone_4C7657(inst);
                if ( inst->smokeStreamId != 0xFFFF )
                    sfxHolger_DestroyTrail_481352(inst->smokeStreamId);
                if ( inst->isCluster )
                {
                    /* The binary also pushes dt here; the callee never reads it. */
                    wpnMissile_ClusterFanout_4C7EC5(inst);
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            if ( !inst->hasLockOn || inst->lockOnLinkId == 0xFFFF )
                goto LABEL_43;
            hitId = message_FirstByCategory_46E464(inst->lockOnLinkId, 0);
            if ( hitId == 0xFFFF )
            {
                inst->hasLockOn = 0;
LABEL_43:
                inst->position.x = inst->velocity.x * dt + inst->position.x;
                inst->position.y = inst->velocity.y * dt + inst->position.y;
                inst->position.z = inst->velocity.z * dt + inst->position.z;
            }
            else
            {
                targetObj = message_GetById_46E422(hitId);
                if ( targetObj->target )
                {
                    /* Aim at the world bounding centre of the target model. */
                    qmemcpy(&targetPose, targetObj->positionPtr, sizeof(targetPose));
                    raytest_GetWorldBoundingCenter_466142(targetObj->target, &targetPose.position);
                    wpnMissile_HomingStep_4C767B(inst, &targetPose.position, dt);
                }
                else
                {
                    if ( !targetObj->positionPtr )
                        _assert(OBJ_POOL_NEQ_NULL_6020A0, WPN_MISSILE_C_60206C, 686);
                    wpnMissile_HomingStep_4C767B(inst, targetObj->positionPtr, dt);
                }
            }
            /* For the first second the shooter is excluded from the ray test. */
            if ( inst->timeAlive >= 1.0f )
                alsoSkipId = (uint16_t)-1;
            else
                alsoSkipId = inst->sourceMsgId;
            /* position, forward, right, velocity form a math_pose (ray
             * direction = velocity). */
            hitId = weapons_FindFirstTargetHit_4C3B73(
                        (const math_pose *)&inst->position,
                        self->Id,
                        dt,
                        alsoSkipId,
                        message_GroupIds_7071A0[14],
                        &outResult);
            if ( hitId != 0xFFFF )
            {
                sourceMsgId = inst->sourceMsgId;
                if ( sourceMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) )
                    ++mission_RunStats_7041D0.shotsHit;
                hit.projectileMsgId = self->Id;
                hit.senderTargetMsgId = inst->sourceMsgId;
                hit.weaponClass = inst->weaponType;
                hit.damageAmount = inst->hp;
                hit.impactOrigin = &outResult;
                message_PingTarget_46D80A(hitId, MSG_EVENT_HIT, &hit);
                /* The receiver writes 0xFFFF into projectileMsgId to detonate us. */
                if ( hit.projectileMsgId == 0xFFFF )
                    goto LABEL_62;
            }
LABEL_60:
            /* Y-down world: the missile is above ground while groundY > y.
             * Unordered (NaN) also detonates. */
            groundY = world_QueryHeightAndNormal_4C8BA0(
                          inst->position.x,
                          inst->position.z,
                          &camera_QueryHeightAndNormalContext_7064A4,
                          0);
            if ( !(groundY > inst->position.y) )
            {
                WPN_MISSILE_COPY_F32(inst->position.y, groundY);
LABEL_62:
                memset(&burstVelocity, 0, sizeof(burstVelocity));
                explosions_SpawnFireBurst_4C2D50(&inst->position);
                snd_PlayOneShot3D_58A6E3(0, &inst->position, &burstVelocity, 24.0f, 0.5f, 0, 33, 0x7Du, 0x50u);
                weapons_SpawnDeathLight_4C3C64(&inst->position);
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            if ( inst->tileLightId != 0xFFFF )
            {
                /* Move the attached light (updateFlags 1 = position + radius). */
                light.position = inst->position;
                light.radius = 1.3f;
                light.updateFlags = 1;
                light.pad12 = 0;
                message_PingTarget_46D80A(inst->tileLightId, MSG_EVENT_PRIVATE, &light);
            }
            /* Squared distance to the published audio eye: each delta is
             * squared as (unrounded delta) * (delta rounded to float). */
            diff = inst->position.x - audio_ListenerPos_707A80.x;
            diffF = (float)diff;
            distSq = (float)(diff * diffF);
            diff = inst->position.y - audio_ListenerPos_707A80.y;
            diffF = (float)diff;
            distSq = (float)(diff * diffF + distSq);
            diff = inst->position.z - audio_ListenerPos_707A80.z;
            diffF = (float)diff;
            distSq = (float)(diff * diffF + distSq);
            /* Camera fly-by loop (sound 51) from the shared 4-channel pool
             * while the missile is within 1.5 units of the eye. */
            if ( inst->flybySourceIdx == 255 )
            {
                if ( wpnMissile_ChannelStackTop_64C600 && !(distSq >= 2.25f) )
                {
                    inst->flybySourceIdx = wpnMissile_ChannelStack_64C718[--wpnMissile_ChannelStackTop_64C600];
                    snd_StartLoopSource3D_58AD55(
                        &wpnMissile_Sources_64C608[inst->flybySourceIdx],
                        &inst->position,
                        &inst->velocity,
                        1.5f,
                        0.5f,
                        15,
                        51,
                        0xAu,
                        0x50u,
                        0x14u);
                }
            }
            else if ( !(distSq > 2.25f) )
            {
                snd_Update3DSource_58A620(
                    &wpnMissile_Sources_64C608[inst->flybySourceIdx],
                    &inst->position,
                    &inst->velocity,
                    0x50u);
            }
            else
            {
                snd_StopSource_58ADA8(&wpnMissile_Sources_64C608[inst->flybySourceIdx]);
                wpnMissile_ChannelStack_64C718[wpnMissile_ChannelStackTop_64C600++] = inst->flybySourceIdx;
                inst->flybySourceIdx = (uint8_t)-1;
            }
            return 1;
        case MSG_EVENT_RENDER:
            math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(
                &inst->renderInstance->part0.matrix,
                (const math_pose *)&inst->position,
                &inst->scale);
            object_QueueIfVisible_4715B2(
                *(struct hal_scene_view **)data,
                &inst->renderInstance->header,
                &inst->position,
                1.0f);
            if ( inst->warningToneActive )
                snd_Update3DSource_58A620(&inst->warningTone, &inst->position, &inst->velocity, 0x28u);
            return 1;
        case MSG_EVENT_HIT:
            hitIn = (struct damage_event *)data;
            /* Only weaponType 11 is shot down by incoming damage. */
            if ( (int16_t)inst->weaponType == 11 )
            {
                if ( hitIn->impactOrigin )
                    explosions_SpawnFireBurstSized_4C300B(&hitIn->impactOrigin->position, 0.4f);
                snd_PlayOneShot3D_58A6E3(0, &inst->position, &inst->position, 20.0f, 0.4f, 0, 34, 0x78u, 0x50u);
                if ( hitIn->projectileMsgId != 0xFFFF )
                    message_DestroyObject_46E051(hitIn->projectileMsgId);
                message_DestroyObject_46E051(self->Id);
            }
            return 1;
        case MSG_EVENT_PROJECTILE_COMMAND:
            cmd = (struct weapons_ProjectileCommand *)data;
            switch ( cmd->command )
            {
                case WPN_MISSILE_CMD_LOCK_ON:
                    /* A cluster missile only records that its children lock on. */
                    if ( (int16_t)inst->weaponType == 14 )
                    {
                        inst->clusterFanoutFlag = 1;
                        return 1;
                    }
                    if ( cmd->targetMsgId != 0xFFFF )
                    {
                        if ( inst->lockOnLinkId == 0xFFFF )
                            inst->lockOnLinkId = message_AllocNode_46D35C(self);
                        if ( inst->lockOnLinkId != 0xFFFF )
                        {
                            targetObj = message_GetById_46E422(cmd->targetMsgId);
                            inst->lockOnCellId = message_AddToGroupSorted_46D459(inst->lockOnLinkId, targetObj);
                            if ( inst->lockOnCellId != 0xFFFF )
                            {
                                inst->hasLockOnEnabled = 1;
                                WPN_MISSILE_COPY_F32(inst->trackingPeriod, cmd->trackingPeriod);
                                if ( !(cmd->maxActiveTime >= 0.0f) )
                                    _assert(MC_MAXACTIVETIME_GTEQ_ZERO_6020E8, WPN_MISSILE_C_6020B4, 831);
                                if ( !(cmd->maxActiveTime < 0.0f || cmd->maxActiveTime > 0.0f) )
                                    inst->maxActiveTime = 12.0f;
                                else
                                    WPN_MISSILE_COPY_F32(inst->maxActiveTime, cmd->maxActiveTime);
                                if ( !cmd->trackingMode || cmd->trackingMode == 1 )
                                    inst->trackingMode = (signed char)cmd->trackingMode;
                                else
                                    inst->trackingMode = WPN_MISSILE_TRACK_TERRAIN_AVOID;
                                if ( cmd->lockParam0C > 0.0f )
                                    WPN_MISSILE_COPY_F32(inst->maxSpeed, cmd->lockParam0C);
                                if ( cmd->lockParam10 >= 0.0f )
                                    WPN_MISSILE_COPY_F32(inst->maneuverFactor, cmd->lockParam10);
                                targetMsgId = cmd->targetMsgId;
                                if ( targetMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) )
                                    inst->isPlayerTarget = 1;
                            }
                        }
                    }
                    break;
                case WPN_MISSILE_CMD_MAX_SPEED:
                    WPN_MISSILE_COPY_F32(inst->maxSpeed, cmd->value);
                    /* fall through: command 3 continues with the command 1 body */
                case WPN_MISSILE_CMD_DAMAGE_SCALE:
                    scaledHp = (double)inst->hp * cmd->value;
                    scaledHpF = (float)scaledHp;
                    if ( scaledHp > 65535.0f )
                        scaledHpF = 65535.0f;
                    inst->hp = (uint16_t)(int32_t)(scaledHpF);
                    return 1;
                case WPN_MISSILE_CMD_HOMING_DELAY:
                    WPN_MISSILE_COPY_F32(inst->homingDelay, cmd->value);
                    return 1;
                case WPN_MISSILE_CMD_MARK_DESTROY:
                    inst->hasReceivedDestroy = 1;
                    return 1;
                default:
                    /* Command 2 (laser lifetime) and unknown commands. */
                    return 1;
            }
            return 1;
        case MSG_EVENT_QUERY_HP:
            query = (struct message_query_hp_payload *)data;
            switch ( (int16_t)inst->weaponType )
            {
                case 10:
                case 11:
                    query->kindCode = 0x1002;
                    break;
                case 13:
                    query->kindCode = 0x1003;
                    break;
                case 14:
                    query->kindCode = 0x1004;
                    break;
                default:
                    return 1;
            }
            return 1;
        default:
            return 1;
    }
}

void __cdecl wpnMissile_StopWarningTone_4C7657(struct wpnMissile_Instance *inst)
{
    if ( inst->warningToneActive == 1 )
    {
        inst->warningToneActive = 0;
        snd_StopSource_58ADA8(&inst->warningTone);
    }
}

void __cdecl wpnMissile_HomingStep_4C767B(struct wpnMissile_Instance *inst, const math_vec3 *targetPos, float dt)
{
    double turnDeg;
    double clearanceExact;
    float distanceToTarget;
    float cosAngle;
    float invVz;
    float invVy;
    float invVx;
    math_vec3 worldUp;
    math_vec3 flatForward;
    float pitchStep;
    math_quat pitchQuat;
    math_vec3 pitchAxis;
    float clearance;
    float worldX;
    float probeY;
    float worldZ;
    float maxTurn;
    float pitchDegNeg;
    float pitchDegPos;
    math_vec3 axis;
    math_vec3 dst;
    float degrees;
    math_vec3 toTarget;
    math_quat q;

    inst->trackingTimer = inst->trackingTimer - dt;
    if ( !(inst->trackingTimer > 0.0f) )
    {
        WPN_MISSILE_COPY_F32(inst->trackingTimer, inst->trackingPeriod);
        toTarget.x = targetPos->x - inst->position.x;
        toTarget.y = targetPos->y - inst->position.y;
        toTarget.z = targetPos->z - inst->position.z;
        if ( inst->isPlayerTarget )
        {
            distanceToTarget = (float)math_Vec3Length_568A50(&toTarget);
            wpnMissile_ProximityBeepTick_4C7BFC(inst, distanceToTarget, dt);
        }
        if ( !(math_Vec3Length_568A50(&toTarget) >= 4.0f) )
            inst->trackingMode = WPN_MISSILE_TRACK_GUIDED;
        math_Vec3NormalizeTo_568AC0(&dst, &toTarget);
        math_Vec3Cross_568B20(&axis, &inst->forward, &dst);
        if ( math_Vec3Length_568A50(&axis) > 1.0e-5f )
        {
            maxTurn = inst->maneuverFactor * 30.0f * dt;
            cosAngle = (float)math_Vec3Dot_568B00(&dst, &inst->forward);
            turnDeg = math_Acos_568110(cosAngle) * 57.29578f;
            degrees = (float)turnDeg;
            /* The upper clamp compares the unrounded angle. */
            if ( turnDeg > maxTurn )
                WPN_MISSILE_COPY_F32(degrees, maxTurn);
            else if ( -maxTurn > degrees )
                degrees = -maxTurn;
            math_QuatFromAxisAngle_568C50(&q, &axis, degrees);
            math_QuatRotateVector_568D90(&q, &inst->forward, &dst);
            inst->forward = dst;
            math_QuatRotateVector_568D90(&q, &inst->right, &dst);
            inst->right = dst;
            math_MatrixOrthonormalize_46F4C8((math_pose *)&inst->position);
        }
        if ( inst->trackingMode == WPN_MISSILE_TRACK_TERRAIN_AVOID )
        {
            /* Ground probe ahead: offset = (1 / velocity) * 4 * 30 * dt per
             * axis, 0 for a zero or NaN component. probeY is computed but
             * not used by the query. */
            invVx = !(inst->velocity.x < 0.0f || inst->velocity.x > 0.0f) ? 0.0f : 1.0f / inst->velocity.x;
            worldX = invVx * 4.0f * (30.0f * dt) + inst->position.x;
            invVy = !(inst->velocity.y < 0.0f || inst->velocity.y > 0.0f) ? 0.0f : 1.0f / inst->velocity.y;
            probeY = invVy * 4.0f * (30.0f * dt) + inst->position.y;
            invVz = !(inst->velocity.z < 0.0f || inst->velocity.z > 0.0f) ? 0.0f : 1.0f / inst->velocity.z;
            worldZ = invVz * 4.0f * (30.0f * dt) + inst->position.z;
            clearanceExact = world_QueryHeightAndNormal_4C8BA0(
                                 worldX,
                                 worldZ,
                                 &camera_QueryHeightAndNormalContext_7064A4,
                                 0)
                           - inst->position.y;
            clearance = (float)clearanceExact;
            (void)probeY;
            (void)clearance;
            if ( !(clearanceExact >= 0.1f) )
            {
                pitchStep = (inst->maneuverFactor + 2.0f) * inst->speed * (30.0f * dt);
                WPN_MISSILE_COPY_F32(flatForward.x, inst->forward.x);
                flatForward.y = 0.0f;
                WPN_MISSILE_COPY_F32(flatForward.z, inst->forward.z);
                worldUp.x = 0.0f;
                worldUp.y = 1.0f;
                worldUp.z = 0.0f;
                math_Vec3Normalize_568A80(&flatForward);
                math_Vec3Cross_568B20(&pitchAxis, &worldUp, &flatForward);
                if ( math_Vec3Length_568A50(&pitchAxis) > 1.0e-6f )
                {
                    if ( !(pitchStep >= 0.0f) )
                    {
                        /* Negative (or NaN) step: clamp to -15 degrees. */
                        if ( !(pitchStep >= -15.0f) )
                            pitchDegNeg = -15.0f;
                        else
                            WPN_MISSILE_COPY_F32(pitchDegNeg, pitchStep);
                        math_QuatFromAxisAngle_568C50(&pitchQuat, &pitchAxis, pitchDegNeg);
                        math_QuatRotateVector_568D90(&pitchQuat, &inst->forward, &dst);
                        inst->forward = dst;
                        math_QuatRotateVector_568D90(&pitchQuat, &inst->right, &dst);
                        inst->right = dst;
                        math_MatrixOrthonormalize_46F4C8((math_pose *)&inst->position);
                    }
                    else if ( pitchStep > 0.0f )
                    {
                        /* Positive step: clamp to 15 degrees; a zero step skips. */
                        if ( pitchStep > 15.0f )
                            pitchDegPos = 15.0f;
                        else
                            WPN_MISSILE_COPY_F32(pitchDegPos, pitchStep);
                        math_QuatFromAxisAngle_568C50(&pitchQuat, &pitchAxis, pitchDegPos);
                        math_QuatRotateVector_568D90(&pitchQuat, &inst->forward, &dst);
                        inst->forward = dst;
                        math_QuatRotateVector_568D90(&pitchQuat, &inst->right, &dst);
                        inst->right = dst;
                        math_MatrixOrthonormalize_46F4C8((math_pose *)&inst->position);
                    }
                }
            }
        }
    }
    inst->speedAccel = inst->speedAccel + 0.4f;
    inst->speed = inst->speed + inst->speedAccel;
    if ( inst->speed > inst->maxSpeed )
        WPN_MISSILE_COPY_F32(inst->speed, inst->maxSpeed);
    inst->velocity.x = inst->forward.x * inst->speed;
    inst->velocity.y = inst->forward.y * inst->speed;
    inst->velocity.z = inst->forward.z * inst->speed;
    inst->position.x = inst->velocity.x * dt + inst->position.x;
    inst->position.y = inst->velocity.y * dt + inst->position.y;
    inst->position.z = inst->velocity.z * dt + inst->position.z;
}

void __cdecl wpnMissile_ProximityBeepTick_4C7BFC(struct wpnMissile_Instance *inst, float distanceToTarget, float dt)
{
    inst->warningBeepTimer = inst->warningBeepTimer - dt;
    if ( !(distanceToTarget > 6.0f) )
    {
        inst->warningBeepTimer = 0.0f;
        wpnMissile_StartWarningTone_4C7C8C(inst);
    }
    else if ( !(inst->warningBeepTimer > 0.0f) )
    {
        wpnMissile_StopWarningTone_4C7657(inst);
        inst->warningBeepTimer = distanceToTarget / 25.0f;
        snd_PlayOneShot3D_58A6E3(0, &inst->position, &inst->velocity, 24.0f, 0.1f, 0, 64, 0x7Fu, 0x28u);
    }
}

void __cdecl wpnMissile_StartWarningTone_4C7C8C(struct wpnMissile_Instance *inst)
{
    if ( !inst->warningToneActive )
    {
        inst->warningToneActive = 1;
        snd_StartLoopSource3D_58AD55(
            &inst->warningTone,
            &inst->position,
            &inst->velocity,
            24.0f,
            0.1f,
            7,
            65,
            1u,
            0x7Fu,
            0x28u);
    }
}

void __cdecl wpnMissile_BurnoutFallStep_4C7CD0(struct wpnMissile_Instance *inst, float dt)
{
    double angleExact;
    float cosAngle;
    math_vec3 axis;
    math_vec3 groundDir;
    math_quat q;
    float angleDeg;

    groundDir.x = 0.0f;
    groundDir.y = 1.0f;
    groundDir.z = 0.0f;
    cosAngle = (float)math_Vec3Dot_568B00(&groundDir, &inst->forward);
    angleExact = math_Acos_568110(cosAngle) * 57.29578f;
    angleDeg = (float)angleExact;
    if ( fabs(angleExact) > 1.0 )
    {
        math_Vec3Cross_568B20(&axis, &inst->forward, &groundDir);
        if ( math_Vec3Length_568A50(&axis) > 1.0e-5f )
        {
            /* angleDeg is nonzero here (|angle| > 1), so q is always built. */
            if ( angleDeg >= 0.0f )
            {
                if ( angleDeg > 0.0f )
                {
                    if ( angleDeg <= 15.0f )
                        math_QuatFromUnitAxisAngle_568CE0(&q, &axis, angleDeg);
                    else
                        math_QuatFromUnitAxisAngle_568CE0(&q, &axis, 15.0f);
                }
            }
            else if ( angleDeg >= -15.0f )
            {
                math_QuatFromUnitAxisAngle_568CE0(&q, &axis, angleDeg);
            }
            else
            {
                math_QuatFromUnitAxisAngle_568CE0(&q, &axis, -15.0f);
            }
            math_QuatRotateVector_568D90(&q, &inst->forward, &axis);
            inst->forward = axis;
            math_QuatRotateVector_568D90(&q, &inst->right, &axis);
            inst->right = axis;
            math_MatrixOrthonormalize_46F4C8((math_pose *)&inst->position);
        }
    }
    inst->speedAccel = inst->speedAccel + 0.4f;
    inst->velocity.x = inst->forward.x * inst->speed;
    inst->velocity.y = inst->forward.y * inst->speed + inst->speedAccel;
    inst->velocity.z = inst->forward.z * inst->speed;
    inst->position.x = inst->velocity.x * dt + inst->position.x;
    inst->position.y = inst->velocity.y * dt + inst->position.y;
    inst->position.z = inst->velocity.z * dt + inst->position.z;
}

char __cdecl wpnMissile_ClusterFanout_4C7EC5(struct wpnMissile_Instance *inst)
{
    float degrees;
    uint16_t childId;
    math_quat dst;
    math_pose xformPtr;
    math_quat a;
    math_vec3 axis;
    struct weapons_ProjectileCommand a3;
    math_quat q;
    int i;
    uint16_t outIds[8];

    if ( !inst->clusterFanoutFlag
      || (i = wpnMissile_RankClusterTargets_4C80F7(&inst->position, 7, 35.0f, 35.0f, outIds)) == 0 )
    {
        inst->clusterFanoutFlag = 0;
        i = 7;
    }
    if ( !i )
        return 0;
    a3.trackingPeriod = 0.0f;
    a3.maxActiveTime = 15.0f;
    a3.lockParam0C = 10.0f;
    a3.lockParam10 = 7.5f;
    a3.trackingMode = WPN_MISSILE_TRACK_TERRAIN_AVOID;
    xformPtr.position = inst->position;
    for ( i = 0; i < 7; ++i )
    {
        if ( i )
        {
            /* q (6.25-degree tilt) is built by the i == 0 pass. */
            degrees = (float)((double)i * 60.0f);
            math_QuatFromUnitAxisAngle_568CE0(&a, &inst->forward, degrees);
            math_QuatMultiply_568D10(&a, &q, &dst);
            math_QuatRotateVector_568D90(&dst, &inst->forward, &xformPtr.axisX);
            math_QuatRotateVector_568D90(&dst, &inst->right, &xformPtr.axisY);
            xformPtr.velocity = xformPtr.axisX;
        }
        else
        {
            xformPtr.axisX = inst->forward;
            xformPtr.axisY = inst->right;
            xformPtr.velocity = xformPtr.axisX;
            math_Vec3Cross_568B20(&axis, &inst->right, &inst->forward);
            math_QuatFromUnitAxisAngle_568CE0(&q, &axis, 6.25f);
        }
        childId = weapons_SpawnProjectile_4C3D33(
                      WPN_TYPE_MISSILE_FAST,
                      inst->sourceMsgId,
                      &xformPtr,
                      &wpnMissile_ClusterChildScale_601FB8,
                      0,
                      inst->speed,
                      1.0f);
        if ( inst->clusterFanoutFlag )
        {
            a3.command = WPN_MISSILE_CMD_LOCK_ON;
            a3.targetMsgId = outIds[i];
            message_PingTarget_46D80A(childId, MSG_EVENT_PROJECTILE_COMMAND, &a3);
        }
        a3.command = WPN_MISSILE_CMD_MARK_DESTROY;
        message_PingTarget_46D80A(childId, MSG_EVENT_PROJECTILE_COMMAND, &a3);
    }
    return 1;
}

int __cdecl wpnMissile_RankClusterTargets_4C80F7(
        const math_vec3 originAndForward[2],
        int maxOutCount,
        float maxRange,
        float coneHalfAngleDeg,
        uint16_t *outIds)
{
    int found;
    int src;
    struct ai_MultiCategorySearch searchBlock;
    uint8_t categories[8];

    categories[0] = 31;
    categories[1] = 5;
    categories[2] = 6;
    categories[3] = 7;
    categories[4] = (uint8_t)-1;
    searchBlock.origin = *originAndForward;
    searchBlock.coneAxis = originAndForward[1];
    WPN_MISSILE_COPY_F32(searchBlock.coneHalfAngleDeg, coneHalfAngleDeg);
    WPN_MISSILE_COPY_F32(searchBlock.maxRange, maxRange);
    searchBlock.minRange = 0.0f;
    searchBlock.excludeMsgId = (uint16_t)-1;
    searchBlock.categoryListPtr = categories;
    searchBlock.enforceStuckCheck = 1;
    found = ai_PickTargetFromMultiCategory_40318D(&searchBlock);
    if ( found > 0 && found < maxOutCount )
    {
        src = 0;
        while ( found < maxOutCount )
            searchBlock.resultIds[found++] = searchBlock.resultIds[src++];
    }
    memcpy(outIds, searchBlock.resultIds, 2 * maxOutCount);
    return found;
}

void __cdecl wpnMissile_InitChannelPool_4C81CD(void)
{
    int i;

    for ( i = 0; i < 4; ++i )
        wpnMissile_ChannelStack_64C718[i] = (uint8_t)i;
    wpnMissile_ChannelStackTop_64C600 = 4;
}
