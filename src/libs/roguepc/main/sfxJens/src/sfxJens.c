/**
 * @file sfxJens.c
 * @brief Impact / water / wake / ion FX spawner family: water-spray + splash +
 *        mist + glow emitters, ground / ion / streak impacts, wake twin-instance
 *        handler, per-projectile impact routing and the Calamari ambient-drip
 *        tick. Sibling of sfxImpact.
 *
 * The x87 __asm arithmetic blocks in the original pseudocode are transcribed to
 * plain C with the same operand order, constant folding and stack-slot reuse.
 * The two originally-__usercall helpers pass values through the FPU stack in
 * the binary: SpawnSplashParticleEmitter has a fake double input in ST(0) that
 * the body never reads (effective prototype: origin, scale, gravity), and
 * GetCameraDistance returns the unrounded distance in ST(0) (modelled as a
 * double return).
 *
 * Original source file: sfx_jens.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

#include "internal/sfxJens_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gsys/log.h"

/* The binary's _assert(msg, file, line) logs and execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))


//----- (00482450) --------------------------------------------------------
void __cdecl sfxJens_Init_482450(void)
{
    uint16_t placeholderMatId;
    uint16_t texAnimId;
    uint16_t newId;
    struct object_simple_instance *instance;
    struct hal_material material;
    struct texAnim_frame_header *rawData;

    sfxJens_waterHitCooldown_64BCDC = 0.0f;
    sfxJens_splashAction_64BCB8.isLocal = 0;
    sfxJens_splashAction_64BCB8.accel.x = 0.0f;
    sfxJens_splashAction_64BCB8.accel.y = 2.0f;
    sfxJens_splashAction_64BCB8.accel.z = 0.0f;
    sfxJens_unusedAction_64BCE8.isLocal = 0;
    sfxJens_unusedAction_64BCE8.accel.x = 0.0f;
    sfxJens_unusedAction_64BCE8.accel.y = 1.5f;
    sfxJens_unusedAction_64BCE8.accel.z = 0.0f;
    sfxJens_glowAction_64BC90.isLocal = 0;
    sfxJens_glowAction_64BC90.accel.x = 0.0f;
    sfxJens_glowAction_64BC90.accel.y = 0.5f;
    sfxJens_glowAction_64BC90.accel.z = 0.0f;
    object_LoadModel_46FA6C(GNRC_STUFF_WTRSPRAY_PATH_5FAED8, 0, 0, 0);
    instance = object_LookupAndAllocInstance_4706D7(WTRSPRAY_5FAEEC);
    placeholderMatId = hal_FindMaterialByName_569B00(WATERWHITE_1_5FAEF8);
    if (placeholderMatId == 0xFFFF)
        _assert(ID_NEQ_HAL_MATERR_5FAF38, SFX_JENS_C_5FAF08, 94);
    hal_FreeMaterial_5697E0(placeholderMatId);
    rawData = data_LoadRawDataDefault_469116(GNRC_STUFF_WTRSPRAY_ANM_PATH_5FAF4C);
    material.type = 1;
    material.ambient = 1.0f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;
    strcpy(material.name, WATERWHITE_1_5FAF64);
    halHelper_FixupTexInfoPointers_46C2D0(&rawData->texInfo, &rawData->texInfo);
    newId = hal_CreateMaterial_5698B0(&material, &rawData->texInfo, 0);
    if (newId == 0xFFFF)
        _assert(NEWID_NEQ_HAL_MATERR_5FAFA4, SFX_JENS_C_5FAF74, 107);
    gsys_free_584960(rawData);
    object_RemapFaceMaterials_471DCC(*((void **)instance->part0.extras + 2), placeholderMatId, newId);
    object_DisposeInstance_4710E0(&instance->header);
    texAnimId = texAnim_LoadAnimation_48C617(WATERWHITE_1_5FAFD0, GNRC_STUFF_WTRSPRAY_ANM_PATH_5FAFB8);
    if (texAnimId == 0xFFFF)
        _assert(ID_NEQ_TEX_ANIM_ERROR_5FB010, SFX_JENS_C_5FAFE0, 116);
    texAnim_SetAnimParams_48C451(texAnimId, 12.0f, 0);
    sfxJens_initialized_64BC88 = 1;
    sfxJens_calamariDripCooldown_64BCB4 = 0.0f;
    sfxJens_wakeSpawnCooldown_64BCE0 = 0.0f;
}

//----- (0048266D) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnWaterSprayAtMessage_48266D(uint16_t parentMsgId, math_vec3 *sizeXYZ)
{
    struct message_object *parent;
    struct sfxJens_water_spray_init_args initData;

    if (!sfxJens_initialized_64BC88)
        return (uint16_t)-1;
    initData.parentMsgId = parentMsgId;
    initData.sizeTriple = sizeXYZ;
    initData.mode = 0;
    parent = message_GetById_46E422(parentMsgId);
    return message_NewObject_46DB96(sfxJens_HandleWaterSprayMsg_4826C4, &initData, MSG_OMEM_SMALL, parent->priority + 1);
}

//----- (004826C4) --------------------------------------------------------
int __cdecl sfxJens_HandleWaterSprayMsg_4826C4(struct message_object *obj, uint16_t eventType, void *data)
{
    float ringPeakScale;
    float asinArg;
    float ringLifetime;
    uint8_t renderMode;
    double phaseWaveA;
    double baseHeight;
    uint8_t tickMode;
    uint8_t destroyMode;
    int randPhaseB;
    int randPhaseA;
    uint8_t mode;
    float maxXY;
    math_vec3 scaleXYZ;
    struct hal_scene_view **renderData;
    math_vec3 ringOrigin;
    int subTarget = 0;
    void *tickData;
    float dt;
    struct sfxJens_water_spray_init_args *initArgs;
    float maxExtent;
    struct sfxJens_water_spray_vars *vars;

    vars = obj->vars;
    switch (eventType)
    {
    case MSG_EVENT_INIT:
        initArgs = data;
        vars->parentMsgId = initArgs->parentMsgId;
        vars->sizeTriple = *initArgs->sizeTriple;
        if (vars->sizeTriple.x > vars->sizeTriple.y)
            memcpy(&maxXY, &vars->sizeTriple.x, sizeof(maxXY));
        else
            memcpy(&maxXY, &vars->sizeTriple.y, sizeof(maxXY));
        memcpy(&maxExtent, &maxXY, sizeof(maxExtent));
        if (vars->sizeTriple.z > maxXY)
            memcpy(&maxExtent, &vars->sizeTriple.z, sizeof(maxExtent));
        vars->mode = (uint8_t)initArgs->mode;
        mode = vars->mode;
        if (mode)
        {
            if (mode <= 3u)
            {
                vars->instance = (struct object_simple_instance *)object_LookupAndDeepCopy_470C63(WTRSPRAY_5FB080);
                if (!vars->instance)
                    _assert(WATER_INST_SIMPLE_NEQ_NULL_5FB0BC, SFX_JENS_C_5FB08C, 248);
                object_SetFlags_471D89(&vars->instance->header, 0, 0x9010000u, 0);
                vars->xform.position = *initArgs->origin;
                vars->xform.axisX.x = 0.0f;
                vars->xform.axisX.y = 0.0f;
                vars->xform.axisX.z = 1.0f;
                vars->xform.axisY.x = 0.0f;
                vars->xform.axisY.y = 1.0f;
                vars->xform.axisY.z = 0.0f;
                vars->xform.velocity.z = 0.0f;
                vars->xform.velocity.y = 0.0f;
                vars->xform.velocity.x = 0.0f;
                vars->sizeDelta = initArgs->sizeDelta;
                vars->invLifetime = initArgs->invLifetime;
                vars->ageAccum = 0.0f;
                if (vars->mode == 3)
                {
                    vars->color = *(hal_color_rgba *)initArgs->modeColor;
                }
                else
                {
                    vars->color.r = (uint8_t)-1;
                    vars->color.g = (uint8_t)-1;
                    vars->color.b = (uint8_t)-1;
                    vars->color.a = (uint8_t)-1;
                }
                object_RetintInstance_470E81(vars->instance, &vars->color);
                vars->parentSubId = (uint16_t)-1;
                vars->visRadius = ((struct hob_object *)vars->instance->header.modelData)->boundingRadius * maxExtent;
                if (vars->mode == 2 || vars->mode == 3)
                {
                    vars->peakSize = initArgs->peakHeight;
                    asinArg = vars->sizeTriple.y / vars->peakSize;
                    vars->bobAngle = (float)math_Asin_568020(asinArg);
                    vars->bobDuration = 3.1415927f - vars->bobAngle;
                    vars->stateFlag = 0;
                    vars->bobAmplitude = vars->sizeTriple.x + vars->sizeDelta;
                }
            }
            goto LABEL_23;
        }
        vars->instance = object_LookupAndAllocInstance_4706D7(WTRSPRAY_5FB028);
        if (!vars->instance)
            _assert(WATER_INST_NORMAL_NEQ_NULL_5FB064, SFX_JENS_C_5FB034, 224);
        object_SetFlags_471D89(&vars->instance->header, 0, 0x9010000u, 0);
        qmemcpy(vars, message_GetPositionById_46E438(vars->parentMsgId), 0x30u);
        vars->xform.position.y = world_QueryHeightAndNormal_4C8BA0(
            vars->xform.position.x,
            vars->xform.position.z,
            &camera_QueryHeightAndNormalContext_7064A4,
            0);
        vars->xform.velocity.z = 0.0f;
        vars->xform.velocity.y = 0.0f;
        vars->xform.velocity.x = 0.0f;
        vars->parentSubId = message_Subscribe_46E8D2(0xFFFFu, vars->parentMsgId);
        if (vars->parentSubId != 0xFFFF)
        {
            vars->visRadius = ((struct hob_object *)vars->instance->header.modelData)->boundingRadius * maxExtent;
            randPhaseA = rand() & 0x7F;
            vars->bobAngle = (float)fabs((randPhaseA - 64.0) / 64.0);
            memcpy(&vars->bobDuration, &vars->sizeTriple.y, sizeof(vars->bobDuration));
            randPhaseB = rand() & 0x7F;
            vars->peakSize = (float)fabs((randPhaseB - 64.0) / 64.0);
            vars->stateFlag = 1;
            vars->bobAmplitude = 1.0f;
LABEL_23:
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], obj);
            return 1;
        }
LABEL_13:
        message_DestroyObject_46E051(obj->Id);
        return 1;
    case MSG_EVENT_DESTROY:
        if (vars->parentSubId != 0xFFFF)
            message_ReleaseSubscription_46E945(vars->parentSubId);
        if (vars->instance)
        {
            destroyMode = vars->mode;
            if (destroyMode)
            {
                if (destroyMode <= 3u)
                    object_DisposeInstance_4710E0(&vars->instance->header);
            }
            else
            {
                object_DisposeInstance_4710E0(&vars->instance->header);
            }
        }
        return 1;
    case MSG_EVENT_TICK:
        tickData = data;
        dt = *(float *)tickData;
        tickMode = vars->mode;
        if (tickMode)
        {
            if (tickMode <= 3u)
            {
                vars->ageAccum = vars->invLifetime * dt + vars->ageAccum;
                if (vars->ageAccum >= 1.0f)
                    goto LABEL_13;
                vars->sizeTriple.x = vars->sizeDelta * vars->invLifetime * dt + vars->sizeTriple.x;
                vars->sizeTriple.z = vars->sizeDelta * vars->invLifetime * dt + vars->sizeTriple.z;
                vars->color.a = (uint8_t)(int32_t)(255.0 - 255.0 * vars->ageAccum);
                object_RetintInstance_470E81(vars->instance, &vars->color);
                if (vars->mode == 2 || vars->mode == 3)
                {
                    vars->bobAngle = vars->bobDuration * vars->invLifetime * dt + vars->bobAngle;
                    vars->sizeTriple.y = (float)(sin(vars->bobAngle) * vars->peakSize);
                    if (!(vars->sizeTriple.y > 0.0f))
                        vars->sizeTriple.y = 0.0099999998f;
                }
                if (vars->mode == 2 && !vars->stateFlag && vars->ageAccum > 0.40000001f)
                {
                    vars->stateFlag = 1;
                    ringOrigin.x = vars->xform.position.x;
                    ringOrigin.y = vars->xform.position.y - world_WaterToleranceHeight_703DC8 - 0.050000001f;
                    ringOrigin.z = vars->xform.position.z;
                    ringLifetime = 1.0f / vars->invLifetime * 2.2f;
                    ringPeakScale = vars->bobAmplitude * 0.60000002f;
                    sfxImpact_SpawnShockRingOriented_47FECD(&ringOrigin, 0, 0, 0.0099999998f, ringPeakScale, ringLifetime);
                }
            }
        }
        else
        {
            subTarget = 0;
            *(uint16_t *)&subTarget = message_GetSubscriptionTarget_46EACF(vars->parentSubId);
            if (subTarget == 0xFFFF)
                goto LABEL_13;
            qmemcpy(vars, message_GetPositionById_46E438(vars->parentMsgId), 0x30u);
            vars->xform.axisX.x = 0.0f;
            vars->xform.axisX.y = 0.0f;
            vars->xform.axisX.z = 1.0f;
            vars->xform.axisY.x = 0.0f;
            vars->xform.axisY.y = 1.0f;
            vars->xform.axisY.z = 0.0f;
            vars->xform.position.y = world_QueryHeightAndNormal_4C8BA0(
                vars->xform.position.x,
                vars->xform.position.z,
                &camera_QueryHeightAndNormalContext_7064A4,
                0);
            vars->stateFlag = world_IsWaterAt_4CA7E6(vars->xform.position.x, vars->xform.position.z) != 0;
            if (vars->stateFlag)
            {
                vars->bobAmplitude = vars->bobAmplitude + dt;
                if (vars->bobAmplitude > 1.0f)
                    vars->bobAmplitude = 1.0f;
            }
            else
            {
                vars->bobAmplitude = vars->bobAmplitude - dt * 2.0f;
                if (!(vars->bobAmplitude > 0.0f))
                    vars->bobAmplitude = 0.0f;
            }
            vars->bobAngle = vars->bobAngle + dt;
            if (vars->bobAngle >= 1.0f)
                vars->bobAngle = vars->bobAngle - 1.0f;
            vars->peakSize = dt * 1.6f + vars->peakSize;
            if (vars->peakSize >= 1.0f)
                vars->peakSize = vars->peakSize - 1.0f;
            baseHeight = vars->bobDuration;
            phaseWaveA = (sin(vars->bobAngle * (double)3.1415927f * 2.0) + 1.0) / 2.0;
            vars->sizeTriple.y = (float)((sin(vars->peakSize * (double)3.1415927f * 2.0) + 1.0) / 2.0 * 2.0 * phaseWaveA
                                         + baseHeight);
            if (!(vars->sizeTriple.y > 0.0f))
                vars->sizeTriple.y = 0.000099999997f;
        }
        return 1;
    case MSG_EVENT_RENDER:
        renderData = data;
        renderMode = vars->mode;
        if (renderMode)
        {
            if (renderMode <= 3u)
            {
                math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&vars->instance->part0.matrix, &vars->xform, &vars->sizeTriple);
                object_QueueIfVisible_4715B2(*renderData, &vars->instance->header, &vars->xform.position, vars->visRadius);
            }
        }
        else
        {
            scaleXYZ.x = vars->sizeTriple.x;
            scaleXYZ.y = vars->sizeTriple.y * vars->bobAmplitude;
            scaleXYZ.z = vars->sizeTriple.z;
            if (vars->bobAmplitude > 0.0f)
            {
                math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&vars->instance->part0.matrix, &vars->xform, &scaleXYZ);
                object_QueueIfVisible_4715B2(*renderData, &vars->instance->header, &vars->xform.position, vars->visRadius);
            }
        }
        return 1;
    default:
        return 1;
    }
}

//----- (004830A1) --------------------------------------------------------
void __cdecl sfxJens_SpawnWaterImpact_4830A1(
    math_vec3 *origin,
    float baseSize,
    float peakSize,
    float startHeight,
    float peakHeight,
    float duration)
{
    float baseScale;
    float scale;
    float scalea;
    float gravity;
    float gravitya;
    math_vec3 sizeOrRingOrigin;
    struct sfxJens_water_spray_init_args initData;

    if (sfxJens_initialized_64BC88)
    {
        initData.parentMsgId = (uint16_t)-1;
        initData.mode = 2;
        initData.origin = origin;
        sizeOrRingOrigin.x = baseSize;
        sizeOrRingOrigin.y = startHeight;
        sizeOrRingOrigin.z = baseSize;
        initData.sizeTriple = &sizeOrRingOrigin;
        initData.peakHeight = peakHeight;
        initData.invLifetime = 1.0f / duration;         /* fld flt_5C06D0; fdiv duration */
        initData.sizeDelta = peakSize - baseSize;
        message_NewObject_46DB96(sfxJens_HandleWaterSprayMsg_4826C4, &initData, MSG_OMEM_SMALL, 0xFu);
        gravity = peakHeight * 0.40000001f;             /* fld peakHeight; fmul flt_5C06EC */
        scale = peakSize * 0.75f;                       /* fld peakSize; fmul flt_5C06FC */
        sfxJens_SpawnSplashParticleEmitter_48335D(origin, scale, gravity);
        sizeOrRingOrigin.x = origin->x;
        sizeOrRingOrigin.y = origin->y - world_WaterToleranceHeight_703DC8 - 0.050000001f; /* fld [origin+4]; fsub tol; fsub flt_5C06F0 */
        sizeOrRingOrigin.z = origin->z;
        gravitya = duration * 2.2f;                     /* fld duration; fmul flt_5C06F4 -> lifetime slot */
        scalea = peakSize * 0.60000002f;                /* fld peakSize; fmul flt_5C06F8 -> peakScale slot */
        baseScale = baseSize * 0.30000001f;             /* fld baseSize; fmul flt_5C0700 -> baseScale slot */
        sfxImpact_SpawnShockRingOriented_47FECD(&sizeOrRingOrigin, 0, 0, baseScale, scalea, gravitya);
    }
}

//----- (00483197) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnWaterMistEmitter_483197(
    math_vec3 *origin,
    uint16_t targetId,
    float spawnRate,
    float baseSize,
    float gravity,
    float lifetime)
{
    uint16_t emitterId;
    struct particle_emitter_init initData;
    float endSizeScale;
    float baseSizeScale;

    baseSizeScale = 1.0f * baseSize * 0.5f;
    endSizeScale = 3.0f * baseSize * 0.5f;
    if (game_LowFxMode_64AF0C)
        spawnRate = spawnRate * 0.5f;
    initData.visRadius = 5.0f;
    initData.pos = *origin;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -1.0f * gravity;
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0f;
    initData.axisSide.x = 1.0f;
    initData.axisSide.y = 0.0f;
    initData.axisSide.z = 0.0f;
    initData.spawnDiscRadius = 0.1f * spawnRate * 0.25f;
    initData.axisXSpreadDeg = 0;
    initData.axisSideSpreadDeg = 0;
    initData.spawnRate = 4.0f * spawnRate;
    initData.spawnRateRandom = 0.0f;
    initData.spawnRateDecay = 0.0f;
    initData.particleLifetime = 1.0f * spawnRate / gravity;
    initData.particleLifetimeRand = 0.0f;
    initData.drag = 0.80000001f;
    initData.reserved58 = 1.0f;
    initData.reserved5C = 0.0f;
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 12;
    initData.spriteFrameCount = 2;
    initData.colorPaletteArray = particle_ColorPalette_704CC8;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = (uint16_t)(int32_t)(256.0 * baseSizeScale + 1.0);
    initData.endSize = (uint16_t)(int32_t)(256.0 * endSizeScale + 1.0);
    initData.particleCountdown = (int16_t)(int32_t)((double)initData.spawnRate * lifetime);
    initData.halObjectFlags = 150994944;
    initData.flags = 3;
    emitterId = particle_SpawnEmitter_473344(&initData);
    if (targetId != 0xFFFF)
        particle_BindTarget_473404(emitterId, targetId, 0, 0.0f);
    return emitterId;
}

//----- (0048335D) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnSplashParticleEmitter_48335D(
    math_vec3 *origin,
    float scale,
    float gravity)
{
    double camDist;
    uint16_t emitterId;
    struct particle_emitter_init initData;
    float endSizeScale;
    float baseSizeScale;

    camDist = sfxJens_GetCameraDistance_4836F3(origin);
    scale = (float)(camDist / 4.5 * scale);                 /* fdiv flt_5C0720; fmul scale; fstp scale */
    baseSizeScale = (float)(1.0 * scale * 0.5);             /* flt_5C06D0 * scale * flt_5C0704 */
    endSizeScale = (float)(3.0 * scale * 0.5);              /* flt_5C0708 * scale * flt_5C0704 */
    initData.visRadius = 5.0f;
    initData.pos = *origin;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -1.0f * gravity;                   /* flt_5C070C * gravity */
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0f;
    initData.axisSide.x = 1.0f;
    initData.axisSide.y = 0.0f;
    initData.axisSide.z = 0.0f;
    initData.spawnDiscRadius = 0.025f;
    initData.axisXSpreadDeg = 30;
    initData.axisSideSpreadDeg = 30;
    initData.spawnRate = 60.0f;
    initData.spawnRateRandom = 0.0f;
    initData.spawnRateDecay = 0.0f;
    initData.particleLifetime = 0.5f;
    initData.particleLifetimeRand = 0.0f;
    initData.drag = 0.050000001f;
    initData.reserved58 = 1.0f;
    initData.reserved5C = 0.0f;
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 14;
    initData.spriteFrameCount = 1;
    if (game_levelId_704264 == 4)
        initData.colorPaletteArray = (char *)particle_ColorPalette_704CC8 + 48 * 4;
    else
        initData.colorPaletteArray = (char *)particle_ColorPalette_704CC8 + 32 * 4;
    initData.colorAnimFrameCount = 16;
    camDist = 256.0 * baseSizeScale + 1.0;                  /* fld flt_5C071C; fmul baseSizeScale; fadd flt_5C06D0 */
    initData.baseSize = (uint16_t)(int32_t)(camDist);
    camDist = 256.0 * endSizeScale + 1.0;                   /* fld flt_5C071C; fmul endSizeScale; fadd flt_5C06D0 */
    initData.endSize = (uint16_t)(int32_t)(camDist);
    initData.particleCountdown = 20;
    initData.halObjectFlags = 150994944;
    initData.flags = 3;
    emitterId = particle_SpawnEmitter_473344(&initData);
    particle_BindAction_47337B(emitterId, &sfxJens_splashAction_64BCB8);
    return emitterId;
}

//----- (0048351C) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnSmokePuffEmitter_48351C(
    math_vec3 *origin,
    uint16_t targetId,
    float spawnRate,
    float baseSize,
    float lifetimeBase,
    float burstDuration)
{
    uint16_t emitterId;
    struct particle_emitter_init initData;
    float endSizeScale;
    float baseSizeScale;

    if (targetId == 0xFFFF)
        return (uint16_t)-1;
    baseSizeScale = 1.0f * baseSize * 0.5f;
    endSizeScale = 3.0f * baseSize * 0.5f;
    if (!(lifetimeBase < 0.0f || lifetimeBase > 0.0f))
        lifetimeBase = 1.0f;
    initData.visRadius = 5.0f;
    initData.pos = *origin;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -0.000099999997f;
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0f;
    initData.axisSide.x = 1.0f;
    initData.axisSide.y = 0.0f;
    initData.axisSide.z = 0.0f;
    initData.spawnDiscRadius = 0.1f * spawnRate * 0.25f;
    initData.axisXSpreadDeg = 0;
    initData.axisSideSpreadDeg = 0;
    initData.spawnRate = 4.0f * spawnRate;
    initData.spawnRateRandom = 0.0f;
    initData.spawnRateDecay = 0.0f;
    initData.particleLifetime = 1.0f * spawnRate / lifetimeBase;
    initData.particleLifetimeRand = 0.0f;
    initData.drag = 0.80000001f;
    initData.reserved58 = 1.0f;
    initData.reserved5C = 0.0f;
    initData.spriteFrameArray = explosions_Explo2Mats_704120;
    initData.spriteFrameCount = 20;
    initData.spriteFrameRate = 5120;
    initData.colorPaletteArray = 0;
    initData.colorAnimFrameCount = 0;
    initData.baseSize = (uint16_t)(int32_t)(256.0 * baseSizeScale + 1.0);
    initData.endSize = (uint16_t)(int32_t)(256.0 * endSizeScale + 1.0);
    initData.particleCountdown = (int16_t)(int32_t)((double)initData.spawnRate * burstDuration);
    initData.halObjectFlags = 150994944;
    initData.flags = 27;
    emitterId = particle_SpawnEmitter_473344(&initData);
    if (targetId != 0xFFFF)
        particle_BindTarget_473404(emitterId, targetId, 0, 0.0f);
    return emitterId;
}

//----- (004836F3) --------------------------------------------------------
double __cdecl sfxJens_GetCameraDistance_4836F3(math_vec3 *worldPos)
{
    math_vec3 delta;
    math_matrix4x3 *camMatrix;

    camMatrix = &viewport_States_705000[0].activeCamera->matrix;
    delta.x = worldPos->x - camMatrix->m[9];
    delta.y = worldPos->y - camMatrix->m[10];
    delta.z = worldPos->z - camMatrix->m[11];
    return (double)math_Vec3Length_568A50(&delta);
}

//----- (0048373C) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnSplashGlowEmitter_48373C(math_vec3 *origin, float sizeMul, float gravity)
{
    uint16_t emitterId;
    int particleCount = 0;
    struct particle_emitter_init initData;
    float endSizeScale;
    float outDistance;
    float baseSizeScale;
    float scaledSize;

    if (!sfxJens_IsVisibleToCamera_48393B(origin, &outDistance))
        return (uint16_t)-1;
    *(int16_t *)&particleCount = 20;                /* dword stores (= 20 / = 1); only the low word reaches particleCountdown */
    if (outDistance > 6.0f)
    {
        particleCount = (int32_t)(20 * 6.0 / outDistance);
        if (particleCount < 1)
            *(int16_t *)&particleCount = 1;
    }
    scaledSize = outDistance / 4.5f * sizeMul;
    baseSizeScale = 3.0f * scaledSize * 0.5f;
    endSizeScale = 1.0f * scaledSize * 0.00050000002f;
    initData.visRadius = 5.0f;
    initData.pos = *origin;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -1.0f * gravity;
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0f;
    initData.axisSide.x = 1.0f;
    initData.axisSide.y = 0.0f;
    initData.axisSide.z = 0.0f;
    initData.spawnDiscRadius = 0.025f;
    initData.axisXSpreadDeg = 360;
    initData.axisSideSpreadDeg = 360;
    initData.spawnRate = 120.0f;
    initData.spawnRateRandom = 0.0f;
    initData.spawnRateDecay = 0.0f;
    initData.particleLifetime = 1.0f;
    initData.particleLifetimeRand = 0.0f;
    initData.drag = 0.0f;
    initData.reserved58 = 1.0f;
    initData.reserved5C = 0.0f;
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 15;
    initData.spriteFrameCount = 1;
    initData.colorPaletteArray = (char *)particle_ColorPalette_704CC8 + 64 * 4;
    initData.colorAnimFrameCount = 16;
    initData.baseSize = (uint16_t)(int32_t)(256.0 * baseSizeScale + 1.0);
    initData.endSize = (uint16_t)(int32_t)(256.0 * endSizeScale + 1.0);
    initData.particleCountdown = (int16_t)particleCount;
    initData.halObjectFlags = 150994944;
    initData.flags = 11;
    emitterId = particle_SpawnEmitter_473344(&initData);
    particle_BindAction_47337B(emitterId, &sfxJens_glowAction_64BC90);
    return emitterId;
}

//----- (0048393B) --------------------------------------------------------
uint8_t __cdecl sfxJens_IsVisibleToCamera_48393B(math_vec3 *worldPos, float *outDistance)
{
    math_vec3 camForward;
    math_vec3 delta;
    math_matrix4x3 *camMatrix;

    camMatrix = &viewport_States_705000[0].activeCamera->matrix;
    delta.x = worldPos->x - camMatrix->m[9];
    delta.y = worldPos->y - camMatrix->m[10];
    delta.z = worldPos->z - camMatrix->m[11];
    camForward.x = camMatrix->m[2];
    camForward.y = camMatrix->m[5];
    camForward.z = camMatrix->m[8];
    *outDistance = (float)math_Vec3Length_568A50(&delta);
    return *outDistance > 0.0f && math_Vec3Dot_568B00(&camForward, &delta) / *outDistance > 0.173648f;
}

//----- (004839D9) --------------------------------------------------------
char __cdecl sfxJens_DispatchSurfaceImpact_4839D9(math_vec3 *origin, float *velocity, uint16_t sourceMsgId)
{
    double waterHeight;
    math_vec3 splashPos;
    math_vec3 debrisVel;
    int surfaceKind;

    surfaceKind = world_IsWaterAt_4CA7E6(origin->x, origin->z);
    if (surfaceKind)
    {
        if (surfaceKind == 1)
        {
            splashPos.x = origin->x;
            splashPos.z = origin->z;
            waterHeight = world_QueryHeightAndNormal_4C8BA0(
                splashPos.x,
                splashPos.z,
                &camera_QueryHeightAndNormalContext_7064A4,
                0);
            splashPos.y = (float)(waterHeight - world_WaterToleranceHeight_703DC8);
            if (game_levelId_704264 == 13)
            {
                if (sourceMsgId == world_GetPlayerCraftMsgId_4D9D7D(0))
                    sfxJens_SpawnWaterDropColumn_483C7E(origin, 0.1f, 0.40000001f, 1.0f);
            }
            else
            {
                sfxJens_SpawnSplashParticleEmitter_48335D(&splashPos, 0.1f, 0.40000001f);
                explosions_SpawnSmoke_4C359B(&splashPos, 0.5f, explosions_PaletteWater_704080);
                sfxJens_SpawnSplashBurst_483C0F(&splashPos, 0.050000001f, 0.40000001f, 0.30000001f, 0.30000001f);
            }
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        explosions_SpawnSmoke_4C359B(origin, 0.5f, explosions_PaletteGround_7040E0);
        if (sourceMsgId == world_GetPlayerCraftMsgId_4D9D7D(0))
        {
            /* fld cooldown; fadd flt_5C0710; fcomp elapsed; test ah,1 -> taken when (cooldown + 0.1f) < elapsed OR unordered */
            if (!(sfxJens_waterHitCooldown_64BCDC + 0.10000000149011612f >= game_ElapsedSeconds_704268))
            {
                sfxJens_waterHitCooldown_64BCDC = game_ElapsedSeconds_704268;
                shadows_SpawnGroundAnchored_4885F3(origin->x, origin->z, 0.079999998f, 0.079999998f, 0xCu);
            }
            surfaceKind = rand() % 100;
            if (surfaceKind >= 2)
            {
                if (surfaceKind < 10)
                    sfxJens_SpawnWaterMistEmitter_483197(origin, 0xFFFFu, 1.2f, 0.25f, 0.80000001f, 0.5f);
            }
            else
            {
                debrisVel.x = *velocity;
                debrisVel.y = -1.0f;
                debrisVel.z = velocity[2];
                sfxImpact_SpawnDebrisChunk_47F124(origin, &debrisVel, 20.0f, 0.5f, 0.1f);
            }
            if (game_levelId_704264 == 13)
            {
                /* fld [origin+4]; fcomp flt_5C0730 -> C0 clear when origin->y >= 10.0 (ordered; NaN skips) */
                if (origin->y >= 10.0f)
                    sfxJens_SpawnWaterDropColumn_483C7E(origin, 0.1f, 0.40000001f, 1.0f);
            }
        }
        return 0;
    }
}

//----- (00483C0F) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnSplashBurst_483C0F(
    math_vec3 *origin,
    float baseSize,
    float peakSize,
    float scaleY,
    float duration)
{
    uint16_t result;
    math_vec3 sizeTriple;
    struct sfxJens_water_spray_init_args initData;

    result = sfxJens_initialized_64BC88;
    if (sfxJens_initialized_64BC88)
    {
        initData.parentMsgId = (uint16_t)-1;
        initData.mode = 1;
        initData.origin = origin;
        sizeTriple.x = baseSize;
        sizeTriple.y = scaleY;
        sizeTriple.z = baseSize;
        initData.sizeTriple = &sizeTriple;
        initData.peakHeight = scaleY;
        initData.invLifetime = 1.0f / duration;
        initData.sizeDelta = peakSize - baseSize;
        return message_NewObject_46DB96(sfxJens_HandleWaterSprayMsg_4826C4, &initData, MSG_OMEM_SMALL, 0xFu);
    }
    return result;
}

//----- (00483C7E) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnWaterDropColumn_483C7E(
    math_vec3 *origin,
    float sizeScale,
    float unusedArg3,
    float unusedArg4)
{
    double dripSize;
    float dripCountF;
    math_vec3 floorPos;
    int dripCount;
    int i;
    float distScale;
    struct sfxJens_water_drip_init_args initData;
    int splashColor;
    int dripColor;
    float sizeScaled;

    (void)unusedArg3;
    (void)unusedArg4;
    dripColor = (int)4281348224u;                   /* bytes 80 30 30 FF -> 0xFF303080 */
    splashColor = (int)0xFF06227C;                  /* bytes 7C 22 06 FF -> 0xFF06227C */
    distScale = (float)(sfxJens_GetCameraDistance_4836F3(origin) / 2.5);
    sizeScaled = sizeScale * distScale;
    if (distScale > 0.0f)
        dripCountF = 7.0f / distScale;
    else
        dripCountF = 1.0f;
    dripCount = (int32_t)(dripCountF);
    if (dripCount > 7)
        dripCount = 7;
    floorPos.x = origin->x;
    floorPos.z = origin->z;
    floorPos.y = world_QueryHeightAndNormal_4C8BA0(floorPos.x, floorPos.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
    initData.position = &floorPos;
    initData.parentMsgId = -1;
    initData.dripColor = (uint32_t *)&dripColor;
    initData.splashColor = (uint32_t *)&splashColor;
    for (i = 0; i < dripCount; ++i)
    {
        dripSize = ((rand() & 0x7F) - 64.0) / 1280.0 + sizeScaled;
        initData.size = (float)dripSize;
        if (!(dripSize > 0.0))
            initData.size = 0.001f;                 /* 0x3A83126F; compare on the unrounded value (fst + fcomp) */
        message_NewObject_46DB96(sfxJens_HandleWaterDripMsg_483DEC, &initData, MSG_OMEM_SMALL, 0xAu);
    }
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
        &floorPos,
        0,
        &dripColor,
        0.050000001f,
        0.18000001f,
        0.40000001f,
        0.5f);
    return sfxJens_SpawnSplashGlowEmitter_48373C(&floorPos, 0.1f, 0.40000001f);
}

//----- (00483DEC) --------------------------------------------------------
int __cdecl sfxJens_HandleWaterDripMsg_483DEC(struct message_object *obj, uint16_t eventType, void *data)
{
    double spriteAngle;
    double floorHeight;
    float cosFall;
    math_vec3 tmpVec;
    math_vec3 crossVec;
    float angleOrFloorY;
    float dt;
    struct sfxJens_water_drip_init_args *initArgs;
    struct sfxJens_water_drip_vars *vars;

    vars = obj->vars;
    if (eventType == MSG_EVENT_INIT)
    {
        initArgs = data;
        vars->renderFlags = 513;
        vars->colorWord = *initArgs->dripColor;
        vars->_flag90 = 0;
        vars->_flag88 = 0;
        memcpy(&vars->velocityRaw80, &initArgs->size, sizeof(vars->velocityRaw80));
        memcpy(&vars->velocityRaw84, &initArgs->size, sizeof(vars->velocityRaw84));
        vars->billboardPitchDeg = 0.0f;
        vars->xform.position = *initArgs->position;
        vars->frame = 0.0f;
        vars->splashColor = *initArgs->splashColor;
        sfxImpact_BuildRandomDirVec_47F7D4(&vars->xform.axisY, &vars->xform.axisX, 0.0f, 50, 0, 0);
        vars->xform.axisY.x = 1.0f - vars->xform.axisX.x;
        vars->xform.axisY.y = 1.0f - vars->xform.axisX.y;
        vars->xform.axisY.z = 1.0f - vars->xform.axisX.z;
        math_MatrixOrthonormalize_46F4C8((math_pose *)vars);
        vars->xform.velocity = vars->xform.axisX;
        sfxImpact_ScaleVecByRandomFactor_47F95D(&vars->xform.velocity, 0.80000001f, 3.5f);
        vars->_scratch100 = 0;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], obj);
    }
    else if (eventType == MSG_EVENT_TICK)
    {
        tmpVec.x = 0.0f;
        tmpVec.y = -1.0f;
        tmpVec.z = 0.0f;
        dt = *(float *)data;
        vars->xform.position.x = vars->xform.velocity.x * dt + vars->xform.position.x;
        vars->xform.position.y = vars->xform.velocity.y * dt + vars->xform.position.y;
        vars->xform.position.z = vars->xform.velocity.z * dt + vars->xform.position.z;
        vars->xform.velocity.y = 5.0f * dt + vars->xform.velocity.y;
        math_Vec3NormalizeTo_568AC0(&vars->xform.axisX, &vars->xform.velocity);
        cosFall = (float)math_Vec3Dot_568B00(&tmpVec, &vars->xform.axisX);
        angleOrFloorY = (float)(math_Acos_568110(cosFall) * 57.29578f);
        tmpVec.x = vars->xform.position.x - viewport_States_705000[0].activeCamera->matrix.m[9];
        tmpVec.y = vars->xform.position.y - viewport_States_705000[0].activeCamera->matrix.m[10];
        tmpVec.z = vars->xform.position.z - viewport_States_705000[0].activeCamera->matrix.m[11];
        math_Vec3Cross_568B20(&crossVec, &tmpVec, &vars->xform.axisX);
        if (!(crossVec.y >= 0.0f))
            spriteAngle = angleOrFloorY + 45.0;
        else
            spriteAngle = 45.0 - angleOrFloorY;
        vars->billboardPitchDeg = (float)spriteAngle;
        if (vars->xform.velocity.y > 0.0f)
        {
            vars->frame = dt * 10.0f + vars->frame;
            if (vars->frame > 5.0f)
                vars->frame = 5.0f;
        }
        floorHeight = world_QueryHeightAndNormal_4C8BA0(
            vars->xform.position.x,
            vars->xform.position.z,
            &camera_QueryHeightAndNormalContext_7064A4,
            0);
        angleOrFloorY = (float)floorHeight;
        if (!(floorHeight >= vars->xform.position.y))
        {
            tmpVec.x = vars->xform.position.x;
            tmpVec.y = angleOrFloorY - 0.2f;
            tmpVec.z = vars->xform.position.z;
            sfxJens_SpawnSplashBurstColored_484243(&tmpVec, (int *)&vars->splashColor, 0.050000001f, 0.2f, 0.2f, 0.40000001f, 0.5f);
            message_DestroyObject_46E051(obj->Id);
            return 1;
        }
    }
    else if (eventType == MSG_EVENT_RENDER
             && view_IsVisibleInFrustum_569100(*(struct hal_scene_view **)data, 0, &vars->xform.position, 1.0f, 0))
    {
        vars->spriteFrameId = particle_MaterialList_704CC4[(int32_t)(vars->frame) + 6];
        vars->screenX = (int16_t)(int32_t)((vars->xform.position.x - *((float *)data + 6)) * 256.0);
        vars->screenY = (int16_t)(int32_t)((vars->xform.position.y - *((float *)data + 7)) * 256.0);
        vars->screenZ = (int16_t)(int32_t)((vars->xform.position.z - *((float *)data + 8)) * 256.0);
        vars->renderLinkNext = *(void **)(*((char **)data + 18) + 32);
        if (vars->renderLinkNext)
            *((void **)vars->renderLinkNext + 1) = &vars->renderLinkNext;
        vars->renderLinkPrev = 0;
        *(void **)(*((char **)data + 18) + 32) = &vars->renderLinkNext;
    }
    return 1;
}

//----- (00484243) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnSplashBurstColored_484243(
    math_vec3 *origin,
    int *colorWord,
    float baseSize,
    float peakSize,
    float scaleY,
    float intensity,
    float duration)
{
    uint16_t result;
    math_vec3 sizeTriple;
    struct sfxJens_water_spray_init_args initData;

    result = sfxJens_initialized_64BC88;
    if (sfxJens_initialized_64BC88)
    {
        initData.parentMsgId = (uint16_t)-1;
        initData.mode = 3;
        initData.origin = origin;
        sizeTriple.x = baseSize;
        sizeTriple.y = scaleY;
        sizeTriple.z = baseSize;
        initData.sizeTriple = &sizeTriple;
        initData.peakHeight = intensity;
        initData.invLifetime = 1.0f / duration;
        initData.sizeDelta = peakSize - baseSize;
        initData.modeColor = (uint32_t *)colorWord;
        return message_NewObject_46DB96(sfxJens_HandleWaterSprayMsg_4826C4, &initData, MSG_OMEM_SMALL, 0xFu);
    }
    return result;
}

//----- (004842B8) --------------------------------------------------------
void __cdecl sfxJens_GetTargetBoundsAtMessage_4842B8(
    uint16_t targetMsgId,
    math_vec3 *outExtents,
    math_vec3 *outCenterLocal)
{
    math_pose *targetPose;
    double sizeZ;
    double sizeY;
    double sizeX;
    math_matrix4x3 *partMatrix;
    math_vec3 bboxMaxWorld;
    math_matrix4x3 invPoseMatrix;
    math_vec3 bboxMinWorld;
    math_vec3 *bboxMax;
    struct object_simple_instance *target;
    float *bboxMin;
    math_matrix4x3 poseMatrix;

    target = message_GetById_46E422(targetMsgId)->target;
    partMatrix = &target->part0.matrix;
    bboxMin = ((struct hob_object *)target->header.modelData)->bbox;
    bboxMax = (math_vec3 *)&((struct hob_object *)target->header.modelData)->bbox[3];
    math_TransformPoint_568950(&target->part0.matrix, (math_vec3 *)bboxMin, &bboxMinWorld);
    math_TransformPoint_568950(partMatrix, bboxMax, &bboxMaxWorld);
    sizeX = (double)bboxMax->x - (double)*bboxMin;
    outExtents->x = (float)(sqrt(partMatrix->m[0] * partMatrix->m[0] + partMatrix->m[3] * partMatrix->m[3]
                                 + partMatrix->m[6] * partMatrix->m[6]) * sizeX);
    sizeY = (double)bboxMax->y - (double)bboxMin[1];
    outExtents->y = (float)(sqrt(partMatrix->m[1] * partMatrix->m[1] + partMatrix->m[4] * partMatrix->m[4]
                                 + partMatrix->m[7] * partMatrix->m[7]) * sizeY);
    sizeZ = (double)bboxMax->z - (double)bboxMin[2];
    outExtents->z = (float)(sqrt(partMatrix->m[2] * partMatrix->m[2] + partMatrix->m[5] * partMatrix->m[5]
                                 + partMatrix->m[8] * partMatrix->m[8]) * sizeZ);
    if (outCenterLocal)
    {
        outCenterLocal->x = (bboxMaxWorld.x - bboxMinWorld.x) / 2.0f + bboxMinWorld.x;
        outCenterLocal->y = (bboxMaxWorld.y - bboxMinWorld.y) / 2.0f + bboxMinWorld.y;
        outCenterLocal->z = (bboxMaxWorld.z - bboxMinWorld.z) / 2.0f + bboxMinWorld.z;
        targetPose = message_GetPositionById_46E438(targetMsgId);
        math_BuildMatrix4x3FromPose_46F260(&poseMatrix, targetPose, 1.0f);
        math_InvertMatrix4x3_568400(&invPoseMatrix, &poseMatrix);
        math_TransformPoint_568950(&invPoseMatrix, outCenterLocal, outCenterLocal);
    }
}

//----- (004844CE) --------------------------------------------------------
void __cdecl sfxJens_SpawnIonImpact_4844CE(
    math_vec3 *origin,
    uint16_t targetMsgId,
    float intensity,
    char spawnTrail)
{
    float scale;
    struct sfxJens_ion_flash_init_args initData;

    if (origin)
    {
        scale = intensity * 2.0f;
        explosions_SpawnIonFlashLarge_4C3534(origin, intensity, scale, 0);
    }
    if (spawnTrail)
    {
        initData.targetMsgId = targetMsgId;
        initData.scaleBase = 0.60000002f;
        initData.intensity = intensity;
        message_NewObject_46DB96(sfxJens_HandleIonFlashMsg_484534, &initData, MSG_OMEM_SKIP, 0xAu);
    }
}

//----- (00484534) --------------------------------------------------------
int __cdecl sfxJens_HandleIonFlashMsg_484534(struct message_object *obj, uint16_t eventType, void *data)
{
    int randTick;
    int randAge;
    int randRadius;
    const math_pose *targetPose;
    math_matrix4x3 targetMatrix;
    struct sfxJens_ion_flash_init_args *initArgs;
    struct sfxJens_ion_flash_vars *vars;

    vars = obj->vars;
    switch (eventType)
    {
    case MSG_EVENT_INIT:
        initArgs = data;
        obj->vars = gsys_Malloc_5846F0(0xF8u, 0);
        vars = obj->vars;
        if (!obj->vars)
            _assert(OBJ_DATA_5FB108, SFX_JENS_C_5FB0D8, 1183);
        vars->_halListBlock1[3] = 0;
        vars->_halListBlock1[2] = 0;
        vars->_halListBlock1[1] = 0;
        vars->_halListBlock1[0] = 0;
        vars->_halListBlock1Tail = 0;
        vars->halSlotSelfRef = vars->halSlot;
        vars->halSlot[2] = 0;
        vars->halSlot[1] = 0;
        vars->halSlot[0] = 0;
        vars->halSlot[3] = 1224736768;
        vars->halSlot[4] = 0;
        vars->halSlot[6] = 0;
        vars->halSlot[5] = 0;
        vars->halSubSlotSelfRef = vars->halSubSlot;
        vars->halSubSlot[1] = 0;
        vars->halSubSlot[0] = 0;
        vars->_halSubSlotZero[2] = 0;
        vars->_halSubSlotZero[1] = 0;
        vars->_halSubSlotZero[0] = 0;
        vars->halRenderFlags = 768;
        vars->halRenderFlags |= rand() & 0x1C00;
        vars->color.b = (uint8_t)-1;
        vars->color.g = (uint8_t)-1;
        vars->color.r = (uint8_t)-1;
        vars->color.a = (uint8_t)-1;
        vars->alpha = 255.0f;
        vars->intensity = initArgs->intensity;
        randRadius = rand() & 0x7F;
        vars->radius = (float)((fabs((randRadius - 64.0) / 256.0) + 0.625) * vars->intensity);
        vars->radiusDelta = vars->radius * 2.0f - vars->radius;
        vars->spawnSize = vars->radius + 0.000099999997f;
        memcpy(&vars->minSpawnSize, &vars->spawnSize, sizeof(vars->minSpawnSize));
        vars->spriteFrameId = explosions_Ion2Mats_704190[0];
        hal_ClearCacheRef_56E960(vars->halSlot);
        vars->position.x = -100.0f;
        vars->position.y = -100.0f;
        vars->position.z = -100.0f;
        randAge = rand() & 0x7F;
        vars->phase = (float)fabs((randAge - 64.0) / 160.0);
        vars->frame = vars->phase * 16.0f;
        vars->alpha = 255.0f - vars->phase * 255.0f * 2.0f;
        vars->targetMsgId = initArgs->targetMsgId;
        vars->subscriptionId = message_Subscribe_46E8D2(0xFFFFu, initArgs->targetMsgId);
        if (vars->subscriptionId == 0xFFFF)
            goto LABEL_5;
        vars->scaleBase = initArgs->scaleBase;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], obj);
        sfxJens_RandomPointOnTargetBboxLocal_4858C4(vars->targetMsgId, &vars->bboxOffset, vars->scaleBase);
        return 1;
    case MSG_EVENT_DESTROY:
        if (vars->subscriptionId != 0xFFFF)
            message_ReleaseSubscription_46E945(vars->subscriptionId);
        return 1;
    case MSG_EVENT_TICK:
        if (message_GetSubscriptionTarget_46EACF(vars->subscriptionId) == 0xFFFF)
        {
LABEL_5:
            message_DestroyObject_46E051(obj->Id);
            return 1;
        }
        else
        {
            vars->phase = vars->phase + *(float *)data;
            vars->frame = vars->phase * 16.0f;
            vars->alpha = 255.0f - vars->phase * 255.0f * 2.0f;
            vars->radius = vars->radiusDelta * *(float *)data * 2.0f + vars->radius;
            memcpy(&vars->spawnSize, &vars->intensity, sizeof(vars->spawnSize));
            memcpy(&vars->minSpawnSize, &vars->spawnSize, sizeof(vars->minSpawnSize));
            if (vars->phase > 0.5f)
            {
                vars->alpha = 255.0f;
                vars->phase = 0.0f;
                vars->frame = 0.0f;
                sfxJens_RandomPointOnTargetBboxLocal_4858C4(vars->targetMsgId, &vars->bboxOffset, vars->scaleBase);
                randTick = rand() & 0x7F;
                vars->radius = (float)((fabs((randTick - 64.0) / 256.0) + 0.625) * vars->intensity);
                vars->radiusDelta = vars->radius * 2.0f - vars->radius;
                memcpy(&vars->spawnSize, &vars->radius, sizeof(vars->spawnSize));
                memcpy(&vars->minSpawnSize, &vars->spawnSize, sizeof(vars->minSpawnSize));
            }
            else
            {
                vars->color.a = (uint8_t)(int32_t)(vars->alpha);
            }
            targetPose = message_GetPositionById_46E438(vars->targetMsgId);
            math_BuildMatrix4x3FromPose_46F260(&targetMatrix, (math_pose *)targetPose, 1.0f);
            math_TransformPoint_568950(&targetMatrix, &vars->bboxOffset, &vars->position);
            return 1;
        }
    case MSG_EVENT_RENDER:
        math_SetIdentityWithTranslation_5685B0(
            &vars->renderTransform,
            vars->position.x,
            vars->position.y,
            vars->position.z);
        vars->spriteFrameId = explosions_Ion2Mats_704190[(int32_t)(vars->frame) % 8];
        if (view_IsVisibleInFrustum_569100(*(struct hal_scene_view **)data, 0, &vars->position, 1.0f, 0))
        {
            vars->_halListBlock1[0] = *(int *)*(void **)data;
            if (vars->_halListBlock1[0])
                *(void **)(*(char **)*(void **)data + 4) = vars->_halListBlock1;
            *(int **)*(void **)data = vars->_halListBlock1;
            vars->_halListBlock1[1] = 0;
        }
        return 1;
    default:
        return 1;
    }
}

//----- (00484BE7) --------------------------------------------------------
void __cdecl sfxJens_BuildCameraAlignedRandomVec_484BE7(
    math_vec3 *outScaled,
    math_vec3 *outUnitDir,
    float scale,
    int randRangeDeg,
    int baseAngleDeg,
    char horizontalMode)
{
    long double levelLen;
    float x;
    float xa;
    float xb;
    float xc;
    float xd;
    float xe;
    float xf;
    math_vec3 levelDir;
    math_vec3 fwdAxis;
    math_vec3 refAxis;
    float lenThenAngle;
    math_quat qSpin;
    math_quat qCone;
    math_pose camPose;
    math_quat q;

    math_BuildPoseFromMatrix4x3_46F44C(&camPose, &viewport_States_705000[0].activeCamera->matrix);
    if (horizontalMode)
    {
        if (randRangeDeg)
        {
            xe = (float)(rand() % randRangeDeg + baseAngleDeg);
            math_QuatFromUnitAxisAngle_568CE0(&qCone, &camPose.axisX, xe);
            xf = (float)rand();                     /* rand() used directly as a spin angle in degrees (0..32767) */
            math_QuatFromUnitAxisAngle_568CE0(&qSpin, &camPose.axisY, xf);
            math_QuatMultiply_568D10(&qSpin, &qCone, &q);
            math_QuatRotateVector_568D90(&q, &camPose.axisY, outUnitDir);
        }
        else
        {
            refAxis.x = 0.0f;
            refAxis.y = 1.0f;
            refAxis.z = 0.0f;
            math_Vec3Cross_568B20(&fwdAxis, &camPose.axisY, &camPose.axisX);
            math_Vec3Cross_568B20(&levelDir, &refAxis, &camPose.axisX);
            levelLen = math_Vec3Length_568A50(&levelDir);
            lenThenAngle = (float)levelLen;         /* two roles: |levelDir| (float-rounded divisor), then the asin angle in degrees */
            if (levelLen > 0.0000099999997f)        /* fst/fcomp flt_5C0764 on the unrounded length, test ah,41h */
            {
                levelDir.x = levelDir.x / lenThenAngle;
                levelDir.y = levelDir.y / lenThenAngle;
                levelDir.z = levelDir.z / lenThenAngle;
                math_Vec3Cross_568B20(&refAxis, &camPose.axisX, &levelDir);
                math_Vec3Normalize_568A80(&refAxis);
                xc = (float)math_Vec3Dot_568B00(&fwdAxis, &refAxis);
                lenThenAngle = (float)(-math_Asin_568020(xc) * 57.29578f);
                math_QuatFromUnitAxisAngle_568CE0(&q, &camPose.axisX, lenThenAngle);
                math_QuatRotateVector_568D90(&q, &camPose.axisY, &levelDir);
            }
            math_Vec3Cross_568B20(&fwdAxis, &levelDir, &camPose.axisX);
            if (math_Vec3Length_568A50(&fwdAxis) > 0.0000099999997f)
            {
                xd = (float)baseAngleDeg;           /* if this test fails outUnitDir is NOT written */
                math_QuatFromAxisAngle_568C50(&q, &fwdAxis, xd);
                math_QuatRotateVector_568D90(&q, &levelDir, outUnitDir);
            }
        }
    }
    else
    {
        if (randRangeDeg)
        {
            xa = (float)(rand() % randRangeDeg + baseAngleDeg);
            math_QuatFromUnitAxisAngle_568CE0(&qCone, &camPose.axisY, xa);
            xb = (float)rand();                     /* rand() used directly as a spin angle in degrees (0..32767) */
            math_QuatFromUnitAxisAngle_568CE0(&qSpin, &camPose.axisX, xb);
            math_QuatMultiply_568D10(&qSpin, &qCone, &q);
        }
        else
        {
            x = (float)baseAngleDeg;
            math_QuatFromUnitAxisAngle_568CE0(&q, &camPose.axisY, x);
        }
        math_QuatRotateVector_568D90(&q, &camPose.axisX, outUnitDir);
    }
    if (outScaled)
    {
        outScaled->x = outUnitDir->x * scale;
        outScaled->y = outUnitDir->y * scale;
        outScaled->z = outUnitDir->z * scale;
    }
}

//----- (00484EA2) --------------------------------------------------------
void __cdecl sfxJens_SpawnGroundImpactBurst_484EA2(math_vec3 *origin, float scale)
{
    double floorHeight;
    float ffStrength;
    float ffStrengtha;
    float ffRadius;
    float scaleZ;
    float scaleZa;
    float lifetime;
    float lifetimea;
    /* STACK-ALIASING: the decomp's lightInit[4] / v11 / v12 / v13 / v14 / v15
     * are one contiguous 32-byte run at [ebp-28h] .. [ebp-0Ch], and `initData`
     * is handed to message_NewObject as the tile-light spawn payload (type
     * tileLight_SpawnInit, MSG_EVENT_INIT), which
     * tileLight_HandleMessage_4D40E1 reads as:
     *   +0x00 position[3] / +0x0C radius
     *   +0x10 updateFlags    = 0x300 = TILELIGHT_UPDATE_PALETTE | TILELIGHT_UPDATE_ONESHOT
     *   +0x14 palette        = weapons_LightsPalette_704070
     *   +0x18 animFrameStart / +0x19 animFrameEnd
     *   +0x1C animSpeed      = 30.0f
     * As separate locals only the first 16 bytes were the array, so the light
     * received a garbage palette pointer while updateFlags still advertised
     * one -- tileLight then dereferenced it at tileLight_message.c:88. */
    struct sfxJens_tile_light_init
    {
        float         position[3];
        float         radius;
        uint16_t      updateFlags;
        uint16_t      pad12;
        void         *palette;
        unsigned char animFrameStart;
        unsigned char animFrameEnd;
        uint16_t      pad1A;
        float         animSpeed;
    } initData;
    float floorHeightF;
    int colorWord;

    colorWord = -1305;                              /* bytes E7 FA FF FF */
    lifetime = 0.37f * scale;
    scaleZ = 0.69999999f * scale;
    ffStrength = 0.1f * scale;
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_SPHERE_ION,
        origin,
        0,
        &colorWord,
        ffStrength,
        scaleZ,
        scaleZ,
        lifetime);
    lifetimea = 0.69999999f * scale;
    scaleZa = 0.5f * scale;
    ffRadius = 1.5f * scale;
    ffStrengtha = 0.15000001f * scale;
    sfxImpact_SpawnShockRingWithFf_47FE00(
        SHOCK_RING_BIG,
        origin,
        0,
        &colorWord,
        ffStrengtha,
        ffRadius,
        scaleZa,
        lifetimea);
    floorHeight = world_QueryHeightAndNormal_4C8BA0(
        origin->x,
        origin->z,
        &camera_QueryHeightAndNormalContext_7064A4,
        0);
    floorHeightF = (float)floorHeight;
    /* (height - 2.0f) kept unrounded, fcomp origin.y, test ah,1 -> light spawned when less OR NaN */
    if (!(floorHeight - 2.0 >= origin->y))
    {
        initData.position[0] = origin->x;
        initData.position[1] = floorHeightF - 2.0f;
        initData.position[2] = origin->z;
        initData.radius = 4.0f;
        initData.palette = weapons_LightsPalette_704070;
        initData.animFrameStart = 48;
        initData.animFrameEnd = 64;
        initData.animSpeed = 30.0f;
        initData.updateFlags = 768;
        message_NewObject_46DB96(tileLight_HandleMessage_4D40E1, &initData, 2u, 0xFu);
    }
}

//----- (00484FD5) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnImpactStreak_484FD5(
    math_vec3 *origin,
    int16_t parentMsgId,
    float baseSize,
    float peakSize,
    float sizeFactor,
    float sinAmpX,
    float sinAmpY,
    float cameraDrift,
    float fadeStart,
    float lifetime)
{
    float safeLifetime;
    struct sfxJens_impact_streak_init_args initData;

    initData.position = origin;
    if (!(lifetime > 0.0f))                         /* test ah,41h -> 1.0 when lifetime <= 0 OR NaN */
        safeLifetime = 1.0f;
    else
        safeLifetime = lifetime;
    initData.invLifetime = 1.0f / safeLifetime;
    initData.baseSize = baseSize;
    initData.peakSize = peakSize;
    initData.parentMsgId = (uint16_t)parentMsgId;
    initData.sizeFactor = sizeFactor;
    initData.sinAmpX = sinAmpX;
    initData.sinAmpY = sinAmpY;
    initData.cameraDrift = cameraDrift;
    initData.fadeStart = fadeStart;
    return message_NewObject_46DB96(sfxJens_HandleImpactStreakMsg_48505F, &initData, MSG_OMEM_SMALL, 0x64u);
}

//----- (0048505F) --------------------------------------------------------
int __cdecl sfxJens_HandleImpactStreakMsg_48505F(struct message_object *self, uint16_t eventType, void *data)
{
    double baseSizeY;
    double baseSizeX;
    float dt;
    float toCamX;
    float toCamY;
    float toCamZ;
    struct sfxJens_impact_streak_init_args *initArgs;
    struct sfxJens_impact_streak_vars *vars;

    vars = self->vars;
    if (eventType == MSG_EVENT_INIT)
    {
        initArgs = data;
        vars->screenZ = 0;
        vars->screenY = 0;
        vars->screenX = 0;
        vars->_flag42 = 0;
        vars->_flag40 = 0;
        vars->renderFlags = 769;
        vars->color.r = (uint8_t)-1;
        vars->color.g = (uint8_t)-1;
        vars->color.b = (uint8_t)-1;
        vars->color.a = (uint8_t)-1;
        vars->_scratch28 = 0;
        vars->baseSize = initArgs->baseSize;
        vars->sizeFactor = initArgs->sizeFactor;
        vars->spriteFrameId = particle_MaterialList_704CC4[16];
        vars->currentSizeX = 0.001f;
        vars->currentSizeY = 0.001f;
        vars->position = *initArgs->position;
        vars->age = 0.0f;
        vars->invLifetime = initArgs->invLifetime;
        vars->sizeXTarget = 1.0f;
        vars->sizeYTarget = 1.0f;
        vars->peakSizeDelta = initArgs->peakSize - initArgs->baseSize;
        vars->cameraDrift = initArgs->cameraDrift;
        vars->sinAmpX = initArgs->sinAmpX;
        vars->sinAmpY = initArgs->sinAmpY;
        vars->fadeStart = initArgs->fadeStart;
        if (!(vars->fadeStart < 0.0f || vars->fadeStart > 0.0f))   /* test ah,40h -> replaced when 0.0 OR NaN */
            vars->fadeStart = 0.033333335f;
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
    }
    else if (eventType == MSG_EVENT_TICK)
    {
        dt = *(float *)data;
        vars->age = vars->invLifetime * *(float *)data + vars->age;
        if (vars->age >= 1.0f)
        {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
        baseSizeX = vars->baseSize;
        vars->sizeXTarget = (float)((1.0 - cos(vars->age * (double)3.1415927f / 2.0))
                                    * vars->peakSizeDelta
                                    * (vars->sizeFactor * 3.0)
                                    * vars->sinAmpX
                                    + baseSizeX);
        baseSizeY = vars->baseSize;
        vars->sizeYTarget = (float)((1.0 - cos(vars->age * (double)3.1415927f / 2.0))
                                    * vars->peakSizeDelta
                                    * (vars->sizeFactor / 4.0)
                                    * vars->sinAmpY
                                    + baseSizeY);
        vars->currentSizeX = vars->sizeXTarget;
        if (!(vars->currentSizeX >= 0.001f))
            vars->currentSizeX = 0.001f;
        vars->currentSizeY = vars->sizeYTarget;
        if (!(vars->currentSizeY >= 0.001f))
            vars->currentSizeY = 0.001f;
        if (vars->age > vars->fadeStart)
            vars->color.a = (uint8_t)(int32_t)((1.0 - vars->age) * (1.0 / vars->fadeStart) * 255.0);
        if (vars->cameraDrift > 0.0f)
        {
            toCamX = viewport_States_705000[0].activeCamera->matrix.m[9] - vars->position.x;
            toCamY = viewport_States_705000[0].activeCamera->matrix.m[10] - vars->position.y;
            toCamZ = viewport_States_705000[0].activeCamera->matrix.m[11] - vars->position.z;
            vars->position.x = toCamX * vars->cameraDrift * dt + vars->position.x;
            vars->position.y = toCamY * vars->cameraDrift * dt + vars->position.y;
            vars->position.z = toCamZ * vars->cameraDrift * dt + vars->position.z;
        }
    }
    else if (eventType == MSG_EVENT_RENDER
             && (vars->sizeXTarget > vars->sizeYTarget
                     ? view_IsVisibleInFrustum_569100(*(struct hal_scene_view **)data, 0, &vars->position, vars->sizeXTarget, 0)
                     : view_IsVisibleInFrustum_569100(*(struct hal_scene_view **)data, 0, &vars->position, vars->sizeYTarget, 0)))
    {
        vars->screenX = (int16_t)(int32_t)((vars->position.x - *((float *)data + 6)) * 256.0);
        vars->screenY = (int16_t)(int32_t)((vars->position.y - *((float *)data + 7)) * 256.0);
        vars->screenZ = (int16_t)(int32_t)((vars->position.z - *((float *)data + 8)) * 256.0);
        vars->renderLinkNext = *(void **)(*((char **)data + 18) + 32);
        if (vars->renderLinkNext)
            *((void **)vars->renderLinkNext + 1) = vars;
        vars->renderLinkPrev = 0;
        *(void **)(*((char **)data + 18) + 32) = vars;
    }
    return 1;
}

//----- (00485508) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnImpactStreakDefault_485508(
    math_vec3 *origin,
    int16_t parentMsgId,
    float baseSize,
    float peakSize,
    float lifetime)
{
    return sfxJens_SpawnImpactStreak_484FD5(
        origin,
        parentMsgId,
        baseSize,
        peakSize,
        1.3333334f,
        1.0f,
        1.0f,
        3.0f,
        0.5f,
        lifetime);
}

//----- (00485543) --------------------------------------------------------
void __cdecl sfxJens_OffsetHitPointAlongNormal_485543(float *hitPosNormal, int unused, math_vec3 *dst, float distance)
{
    (void)unused;
    dst->x = *hitPosNormal - hitPosNormal[3] * distance;
    dst->y = hitPosNormal[1] - hitPosNormal[4] * distance;
    dst->z = hitPosNormal[2] - hitPosNormal[5] * distance;
}

//----- (00485585) --------------------------------------------------------
void __cdecl sfxJens_RandomPointOnTargetBboxWorld_485585(uint16_t targetMsgId, math_vec3 *dstWorld, float bboxScale)
{
    sfxJens_RandomPointOnTargetBboxEx_4855A1(targetMsgId, dstWorld, 0, bboxScale);
}

//----- (004855A1) --------------------------------------------------------
void __cdecl sfxJens_RandomPointOnTargetBboxEx_4855A1(
    uint16_t targetMsgId,
    math_vec3 *dstWorld,
    math_vec3 *dstLocal,
    float bboxScale)
{
    long double camDist;
    double faceOffsetZ;
    double faceOffsetY;
    double faceOffsetX;
    int face;
    float dotAxisYxX;
    float dotAxisY;
    math_vec3 outCenterLocal;
    float camDistThenDotAxisX;
    math_pose *xform;
    struct camera_state *activeCamera;
    math_vec3 dirThenExtents;
    math_vec3 localPoint;
    math_matrix4x3 targetMatrix;

    activeCamera = viewport_States_705000[0].activeCamera;
    xform = message_GetPositionById_46E438(targetMsgId);
    dirThenExtents.x = xform->position.x - activeCamera->matrix.m[9];
    dirThenExtents.y = xform->position.y - activeCamera->matrix.m[10];
    dirThenExtents.z = xform->position.z - activeCamera->matrix.m[11];
    camDist = math_Vec3Length_568A50(&dirThenExtents);
    camDistThenDotAxisX = (float)camDist;
    if (!(camDist < 0.0 || camDist > 0.0))          /* test ah,40h -> taken when 0.0 OR NaN; dstLocal untouched on this path */
    {
        *dstWorld = xform->position;
    }
    else
    {
        dirThenExtents.x = dirThenExtents.x / camDistThenDotAxisX;
        dirThenExtents.y = dirThenExtents.y / camDistThenDotAxisX;
        dirThenExtents.z = dirThenExtents.z / camDistThenDotAxisX;
        camDistThenDotAxisX = (float)math_Vec3Dot_568B00(&xform->axisX, &dirThenExtents);
        dotAxisY = (float)math_Vec3Dot_568B00(&xform->axisY, &dirThenExtents);
        math_Vec3Cross_568B20(&localPoint, &xform->axisY, &xform->axisX);
        dotAxisYxX = (float)math_Vec3Dot_568B00(&localPoint, &dirThenExtents);
        sfxJens_GetTargetBoundsAtMessage_4842B8(targetMsgId, &dirThenExtents, &outCenterLocal);
        face = rand() % 3;
        if (face)
        {
            if (face == 1)
            {
                localPoint.x = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (dirThenExtents.x * 0.5 * bboxScale)));
                if (!(dotAxisY >= 0.0f))
                    faceOffsetY = dirThenExtents.y * 0.5 * bboxScale;
                else
                    faceOffsetY = dirThenExtents.y * -0.5 * bboxScale;
                localPoint.y = (float)faceOffsetY;
                localPoint.z = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (dirThenExtents.z * 0.5 * bboxScale)));
            }
            else if (face == 2)
            {
                if (!(dotAxisYxX >= 0.0f))
                    faceOffsetX = dirThenExtents.x * 0.5 * bboxScale;
                else
                    faceOffsetX = dirThenExtents.x * -0.5 * bboxScale;
                localPoint.x = (float)faceOffsetX;
                localPoint.y = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (dirThenExtents.y * 0.5 * bboxScale)));
                localPoint.z = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (dirThenExtents.z * 0.5 * bboxScale)));
            }
        }
        else
        {
            localPoint.x = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (dirThenExtents.x * 0.5 * bboxScale)));
            localPoint.y = (float)(((rand() & 0x7F) - 64.0) / (64.0 / (dirThenExtents.y * 0.5 * bboxScale)));
            if (!(camDistThenDotAxisX >= 0.0f))
                faceOffsetZ = dirThenExtents.z * 0.5 * bboxScale;
            else
                faceOffsetZ = dirThenExtents.z * -0.5 * bboxScale;
            localPoint.z = (float)faceOffsetZ;
        }
        localPoint.x = outCenterLocal.x + localPoint.x;
        localPoint.y = outCenterLocal.y + localPoint.y;
        localPoint.z = outCenterLocal.z + localPoint.z;
        if (dstLocal)
            *dstLocal = localPoint;
        math_BuildMatrix4x3FromPose_46F260(&targetMatrix, xform, 1.0f);
        math_TransformPoint_568950(&targetMatrix, &localPoint, dstWorld);
    }
}

//----- (004858C4) --------------------------------------------------------
void __cdecl sfxJens_RandomPointOnTargetBboxLocal_4858C4(uint16_t targetMsgId, math_vec3 *dstLocal, float bboxScale)
{
    math_vec3 worldScratch;

    sfxJens_RandomPointOnTargetBboxEx_4855A1(targetMsgId, &worldScratch, dstLocal, bboxScale);
}

//----- (004858E7) --------------------------------------------------------
void __cdecl sfxJens_GetTargetBboxFaceEdges_4858E7(
    uint16_t targetMsgId,
    math_vec3 *outCorner,
    math_vec3 *outEdgeX,
    math_vec3 *outEdgeY,
    float bboxScale)
{
    math_pose *targetPose;
    math_vec3 point;
    math_matrix4x3 targetMatrix;
    math_vec3 outExtents;
    math_vec3 outCenterLocal;

    targetPose = message_GetPositionById_46E438(targetMsgId);
    math_BuildMatrix4x3FromPose_46F260(&targetMatrix, targetPose, 1.0f);
    sfxJens_GetTargetBoundsAtMessage_4842B8(targetMsgId, &outExtents, &outCenterLocal);
    point.x = outCenterLocal.x - outExtents.x * 0.5f * bboxScale;
    point.y = outExtents.y * 0.5f * bboxScale + outCenterLocal.y;
    point.z = outCenterLocal.z - outExtents.z * 0.5f * bboxScale;
    math_TransformPoint_568950(&targetMatrix, &point, outCorner);
    point.x = outExtents.x * 0.5f * bboxScale + outCenterLocal.x;
    point.y = outExtents.y * 0.5f * bboxScale + outCenterLocal.y;
    point.z = outCenterLocal.z - outExtents.z * 0.5f * bboxScale;
    math_TransformPoint_568950(&targetMatrix, &point, &point);
    outEdgeX->x = point.x - outCorner->x;
    outEdgeX->y = point.y - outCorner->y;
    outEdgeX->z = point.z - outCorner->z;
    point.x = outCenterLocal.x - outExtents.x * 0.5f * bboxScale;
    point.y = outExtents.y * 0.5f * bboxScale + outCenterLocal.y;
    point.z = outExtents.z * 0.5f * bboxScale + outCenterLocal.z;
    math_TransformPoint_568950(&targetMatrix, &point, &point);
    outEdgeY->x = point.x - outCorner->x;
    outEdgeY->y = point.y - outCorner->y;
    outEdgeY->z = point.z - outCorner->z;
}

//----- (00485A4A) --------------------------------------------------------
void __cdecl sfxJens_SpawnProjectileImpactByType_485A4A(void *hitEvent)
{
    math_vec3 origin;

    /* 0x00485A50: `mov eax,[ebp+8] / cmp dword ptr [eax+8], 0 / je` -- the
     * binary's ONLY guard here is the impactOrigin POINTER at +0x08, read as a
     * dword. The weaponClass word it routes on lives at +0x04 and is not
     * fetched until 0x00485A9C (`xor ecx,ecx / mov cx, word ptr [eax+4]`).
     *
     * The scripted, non-physical hit mission_DamageBox_40B94E builds (type 7 at
     * +0x04, NULL at +0x08) is exactly what this one test is there to drop. */
    if (*((void **)hitEvent + 2))
    {
        if (mission_PauseFlag_704D28)
            origin = **((math_vec3 **)hitEvent + 2);
        else
            sfxJens_OffsetHitPointAlongNormal_485543(*((float **)hitEvent + 2), 0, &origin, 0.2f);
        switch (*((uint16_t *)hitEvent + 2))
        {
        case 8:
        case 9:
            return;
        case 0xA:
        case 0xB:
        case 0xD:
        case 0xE:
            explosions_SpawnFireBurstSized_4C300B(&origin, 0.60000002f);
            break;
        case 0xC:
            sfxJens_SpawnIonImpact_4844CE(&origin, 0xFFFF, 0.40000001f, 0);
            break;
        default:
            sfxJens_SpawnSplashGlowEmitter_48373C(&origin, 0.050000001f, 0.2f);
            explosions_SpawnFireBurstSized_4C300B(&origin, 0.2f);
            break;
        }
    }
}

//----- (00485B34) --------------------------------------------------------
void __cdecl sfxJens_TickCalamariAmbientDrips_485B34(void)
{
    double distSqWide;
    double distWide;
    double camDist;
    double dripSpeed;
    double jitter;
    float X;
    float X_4;
    int randByte;
    double now;
    float dripCountF;
    float dripPos[3];
    math_vec3 ventPos;
    float distScale;
    struct sfxJens_water_drip_init_args dripInit;
    uint8_t dripAnimParams[4];
    int ringColor;
    float dripBaseSpeed;
    math_vec3 debrisDir;
    int numCandidates;
    int loopGuardThenDripCount;
    char *vent;
    int idx;
    float camX;
    float camY;
    float camZ;
    float distSqThenDist;
    math_vec3 camToVent;
    /* [FRAME] The candidate buffer overruns, in the ORIGINAL as well as here:
     * the loop guard below tests a variable set to 0 before the loop and never
     * incremented inside it (0x485BA9 `mov [ebp-0x44],0`, guard 0x485BC2
     * `cmp [ebp-0x44],0Ch`), while the real counter is unbounded. The port is
     * faithful in overrunning; what it must not do is overrun into different
     * storage.
     *
     * The original lays three locals back to back from ebp-0x1C:
     *     ebp-0x1C  candidate buffer, 12 bytes  (store: 0x485C7C
     *                                            `mov [ebp+edx-0x1c],al`)
     *     ebp-0x10  p_matrix   -- written once at 0x485B69, read only before
     *                             the loop, dead after it
     *     ebp-0x0C  velocity   -- written before the loop, READ inside it and
     *                             again after it
     * so 28 bytes are reachable, and a stored index always reads back intact
     * because nothing in the loop rewrites that region. At most 24 vents fall
     * inside the 30-unit sphere on lv.d, so retail never exceeds 28 -- it
     * survives by accident, but deterministically.
     *
     * Given three separate locals the compiler picks its own layout, and the
     * overrun landed on a vec3 rewritten every iteration; slot >= 20 then read
     * back float mantissa bytes and indexed a 40-entry array. Spell the
     * original's layout out instead of hoping for it. Corrupting velocity is
     * part of the behaviour being reproduced: it degrades the in-front-of-
     * camera test inside the loop and steers the debris direction after it. */
    union {
        int8_t cand[28];
        struct {
            int8_t          pad_00[12];
            math_matrix4x3 *p_matrix;
            math_vec3       velocity;
        } f;
    } frame;
    _Static_assert(sizeof(frame) == 28,
                   "original cand/p_matrix/velocity frame is 28 bytes");

    if (game_levelId_704264 == 13 && game_ElapsedSeconds_704268 > sfxJens_calamariDripCooldown_64BCB4)
    {
        frame.f.p_matrix = &viewport_States_705000[0].activeCamera->matrix;
        camX = frame.f.p_matrix->m[9];
        camY = frame.f.p_matrix->m[10];
        camZ = frame.f.p_matrix->m[11];
        frame.f.velocity.x = frame.f.p_matrix->m[2];
        frame.f.velocity.y = frame.f.p_matrix->m[5];
        frame.f.velocity.z = frame.f.p_matrix->m[8];
        idx = 0;
        loopGuardThenDripCount = 0;
        numCandidates = 0;
        while (loopGuardThenDripCount < 0xC && idx < l3d_LevelData_704040->numAuxObjects)
        {
            vent = l3d_LevelData_704040->auxObjects[idx];
            camToVent.x = *((float *)vent + 4) - camX;
            camToVent.y = *((float *)vent + 5) - camY;
            camToVent.z = *((float *)vent + 6) - camZ;
            distSqWide = camToVent.x * camToVent.x + camToVent.y * camToVent.y + camToVent.z * camToVent.z;
            distSqThenDist = (float)distSqWide;
            if (!(distSqWide >= 900.0))             /* test ah,1 -> accepted when < 900 (30 units) OR NaN */
            {
                distWide = sqrt(distSqThenDist);
                distSqThenDist = (float)distWide;
                if (distWide > 0.0 && math_Vec3Dot_568B00(&frame.f.velocity, &camToVent) / distSqThenDist >= 0.0)
                    frame.cand[numCandidates++] = (int8_t)idx;
            }
            ++idx;
        }
        if (numCandidates)
        {
            ringColor = -7302926;
            dripAnimParams[0] = (uint8_t)-90;
            dripAnimParams[1] = 57;
            dripAnimParams[2] = 28;
            dripAnimParams[3] = (uint8_t)-1;
            vent = l3d_LevelData_704040->auxObjects[(uint8_t)frame.cand[rand() % numCandidates]];
            dripBaseSpeed = 0.2f;
            camDist = sfxJens_GetCameraDistance_4836F3((math_vec3 *)((float *)vent + 4));
            distScale = (float)camDist;
            if (camDist > 4.0)
                distScale = 4.0f;
            distScale = distScale / 2.5f;
            dripBaseSpeed = dripBaseSpeed * distScale;
            if (distScale > 0.0f)
                dripCountF = 12.0f / distScale;
            else
                dripCountF = 1.0f;
            loopGuardThenDripCount = (int32_t)(dripCountF);
            if (loopGuardThenDripCount > 7)
                loopGuardThenDripCount = 12;        /* count above 7 becomes 12, not 7 */
            ventPos.x = *((float *)vent + 4);
            ventPos.z = *((float *)vent + 6);
            ventPos.y = world_QueryHeightAndNormal_4C8BA0(ventPos.x, ventPos.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
            dripInit.parentMsgId = -1;
            dripInit.dripColor = (uint32_t *)&ringColor;
            dripInit.splashColor = (uint32_t *)dripAnimParams;
            dripInit.position = (math_vec3 *)dripPos;
            dripPos[1] = ventPos.y;
            for (idx = 0; idx < loopGuardThenDripCount; ++idx)
            {
                dripPos[0] = (float)(((rand() & 0x7F) - 64.0) / 106.66666f + ventPos.x);
                dripPos[2] = (float)(((rand() & 0x7F) - 64.0) / 106.66666f + ventPos.z);
                dripSpeed = ((rand() & 0x7F) - 64.0) / 640.0 + dripBaseSpeed;
                dripInit.size = (float)dripSpeed;
                if (!(dripSpeed > 0.0))
                    dripInit.size = 0.001f;         /* 0x3A83126F */
                message_NewObject_46DB96(sfxJens_HandleWaterDripMsg_483DEC, &dripInit, MSG_OMEM_SMALL, 0xAu);
            }
            sfxImpact_SpawnShockRingWithFf_47FE00(
                SHOCK_RING_FLAG_PULSE | SHOCK_RING_SPHERE_FIRE,
                &ventPos,
                0,
                &ringColor,
                0.40000001f,
                1.3f,
                0.40000001f,
                0.5f);
            ventPos.y = ventPos.y - 0.30000001f;
            sfxJens_SpawnSplashGlowEmitter_48373C(&ventPos, 0.2f, 0.40000001f);
            explosions_SpawnSmoke_4C359B(&ventPos, 2.5f, explosions_PaletteWater_704080);
            if ((rand() & 3) != 0)
            {
                sfxImpact_BuildRandomDirVec_47F7D4(&frame.f.velocity, &debrisDir, 0.60000002f, 40, 0, 0);
                ventPos.x = ventPos.x + frame.f.velocity.x;
                ventPos.y = ventPos.y + frame.f.velocity.y;
                ventPos.z = ventPos.z + frame.f.velocity.z;
                sfxImpact_ScaleVecByRandomFactor_47F95D(&debrisDir, 0.5f, 1.5f);
                X_4 = (float)(((rand() & 0x7F) - 64.0) / 320.0 + 0.80000001f);   /* this rand() runs before the one for X */
                X = (float)-(((rand() & 0x7F) - 64.0) / 64.0 + 3.0);
                sfxImpact_SpawnDebrisChunk_47F124(&ventPos, &debrisDir, 10.0f, X, X_4);
            }
            memset(&frame.f.velocity, 0, sizeof(frame.f.velocity));
            snd_PlayOneShot3D_58A6E3((snd_3dSource *)0, &ventPos, &frame.f.velocity, 18.0f, 0.5f, 0, 125, 0x5Au, 0x14u);
            now = game_ElapsedSeconds_704268;
            randByte = rand() & 0x7F;
            jitter = fabs((randByte - 64.0) / 64.0);
            sfxJens_calamariDripCooldown_64BCB4 = (float)((jitter + 0.5) / (numCandidates / 3.0) + now);
        }
        else
        {
            sfxJens_calamariDripCooldown_64BCB4 = game_ElapsedSeconds_704268;
        }
    }
}

//----- (00486054) --------------------------------------------------------
void __cdecl sfxJens_SpawnWake_486054(
    int16_t targetMsgId,
    math_pose *xform,
    float axisAmplitude,
    float yawDeg,
    float pitchDeg,
    float drift,
    float lifetime,
    math_vec3 *targetOffset,
    float emitterSize)
{
    struct sfxJens_wake_init_args wakeInit;

    if (sfxJens_initialized_64BC88 && drift > 0.0f && math_Vec3Length_568A50(&xform->velocity) > 0.0)
    {
        wakeInit.xform = xform;
        wakeInit.axisAmplitude = axisAmplitude / 2.0f;
        wakeInit.drift = drift;
        wakeInit.yawDeg = yawDeg;
        wakeInit.pitchDeg = pitchDeg;
        wakeInit.fadeRate = 1.0f / lifetime;
        wakeInit.targetMsgId = targetMsgId;
        wakeInit.targetOffset = targetOffset;
        wakeInit.emitterSize = emitterSize;
        wakeInit.emitterGravity = 0.30000001f;
        wakeInit.rgbPalette = &sfxJens_Color_5FAED4;
        wakeInit.colorPaletteOverride = 0;
        message_NewObject_46DB96(sfxJens_HandleWakeMsg_486107, &wakeInit, 2u, 0xFu);
    }
}

//----- (00486107) --------------------------------------------------------
int __cdecl sfxJens_HandleWakeMsg_486107(struct message_object *self, uint16_t eventType, void *data)
{
    float degrees;
    float degreesa;
    float dt;
    math_quat qTmp;
    math_quat qAcc;
    math_vec3 sideAxis;
    struct sfxJens_wake_vars *vars;
    math_vec3 sprayOrigin;
    float sprayOffset;
    math_quat qRot;

    vars = self->vars;
    switch (eventType)
    {
    case MSG_EVENT_INIT:
        if ((self->flagWord & 1) != 0)
            _assert(SIZEOF_STRUCT_WAKE_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FB14C, SFX_JENS_C_5FB11C, 2141);
        vars->wakeInstPrimary = (struct object_simple_instance *)object_LookupAndDeepCopy_470C63(WAKE_5FB17C);
        if (!vars->wakeInstPrimary)
            _assert(WAKE_INST_NEQ_NULL_5FB1B4, SFX_JENS_C_5FB184, 2144);
        object_SetFlags_471D89(&vars->wakeInstPrimary->header, 0, 0x9010000u, 0);
        vars->wakeInstMirror = (struct object_simple_instance *)object_LookupAndDeepCopy_470C63(WAKE_5FB1C8);
        if (!vars->wakeInstMirror)
            _assert(WAKE_INST2_NEQ_NULL_5FB200, SFX_JENS_C_5FB1D0, 2148);
        object_SetFlags_471D89(&vars->wakeInstMirror->header, 0, 0x9010000u, 0);
        qmemcpy(vars, *(void **)data, 0x30u);
        math_Vec3Cross_568B20(&sideAxis, &vars->primary.axisY, &vars->primary.axisX);
        sprayOffset = (float)(((rand() & 0x7F) - 64.0) / (64.0 / *((float *)data + 4)));
        sprayOrigin.x = sideAxis.x * sprayOffset + vars->primary.position.x;
        sprayOrigin.y = sideAxis.y * sprayOffset + vars->primary.position.y;
        sprayOrigin.z = sideAxis.z * sprayOffset + vars->primary.position.z;
        sfxJens_SpawnWakeSprayEmitter_4867F3(*((uint16_t *)data + 22), &sprayOrigin, *((math_vec3 **)data + 1),
                                             *((float *)data + 9), *((float *)data + 10), *((void **)data + 3));
        vars->initialAxisXSnapshot = vars->primary.axisX;
        vars->initialAxisYSnapshot = vars->primary.axisY;
        vars->primary.position.x = vars->primary.position.x - sideAxis.x * *((float *)data + 4);
        vars->primary.position.y = vars->primary.position.y - sideAxis.y * *((float *)data + 4);
        vars->primary.position.z = vars->primary.position.z - sideAxis.z * *((float *)data + 4);
        math_QuatFromUnitAxisAngle_568CE0(&qRot, &sideAxis, 5.0f);
        math_QuatFromUnitAxisAngle_568CE0(&qAcc, &vars->primary.axisX, *((float *)data + 7));
        math_QuatMultiply_568D10(&qRot, &qAcc, &qTmp);
        qAcc = qTmp;
        math_QuatFromUnitAxisAngle_568CE0(&qTmp, &vars->primary.axisY, *((float *)data + 6));
        math_QuatMultiply_568D10(&qAcc, &qTmp, &qRot);
        math_QuatRotateVector_568D90(&qRot, &vars->primary.axisX, &vars->primary.axisX);
        math_QuatRotateVector_568D90(&qRot, &vars->primary.axisY, &vars->primary.axisY);
        qmemcpy(&vars->mirror, *(void **)data, sizeof(vars->mirror));
        vars->mirror.position.x = sideAxis.x * *((float *)data + 4) + vars->mirror.position.x;
        vars->mirror.position.y = sideAxis.y * *((float *)data + 4) + vars->mirror.position.y;
        vars->mirror.position.z = sideAxis.z * *((float *)data + 4) + vars->mirror.position.z;
        math_QuatFromUnitAxisAngle_568CE0(&qRot, &sideAxis, 5.0f);
        degrees = -*((float *)data + 7);
        math_QuatFromUnitAxisAngle_568CE0(&qAcc, &vars->mirror.axisX, degrees);
        math_QuatMultiply_568D10(&qRot, &qAcc, &qTmp);
        qAcc = qTmp;
        degreesa = -*((float *)data + 6);
        math_QuatFromUnitAxisAngle_568CE0(&qTmp, &vars->mirror.axisY, degreesa);
        math_QuatMultiply_568D10(&qAcc, &qTmp, &qRot);
        math_QuatRotateVector_568D90(&qRot, &vars->mirror.axisX, &vars->mirror.axisX);
        math_QuatRotateVector_568D90(&qRot, &vars->mirror.axisY, &vars->mirror.axisY);
        vars->color.r = **((uint8_t **)((sfx_rgba **)data + 2));
        vars->color.g = (*((sfx_rgba **)data + 2))->g;
        vars->color.b = (*((sfx_rgba **)data + 2))->b;
        vars->color.a = (uint8_t)-1;
        object_RetintInstance_470E81(vars->wakeInstPrimary, &vars->color);
        object_RetintInstance_470E81(vars->wakeInstMirror, &vars->color);
        vars->visRadius = ((struct hob_object *)vars->wakeInstPrimary->header.modelData)->boundingRadius;
        vars->currentScale.x = 0.2f;
        vars->currentScale.y = 0.2f;
        vars->currentScale.z = 0.2f * *((float *)data + 5);
        vars->scaleRate.x = 0.2f;
        vars->scaleRate.y = 0.2f;
        vars->scaleRate.z = 0.40000001f * *((float *)data + 5);
        vars->age = 0.0f;
        vars->invLifetime = *((float *)data + 8);
        message_AddToGroupSorted_46D459(message_GroupIds_7071A0[10], self);
        return 1;
    case MSG_EVENT_DESTROY:
        object_DisposeInstance_4710E0(&vars->wakeInstPrimary->header);
        object_DisposeInstance_4710E0(&vars->wakeInstMirror->header);
        return 1;
    case MSG_EVENT_TICK:
        dt = *(float *)data;
        vars->age = *(float *)data * vars->invLifetime + vars->age;
        if (vars->age >= 1.0f)
        {
            message_DestroyObject_46E051(self->Id);
            return 1;
        }
        else
        {
            vars->color.a = (uint8_t)(int32_t)(255.0 - 255.0 * vars->age);
            object_RetintInstance_470E81(vars->wakeInstPrimary, &vars->color);
            object_RetintInstance_470E81(vars->wakeInstMirror, &vars->color);
            vars->currentScale.x = vars->scaleRate.x * dt * vars->invLifetime + vars->currentScale.x;
            vars->currentScale.y = vars->scaleRate.y * dt * vars->invLifetime + vars->currentScale.y;
            vars->currentScale.z = vars->scaleRate.z * dt * vars->invLifetime + vars->currentScale.z;
            vars->primary.position.y = 0.2f * dt + vars->primary.position.y;
            vars->mirror.position.y = 0.2f * dt + vars->mirror.position.y;
            return 1;
        }
    case MSG_EVENT_RENDER:
        math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(
            &vars->wakeInstPrimary->part0.matrix,
            &vars->primary,
            &vars->currentScale);
        object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &vars->wakeInstPrimary->header, &vars->primary.position, vars->visRadius);
        math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(
            &vars->wakeInstMirror->part0.matrix,
            &vars->mirror,
            &vars->currentScale);
        object_QueueIfVisible_4715B2(*(struct hal_scene_view **)data, &vars->wakeInstMirror->header, &vars->mirror.position, vars->visRadius);
        return 1;
    default:
        return 1;
    }
}

//----- (004867F3) --------------------------------------------------------
uint16_t __cdecl sfxJens_SpawnWakeSprayEmitter_4867F3(
    uint16_t targetMsgId,
    math_vec3 *origin,
    math_vec3 *targetOffset,
    float emitterSize,
    float gravity,
    void *colorPaletteOverride)
{
    uint16_t emitterId;
    struct particle_emitter_init initData;
    float endHalfSize;
    float baseHalfSize;

    if (targetMsgId == 0xFFFF)
        _assert(PARENT_NEQ_NODE_NIL_5FB244, SFX_JENS_C_5FB214, 2035);
    baseHalfSize = 1.0f * emitterSize * 0.5f;
    endHalfSize = 3.0f * emitterSize * 0.5f;
    initData.visRadius = 5.0f;
    initData.pos = *origin;
    initData.baseVel.x = 0.0f;
    initData.baseVel.y = -1.0f * gravity;
    memset(&initData.baseVel.z, 0, 16);
    initData.axisX.z = 1.0f;
    initData.axisSide.x = 1.0f;
    initData.axisSide.y = 0.0f;
    initData.axisSide.z = 0.0f;
    initData.spawnDiscRadius = 0.025f;
    initData.axisXSpreadDeg = 30;
    initData.axisSideSpreadDeg = 30;
    initData.spawnRate = 10.0f;
    initData.spawnRateRandom = 0.0f;
    initData.spawnRateDecay = 0.0f;
    initData.particleLifetime = 0.5f;
    initData.particleLifetimeRand = 0.0f;
    initData.drag = 0.050000001f;
    initData.reserved58 = 1.0f;
    initData.reserved5C = 0.0f;
    initData.spriteFrameArray = particle_MaterialList_704CC4 + 14;
    initData.spriteFrameCount = 1;
    if (colorPaletteOverride)
    {
        initData.colorPaletteArray = colorPaletteOverride;
        initData.colorAnimFrameCount = 16;
    }
    else
    {
        if (game_levelId_704264 == GAME_LV_GERRARD_V)
            initData.colorPaletteArray = (char *)particle_ColorPalette_704CC8 + 48 * 4;
        else
            initData.colorPaletteArray = (char *)particle_ColorPalette_704CC8 + 32 * 4;
        initData.colorAnimFrameCount = 16;
    }
    initData.baseSize = (uint16_t)(int32_t)(256.0 * baseHalfSize + 1.0);
    initData.endSize = (uint16_t)(int32_t)(256.0 * endHalfSize + 1.0);
    initData.particleCountdown = 5;
    initData.halObjectFlags = 150994944;
    initData.flags = 3;
    emitterId = particle_SpawnEmitter_473344(&initData);
    particle_BindAction_47337B(emitterId, &sfxJens_splashAction_64BCB8);
    particle_BindTarget_473404(emitterId, targetMsgId, targetOffset, 0.0f);
    return emitterId;
}

//----- (004869EB) --------------------------------------------------------
void __cdecl sfxJens_SpawnWakeRateLimited_4869EB(
    int16_t targetMsgId,
    math_pose *xform,
    float axisAmplitude,
    float yawDeg,
    float pitchDeg,
    float drift,
    float lifetime,
    math_vec3 *targetOffset,
    float emitterSize)
{
    double distScaleWide;
    double dripSpeed;
    float dripCountF;
    float cooldownTicks;
    math_vec3 floorPos;
    int dripCount;
    int i;
    float distScale;
    struct sfxJens_water_drip_init_args dripInit;
    uint8_t dripAnimParams[4];
    uint8_t dripColor[4];
    float dripBaseSpeed;
    struct sfxJens_wake_init_args wakeInit;

    if (sfxJens_initialized_64BC88 && game_ElapsedSeconds_704268 >= sfxJens_wakeSpawnCooldown_64BCE0)
    {
        if (game_LowFxMode_64AF0C)
            cooldownTicks = 8.0f;
        else
            cooldownTicks = 4.0f;
        sfxJens_wakeSpawnCooldown_64BCE0 = 0.033333335f * cooldownTicks + game_ElapsedSeconds_704268;
        if (drift > 0.0f && math_Vec3Length_568A50(&xform->velocity) > 0.0)
        {
            if (world_IsWaterAt_4CA7E6(xform->position.x, xform->position.z))
            {
                wakeInit.rgbPalette = &sfxJens_Color_5FAED4;
                wakeInit.colorPaletteOverride = 0;
            }
            else
            {
                wakeInit.colorPaletteOverride = explosions_PaletteGround_7040E0;
                wakeInit.rgbPalette = (sfx_rgba *)explosions_PaletteGround_7040E0;
            }
            wakeInit.xform = xform;
            wakeInit.axisAmplitude = axisAmplitude / 2.0f;
            wakeInit.drift = drift;
            wakeInit.yawDeg = yawDeg;
            wakeInit.pitchDeg = pitchDeg;
            wakeInit.fadeRate = 1.0f / lifetime;
            wakeInit.targetMsgId = targetMsgId;
            wakeInit.targetOffset = targetOffset;
            wakeInit.emitterSize = emitterSize;
            wakeInit.emitterGravity = 0.30000001f;
            message_NewObject_46DB96(sfxJens_HandleWakeMsg_486107, &wakeInit, 2u, 0xFu);
        }
        if (game_levelId_704264 == 13)
        {
            dripColor[0] = (uint8_t)-60;
            memset(&dripColor[1], 96, 2);
            dripColor[3] = (uint8_t)-1;
            dripAnimParams[0] = (uint8_t)-90;
            dripAnimParams[1] = 57;
            dripAnimParams[2] = 28;
            dripAnimParams[3] = (uint8_t)-1;
            distScaleWide = sfxJens_GetCameraDistance_4836F3(&xform->position) / 2.5;
            distScale = (float)distScaleWide;
            dripBaseSpeed = (float)(distScaleWide * 0.050000001f);
            if (distScale > 0.0f)
                dripCountF = 7.0f / distScale;
            else
                dripCountF = 1.0f;
            dripCount = (int32_t)(dripCountF);
            if (dripCount > 7)
                dripCount = 7;
            floorPos.x = xform->position.x;
            floorPos.z = xform->position.z;
            floorPos.y = world_QueryHeightAndNormal_4C8BA0(floorPos.x, floorPos.z, &camera_QueryHeightAndNormalContext_7064A4, 0);
            dripInit.position = &floorPos;
            dripInit.parentMsgId = -1;
            dripInit.dripColor = (uint32_t *)dripColor;
            dripInit.splashColor = (uint32_t *)dripAnimParams;
            for (i = 0; i < dripCount; ++i)
            {
                dripSpeed = ((rand() & 0x7F) - 64.0) / 1280.0 + dripBaseSpeed;
                dripInit.size = (float)dripSpeed;
                if (!(dripSpeed > 0.0))
                    dripInit.size = 0.001f;         /* 0x3A83126F */
                message_NewObject_46DB96(sfxJens_HandleWaterDripMsg_483DEC, &dripInit, MSG_OMEM_SMALL, 0xAu);
            }
            sfxJens_SpawnSplashGlowEmitter_48373C(&floorPos, 0.1f, 0.5f);
        }
    }
}
