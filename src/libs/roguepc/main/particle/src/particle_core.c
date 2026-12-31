/**
 * @file particle_core.c
 * @brief Particle subsystem lifecycle, emitter API wrappers and spawn helpers.
 *
 * Lifecycle and API functions of particle.c
 * (D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c): Init, Cleanup,
 * SpawnEmitter, KillEmitter, BindAction, BindTarget, SetEmitterPos,
 * GetEmitterVars, SetupForSpawn and SpawnTestEmitter. The emitter message
 * handler and the per-particle spawn / tick functions live in
 * particle_emitter.c.
 */

#include "internal/particle_internal.h"

/* ------------------------------------------------------------------ */
/*  Assertion message + resource-name string constants (.rdata)        */
/* ------------------------------------------------------------------ */

char PARTICLE_C_5F97F4[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c";
char PARTICLE_POOL_NEQ_NULL_5F9824[]     = "particle_pool != NULL";
char PART_SPR_5F983C[]                   = "part_spr";
char PART_PAL_5F9848[]                   = "part_pal";
char PARTICLE_C_5F9854[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c";
char PARTICLE_COLORS_NEQ_NULL_5F9884[]   = "particle_colors != NULL";
char PARTICLE_C_5F989C[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c";
char VARS_NEQ_NULL_5F98CC[]              = "vars != NULL";
char PARTICLE_C_5F98DC[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c";
char VARS_PARTICLES_EQ_NODE_NIL_5F990C[] = "vars->particles == NODE_NIL";

/* ------------------------------------------------------------------ */
/*  Globals (.bss, zero-initialised)                                   */
/* ------------------------------------------------------------------ */

uint16_t              particle_FreeListHead_64B770;
particle_action_block particle_TestAttractor_64B778;
particle_slot        *particle_Pool_64B79C;
uint16_t             *particle_MaterialList_704CC4;
particle_color       *particle_ColorPalette_704CC8;

void __cdecl particle_Init_4731E0(void)
{
    uint16_t nextLink;
    uint16_t prevLink;
    int slotIndex;
    int palIndex;

    particle_Pool_64B79C = (particle_slot *)gsys_Malloc_5846F0(0x3600u, 0);
    if ( !particle_Pool_64B79C )
        gsys_ReportFatalAssert(PARTICLE_POOL_NEQ_NULL_5F9824, PARTICLE_C_5F97F4, 72);
    for ( slotIndex = 0; slotIndex < 128; ++slotIndex )
    {
        if ( slotIndex )
            prevLink = (uint16_t)(slotIndex - 1);
        else
            prevLink = 0xFFFF;
        particle_Pool_64B79C[slotIndex].linkPrev = prevLink;
        if ( slotIndex == 127 )
            nextLink = 0xFFFF;
        else
            nextLink = (uint16_t)(slotIndex + 1);
        particle_Pool_64B79C[slotIndex].linkNext = nextLink;
    }
    particle_FreeListHead_64B770 = 0;
    /* Port change: the effects show the sprites 0 to 18. */
    particle_MaterialList_704CC4 = halHelper_LoadMaterialList_46C416(PART_SPR_5F983C, NULL, NULL, 0, 0, 19, 0);
    particle_ColorPalette_704CC8 =
        (particle_color *)data_LoadRawDataOfSize(PART_PAL_5F9848, 1024); /* Guard: 256 entries of 4 bytes */
    if ( !particle_ColorPalette_704CC8 )
        gsys_ReportFatalAssert(PARTICLE_COLORS_NEQ_NULL_5F9884, PARTICLE_C_5F9854, 88);
    for ( palIndex = 0; palIndex < 128; ++palIndex )
        particle_ColorPalette_704CC8[palIndex].a = particle_ColorPalette_704CC8[palIndex + 128].r;
}

void __cdecl particle_Cleanup_47331C(void)
{
    gsys_free_584960(particle_Pool_64B79C);
    gsys_free_584960(particle_MaterialList_704CC4);
    gsys_free_584960(particle_ColorPalette_704CC8);
}

uint16_t __cdecl particle_SpawnEmitter_473344(particle_emitter_init *initData)
{
    return message_NewObject_46DB96(particle_HandleEmitterMessage_473545, initData, MSG_OMEM_SKIP, 0xFu);
}

void __cdecl particle_KillEmitter_473369(uint16_t emitterId)
{
    message_DestroyObject_46E051(emitterId);
}

void __cdecl particle_BindAction_47337B(uint16_t emitterId, particle_action_block *action)
{
    int slot;
    particle_emitter_vars *vars;

    vars = NULL;
    if ( emitterId != 0xFFFF )
    {
        message_PingTarget_46D80A(emitterId, MSG_EVENT_PRIVATE, &vars);
        if ( vars )
        {
            for ( slot = 0; slot < 2; ++slot )
            {
                if ( !vars->actionList[slot] )
                {
                    vars->actionList[slot] = action;
                    vars->actionList[slot + 1] = NULL;
                    return;
                }
            }
        }
    }
}

void __cdecl particle_BindTarget_473404(uint16_t emitterId, uint16_t targetId,
                                        math_vec3 *targetOffset, float velocityScale)
{
    particle_emitter_vars *vars;

    vars = NULL;
    if ( emitterId != 0xFFFF && targetId != 0xFFFF )
    {
        message_PingTarget_46D80A(emitterId, MSG_EVENT_PRIVATE, &vars);
        if ( vars )
        {
            if ( vars->targetSubId == 0xFFFF )
                vars->targetSubId = message_Subscribe_46E8D2(emitterId, targetId);
            if ( targetOffset )
                vars->targetOffset = *targetOffset;
            vars->velocityScale = velocityScale;
        }
    }
}

void __cdecl particle_SetEmitterPos_4734B1(uint16_t emitterId, math_vec3 *worldPos)
{
    particle_emitter_vars *vars;

    vars = NULL;
    if ( emitterId != 0xFFFF )
    {
        message_PingTarget_46D80A(emitterId, MSG_EVENT_PRIVATE, &vars);
        if ( vars )
            vars->init.pos = *worldPos;
    }
}

particle_emitter_vars *__cdecl particle_GetEmitterVars_473504(uint16_t emitterId)
{
    particle_emitter_vars *vars;

    vars = NULL;
    if ( emitterId == 0xFFFF )
        return NULL;
    message_PingTarget_46D80A(emitterId, MSG_EVENT_PRIVATE, &vars);
    if ( !vars )
        return NULL;
    return vars;
}

void __cdecl particle_SetupForSpawn_474B52(particle_emitter_init *blob, math_pose *baseXform, int reserved)
{
    (void)reserved;

    if ( baseXform )
    {
        blob->pos = baseXform->position;
        blob->axisX = baseXform->axisX;
        math_Vec3Cross_568B20(&blob->axisSide, &baseXform->axisX, &baseXform->axisY);
    }
    else
    {
        /* Without a pose blob->pos keeps whatever the caller left in it. */
        blob->axisX.x = 0.0f;
        blob->axisX.y = 0.0f;
        blob->axisX.z = 1.0f;
        blob->axisSide.x = 1.0f;
        blob->axisSide.y = 0.0f;
        blob->axisSide.z = 0.0f;
    }
    blob->baseVel.z = 0.0f;
    blob->baseVel.y = 0.0f;
    blob->baseVel.x = 0.0f;
    blob->velRandomness = 0.0f;
    blob->spawnDiscRadius = 0.0f;
    blob->axisSideSpreadDeg = 0;
    blob->axisXSpreadDeg = 0;
    blob->spawnRate = 10.0f;
    blob->spawnRateRandom = 0.0f;
    blob->spawnRateDecay = 0.0f;
    blob->particleLifetime = 2.0f;
    blob->particleLifetimeRand = 0.0f;
    blob->drag = 0.0f;
    blob->reserved58 = 1.0f;
    blob->reserved5C = 0.69999999f;
    blob->spriteFrameArray = particle_MaterialList_704CC4;
    blob->colorPaletteArray = NULL;
    blob->spriteFrameCount = 0;
    blob->colorAnimFrameCount = 0;
    blob->baseSize = 12;
    blob->endSize = 0;
    blob->particleCountdown = 0;
    blob->flags = PARTICLE_FLAG_TRANSLUCENT;
    blob->halObjectFlags = 0;
    blob->visRadius = 5.0f;
}

void __cdecl particle_SpawnTestEmitter_474CD7(uint16_t objectId)
{
    particle_emitter_init initData;
    math_pose *objectPose;
    uint16_t emitterId;

    objectPose = message_GetPositionById_46E438(objectId);
    if ( objectPose )
    {
        particle_SetupForSpawn_474B52(&initData, objectPose, 0);
        initData.spriteFrameArray = particle_MaterialList_704CC4;
        initData.spriteFrameCount = 6;
        initData.colorPaletteArray = particle_ColorPalette_704CC8;
        initData.colorAnimFrameCount = 16;
        initData.baseSize = 25;
        initData.endSize = 256;
        initData.reserved58 = 1.0f;
        initData.flags |= PARTICLE_FLAG_TRACK_TARGET_AXES;
        initData.baseVel.y = -1.0f;
        initData.axisXSpreadDeg = 360;
        emitterId = particle_SpawnEmitter_473344(&initData);
        /* The attractor is filled but never passed to particle_BindAction. */
        particle_TestAttractor_64B778.isLocal = 1;
        particle_TestAttractor_64B778.center.x = 113.0f;
        particle_TestAttractor_64B778.center.y = 0.0f;
        particle_TestAttractor_64B778.center.z = 115.0f;
        particle_TestAttractor_64B778.accel.x = 0.0f;
        particle_TestAttractor_64B778.accel.y = 0.0f;
        particle_TestAttractor_64B778.accel.z = 0.0f;
        particle_TestAttractor_64B778.radiusSq = 128.0f;
        particle_TestAttractor_64B778.pullStrength = 1.0f;
        particle_BindTarget_473404(emitterId, world_CraftSlots_704D40[0].cv.msgObjectId, NULL, 0.0f);
    }
}
