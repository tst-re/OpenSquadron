/**
 * @file sfxImpact.c
 * @brief Craft-downstream impact FX: debris chunks + bound fire emitters,
 *        shock rings (base / force-feedback / oriented variants), random
 *        direction and scale helpers, and the impact-trail bridge into the
 *        sfxHolger trail handler.
 *
 * Original source file: sfxImpact.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include "internal/sfxImpact_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


//----- (0047EFC0) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnDebrisFireEmitter_47EFC0(
        uint16_t targetMsgId,
        math_pose *baseXform,
        float lifetime,
        float spawnRate,
        float scale)
{
    math_vec3 targetOffset; // [esp+0h] [ebp-90h] BYREF
    struct particle_emitter_init initData; // [esp+Ch] [ebp-84h] BYREF
    uint16_t emitterId; // [esp+8Ch] [ebp-4h]

    particle_SetupForSpawn_474B52(&initData, baseXform, 0);
    initData.spriteFrameArray = explosions_Explo2Mats_704120;
    initData.spriteFrameCount = 11;
    initData.spriteFrameRate = 7680;
    /* &particle_ColorPalette_704CC8[16] -- particle_ColorPalette_704CC8 is a
     * POINTER to the loaded 'part_pal' table and particle_color is 4 B, so the
     * 16th entry is at value + 16 * 4. Taking the address OF the pointer, or
     * offsetting by 16 bytes, both walk unrelated storage. */
    initData.colorPaletteArray = particle_ColorPalette_704CC8 + 16;
    initData.colorAnimFrameCount = 16;
    initData.flags |= 0x18u;
    if (!(lifetime >= 0.0f)) /* fcomp + test ah,1 at 0x47F00C: negative OR NaN */
    {
        initData.spriteFrameCount = 20;
        initData.spriteFrameRate = 0;
        initData.colorPaletteArray = 0;
        initData.colorAnimFrameCount = 0;
        initData.flags &= ~0x10u;
        lifetime = -lifetime;
    }
    initData.baseSize = (uint16_t)(int32_t)(scale / 8.0f * 256.0f);
    initData.endSize = (uint16_t)(int32_t)(scale / 6.0f * 256.0f);
    initData.reserved58 = 1.0f;
    memset(&initData.baseVel, 0, sizeof(initData.baseVel));
    initData.axisXSpreadDeg = 0;
    initData.axisSideSpreadDeg = 0;
    initData.spawnDiscRadius = 0.0f;
    initData.drag = 0.80000001f;
    initData.halObjectFlags |= 0x9000000u;
    initData.spawnRate = spawnRate;
    initData.particleLifetime = lifetime;
    emitterId = particle_SpawnEmitter_473344(&initData);
    if (targetMsgId != 0xFFFF)
    {
        memset(&targetOffset, 0, sizeof(targetOffset));
        particle_BindTarget_473404(emitterId, targetMsgId, &targetOffset, 0.0f);
    }
    return emitterId;
}

//----- (0047F124) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnDebrisChunk_47F124(
        math_vec3 *origin,
        math_vec3 *velocity,
        float spawnRate,
        float chunkScale,
        float lifetime)
{
    struct sfxImpact_debris_init_args initData; // [esp+0h] [ebp-14h] BYREF

    initData.origin = origin;
    initData.velocity = velocity;
    initData.lifetime = lifetime;
    initData.chunkScale = chunkScale;
    initData.spawnRate = spawnRate;
    return message_NewObject_46DB96(sfxImpact_HandleDebrisChunkMsg_47F169, &initData, MSG_OMEM_SMALL, 0xFu);
}

//----- (0047F169) --------------------------------------------------------
int __cdecl sfxImpact_HandleDebrisChunkMsg_47F169(struct message_object *self, enum message_event_type eventType, void *data)
{
    double groundY; // st7
    double dot2; // st7
    double bounceSpeedX87; // st7
    float emitterLifetime; // [esp+4h] [ebp-60h]
    float reflectDot2; // [esp+10h] [ebp-54h]
    float speed; // [esp+14h] [ebp-50h]
    float bounceSpeed; // [esp+14h] [ebp-50h]
    struct world_query_result outResult; // [esp+18h] [ebp-4Ch] BYREF
    math_quat q; // [esp+40h] [ebp-24h] BYREF
    float dt; // [esp+50h] [ebp-14h]
    math_vec3 dir; // [esp+54h] [ebp-10h] BYREF
    struct sfxImpact_debris_vars *vars; // [esp+60h] [ebp-4h]
    float degrees;

    vars = self->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
        {
            struct sfxImpact_debris_init_args *init = data;
            vars->xform.position = *init->origin;
            vars->xform.velocity = *init->velocity;
            vars->xform.axisX = vars->xform.velocity;
            vars->xform.axisX.z = 0.0f;
            /* test ah,40h on both compares (0x47F201, 0x47F214): NaN counts as equal to 0 */
            if (!(vars->xform.axisX.x < 0.0f || vars->xform.axisX.x > 0.0f)
                && !(vars->xform.axisX.z < 0.0f || vars->xform.axisX.z > 0.0f))
            {
                vars->xform.axisX.x = 0.0f;
                vars->xform.axisX.y = 0.0f;
                vars->xform.axisX.z = 1.0f;
                vars->tumbleRateDeg = 360.0f;
            }
            else
            {
                /* math_Vec3Normalize returns the length as an x87 value (long double
                 * here); the product is formed at that precision and rounded to
                 * float once on the store -- no intermediate float rounding. */
                vars->tumbleRateDeg = (float)(math_Vec3Normalize_568A80(&vars->xform.axisX) * 360.0f);
            }
            vars->xform.axisY.x = 0.0f;
            vars->xform.axisY.z = 0.0f;
            vars->xform.axisY.y = 1.0f;
            self->positionPtr = &vars->xform.position;
            vars->tumbleAxis.x = -vars->xform.velocity.z;
            vars->tumbleAxis.y = 0.0f;
            vars->tumbleAxis.z = vars->xform.velocity.x;
            /* test ah,40h (0x47F2B3, 0x47F2C6): NaN counts as equal to 0 */
            if (!(vars->tumbleAxis.x < 0.0f || vars->tumbleAxis.x > 0.0f)
                && !(vars->tumbleAxis.z < 0.0f || vars->tumbleAxis.z > 0.0f))
                vars->tumbleAxis.x = 1.0f;
            math_Vec3Normalize_568A80(&vars->tumbleAxis);
            vars->gravityY = 4.0f;
            vars->drag = 0.0f;
            vars->bounceRestitution = 0.5f;
            vars->age = 2.0f;
            vars->bounceAccum = 0.0f;
            vars->meshScale = 0.050000001f * init->chunkScale;
            if (vars->meshScale >= 0.0f && (rand() & 3) != 0)
            {
                vars->meshInstance = object_LookupAndAllocInstance_4706D7(DEBRIS1_5FACF8);
            }
            else
            {
                if (!(vars->meshScale >= 0.0f)) /* test ah,1 at 0x47F353: < 0 OR NaN */
                    init->chunkScale = -init->chunkScale;
                vars->gravityY = 0.0f;
                vars->drag = 0.80000001f;
                vars->meshInstance = 0;
                vars->age = vars->age / 2.0f;
            }
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
            if (vars->meshInstance)
                emitterLifetime = init->lifetime;
            else
                emitterLifetime = -init->lifetime;
            vars->emitterId = sfxImpact_SpawnDebrisFireEmitter_47EFC0(
                                  self->Id,
                                  (math_pose *)self->positionPtr,
                                  emitterLifetime,
                                  init->spawnRate,
                                  init->chunkScale);
            return 1;
        }
        case MSG_EVENT_DESTROY:
            if (vars->meshInstance)
                object_DisposeInstance_4710E0(&vars->meshInstance->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(float *)data;
            if (vars->age >= 0.0f)
            {
                vars->age = vars->age - dt;
                if (!(vars->age >= 0.0f)) /* test ah,1 at 0x47F467: < 0 OR NaN */
                {
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                }
            }
            vars->bounceAccum = vars->bounceAccum + dt;
            groundY = world_QueryHeightAndNormal_4C8BA0(
                          vars->xform.position.x,
                          vars->xform.position.z,
                          &camera_QueryHeightAndNormalContext_7064A4,
                          &outResult);
            if (groundY >= vars->xform.position.y)
                goto LABEL_38;
            if (world_IsWaterAt_4CA7E6(vars->xform.position.x, vars->xform.position.z))
            {
                sfxJens_DispatchSurfaceImpact_4839D9(&vars->xform.position, &vars->xform.axisX.x, 0xFFFFu);
                vars->age = 0.0f;
                return 1;
            }
            speed = (float)math_Vec3NormalizeTo_568AC0(&dir, &vars->xform.velocity);
            dot2 = (dir.x * outResult.normal.x + dir.y * outResult.normal.y + dir.z * outResult.normal.z) * 2.0f;
            reflectDot2 = (float)dot2;
            if (!(dot2 > 0.0)) /* test ah,41h at 0x47F541: <= 0 OR NaN skips the bounce */
                goto LABEL_38;
            /* both tests take NaN as true (0x47F558, 0x47F57F: test ah,1) */
            if (!(vars->bounceAccum >= 0.25f)
                && !(vars->xform.velocity.x * vars->xform.velocity.x + vars->xform.velocity.z * vars->xform.velocity.z >= 0.040000003f))
            {
                speed = 0.0f;
            }
            vars->bounceAccum = 0.0f;
            bounceSpeedX87 = speed * vars->bounceRestitution;
            bounceSpeed = (float)bounceSpeedX87;
            if (bounceSpeedX87 >= 0.0099999998f) /* flt_5C068C = 0x3C23D70A (0.01f) */
            {
                if (!(vars->age >= 0.0f)) /* entered when age < 0 OR NaN (0x47F5DC) */
                {
                    vars->age = vars->age + 1.0f;
                    if (vars->age >= 0.0f)
                    {
                        vars->age = 0.0f;
                        return 1;
                    }
                }
                vars->xform.velocity.x = (dir.x - reflectDot2 * outResult.normal.x) * bounceSpeed;
                vars->xform.velocity.y = (dir.y - reflectDot2 * outResult.normal.y) * bounceSpeed;
                vars->xform.velocity.z = (dir.z - reflectDot2 * outResult.normal.z) * bounceSpeed;
            }
            else
            {
                vars->xform.velocity.z = 0.0f;
                vars->xform.velocity.y = 0.0f;
                vars->xform.velocity.x = 0.0f;
            }
LABEL_38:
            vars->xform.position.x = vars->xform.velocity.x * dt + vars->xform.position.x;
            vars->xform.position.y = vars->xform.velocity.y * dt + vars->xform.position.y;
            vars->xform.position.z = vars->xform.velocity.z * dt + vars->xform.position.z;
            vars->xform.velocity.y = vars->gravityY * dt + vars->xform.velocity.y;
            vars->xform.velocity.x = vars->xform.velocity.x - vars->xform.velocity.x * vars->drag * dt;
            vars->xform.velocity.y = vars->xform.velocity.y - vars->xform.velocity.y * vars->drag * dt;
            vars->xform.velocity.z = vars->xform.velocity.z - vars->xform.velocity.z * vars->drag * dt;
            degrees = vars->tumbleRateDeg * dt;
            math_QuatFromUnitAxisAngle_568CE0(&q, &vars->tumbleAxis, degrees);
            dir = vars->xform.axisX;
            math_QuatRotateVector_568D90(&q, &dir, &vars->xform.axisX);
            dir = vars->xform.axisY;
            math_QuatRotateVector_568D90(&q, &dir, &vars->xform.axisY);
            math_MatrixOrthonormalize_46F4C8((math_pose *)vars);
            return 1;
        case MSG_EVENT_RENDER:
            if (vars->meshInstance)
            {
                math_BuildMatrix4x3FromPose_46F260(&vars->meshInstance->part0.matrix, &vars->xform, vars->meshScale);
                object_QueueIfVisible_4715B2(*(void **)data, &vars->meshInstance->header, &vars->xform.position, 1.0f);
            }
            return 1;
        default:
            return 1;
    }
}

//----- (0047F7D4) --------------------------------------------------------
void __cdecl sfxImpact_BuildRandomDirVec_47F7D4(
        math_vec3 *outScaled,
        math_vec3 *outUnitDir,
        float scale,
        int pitchRangeDeg,
        int tiltPitchDeg,
        int tiltYawDeg)
{
    float degrees; // [esp+0h] [ebp-3Ch]
    float degreesa; // [esp+0h] [ebp-3Ch]
    float degreesb; // [esp+0h] [ebp-3Ch]
    float degreesc; // [esp+0h] [ebp-3Ch]
    int randPitchDeg; // [esp+8h] [ebp-34h]
    math_matrix4x3 m; // [esp+Ch] [ebp-30h] BYREF

    if (pitchRangeDeg)
        randPitchDeg = rand() % pitchRangeDeg;
    else
        randPitchDeg = 0;
    degrees = (float)randPitchDeg;
    math_SetRotationMatrixX_568740(&m, degrees);
    degreesa = (float)rand();
    math_RotateMatrixY_568790(&m, degreesa);
    if (tiltPitchDeg)
    {
        degreesb = (float)tiltPitchDeg;
        math_RotateMatrixX_5686B0(&m, degreesb);
    }
    if (tiltYawDeg)
    {
        degreesc = (float)tiltYawDeg;
        math_RotateMatrixY_568790(&m, degreesc);
    }
    outUnitDir->x = -m.m[1];
    outUnitDir->y = -m.m[4];
    outUnitDir->z = -m.m[7];
    outScaled->x = outUnitDir->x * scale;
    outScaled->y = outUnitDir->y * scale;
    outScaled->z = outUnitDir->z * scale;
}

//----- (0047F894) --------------------------------------------------------
void __cdecl sfxImpact_BuildRandomDirVecPitchBand_47F894(
        math_vec3 *outScaled,
        math_vec3 *outUnitDir,
        float scale,
        int pitchRangeDeg,
        int pitchMinDeg,
        int tiltPitchDeg,
        int tiltYawDeg)
{
    float degrees; // [esp+0h] [ebp-40h]
    float degreesa; // [esp+0h] [ebp-40h]
    float degreesb; // [esp+0h] [ebp-40h]
    float degreesc; // [esp+0h] [ebp-40h]
    int randPitchDeg; // [esp+Ch] [ebp-34h]
    math_matrix4x3 m; // [esp+10h] [ebp-30h] BYREF

    if (pitchRangeDeg)
        randPitchDeg = rand() % pitchRangeDeg;
    else
        randPitchDeg = 0;
    degrees = (float)(randPitchDeg + pitchMinDeg);
    math_SetRotationMatrixX_568740(&m, degrees);
    degreesa = (float)rand();
    math_RotateMatrixY_568790(&m, degreesa);
    if (tiltPitchDeg)
    {
        degreesb = (float)tiltPitchDeg;
        math_RotateMatrixX_5686B0(&m, degreesb);
    }
    if (tiltYawDeg)
    {
        degreesc = (float)tiltYawDeg;
        math_RotateMatrixY_568790(&m, degreesc);
    }
    outUnitDir->x = -m.m[1];
    outUnitDir->y = -m.m[4];
    outUnitDir->z = -m.m[7];
    outScaled->x = outUnitDir->x * scale;
    outScaled->y = outUnitDir->y * scale;
    outScaled->z = outUnitDir->z * scale;
}

//----- (0047F95D) --------------------------------------------------------
void __cdecl sfxImpact_ScaleVecByRandomFactor_47F95D(math_vec3 *inOutVec3, float minFactor, float maxFactor)
{
    float factor; // [esp+4h] [ebp-4h]

    factor = (float)(rand() & 0xFFF) * (maxFactor - minFactor) / 4095.0f + minFactor;
    inOutVec3->x = inOutVec3->x * factor;
    inOutVec3->y = inOutVec3->y * factor;
    inOutVec3->z = inOutVec3->z * factor;
}

//----- (0047F9B6) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnShockRing_47F9B6(
        enum sfxImpact_shock_ring_type typeFlags,
        const math_pose *xform,
        const struct hal_color_rgba *color,
        float baseScale,
        float peakScale,
        float lifetime)
{
    uint16_t result; // ax
    struct sfxImpact_shock_ring_init_args initData; // [esp+0h] [ebp-18h] BYREF

    result = game_LowFxMode_64AF0C;
    if (!game_LowFxMode_64AF0C || (unsigned int)typeFlags > SHOCK_RING_BIG || game_levelId_704264 == GAME_LV_LEC_LOGO)
    {
        initData.xform = xform;
        initData.color = color;
        initData.typeFlags = typeFlags;
        initData.baseScale = baseScale;
        initData.peakScale = peakScale;
        initData.lifetime = lifetime;
        return message_NewObject_46DB96(sfxImpact_HandleShockRingMsg_47FA1B, &initData, MSG_OMEM_SMALL, 0xFu);
    }
    return result;
}

//----- (0047FA1B) --------------------------------------------------------
int __cdecl sfxImpact_HandleShockRingMsg_47FA1B(struct message_object *obj, enum message_event_type eventType, void *data)
{
    int fireFrame; // eax
    int ionFrame; // eax
    float cullRadius; // [esp+4h] [ebp-6Ch]
    double pulseBaseScale; // [esp+10h] [ebp-60h]
    double halfSineBaseScale; // [esp+18h] [ebp-58h]
    math_matrix4x3 spinMatrix; // [esp+2Ch] [ebp-44h] BYREF
    math_vec3 scaleXYZ; // [esp+5Ch] [ebp-14h] BYREF
    float ringScale; // [esp+68h] [ebp-8h]
    struct sfxImpact_shock_ring_vars *vars; // [esp+6Ch] [ebp-4h]

    vars = obj->vars;
    switch (eventType)
    {
        case MSG_EVENT_INIT:
        {
            struct sfxImpact_shock_ring_init_args *init = data;
            qmemcpy(&vars->xform, init->xform, sizeof(vars->xform));
            obj->positionPtr = &vars->xform.position;
            vars->typeFlags = init->typeFlags;
            /* Only the low byte selects the model variant; bit 15
             * (SHOCK_RING_FLAG_PULSE) rides along in the same word and must be
             * masked out of the index. The export drops the mask; 0x47FA85 is
             * `mov ecx,[eax+38h] / and ecx,0FFh / mov edx,[ecx*4+5FA808h]`.
             * Unmasked, a pulse ring indexes element 0x8002 and the resulting
             * garbage name never matches, so the lookup returns NULL and the
             * flag write below faults. */
            vars->instance = object_LookupAndDeepCopy_470C63(
                shockResourceNames_5FA808[vars->typeFlags & 0xFF]);
            vars->instance->extra0.flags = vars->instance->extra0.flags & 0xF03FFFFF | 0x9000000;
            vars->baseScale = 1.0f * init->baseScale;
            vars->peakScaleDelta = init->peakScale - init->baseScale;
            vars->age = 1.0f;
            vars->spinRate = 640.0f;
            vars->spinAngle = 0.0f;
            vars->fadeRate = 1.0f / init->lifetime;
            if (init->color)
            {
                vars->color = *init->color;
            }
            else
            {
                /* NULL colour: r,g,b = 255; the alpha byte is not written here,
                 * RENDER sets it every frame. */
                vars->color.r = (uint8_t)-1;
                vars->color.g = (uint8_t)-1;
                vars->color.b = (uint8_t)-1;
            }
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], obj);
            return 1;
        }
        case MSG_EVENT_DESTROY:
            object_DisposeInstance_4710E0(&vars->instance->header);
            return 1;
        case MSG_EVENT_TICK:
        {
            float dt = *(float *)data;
            vars->age = vars->age - *(float *)data * vars->fadeRate;
            if (vars->age > 0.0f)
            {
                vars->spinAngle = vars->spinRate * dt + vars->spinAngle;
                return 1;
            }
            else
            {
                message_DestroyObject_46E051(obj->Id);
                return 1;
            }
        }
        case MSG_EVENT_RENDER:
            vars->color.a = (uint8_t)(int32_t)(255.0f * vars->age);
            object_RetintInstance_470E81(vars->instance, &vars->color);
            /* Low byte only, exactly as the INIT lookup above: the binary
             * masks before each of these two compares --
             *   0x47FC03: 8b 42 38 / 25 ff 00 00 00 / 83 f8 02
             *   0x47FC4B: 8b 42 38 / 25 ff 00 00 00 / 83 f8 03
             * while the pulse test that follows deliberately does not
             * (0x47FC94: 25 00 80 00 00). Callers OR in 0x8000 at 13 sites,
             * so an unmasked compare against 0x8002 is false and the
             * per-frame material remap never runs. Types 2 and 3 share the
             * shock_sph model and differ ONLY by that remap, so skipping it
             * leaves the sphere on its base texture -- the wrong colour
             * rather than a missing effect. */
            if ((vars->typeFlags & 0xFF) == SHOCK_RING_SPHERE_FIRE)
            {
                fireFrame = (int32_t)((1.0f - vars->age) * 20.0f);
                object_RemapFaceMaterials_471DCC(&vars->instance->extra0, 0xFFFFu, explosions_Explo2Mats_704120[fireFrame]);
            }
            else if ((vars->typeFlags & 0xFF) == SHOCK_RING_SPHERE_ION)
            {
                ionFrame = (int32_t)((1.0f - vars->age) * 6.0f);
                object_RemapFaceMaterials_471DCC(&vars->instance->extra0, 0xFFFFu, explosions_IonMats_7040C0[ionFrame]);
            }
            if ((vars->typeFlags & 0x8000) != 0)
            {
                if (!(vars->age > 0.5f)) /* test ah,41h at 0x47FCE0: <= 0.5 OR NaN */
                {
                    ringScale = (float)(sin((1.0f - vars->age) * 3.1415927f) * (vars->baseScale + vars->peakScaleDelta));
                }
                else
                {
                    pulseBaseScale = vars->baseScale;
                    ringScale = (float)(sin((1.0f - vars->age) * 3.1415927f) * vars->peakScaleDelta + pulseBaseScale);
                }
            }
            else
            {
                halfSineBaseScale = vars->baseScale;
                ringScale = (float)(sin((1.0f - vars->age) * 3.1415927f / 2.0f) * vars->peakScaleDelta + halfSineBaseScale);
            }
            scaleXYZ.x = vars->xform.velocity.x * ringScale;
            scaleXYZ.y = vars->xform.velocity.y * ringScale;
            scaleXYZ.z = vars->xform.velocity.z * ringScale;
            math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&vars->instance->part0.matrix, &vars->xform, &scaleXYZ);
            math_SetRotationMatrixY_568820(&spinMatrix, vars->spinAngle);
            math_MultiplyMatrix4x3_5682E0(&vars->instance->part0.matrix, &spinMatrix, &vars->instance->part0.matrix);
            cullRadius = ringScale * 2.0f;
            object_QueueIfVisible_4715B2(*(void **)data, &vars->instance->header, &vars->xform.position, cullRadius);
            return 1;
        default:
            return 1;
    }
}

//----- (0047FE00) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnShockRingWithFf_47FE00(
        enum sfxImpact_shock_ring_type typeFlags,
        math_vec3 *origin,
        math_vec3 *upAxis,
        const struct hal_color_rgba *color,
        float baseScale,
        float peakScale,
        float axialScale,
        float lifetime)
{
    math_pose pose; // [esp+0h] [ebp-30h] BYREF

    /* 0x47FE06..0x47FE18 pushes five arguments: cv = 0, origin, strength,
     * radiusScale and lifetime. */
    craft_FfProximityPing_414437(0, origin, baseScale, peakScale, lifetime);
    pose.position = *origin;
    if (upAxis)
    {
        pose.axisY = *upAxis;
    }
    else
    {
        pose.axisY.x = 0.0f;
        pose.axisY.y = 1.0f;
        pose.axisY.z = 0.0f;
    }
    pose.axisX.x = 1.0f - pose.axisY.x;
    pose.axisX.y = 1.0f - pose.axisY.y;
    pose.axisX.z = 1.0f - pose.axisY.z;
    pose.velocity.x = 1.0f;
    pose.velocity.y = axialScale;
    pose.velocity.z = 1.0f;
    math_MatrixOrthonormalize_46F4C8(&pose);
    return sfxImpact_SpawnShockRing_47F9B6(typeFlags, &pose, color, baseScale, peakScale, lifetime);
}

//----- (0047FECD) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnShockRingOriented_47FECD(
        math_vec3 *origin,
        math_vec3 *upAxis,
        const struct hal_color_rgba *color,
        float baseScale,
        float peakScale,
        float lifetime)
{
    math_pose pose; // [esp+0h] [ebp-30h] BYREF

    pose.position = *origin;
    if (upAxis)
    {
        pose.axisY = *upAxis;
    }
    else
    {
        pose.axisY.x = 0.0f;
        pose.axisY.y = 1.0f;
        pose.axisY.z = 0.0f;
    }
    pose.axisX.x = 1.0f - pose.axisY.x;
    pose.axisX.y = 1.0f - pose.axisY.y;
    pose.axisX.z = 1.0f - pose.axisY.z;
    pose.velocity.z = 1.0f;
    pose.velocity.y = 1.0f;
    pose.velocity.x = 1.0f;
    math_MatrixOrthonormalize_46F4C8(&pose);
    return sfxImpact_SpawnShockRing_47F9B6(SHOCK_RING_SMALL, &pose, color, baseScale, peakScale, lifetime);
}

//----- (0047FF7D) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnShockRingOrientedTiny_47FF7D(
        math_vec3 *origin,
        math_vec3 *upAxis,
        const struct hal_color_rgba *color,
        float peakScale,
        float lifetime)
{
    return sfxImpact_SpawnShockRingOriented_47FECD(origin, upAxis, color, 0.000099999997f, peakScale, lifetime);
}

//----- (0047FFA3) --------------------------------------------------------
uint16_t __cdecl sfxImpact_SpawnImpactTrail_47FFA3(
        uint16_t parentMsgId,
        float halfWidth,
        int16_t segmentPeriod,
        math_vec3 *anchorOffset,
        struct trails_rgba *colorPtr,
        uint8_t orphan,
        uint8_t trackColorPtr)
{
    struct message_object *parent; // [esp+4h] [ebp-20h]
    /* 28-byte sfxHolger trail-spawn payload, laid out to match the decomp's
     * stack frame (ebp-1C .. ebp-3). */
    struct
    {
        uint16_t parentMsgId;        // ebp-1C
        int16_t  segmentPeriod;      // ebp-1A
        uint8_t  _pad_18[4];         // ebp-18 .. ebp-15 (never written)
        int      anchorXform;        // ebp-14
        float    halfWidth;          // ebp-10
        math_vec3 *anchorOffset;     // ebp-0C
        struct trails_rgba *colorPtr;// ebp-08
        uint8_t  orphan;             // ebp-04
        uint8_t  trackColorPtr;      // ebp-03
        uint8_t  _tail[2];
    } initData;

    parent = message_GetById_46E422(parentMsgId);
    if (!parent)
        return (uint16_t)-1;
    initData.parentMsgId = parentMsgId;
    initData.orphan = orphan;
    initData.trackColorPtr = trackColorPtr;
    initData.anchorOffset = anchorOffset;
    initData.segmentPeriod = segmentPeriod;
    if (segmentPeriod < 1)
        initData.segmentPeriod = 1; /* movsx + cmp 1 / jge: signed clamp keeps 210 / segmentPeriod finite */
    initData.halfWidth = halfWidth;
    initData.anchorXform = -1;
    initData.colorPtr = colorPtr;
    return message_NewObject_46DB96(sfxHolger_HandleTrailMsg_48003F, &initData, MSG_OMEM_SKIP, parent->priority + 1);
}
