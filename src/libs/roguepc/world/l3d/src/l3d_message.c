/**
 * @file l3d_message.c
 * @brief Default message handler for level objects spawned from a placement
 *        record.
 *
 * worldObjects_SpawnObject_4C0CB6 creates the object with
 * message_NewObject_46DB96(l3d_ObjectMessageHandler_4CC0FC, initData,
 * MSG_OMEM_SMALL, 0x28) for the level-object types that have no handler of
 * their own. The 128-byte vars block of the message object is an
 * l3d_object_vars.
 *
 * Payload of each event (data):
 *   MSG_EVENT_INIT    struct l3d_object * -- the placement record; it is
 *                     the initData passed to message_NewObject_46DB96 (the
 *                     record of an object, or of a box whose flags bit 7 is
 *                     set, viewed as l3d_object)
 *   MSG_EVENT_DESTROY unused
 *   MSG_EVENT_TICK    float * -- frame time in seconds
 *   MSG_EVENT_RENDER  render context whose first field is the
 *                     struct hal_scene_view *; the whole context is forwarded
 *                     to sfxHolger_RenderGlowAnchor_481D18
 *   MSG_EVENT_HIT     uint16_t * -- sender message id (0xFFFF = none)
 *
 * Original source file: l3d.c (RoguePC/src/world/l3d.c)
 */

#include "internal/l3d_internal.h"

int __cdecl l3d_ObjectMessageHandler_4CC0FC(struct message_object *self, enum message_event_type eventType, void *data)
{
    struct object_simple_instance *newInstance;
    char *modelName;
    char remappedName[16];
    struct l3d_object_vars *vars;
    struct l3d_object *def;
    float maxScale;

    vars = (struct l3d_object_vars *)self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            def = (struct l3d_object *)data; /* initData: the placement record */
            modelName = def->instanceName;
            if ( game_CutsceneActive_7041CF == 1
              && cutscene_RemapHiTextureToDst_42EDB4(def->instanceName, remappedName, &def->spawnPosition, 0) )
            {
                modelName = remappedName;
            }
            newInstance = object_LookupAndAllocInstance_4706D7(modelName);
            vars->instance = newInstance;
            if ( vars->instance )
            {
                vars->instance->header.flagWord |= OBJ_INST_RETENTION_LOCK;
                vars->position.x = def->spawnPosition.x;
                vars->position.y = def->spawnPosition.y;
                vars->position.z = def->spawnPosition.z;
                math_SetRotationMatrixX_568740(&vars->instance->part0.matrix, def->spawnEulerXYZ.x);
                math_RotateMatrixY_568790(&vars->instance->part0.matrix, def->spawnEulerXYZ.y);
                math_RotateMatrixZ_568870(&vars->instance->part0.matrix, def->spawnEulerXYZ.z);
                math_ScaleMatrix_5685F0(&vars->instance->part0.matrix,
                                        def->scaleXYZ.x, def->scaleXYZ.y, def->scaleXYZ.z);
                math_TranslateMatrix_568580(&vars->instance->part0.matrix,
                                            vars->position.x, vars->position.y, vars->position.z);
                self->positionPtr = &vars->position;
                self->target = vars->instance;
                message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
                vars->offscreenTicks = 0;
                vars->def = def;
                if ( vars->def->scaleXYZ.x >= (double)vars->def->scaleXYZ.y )
                {
                    if ( vars->def->scaleXYZ.x >= (double)vars->def->scaleXYZ.z )
                    {
                        maxScale = vars->def->scaleXYZ.x;
                    }
                    else
                    {
                        vars->instance->header.flagWord |= 0x800; /* Z is the largest */
                        maxScale = vars->def->scaleXYZ.z;
                    }
                }
                else if ( vars->def->scaleXYZ.z >= (double)vars->def->scaleXYZ.y )
                {
                    vars->instance->header.flagWord |= 0x800;     /* Z is the largest */
                    maxScale = vars->def->scaleXYZ.z;
                }
                else
                {
                    vars->instance->header.flagWord |= 0x400;     /* Y is the largest */
                    maxScale = vars->def->scaleXYZ.y;
                }
                vars->cullRadius = vars->instance->header.modelData->boundingRadius * maxScale;
                sfxHolger_BindCraftGlows_4815A1((struct sfxHolger_glow_anim *)vars->glow, vars->instance);
                return 1;
            }
            message_DestroyObject_46E051(self->Id);
            return 0;
        case MSG_EVENT_DESTROY:
            if ( vars->instance )
            {
                l3d_InsertObjectIntoGrid_4CA9D0(vars->def, &vars->def->spawnPosition);
                sfxHolger_FreeGlowAnchor_481B7B((struct sfxHolger_glow_anim *)vars->glow);
                object_DisposeInstance_4710E0(&vars->instance->header);
            }
            self->Id = (uint16_t)-1;
            return 1;
        case MSG_EVENT_TICK:
            /* data: float * -- frame time */
            if ( l3d_IsActiveCameraInRangeOf_4CC03B(&vars->position) )
            {
                vars->offscreenTicks = 0;
            }
            else if ( ++vars->offscreenTicks > 20 )
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            if ( vars->glow[0] != 255 )
                sfxHolger_TickGlowAnchor_481C4E((struct sfxHolger_glow_anim *)vars->glow, vars->instance, *(float *)data);
            return 1;
        case MSG_EVENT_RENDER:
            /* data: render context; its first field is the hal_scene_view * */
            if ( object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data,
                                              &vars->instance->header,
                                              &vars->position,
                                              vars->cullRadius)
              && vars->glow[0] != 255 )
                sfxHolger_RenderGlowAnchor_481D18((struct sfxHolger_glow_anim *)vars->glow, &vars->instance->header,
                                                   (struct game_mission_render_payload *)data);
            return 1;
        case MSG_EVENT_HIT:
            /* data: uint16_t * -- sender message id (0xFFFF = none) */
            if ( *(uint16_t *)data != 0xFFFF )
                *(uint16_t *)data = (uint16_t)-1;
            return 1;
        default:
            return 1;
    }
}
