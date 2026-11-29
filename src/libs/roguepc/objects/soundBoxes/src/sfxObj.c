/**
 * @file sfxObj.c
 * @brief Detached model-part physics-fragment message handler.
 *
 * Faithful port of sfxObj.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include "internal/soundBoxes_internal.h"

/*----- (00486C70) --------------------------------------------------------*/
/** @brief Accumulate a HOB part's world matrix by walking its parent chain. */
void __cdecl sfxObj_GetPartWorldMatrix_486C70(struct object_part *part, math_matrix4x3 *dst)
{
    math_matrix4x3 *outMatrix;                   /* [esp+0h] [ebp-70h] */
    int             flip;                        /* [esp+4h] [ebp-6Ch] */
    math_matrix4x3 *running;                     /* [esp+8h] [ebp-68h] */
    math_matrix4x3  scratch[2];                  /* [esp+10h] [ebp-60h] BYREF */

    flip = 0;
    if ( part->links[2] )
    {
        for ( running = &part->matrix; ; running = outMatrix )
        {
            part = (struct object_part *)part->links[2];
            if ( !part )
                break;
            if ( part->links[2] )
                outMatrix = &scratch[++flip & 1];
            else
                outMatrix = dst;
            math_MultiplyMatrix4x3_5682E0(&part->matrix, running, outMatrix);
        }
    }
    else
    {
        memcpy(dst, &part->matrix, 0x30u);
    }
}

/*----- (00486CFE) --------------------------------------------------------*/
/** @brief Random unit direction inside an upward cone (world is Y-down, so "up" is -Y). */
void __cdecl sfxObj_RandomUpConeDir_486CFE(math_vec3 *outDir, int16_t maxPitchDeg)
{
    float          degrees;                      /* [esp+0h] [ebp-3Ch] */
    float          degreesa;                     /* [esp+0h] [ebp-3Ch] */
    math_matrix4x3 rot;                          /* [esp+Ch] [ebp-30h] BYREF */

    degrees = (float)(rand() % maxPitchDeg);
    math_SetRotationMatrixX_568740(&rot, degrees);
    degreesa = (float)rand();
    math_RotateMatrixY_568790(&rot, degreesa);
    outDir->x = -rot.m[1];
    outDir->y = -rot.m[4];
    outDir->z = -rot.m[7];
}

/*----- (00486D5D) --------------------------------------------------------*/
int __cdecl sfxObj_HandleMessage_486D5D(struct message_object *self, uint16_t eventType, void *data)
{
    float worldX;
    float worldZ;
    math_vec3 point;
    math_matrix4x3 a;
    struct object_part *part;
    struct world_query_result outResult;
    math_quat q;
    struct message_object *v19;
    uint16_t a1;
    math_vec3 src;
    SFX_DETACH_VARS *vars;

    vars = (SFX_DETACH_VARS *)self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
        {
            struct sfxObj_detach_init_args *args = (struct sfxObj_detach_init_args *)data;

            if ((self->flagWord & 1) != 0)
                _assert(SIZEOF_SFX_DETACH_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FB288, SFX_OBJ_C_5FB258, 98);
            v19 = message_GetById_46E422(args->parentMsgId);
            vars->part = object_FindPartByName_471C50(&v19->target->header, args->partName, NULL);
            vars->subscriptionId = message_Subscribe_46E8D2(self->Id, args->parentMsgId);
            sfxObj_GetPartWorldMatrix_486C70(vars->part, &vars->partMatrix);
            vars->partOffset = args->partOffset;
            /* Integer-mov copy of the translation row (no float round trip). */
            memcpy(&vars->xform.position.x, &vars->partMatrix.m[9], sizeof(float));
            memcpy(&vars->xform.position.y, &vars->partMatrix.m[10], sizeof(float));
            memcpy(&vars->xform.position.z, &vars->partMatrix.m[11], sizeof(float));
            vars->partMatrix.m[9] = -vars->partOffset.x;
            vars->partMatrix.m[10] = -vars->partOffset.y;
            vars->partMatrix.m[11] = -vars->partOffset.z;
            vars->xform.velocity = args->velocity;
            vars->xform.axisX.y = 0.0f;
            vars->xform.axisX.x = 0.0f;
            vars->xform.axisX.z = 1.0f;
            vars->xform.axisY.z = 0.0f;
            vars->xform.axisY.x = 0.0f;
            vars->xform.axisY.y = 1.0f;
            vars->spinAxis.x = -vars->xform.velocity.z;
            vars->spinAxis.y = 0.0f;
            memcpy(&vars->spinAxis.z, &vars->xform.velocity.x, sizeof(float));
            /* x87 test ah,40h: 'equal OR NaN' takes this path in both compares. */
            if (!(vars->spinAxis.x < 0.0f || vars->spinAxis.x > 0.0f)
                && !(vars->spinAxis.z < 0.0f || vars->spinAxis.z > 0.0f))
                vars->spinAxis.x = 1.0f;
            math_Vec3Normalize_568A80(&vars->spinAxis);
            memcpy(&vars->spinRate, &args->spinRate, sizeof(float));
            memcpy(&vars->gravity, &args->gravity, sizeof(float));
            memcpy(&vars->lifeTimer, &args->lifeTimer, sizeof(float));
            memcpy(&vars->restitution, &args->restitution, sizeof(float));
            vars->settleTimer = 0.0f;
            if (vars->part->links[1])
            {
                *(void **)vars->part->links[1] = vars->part->links[0];
                if (*(void **)vars->part->links[1])
                    *((void **)vars->part->links[0] + 1) = vars->part->links[1];
            }
            else if (vars->part->links[0])
            {
                *((void **)vars->part->links[0] + 1) = NULL;
                *((void **)vars->part->links[2] + 3) = vars->part->links[0];
            }
            else
            {
                *((void **)vars->part->links[2] + 3) = NULL;
            }
            vars->part->links[2] = NULL;
            vars->part->links[1] = NULL;
            vars->part->links[0] = NULL;
            self->positionPtr = &vars->xform.position;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
            message_PingTarget_46D80A(self->Id, MSG_EVENT_PART_DRAW, NULL);
            return 1;
        }

        case MSG_EVENT_DESTROY:
            message_ReleaseSubscription_46E945(vars->subscriptionId);
            return 1;

        case MSG_EVENT_TICK:
        {
            float dt = *(float *)data;

            a1 = message_GetSubscriptionTarget_46EACF(vars->subscriptionId);
            if (a1 == 0xFFFF)
            {
                message_DestroyObject_46E051(self->Id);
                return 1;
            }
            if (!self->positionPtr)
                return 1;
            /* x87 test ah,1: 'less OR NaN' -- bounce-counted life without time decay. */
            if (!(vars->lifeTimer >= 0.0f) || (vars->lifeTimer = vars->lifeTimer - dt, vars->lifeTimer >= 0.0f))
            {
                float groundHeight;
                float reflectDot;
                float reflectDotScaled;
                float normalizedSpeed;

                vars->settleTimer = vars->settleTimer + dt;
                worldZ = vars->xform.position.z + vars->partOffset.z;
                worldX = vars->xform.position.x + vars->partOffset.x;
                groundHeight = world_QueryHeightAndNormal_4C8BA0(worldX, worldZ, &camera_QueryHeightAndNormalContext_7064A4, &outResult);
                /* The sum is kept unrounded (x87 fadd chain into fcompp). */
                if ((double)vars->xform.position.y + vars->partOffset.y + 0.0 > groundHeight)
                {
                    double reflectDotD;

                    normalizedSpeed = (float)math_Vec3NormalizeTo_568AC0(&src, &vars->xform.velocity);
                    /* dot * 2 is stored as a float, but the > 0 test uses the unrounded st0 (fst). */
                    reflectDotD = ((double)src.x * outResult.normal.x + (double)src.y * outResult.normal.y
                                   + (double)src.z * outResult.normal.z) * 2.0;
                    reflectDot = (float)reflectDotD;
                    reflectDotScaled = reflectDot;
                    if (reflectDotD > 0.0)
                    {
                        if (!(vars->settleTimer >= 0.25f)
                            && !((double)vars->xform.velocity.x * vars->xform.velocity.x
                                 + (double)vars->xform.velocity.z * vars->xform.velocity.z >= 0.040000003f))
                        {
                            normalizedSpeed = 0.0f;
                        }
                        vars->settleTimer = 0.0f;
                        {
                            /* Test on the unrounded product (fst): >= 0.01 rebounds, less OR NaN comes to rest. */
                            double p = (double)normalizedSpeed * vars->restitution;

                            normalizedSpeed = (float)p;
                            if (p >= 0.0099999998f)
                            {
                                if (!(vars->lifeTimer >= 0.0f))
                                {
                                    vars->lifeTimer = vars->lifeTimer + 1.0f;
                                    if (vars->lifeTimer >= 0.0f)
                                    {
                                        vars->lifeTimer = 0.0f;
                                        return 1;
                                    }
                                }
                                vars->xform.velocity.x = (src.x - reflectDotScaled * outResult.normal.x) * normalizedSpeed;
                                vars->xform.velocity.y = (src.y - reflectDotScaled * outResult.normal.y) * normalizedSpeed;
                                vars->xform.velocity.z = (src.z - reflectDotScaled * outResult.normal.z) * normalizedSpeed;
                                vars->spinAxis.x = -vars->xform.velocity.z;
                                vars->spinAxis.y = 0.0f;
                                memcpy(&vars->spinAxis.z, &vars->xform.velocity.x, sizeof(float));
                                if (!(vars->spinAxis.x < 0.0f || vars->spinAxis.x > 0.0f)
                                    && !(vars->spinAxis.z < 0.0f || vars->spinAxis.z > 0.0f))
                                    vars->spinAxis.x = 1.0f;
                                math_Vec3Normalize_568A80(&vars->spinAxis);
                                vars->spinRate = vars->spinRate * vars->restitution;
                            }
                            else
                            {
                                vars->xform.velocity.z = 0.0f;
                                vars->xform.velocity.y = 0.0f;
                                vars->xform.velocity.x = 0.0f;
                                vars->spinRate = 0.0f;
                            }
                        }
                    }
                }
                vars->xform.position.x = vars->xform.velocity.x * dt + vars->xform.position.x;
                vars->xform.position.y = vars->xform.velocity.y * dt + vars->xform.position.y;
                vars->xform.position.z = vars->xform.velocity.z * dt + vars->xform.position.z;
                vars->xform.velocity.y = vars->gravity * dt + vars->xform.velocity.y;
                {
                    float degrees = vars->spinRate * dt;

                    math_QuatFromUnitAxisAngle_568CE0(&q, &vars->spinAxis, degrees);
                    src = vars->xform.axisX;
                    math_QuatRotateVector_568D90(&q, &src, &vars->xform.axisX);
                    src = vars->xform.axisY;
                    math_QuatRotateVector_568D90(&q, &src, &vars->xform.axisY);
                    math_MatrixOrthonormalize_46F4C8((math_pose *)&vars->xform);
                }
            }
            else
            {
                a1 = message_GetSubscriptionTarget_46EACF(vars->subscriptionId);
                if (a1 != 0xFFFF)
                {
                    uint16_t pingId = a1;
                    struct sfxObj_part_expired_payload expiredPayload;

                    expiredPayload.msgId = self->Id;
                    expiredPayload.worldPos.x = vars->xform.position.x + vars->partOffset.x;
                    expiredPayload.worldPos.y = vars->xform.position.y + vars->partOffset.y;
                    expiredPayload.worldPos.z = vars->xform.position.z + vars->partOffset.z;
                    message_PingTarget_46D80A(pingId, MSG_EVENT_PART_EXPIRED, &expiredPayload);
                    if (expiredPayload.msgId == 0xFFFF)
                        self->positionPtr = NULL;
                }
                if (self->positionPtr)
                    message_DestroyObject_46E051(self->Id);
            }
            return 1;
        }

        case MSG_EVENT_PART_DRAW:
            part = vars->part;
            math_BuildMatrix4x3FromPose_46F260(&a, &vars->xform, 1.0f);
            math_TranslateMatrix_568580(&a, vars->partOffset.x, vars->partOffset.y, vars->partOffset.z);
            math_MultiplyMatrix4x3_5682E0(&a, &vars->partMatrix, &part->matrix);
            if (data)
            {
                point.x = vars->xform.position.x + vars->partOffset.x;
                point.y = vars->xform.position.y + vars->partOffset.y;
                point.z = vars->xform.position.z + vars->partOffset.z;
                if (view_IsVisibleInFrustum_569100(*(struct hal_scene_view **)data, NULL, &point, 5.0f, NULL))
                {
                    part->links[0] = **(void ***)data;
                    if (part->links[0])
                        *((void **)part->links[0] + 1) = part;
                    **(void ***)data = part;
                }
            }
            return 1;

        default:
            return 1;
    }
}

/*----- (00487627) --------------------------------------------------------*/
/** @brief Fill a detach descriptor with the default launch physics. */
void __cdecl sfxObj_SetDefaultDetachArgs_487627(struct sfxObj_detach_init_args *initData)
{
    sfxObj_RandomUpConeDir_486CFE(&initData->velocity, 45);
    initData->velocity.x = initData->velocity.x * 4.0f;
    initData->velocity.y = initData->velocity.y * 4.0f;
    initData->velocity.z = initData->velocity.z * 4.0f;
    initData->gravity = 8.0f;
    initData->spinRate = 360.0f;
    initData->restitution = 0.5f;
    initData->lifeTimer = -2.0f;
    initData->partOffset.x = 0.0f;
    initData->partOffset.y = -0.05f;
    initData->partOffset.z = 0.0f;
}

/*----- (004876B9) --------------------------------------------------------*/
/** @brief Spawn one detached model part as an independent physics fragment. */
uint16_t __cdecl sfxObj_SpawnDetachedPart_4876B9(struct sfxObj_detach_init_args *initData, struct message_object *self,
                                                 const char *anchorName)
{
    initData->parentMsgId = self->Id;
    initData->partName = anchorName;
    /* The priority byte (self + 25) is sign-extended (movsx) before the +1. */
    return message_NewObject_46DB96(
               (int (__cdecl *)(struct message_object *, enum message_event_type, void *))sfxObj_HandleMessage_486D5D,
               initData,
               2u, /* flag bit 1: 256-byte omem slot */
               (uint8_t)((int8_t)self->priority + 1));
}
