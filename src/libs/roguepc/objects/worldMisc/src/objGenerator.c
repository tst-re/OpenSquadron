/**
 * @file objGenerator.c
 * @brief objGenerator message-object dispatcher -- a runtime spawn generator
 *        that periodically clones a named l3d box into a live world object.
 *
 * Faithful 1:1 port of ObjGenerator.c
 * (D:\Scoundrel\Code\RoguePC\src\Objects\ObjGenerator.c).
 */

#include <string.h>
#include "internal/worldMisc_internal.h"

int __cdecl objGenerator_HandleMessage_4A0BC0(struct message_object *self, uint16_t eventType, void *data)
{
    int v4;
    int8_t v5;
    char name[256];
    struct objGenerator_spawn nm = {0}; /* zero-initialised; every path sets nm.appearObj
                                            before it is read (avoids C4701) */
    uint8_t *strBase;
    void *box;
    float v10;
    float *v11;
    struct objGenerator_vars *vars;

    vars = (struct objGenerator_vars *)self->vars;
    switch (eventType) {
    case MSG_EVENT_INIT:
        v11 = (float *)data;
        vars->descriptor = (struct objGenerator_def *)data;
        vars->pose.position.x = v11[4];
        vars->pose.position.y = v11[5];
        vars->pose.position.z = v11[6];
        vars->pose.axisX.z = 0.0f;
        vars->pose.axisX.y = 0.0f;
        vars->pose.axisX.x = 0.0f;
        vars->pose.velocity.z = 0.0f;
        vars->pose.velocity.y = 0.0f;
        vars->pose.velocity.x = 0.0f;
        self->positionPtr = &vars->pose.position;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
        vars->outOfRangeTicks = 0;
        vars->spawnTimer = 0.0f;
        return 1;

    case MSG_EVENT_DESTROY:
        vars->descriptor->spawnedMsgId = 0xFFFFu;
        if (vars->descriptor->liveCount < vars->descriptor->totalQuota || vars->descriptor->totalQuota <= 0) {
            l3d_InsertObjectIntoGrid_4CA9D0(vars->descriptor, &vars->descriptor->spawnPosition);
        }
        return 1;

    case MSG_EVENT_TICK:
        v10 = *(float *)data;
        if (vars->descriptor->gameFlagGate) {
            if (vars->descriptor->gameFlagGate <= 0 || vars->descriptor->gameFlagGate > 128) {
                _assert(GEN_L3DPARAM_VALIDATEFLAG_GT_ZERO_AND_GEN_L3DPARAM_VALIDATEFLAG_LTEQ_MAX_GAME_FLAGS_5FE620,
                        OBJ_GENERATOR_C_5FE5E8, 135);
            }
            if (!mission_GameSystemFlags_70547F[vars->descriptor->gameFlagGate]) {
                return 1;
            }
        }
        if (vars->descriptor->counterGate) {
            if (vars->descriptor->counterGate <= 0 || vars->descriptor->counterGate > 128) {
                _assert(GEN_L3DPARAM_VALIDATECOUNTER_GT_ZERO_AND_GEN_L3DPARAM_VALIDATECOUNTER_LTEQ_MAX_GAME_COUNTERS_5FE6AC,
                        OBJ_GENERATOR_C_5FE674, 141);
            }
            if (mission_Counters_70525C[vars->descriptor->counterGate] < vars->descriptor->counterThreshold) {
                return 1;
            }
        }
        if (vars->descriptor->liveCount >= vars->descriptor->totalQuota && vars->descriptor->totalQuota > 0) {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
        if (vars->descriptor->spawnCount < vars->descriptor->burstLimit
            && (vars->descriptor->liveCount + vars->descriptor->spawnCount < vars->descriptor->totalQuota
                || vars->descriptor->totalQuota <= 0)) {
            if (vars->spawnTimer > 0.0f) {
                vars->spawnTimer = vars->spawnTimer - v10;
            } else {
                strBase = (uint8_t *)vars->descriptor + vars->descriptor->nameListOffset;
                if (!*strBase) {
                    _assert(TARGETS_NEQ_ZERO_5FE740, OBJ_GENERATOR_C_5FE708, 164);
                }
                if (vars->descriptor->useRandomName) {
                    ai_PipeStringPickRandom_4016D0((const char *)strBase, name);
                } else {
                    v4 = ai_PipeStringTokenN_401610((const char *)strBase, vars->descriptor->nameCursor, name);
                    vars->descriptor->nameCursor = v4;
                }
                box = l3d_FindBoxByName_4CBA48(name);
                v5 = *((uint8_t *)box + 2);
                switch (v5) {
                case 3:
                    nm.appearObj = box;
                    if (!box) {
                        _assert(NM_APPEAROBJ_NEQ_NULL_5FE788, OBJ_GENERATOR_C_5FE750, 176);
                    }
                    nm.spawnPoint = (math_vec3 *)((uint8_t *)box + 16);
                    break;
                case 6:
                    nm.appearObj = box;
                    if (!box) {
                        _assert(NM_APPEAROBJ_NEQ_NULL_5FE828, OBJ_GENERATOR_C_5FE7F0, 190);
                    }
                    nm.spawnPoint = (math_vec3 *)((uint8_t *)box + 16);
                    break;
                case 7:
                    nm.appearObj = box;
                    if (!box) {
                        _assert(NM_APPEAROBJ_NEQ_NULL_5FE7D8, OBJ_GENERATOR_C_5FE7A0, 183);
                    }
                    nm.spawnPoint = (math_vec3 *)((uint8_t *)box + 16);
                    break;
                default:
                    nm.appearObj = NULL;
                    break;
                }
                if (nm.appearObj && !ai_PointInActiveFrustum_4015A7(nm.spawnPoint, 2.0f)) {
                    nm.name = name;
                    nm.cloneTemplate = (struct l3d_object *)l3d_FindBoxByName_4CBA48(
                        (const char *)vars->descriptor + vars->descriptor->cloneParamOffset);
                    if (!nm.cloneTemplate) {
                        _assert(NM_L3DCLONEPARAM_NEQ_NULL_5FE878, OBJ_GENERATOR_C_5FE840, 203);
                    }
                    nm.liveCountPtr = &vars->descriptor->liveCount;
                    nm.spawnCountPtr = &vars->descriptor->spawnCount;
                    ++vars->descriptor->spawnCount;
                    /* nm is the clone handler's MSG_EVENT_INIT_FLOAT payload; the returned message id is ignored */
                    worldObjects_SpawnGeneratedObject_4C1145(&nm);
                    /* raw dword copy (mov edx,[eax+74h]); a float assignment would quieten signalling NaNs */
                    memcpy(&vars->spawnTimer, &vars->descriptor->respawnInterval, sizeof(vars->spawnTimer));
                }
            }
        }
        if (l3d_IsActiveCameraInRangeOf_4CC03B(&vars->pose.position)) {
            vars->outOfRangeTicks = 0;
        } else if (++vars->outOfRangeTicks > 20) {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
        return 1;

    case MSG_EVENT_7:
        ai_RelayEvent7AsHit_403C00(self, data);
        return 1;

    default:
        return 1;
    }
}
