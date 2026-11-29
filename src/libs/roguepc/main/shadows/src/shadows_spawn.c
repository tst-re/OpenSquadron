/**
 * @file shadows_spawn.c
 * @brief Self-contained shadow message objects: static decal and fading
 *        ground scorch.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 */
#include "internal/shadows_internal.h"

uint16_t __cdecl shadows_SpawnStaticDecal_488456(
        math_pose *xform,
        float dimX,
        float dimY,
        uint16_t textureClass)
{
    struct shadows_SpawnArgsA initData;

    /* INIT payload: struct shadows_SpawnArgsA (read during INIT only) */
    initData.xform = xform;
    initData.dimX = dimX;
    initData.dimY = dimY;
    initData.textureClass = textureClass;
    return message_NewObject_46DB96(shadows_HandlerStaticDecal_48848F, &initData, MSG_OMEM_SMALL, 10u);
}

int __cdecl shadows_HandlerStaticDecal_48848F(struct message_object *self, enum message_event_type eventType, void *data)
{
    struct shadows_MsgVarsA *vars;
    struct shadows_state *state;
    struct shadows_SpawnArgsA *initData;
    struct shadows_render_payload_view *renderData;

    vars = (struct shadows_MsgVarsA *)self->vars;
    switch ( (uint16_t)eventType )
    {
        case MSG_EVENT_INIT:
            initData = (struct shadows_SpawnArgsA *)data;
            state = shadows_AllocState_48785B(initData->dimX, initData->dimY, initData->textureClass);
            vars->state = state;
            if ( !state )
                goto destroy;
            state->lightSlant = 0.0f;
            state->fadeHeight = 100.0f;
            shadows_TickAndProject_487B58(NULL, NULL, initData->xform, state);
            state->halObject.flags = (state->halObject.flags & 0xF1FFFFFFu) | 0x08000000u; /* bits 25..27 := 4 */
            vars->cachedWorldPos.x = state->node.localTransform.m[9];
            vars->cachedWorldPos.y = state->node.localTransform.m[10];
            vars->cachedWorldPos.z = state->node.localTransform.m[11];
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[26], self);
            break;
        case MSG_EVENT_DESTROY:
            gsys_free_584960(vars->state);
            break;
        case MSG_EVENT_RENDER:
            renderData = (struct shadows_render_payload_view *)data;
            if ( l3d_IsActiveCameraInRangeOf_4CC03B(&vars->cachedWorldPos) )
            {
                shadows_TickAndProject_487B58(renderData->renderListSecondary, renderData->camera, NULL, vars->state);
                return 1;
            }
destroy:
            message_DestroyObject_46E051(self->Id);
            return 1;
        default:
            return 1;
    }
    return 1;
}

uint16_t __cdecl shadows_SpawnGroundAnchored_4885F3(
        float originX,
        float originZ,
        float dimX,
        float dimY,
        uint16_t textureClass)
{
    struct shadows_SpawnArgsB initData;

    /* INIT payload: struct shadows_SpawnArgsB (read during INIT only) */
    initData.originX = originX;
    initData.originZ = originZ;
    initData.dimX = dimX;
    initData.dimY = dimY;
    initData.textureClass = textureClass;
    return message_NewObject_46DB96(shadows_HandlerGroundAnchored_488632, &initData, MSG_OMEM_SMALL, 10u);
}

int __cdecl shadows_HandlerGroundAnchored_488632(struct message_object *self, enum message_event_type eventType, void *data)
{
    math_pose groundPose;
    struct shadows_SpawnArgsB *initData;
    float *dt;
    struct shadows_render_payload_view *renderData;
    struct shadows_MsgVarsB *vars;
    struct shadows_state *state;

    vars = (struct shadows_MsgVarsB *)self->vars;
    switch ( (uint16_t)eventType )
    {
        case MSG_EVENT_INIT:
            initData = (struct shadows_SpawnArgsB *)data;
            vars->fadeProgress = 1.0f;
            state = shadows_AllocState_48785B(initData->dimX, initData->dimY, initData->textureClass);
            vars->state = state;
            if ( !state )
                goto destroy;
            state->alphaScale = vars->fadeProgress;
            state->lightSlant = 0.0f;
            state->fadeHeight = 100.0f;
            groundPose.position.x = initData->originX;
            groundPose.position.y = 0.0f;
            groundPose.position.z = initData->originZ;
            groundPose.axisX.x = 0.0f;
            groundPose.axisX.y = 0.0f;
            groundPose.axisX.z = 1.0f;
            groundPose.axisY.x = 0.0f;
            groundPose.axisY.y = 1.0f;
            groundPose.axisY.z = 0.0f;
            shadows_TickAndProject_487B58(NULL, NULL, &groundPose, state);
            state->halObject.flags = (state->halObject.flags & 0xF1FFFFFFu) | 0x08000000u; /* bits 25..27 := 4 */
            vars->cachedWorldPos.x = state->node.localTransform.m[9];
            vars->cachedWorldPos.y = state->node.localTransform.m[10];
            vars->cachedWorldPos.z = state->node.localTransform.m[11];
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
            return 1;
        case MSG_EVENT_DESTROY:
            gsys_free_584960(vars->state);
            return 1;
        case MSG_EVENT_TICK:
            dt = (float *)data;
            vars->fadeProgress = vars->fadeProgress - 0.5f * *dt;
            /* fcomp 0.0 + test ah,41h: <= 0 or NaN destroys */
            if ( !(vars->fadeProgress > 0.0f) )
            {
destroy:
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            vars->state->alphaScale = vars->fadeProgress;
            return 1;
        case MSG_EVENT_RENDER:
            renderData = (struct shadows_render_payload_view *)data;
            shadows_TickAndProject_487B58(renderData->renderListSecondary, renderData->camera, NULL, vars->state);
            return 1;
        default:
            return 1;
    }
}
