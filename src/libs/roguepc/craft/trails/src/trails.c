/**
 * @file trails.c
 * @brief trails.lib -- craft contrails (sfxHolger trail particles) and the
 *        speed-driven pulse of the engine-glow quads.
 *
 * One slot (trails_Slot_7080E0[0]) is bound to the player craft by its
 * module's INIT handler. Primary trails follow the fxMode latch the craft sets
 * with trails_SetTrailFxParams_41EEB3 (boost / brake), secondary trails follow
 * per-craft speed thresholds, and trails_TickGlowMesh_41F617 scales and rotates
 * the "glw_a" / "glw_b" quads of the craft model with the speed change.
 *
 * x87 notes: "fcomp + test ah,41h" is taken for "greater (not NaN)", "test ah,1"
 * for "less OR NaN" and "test ah,40h" for "equal OR NaN"; the port writes the
 * NaN-sensitive tests as negated comparisons. "fld; fadd/fsub; fst; fcomp" keeps
 * the unrounded value for the compare, so those results are held in doubles.
 * Floats the binary copies with integer moves are copied with memcpy so the
 * bit pattern (signalling NaNs included) survives.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\craft\trails.c.
 */

#include "internal/trails_internal.h"

/* ================================================================== */
/*  trails.lib-owned runtime globals (.bss, zero at load)              */
/* ================================================================== */

/** @brief Glow-quad tracking and pulse state. Original: trails_GlowState_707FE0. */
struct trails_glow_state trails_GlowState_707FE0;

/** @brief Per-slot trail runtime state (one slot). Original: trails_Slot_7080E0. */
struct trails_slot trails_Slot_7080E0[1];

/* ================================================================== */
/*  Function definitions                                              */
/* ================================================================== */

void __cdecl trails_FlushSpawnedFx_41E640(uint8_t slot)
{
    uint8_t ring;
    uint8_t entry;

    trails_Slot_7080E0[slot].emitStateA = TRAILS_EMIT_IDLE;
    for ( ring = 0; ring < 2u; ++ring )
    {
        for ( entry = 0; entry < trails_Slot_7080E0[slot].descriptor->count; ++entry )
        {
            if ( (uint16_t)trails_Slot_7080E0[slot].trailParticleRings[ring][entry] != 0xFFFF )
            {
                message_DestroyObject_46E051((uint16_t)trails_Slot_7080E0[slot].trailParticleRings[ring][entry]);
                trails_Slot_7080E0[slot].trailParticleRings[ring][entry] = -1;
            }
        }
    }
}

void __cdecl trails_StopSpawnedFx_41E749(uint8_t slot)
{
    uint8_t ring;
    uint8_t entry;

    trails_Slot_7080E0[slot].emitStateA = TRAILS_EMIT_STOPPED;
    for ( ring = 0; ring < 2u; ++ring )
    {
        for ( entry = 0; entry < trails_Slot_7080E0[slot].descriptor->count; ++entry )
        {
            if ( (uint16_t)trails_Slot_7080E0[slot].trailParticleRings[ring][entry] != 0xFFFF )
            {
                message_DestroyObject_46E051((uint16_t)trails_Slot_7080E0[slot].trailParticleRings[ring][entry]);
                trails_Slot_7080E0[slot].trailParticleRings[ring][entry] = -1;
            }
        }
    }
}

void __cdecl trails_ResetSlot_41E852(uint8_t slot)
{
    trails_FlushSpawnedFx_41E640(slot);
    trails_Slot_7080E0[slot].emitStateA = TRAILS_EMIT_IDLE;
    trails_Slot_7080E0[slot].emitStateB = TRAILS_EMIT_IDLE;
    trails_Slot_7080E0[slot].fxMode = TRAILS_FX_OFF;
    trails_Slot_7080E0[slot].fxModePrev = TRAILS_FX_OFF;
    trails_CacheVelMag_41E8C9(trails_Slot_7080E0[slot].cv);
}

void __cdecl trails_CacheVelMag_41E8C9(struct craft_state *cv)
{
    memcpy(&trails_GlowState_707FE0.cachedVelMag, &cv->velMag, sizeof(float));   /* integer mov copy */
    trails_GlowState_707FE0.modeScale = 1.0f;
}

void __cdecl trails_BindDescriptor_41E8E7(
        struct craft_state *cv,
        uint8_t slot,
        struct trail_emit_descriptor *descriptor)
{
    uint8_t ring;
    uint8_t entry;

    trails_Slot_7080E0[slot].descriptor = descriptor;
    trails_Slot_7080E0[slot].cv = cv;
    if ( descriptor->count )
    {
        trails_Slot_7080E0[slot].trailParticleRings[0] = gsys_Malloc_5846F0(2 * descriptor->count, 0);
        trails_Slot_7080E0[slot].trailParticleRings[1] = gsys_Malloc_5846F0(2 * descriptor->count, 0);
        if ( !trails_Slot_7080E0[slot].trailParticleRings[0] )
            gsys_ReportFatalAssert(TRAIL_TN_LOC_0_NEQ_NULL_5EA124, TRAILS_C_5EA0F4, 418);
        if ( !trails_Slot_7080E0[slot].trailParticleRings[1] )
            gsys_ReportFatalAssert(TRAIL_TN_LOC_1_NEQ_NULL_5EA16C, TRAILS_C_5EA13C, 419);
        for ( ring = 0; ring < 2u; ++ring )
        {
            for ( entry = 0; entry < trails_Slot_7080E0[slot].descriptor->count; ++entry )
                trails_Slot_7080E0[slot].trailParticleRings[ring][entry] = -1;
        }
        trails_ResetSlot_41E852(slot);
    }
    trails_InitGlowMeshTracking_41EA5A(cv);
}

void __cdecl trails_InitGlowMeshTracking_41EA5A(struct craft_state *cv)
{
    struct hob_meshdef0 *glowMesh;
    unsigned int polyIdx;
    uint8_t meshIdx;
    struct hob_face_header *faceData;
    uint16_t *polyIndices;
    uint8_t n;

    switch ( cv->craftType )
    {
        case CRAFT_XWING:
            trails_GlowState_707FE0.meshDefs[0] =
                (struct hob_meshdef0 **)object_LookupMeshByName_471CFC(&cv->inst->header, GLW_A_5EA184);
            trails_GlowState_707FE0.meshDefs[1] =
                (struct hob_meshdef0 **)object_LookupMeshByName_471CFC(&cv->inst->header, GLW_B_5EA18C);
            trails_GlowState_707FE0.meshCount = 2;
            break;
        case CRAFT_YWING:
        case CRAFT_AWING:
        case CRAFT_VWING:
        case CRAFT_T16:
            trails_GlowState_707FE0.meshDefs[0] =
                (struct hob_meshdef0 **)object_LookupMeshByName_471CFC(&cv->inst->header, GLW_A_5EA194);
            trails_GlowState_707FE0.meshCount = 1;
            break;
        default:
            trails_GlowState_707FE0.meshCount = 0;
            break;
    }
    trails_GlowState_707FE0.entryCount = 0;
    for ( meshIdx = 0; meshIdx < trails_GlowState_707FE0.meshCount; ++meshIdx )
    {
        glowMesh = *trails_GlowState_707FE0.meshDefs[meshIdx];
        glowMesh->flags &= ~8u;
        faceData = glowMesh->primDescriptor->faceData;
        for ( polyIdx = 0; polyIdx < glowMesh->primDescriptor->faceCount; ++polyIdx )
        {
            /* layoutWord bits 18..23: dword offset of the vertex-index block. */
            polyIndices = (uint16_t *)((uint32_t *)faceData + ((faceData->layoutWord & 0xFC0000u) >> 18));
            n = trails_GlowState_707FE0.entryCount;
            trails_GlowState_707FE0.vertexPtrs[n][0] = &glowMesh->positions[polyIndices[0]];
            trails_GlowState_707FE0.vertexCoords[n][0] = glowMesh->positions[polyIndices[0]];
            trails_GlowState_707FE0.vertexPtrs[n][1] = &glowMesh->positions[polyIndices[1]];
            trails_GlowState_707FE0.vertexCoords[n][1] = glowMesh->positions[polyIndices[1]];
            trails_GlowState_707FE0.vertexPtrs[n][2] = &glowMesh->positions[polyIndices[2]];
            trails_GlowState_707FE0.vertexCoords[n][2] = glowMesh->positions[polyIndices[2]];
            trails_GlowState_707FE0.vertexPtrs[n][3] = &glowMesh->positions[polyIndices[3]];
            trails_GlowState_707FE0.vertexCoords[n][3] = glowMesh->positions[polyIndices[3]];
            /* The binary sums the four int16 coordinates in 32 bits and stores the
             * low 16 bits of (sum >> 2) (shr; the high bits never reach the store). */
            trails_GlowState_707FE0.centroid[n].x =
                (int16_t)((trails_GlowState_707FE0.vertexPtrs[n][3]->x
                         + trails_GlowState_707FE0.vertexPtrs[n][2]->x
                         + trails_GlowState_707FE0.vertexPtrs[n][1]->x
                         + trails_GlowState_707FE0.vertexPtrs[n][0]->x) >> 2);
            trails_GlowState_707FE0.centroid[n].y =
                (int16_t)((trails_GlowState_707FE0.vertexPtrs[n][3]->y
                         + trails_GlowState_707FE0.vertexPtrs[n][2]->y
                         + trails_GlowState_707FE0.vertexPtrs[n][1]->y
                         + trails_GlowState_707FE0.vertexPtrs[n][0]->y) >> 2);
            trails_GlowState_707FE0.centroid[n].z =
                (int16_t)((trails_GlowState_707FE0.vertexPtrs[n][3]->z
                         + trails_GlowState_707FE0.vertexPtrs[n][2]->z
                         + trails_GlowState_707FE0.vertexPtrs[n][1]->z
                         + trails_GlowState_707FE0.vertexPtrs[n][0]->z) >> 2);
            /* layoutWord bits 24..29: face size in dwords. */
            faceData = (struct hob_face_header *)((uint32_t *)faceData + ((faceData->layoutWord & 0x3F000000u) >> 24));
            ++trails_GlowState_707FE0.entryCount;
        }
    }
    memcpy(&trails_GlowState_707FE0.cachedVelMag, &cv->velMag, sizeof(float));   /* integer mov copy */
    trails_GlowState_707FE0.modeScale = 1.0f;
}

void __cdecl trails_FreeBuffers_41EE5A(uint8_t slot)
{
    if ( trails_Slot_7080E0[slot].descriptor->count )
    {
        trails_FlushSpawnedFx_41E640(slot);
        gsys_free_584960(trails_Slot_7080E0[slot].trailParticleRings[0]);
        gsys_free_584960(trails_Slot_7080E0[slot].trailParticleRings[1]);
    }
}

void __cdecl trails_SetTrailFxParams_41EEB3(uint8_t slot, uint8_t mode, float timer)
{
    trails_Slot_7080E0[slot].fxMode = mode;
    memcpy(&trails_Slot_7080E0[slot].fxTimer, &timer, sizeof(float));   /* integer mov copy */
}

uint8_t __cdecl trails_GetTrailFxMode_41EEE1(uint8_t slot)
{
    return trails_Slot_7080E0[slot].fxModePrev;
}

float __cdecl trails_GetTrailFxTimer_41EEF7(uint8_t slot)
{
    return trails_Slot_7080E0[slot].fxTimer;
}

void __cdecl trails_TickFrame_41EF0D(uint8_t slot, float dt)
{
    uint8_t segmentPeriodA;
    uint8_t segmentPeriodB;
    uint8_t segmentPeriodSecondary;
    float halfWidthA;
    float halfWidthB;
    float halfWidthSecondary;
    const char *nodeNameA;
    const char *nodeNameB;
    const char *nodeNameSecondary;
    uint8_t spawnModeA;
    uint8_t spawnModeB;
    uint8_t spawnModeSecondary;
    struct trails_rgba *colorA;
    struct trails_rgba *colorB;
    uint8_t emitStateA;
    struct trails_slot *ts;
    int fullTrailLevel;
    uint8_t i;
    uint8_t j;
    uint8_t k;
    uint8_t m;
    int secondaryOn;

    fullTrailLevel = game_levelId_704264 != 5 && game_levelId_704264 != 17;
    ts = &trails_Slot_7080E0[slot];
    if ( !ts->descriptor->count )
        goto tick_glow;
    emitStateA = ts->emitStateA;
    if ( emitStateA == TRAILS_EMIT_IDLE )
    {
        if ( ts->fxMode )
        {
            for ( i = 0; i < ts->descriptor->count; ++i )
            {
                if ( (ts->descriptor->entries[i].flags & 1) != 0
                    && (fullTrailLevel || (ts->descriptor->entries[i].flags & 0xF0) != 0) )
                {
                    if ( ts->fxMode == TRAILS_FX_PRIMARY_A )
                    {
                        colorA = &trails_PrimaryMode1Colors_5E9F80[(ts->descriptor->entries[i].flags & 0xF0) >> 4];
                        spawnModeA = ts->descriptor->entries[i].spawnMode;
                        nodeNameA = ts->descriptor->entries[i].nodeName;
                        segmentPeriodA = (uint8_t)(int32_t)((double)ts->descriptor->entries[i].alpha * 6.0f);
                        halfWidthA = (float)((double)ts->descriptor->entries[i].lifetime * 0.0035000001f);
                        ts->trailParticleRings[0][i] = (int16_t)sfxHolger_SpawnTrail_481277(
                            ts->cv->msgObjectId, halfWidthA, segmentPeriodA, nodeNameA, spawnModeA, colorA, 1u);
                    }
                    else
                    {
                        colorB = &trails_PrimaryMode2Colors_5E9F90[(ts->descriptor->entries[i].flags & 0xF0) >> 4];
                        spawnModeB = ts->descriptor->entries[i].spawnMode;
                        nodeNameB = ts->descriptor->entries[i].nodeName;
                        segmentPeriodB = (uint8_t)(int32_t)((double)ts->descriptor->entries[i].alpha * 7.0f);
                        halfWidthB = (float)((double)ts->descriptor->entries[i].lifetime * 0.0035000001f);
                        ts->trailParticleRings[0][i] = (int16_t)sfxHolger_SpawnTrail_481277(
                            ts->cv->msgObjectId, halfWidthB, segmentPeriodB, nodeNameB, spawnModeB, colorB, 1u);
                    }
                }
            }
            ts->emitStateA = TRAILS_EMIT_ACTIVE;
            ts->fxModePrev = ts->fxMode;
        }
        goto secondary;
    }
    if ( emitStateA == TRAILS_EMIT_ACTIVE )
    {
        /* fcomp + test ah,40h: 0.0 OR NaN is sticky. After the subtraction the
         * float-rounded timer is reloaded; test ah,41h: <= 0 OR NaN expires. */
        if ( !(ts->fxTimer < 0.0f || ts->fxTimer > 0.0f)
            || (ts->fxTimer = ts->fxTimer - dt, ts->fxTimer > 0.0f) )
        {
            if ( ts->fxMode == ts->fxModePrev )
                goto secondary;
        }
        else
        {
            ts->fxMode = TRAILS_FX_OFF;
        }
        for ( j = 0; j < ts->descriptor->count; ++j )
        {
            if ( (ts->descriptor->entries[j].flags & 1) != 0 && (uint16_t)ts->trailParticleRings[0][j] != 0xFFFF )
            {
                sfxHolger_DestroyTrail_481352((uint16_t)ts->trailParticleRings[0][j]);
                ts->trailParticleRings[0][j] = -1;
            }
        }
        ts->fxModePrev = TRAILS_FX_OFF;
        ts->emitStateA = TRAILS_EMIT_IDLE;
    }
secondary:
    if ( fullTrailLevel )
    {
        /* test ah,41h / jnz -> 0: on only for "greater", NaN is off. */
        switch ( ts->cv->craftType )
        {
            case 0u:
                secondaryOn = !xwing_AreSFoilsNotClosed_424410(0);
                break;
            case 2u:
                secondaryOn = ts->cv->velMag > 4.5f;
                break;
            case 3u:
                secondaryOn = ts->cv->velMag > 3.6000001f;
                break;
            case 7u:
                secondaryOn = ts->cv->velMag > 3.8999999f;
                break;
            case 8u:
                secondaryOn = ts->cv->velMag > 4.8000002f;
                break;
            default:
                secondaryOn = 0;
                break;
        }
        if ( secondaryOn )
        {
            if ( ts->emitStateB == TRAILS_EMIT_IDLE )
            {
                for ( k = 0; k < ts->descriptor->count; ++k )
                {
                    if ( (ts->descriptor->entries[k].flags & 2) != 0 )
                    {
                        spawnModeSecondary = ts->descriptor->entries[k].spawnMode;
                        nodeNameSecondary = ts->descriptor->entries[k].nodeName;
                        segmentPeriodSecondary = (uint8_t)(int32_t)((double)ts->descriptor->entries[k].alpha * 3.0f);
                        halfWidthSecondary = (float)((double)ts->descriptor->entries[k].lifetime * 0.0080000004f);
                        ts->trailParticleRings[1][k] = (int16_t)sfxHolger_SpawnTrail_481277(
                            ts->cv->msgObjectId, halfWidthSecondary, segmentPeriodSecondary, nodeNameSecondary,
                            spawnModeSecondary, &trails_SecondaryColor_5E9F78, 1u);
                    }
                }
                ts->emitStateB = TRAILS_EMIT_ACTIVE;
            }
        }
        else if ( ts->emitStateB )
        {
            for ( m = 0; m < ts->descriptor->count; ++m )
            {
                if ( (ts->descriptor->entries[m].flags & 2) != 0 && (uint16_t)ts->trailParticleRings[1][m] != 0xFFFF )
                {
                    sfxHolger_DestroyTrail_481352((uint16_t)ts->trailParticleRings[1][m]);
                    ts->trailParticleRings[1][m] = -1;
                }
            }
            ts->emitStateB = TRAILS_EMIT_IDLE;
        }
    }
tick_glow:
    trails_TickGlowMesh_41F617(ts->cv, dt);
}

void __cdecl trails_TickGlowMesh_41F617(struct craft_state *cv, float dt)
{
    double accelRate;
    double decelRate;
    double grownScale;
    double decayedScale;
    int16_t centroidX;
    int16_t rotX;
    int16_t centroidY;
    int16_t rotY;
    int16_t centroidZ;
    int16_t rotZ;
    float clampedScale;
    math_vec3 axis;
    struct trails_glow_tuning *tuning;
    unsigned int j;
    unsigned int i;
    float velDeltaClamp;
    struct hob_vertex *centroidPtr;
    float baseScale;
    float degrees;
    math_quat q;
    float targetScale;
    math_vec3 vtxOffsets[4];

    if ( trails_GlowState_707FE0.entryCount )
    {
        tuning = &trails_GlowTuning_5E9FA0[cv->craftType];
        baseScale = (float)(((double)cv->velMag - tuning->velMin) * tuning->scaleSpan
                            / ((double)tuning->velMax - tuning->velMin) + tuning->scaleAtVelMin);
        /* fcomp + test ah,1: cached < velMag OR NaN takes the speed-up branch. */
        if ( trails_GlowState_707FE0.cachedVelMag >= cv->velMag )
        {
            if ( trails_GlowState_707FE0.cachedVelMag <= cv->velMag )
            {
                memcpy(&targetScale, &baseScale, sizeof(float));
            }
            else
            {
                decelRate = ((double)trails_GlowState_707FE0.cachedVelMag - cv->velMag) / dt;
                velDeltaClamp = (float)decelRate;
                if ( decelRate > tuning->velDeltaClamp )
                    memcpy(&velDeltaClamp, &tuning->velDeltaClamp, sizeof(float));
                targetScale = (float)(baseScale - (double)tuning->decelDrop / tuning->velDeltaClamp * velDeltaClamp);
            }
        }
        else
        {
            accelRate = ((double)cv->velMag - trails_GlowState_707FE0.cachedVelMag) / dt;
            velDeltaClamp = (float)accelRate;
            if ( accelRate > tuning->velDeltaClamp )
                memcpy(&velDeltaClamp, &tuning->velDeltaClamp, sizeof(float));
            targetScale = (float)((double)tuning->accelBoost / tuning->velDeltaClamp * velDeltaClamp + baseScale);
        }
        /* test ah,41h: grows only for targetScale > modeScale; <= OR NaN decays. */
        if ( !(targetScale > trails_GlowState_707FE0.modeScale) )
        {
            decayedScale = (double)trails_GlowState_707FE0.modeScale - (double)tuning->decayRate * dt;
            trails_GlowState_707FE0.modeScale = (float)decayedScale;
            if ( !(decayedScale >= targetScale) )   /* unrounded; < OR NaN */
                memcpy(&trails_GlowState_707FE0.modeScale, &targetScale, sizeof(float));
        }
        else
        {
            grownScale = (double)tuning->growthRate * dt + trails_GlowState_707FE0.modeScale;
            trails_GlowState_707FE0.modeScale = (float)grownScale;
            if ( grownScale > targetScale )         /* unrounded */
                memcpy(&trails_GlowState_707FE0.modeScale, &targetScale, sizeof(float));
        }
        if ( trails_GlowState_707FE0.modeScale >= 2.2f )
            clampedScale = 2.2f;
        else
            memcpy(&clampedScale, &trails_GlowState_707FE0.modeScale, sizeof(float));
        memcpy(&targetScale, &clampedScale, sizeof(float));
        for ( i = 0; i < trails_GlowState_707FE0.entryCount; ++i )
        {
            centroidPtr = &trails_GlowState_707FE0.centroid[i];
            for ( j = 0; j < 4; ++j )
            {
                vtxOffsets[j].x = (float)((double)(trails_GlowState_707FE0.vertexCoords[i][j].x - centroidPtr->x) * targetScale);
                vtxOffsets[j].y = (float)((double)(trails_GlowState_707FE0.vertexCoords[i][j].y - centroidPtr->y) * targetScale);
                vtxOffsets[j].z = (float)((double)(trails_GlowState_707FE0.vertexCoords[i][j].z - centroidPtr->z) * targetScale);
            }
            degrees = (float)((double)math_Vec3Dot_568B00(&trails_vec_5EA0E8, &cv->pose.axisY) * 90.0f);
            /* axis: the rotation axis here, reused below as the rotated-vector output. */
            math_Vec3Cross_568B20(&axis, vtxOffsets, &vtxOffsets[1]);
            math_QuatFromAxisAngle_568C50(&q, &axis, degrees);
            for ( j = 0; j < 4; ++j )
            {
                math_QuatRotateVector_568D90(&q, &vtxOffsets[j], &axis);
                centroidX = centroidPtr->x;
                rotX = (int16_t)(int32_t)axis.x;
                trails_GlowState_707FE0.vertexPtrs[i][j]->x = (int16_t)(rotX + centroidX);
                centroidY = centroidPtr->y;
                rotY = (int16_t)(int32_t)axis.y;
                trails_GlowState_707FE0.vertexPtrs[i][j]->y = (int16_t)(rotY + centroidY);
                centroidZ = centroidPtr->z;
                rotZ = (int16_t)(int32_t)axis.z;
                trails_GlowState_707FE0.vertexPtrs[i][j]->z = (int16_t)(rotZ + centroidZ);
            }
        }
        memcpy(&trails_GlowState_707FE0.cachedVelMag, &cv->velMag, sizeof(float));   /* integer mov copy */
    }
}
