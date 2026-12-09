/**
 * @file nonDestructibles.c
 * @brief Port of NonDestructibles.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\NonDestructibles.c) -- static
 *        world props (object types 0x33, 0x36, 0x44, 0x4B, 0x4F) with an
 *        out-of-range watchdog, an sfxHolger glow anchor, the type 0x4F
 *        proton-torpedo game event and the type 0x33 one-shot voice cue.
 *
 * Byte/word lvalue writes use the LOBYTE/HIBYTE shims.
 */

#include "internal/nonDestructibles_internal.h"

/*----- (004A0630) --------------------------------------------------------*/
int __cdecl nonDestructibles_HandleMessage_4A0630(struct message_object *self, uint16_t eventType, void *data)
{
    uint16_t flagWord;                           // ax
    uint16_t v4;                                 // dx
    uint16_t v5;                                 // ax
    uint16_t v6;                                 // dx
    uint32_t v7;                                 // ax
    int v9;                                      // [esp+0h] [ebp-20h]
    struct nondestr_def *def;                    // [esp+8h] [ebp-18h]
    float x;                                     // [esp+18h] [ebp-8h]
    struct nondestr_state *vars;                 // [esp+1Ch] [ebp-4h]

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            def = data;
            self->positionPtr = &vars->pose.position;
            math_SetRotationAxesFromAngles_46F626(
                &vars->pose,
                def->header.spawnEulerXYZ.x,
                def->header.spawnEulerXYZ.y,
                def->header.spawnEulerXYZ.z);
            vars->pose.position.x = def->header.spawnPosition.x;
            vars->pose.position.y = def->header.spawnPosition.y;
            vars->pose.position.z = def->header.spawnPosition.z;
            vars->pose.velocity.z = 0.0f;
            vars->pose.velocity.y = 0.0f;
            vars->pose.velocity.x = 0.0f;
            vars->watchdogCounter = 0;
            vars->def = def;
            vars->inst = object_LookupAndAllocInstance_4706D7(def->header.objCfg.instanceName);
            if ( !vars->inst )
                _assert(OBSTACLE_INST_NEQ_NULL_5FE5D0, NON_DESTRUCTABLES_C_5FE594, 150);
            flagWord = vars->inst->header.flagWord;
            LOBYTE(flagWord) = (uint8_t)(flagWord | 0x20);
            vars->inst->header.flagWord = flagWord;
            math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(
                &vars->inst->part0.matrix, &vars->pose, &vars->def->header.scaleXYZ);
            self->target = vars->inst;
            if ( vars->def->header.scaleXYZ.x >= vars->def->header.scaleXYZ.y )
            {
                if ( vars->def->header.scaleXYZ.x >= vars->def->header.scaleXYZ.z )
                {
                    x = vars->def->header.scaleXYZ.x;
                }
                else
                {
                    v6 = vars->inst->header.flagWord;
                    HIBYTE(v6) |= 8u;
                    vars->inst->header.flagWord = v6;
                    x = vars->def->header.scaleXYZ.z;
                }
            }
            else if ( vars->def->header.scaleXYZ.z >= vars->def->header.scaleXYZ.y )
            {
                v5 = vars->inst->header.flagWord;
                HIBYTE(v5) |= 8u;
                vars->inst->header.flagWord = v5;
                x = vars->def->header.scaleXYZ.z;
            }
            else
            {
                v4 = vars->inst->header.flagWord;
                HIBYTE(v4) |= 4u;
                vars->inst->header.flagWord = v4;
                x = vars->def->header.scaleXYZ.y;
            }
            vars->scaledBoundRadius = vars->inst->header.modelData->boundingRadius * x;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            if ( def->header.typeCode == 79 )
            {
                vars->categoryMarker = 1;
                if ( !def->buttonGateBool )
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[19], self);
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[6], self);
            }
            else
            {
                v7 = self->flagWord;
                HIBYTE(v7) |= 1u;
                self->flagWord = (uint16_t)v7;
                vars->categoryMarker = 0;
                if ( !def->buttonGateBool )
                    message_AddToGroupSorted_46D459(message_GroupIds_7071A0[21], self);
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
            }
            sfxHolger_BindCraftGlows_4815A1(&vars->animSub, vars->inst);
            vars->visibleLastFrame = 1;
            vars->triggerFired = 0;
            return 1;
        case MSG_EVENT_DESTROY:
            vars->def->header.spawnedMsgId = (uint16_t)-1;
            l3d_InsertObjectIntoGrid_4CA9D0(vars->def, &vars->pose.position);
            sfxHolger_FreeGlowAnchor_481B7B(&vars->animSub);
            object_DisposeInstance_4710E0(&vars->inst->header);
            return 1;
        case MSG_EVENT_TICK:
            if ( l3d_IsActiveCameraInRangeOf_4CC03B(&vars->pose.position) )
            {
                vars->watchdogCounter = 0;
            }
            else if ( ++vars->watchdogCounter > 0x14u )
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            if ( vars->visibleLastFrame && vars->animSub.typeAndFlags != 255 )
                sfxHolger_TickGlowAnchor_481C4E(&vars->animSub, vars->inst, *(float *)data);
            return 1;
        case MSG_EVENT_RENDER:
            vars->visibleLastFrame = (int8_t)object_QueueIfVisible_4715B2(
                *(struct hal_scene_view **)data,
                &vars->inst->header,
                &vars->pose.position,
                vars->scaledBoundRadius);
            if ( vars->visibleLastFrame && vars->animSub.typeAndFlags != 255 )
                sfxHolger_RenderGlowAnchor_481D18(&vars->animSub, &vars->inst->header, (struct game_mission_render_payload *)data);
            return 1;
        case MSG_EVENT_HIT:
            v9 = ((struct damage_event *)data)->weaponClass;
            if ( v9 != 7 )
            {
                if ( v9 == 13 && vars->categoryMarker == 1 )
                {
                    def = vars->def;
                    worldObjects_ApplyGameEvent_4C1717(
                        def->deathFx.flagId,
                        def->deathFx.flagValue,
                        def->deathFx.counterAId,
                        def->deathFx.counterADelta,
                        def->deathFx.counterBId,
                        def->deathFx.counterBDelta);
                }
                else
                {
                    sfxJens_SpawnProjectileImpactByType_485A4A(data);
                    nonDestructibles_PlaySound_4A0B21(vars, 0xCu);
                    nonDestructibles_TryFireOneShotTrigger_4A0B4F(vars, data);
                }
            }
            if ( ((struct damage_event *)data)->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(((struct damage_event *)data)->projectileMsgId);
            return 1;
        default:
            return 1;
    }
}

/*----- (004A0B21) --------------------------------------------------------*/
void __cdecl nonDestructibles_PlaySound_4A0B21(struct nondestr_state *obstacle, uint16_t soundId)
{
    snd_PlayOneShot3D_58A6E3(
        0,
        &obstacle->pose.position,
        &obstacle->pose.velocity,
        24.0f,
        0.80000001f,
        0,
        soundId,
        0x7Fu,
        0x50u);
}

/*----- (004A0B4F) --------------------------------------------------------*/
void __cdecl nonDestructibles_TryFireOneShotTrigger_4A0B4F(struct nondestr_state *obstacle, struct damage_event *payload)
{
    int senderTargetMsgId;                       // esi

    if ( obstacle->def->header.typeCode == 51 )
    {
        senderTargetMsgId = payload->senderTargetMsgId;
        if ( senderTargetMsgId == world_GetPlayerCraftMsgId_4D9D7D(0) && !obstacle->triggerFired )
        {
            obstacle->triggerFired = 1;
            speech_PlayConditional_48B44B(CUE_IT_MUST_BE_RAY_SHIELDED_347, 115, 0.0f, SPEECH_FLAG_IDLE_ONLY);
        }
    }
}
