/**
 * @file shield.c
 * @brief Faithful 1:1 port of Shield.c
 *        (D:\Scoundrel\Code\RoguePC\src\Objects\Shield.c) -- the deflector-shield
 *        FX entity (level-spawned + parent-attached variants) with a 4-slot
 *        color animator that rasterizes per-slot envelopes into the shield mesh.
 *
 * x87 rounding points are reproduced explicitly: wherever the binary keeps an
 * expression on the FPU stack and rounds to float only at the final store, the
 * port evaluates in double and casts once. Clamp puns use LODWORD reinterprets,
 * and comparisons whose x87 status-word test also accepts NaN are written as
 * negated ordered compares. The HIT payload is a damage_event read as an int
 * array: WORD +0 projectileMsgId, WORD +4 weaponClass, dword +8 impactOrigin
 * (world_query_result: position at +0x0, normal at +0xC).
 */

#include "internal/shield_internal.h"

/*----- (004A6020) --------------------------------------------------------*/
int __cdecl shield_HandleLevelMessage_4A6020(struct message_object *self, uint16_t eventType, void *data)
{
    uint16_t maskTmp;                            // ax
    uint16_t maskTmp2;                           // cx
    uint16_t maskTmp3;                           // cx
    float rotRateBoost;                          // [esp+14h] [ebp-68h]
    math_matrix4x3 invInstMatrix;                // [esp+20h] [ebp-5Ch] BYREF
    math_vec3 hitDirLocal;                       // [esp+50h] [ebp-2Ch] BYREF
    explosions_RGBA *colorOverride;              // [esp+5Ch] [ebp-20h]
    struct shield_damage_event *hit;                                    // [esp+60h] [ebp-1Ch]
    struct hal_scene_view **view;                   // [esp+64h] [ebp-18h]
    float dt;                                    // [esp+68h] [ebp-14h]
    struct shield_state *shield;                 // [esp+6Ch] [ebp-10h]
    struct l3d_object *def;                      // [esp+70h] [ebp-Ch]
    int i;                                       // [esp+74h] [ebp-8h]
    struct shield_anim_slot *slot;               // [esp+78h] [ebp-4h]

    shield = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            def = data;                              /* l3d_object * (OBJTYPE_SHIELD level record) */
            shield = gsys_Malloc_5846F0(0x180u, 0);
            self->vars = shield;
            if ( !shield )
                _assert(SHIELD_NEQ_NULL_5FEC30, SHIELD_C_5FEC00, 338);
            self->positionPtr = &shield->xform.position;
            shield->def = def;
            shield->xform.position.x = def->spawnPosition.x;
            shield->xform.position.y = def->spawnPosition.y;
            shield->xform.position.z = def->spawnPosition.z;
            shield->xform.axisY.x = 0.0f;
            shield->xform.axisY.y = 1.0f;
            shield->xform.axisY.z = 0.0f;
            shield->xform.axisX.x = 0.0f;
            shield->xform.axisX.y = 0.0f;
            shield->xform.axisX.z = 1.0f;
            shield->xform.velocity.z = 0.0f;
            shield->xform.velocity.y = 0.0f;
            shield->xform.velocity.x = 0.0f;
            shield->cameraInactivityCtr = 0;
            shield->stateMachine = SHIELD_STATE_UP;
            shield->inst = object_LookupAndAllocInstance_4706D7(SHIELD_5FEC40);
            self->target = shield->inst;
            if ( !shield->inst )
                _assert(SHIELD_INST_NEQ_NULL_5FEC78, SHIELD_C_5FEC48, 357);
            shield_AllocAndPopulateIlist_4A69E5(&shield->animator, shield->inst);
            shield->inst->header.modelData->shapeTable = NULL;
            shield->inst->header.modelData->boundingRadiusSquared = 1.0f;
            shield->inst->header.modelData->boundingSphereCenter.z = 0.0f;
            shield->inst->header.modelData->boundingSphereCenter.y = 0.0f;
            shield->inst->header.modelData->boundingSphereCenter.x = 0.0f;
            /* First slot: palette[3], pulse mode, axis +X, spins 180 deg/s about
             * Z, frozen at phase 0.5 (no NULL check: all slots were just cleared). */
            slot = shield_FindFreeSlot_4A7191(&shield->animator);
            shield_InitSlotFromPalette_4A71D8(slot, shield_Palette_64C3F4 + 3, 1);
            slot->falloffThreshold = 40000.0f;
            slot->axisX = 256;
            slot->axisZ = 0;
            slot->axisY = 0;
            slot->rotRateZ = 180.0f;
            slot->rotRateY = 0.0f;
            slot->rotRateX = 0.0f;
            maskTmp = slot->stateMask;
            LOBYTE(maskTmp) = (uint8_t)(maskTmp | 4);
            slot->stateMask = maskTmp;
            slot->animSpeed = 0.0f;
            slot->animPhase = 0.5f;
            shield->animTimer = 0.0f;
            /* Uniform scale = scaleXYZ.x / model alpha (one rounding); scale.y/.z
             * are not written by the level variant. */
            shield->scale.x = (float)(1.0 / (double)shield->inst->header.modelData->alpha * (double)def->scaleXYZ.x);
            shield->boundingRadiusScaled = shield->inst->header.modelData->boundingRadius * shield->def->scaleXYZ.x;
            math_BuildMatrix4x3FromPose_46F260(&shield->inst->part0.matrix, &shield->xform, shield->scale.x);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[6], self);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            return 1;
        case MSG_EVENT_DESTROY:
            shield_FreeIlist_4A7181(&shield->animator);
            shield->def->objectId = 0xFFFF;          /* the record no longer owns a live message object */
            if ( shield->stateMachine == SHIELD_STATE_UP )
                /* still UP: put the record back into the l3d grid so it can respawn */
                l3d_InsertObjectIntoGrid_4CA9D0(shield->def, &shield->def->spawnPosition);
            object_DisposeInstance_4710E0(&shield->inst->header);
            return 1;
        case MSG_EVENT_TICK:
            dt = *(float *)data;                     /* float * (tick dt, seconds) */
            switch ( shield->stateMachine )
            {
                case SHIELD_STATE_UP:
                    if ( !shield->def->staticPlacementExt )
                        goto LABEL_16;
                    /* staticPlacementExt != 0 (grid-placed): despawn after > 20
                     * ticks (movsx compare) with the active camera out of range. */
                    if ( l3d_IsActiveCameraInRangeOf_4CC03B(&shield->xform.position) )
                    {
                        shield->cameraInactivityCtr = 0;
                        goto LABEL_16;
                    }
                    if ( ++shield->cameraInactivityCtr <= 20 )
                    {
LABEL_16:
                        def = shield->def;
                        /* gate: flag id at def+0x7C (0 = none), byte
                         * mission_GameSystemFlags[id] (zero-extended) == dword at def+0x80 */
                        if ( SHIELD_DEF_DOWN_GATE(def)->shieldDownFlagId
                          && mission_GameSystemFlags_70547F[SHIELD_DEF_DOWN_GATE(def)->shieldDownFlagId]
                             == SHIELD_DEF_DOWN_GATE(def)->shieldDownFlagValue )
                        {
                            shield->stateMachine = SHIELD_STATE_DROP_BEGIN;
                        }
                        /* gate: counter id at def+0x74 (0 = none),
                         * mission_Counters[id] >= dword at def+0x78 (signed) */
                        if ( SHIELD_DEF_DOWN_GATE(def)->shieldDownCounterId
                          && mission_Counters_70525C[SHIELD_DEF_DOWN_GATE(def)->shieldDownCounterId]
                             >= SHIELD_DEF_DOWN_GATE(def)->shieldDownCounterMin )
                        {
                            shield->stateMachine = SHIELD_STATE_DROP_BEGIN;
                        }
                        shield->animTimer = shield->animTimer - dt;
                        /* animTimer < 0.0f OR NaN (fcomp; test ah,1): seed an idle
                         * shimmer slot from palette[0..2] */
                        if ( !(shield->animTimer >= 0.0f) )
                        {
                            slot = shield_FindFreeSlot_4A7191(&shield->animator);
                            if ( slot )
                            {
                                shield_InitSlotFromPalette_4A71D8(slot, shield_Palette_64C3F4, 3);
                                slot->falloffThreshold = 40000.0f;
                                slot->rotRateY = (float)(180 - rand() % 360);
                                /* |rotRateY| < 90.0 (double compare, NaN also enters):
                                 * push the rate 90 deg/s away from zero
                                 * (rate < 0 or NaN -> -90) */
                                if ( !(fabs(slot->rotRateY) >= 90.0) )
                                {
                                    if ( slot->rotRateY >= 0.0f )
                                        rotRateBoost = 90.0f;
                                    else
                                        rotRateBoost = -90.0f;
                                    slot->rotRateY = slot->rotRateY + rotRateBoost;
                                }
                                maskTmp2 = slot->stateMask;
                                LOBYTE(maskTmp2) = (uint8_t)(maskTmp2 | 2);
                                slot->stateMask = maskTmp2;
                                /* next shimmer in 1 + (rand() & 0xFF) / 255 s */
                                shield->animTimer = (float)((double)(rand() & 0xFF) * 1.0 / 255.0 + 1.0);
                            }
                        }
                        break;
                    }
LABEL_15:
                    message_DestroyObject_46E051(self->Id);
                    return 1;
                case SHIELD_STATE_DROP_BEGIN:
                    for ( i = 0; i < 4; ++i )
                    {
                        /* animSpeed == 0.0f OR NaN (test ah,40h): release frozen slots */
                        if ( shield->animator.slot[i].stateMask
                          && !(shield->animator.slot[i].animSpeed < 0.0f || shield->animator.slot[i].animSpeed > 0.0f) )
                            shield->animator.slot[i].animSpeed = 1.0f;
                    }
                    slot = shield_FindFreeSlot_4A7191(&shield->animator);
                    if ( slot )
                    {
                        /* discharge ring: palette[3], axis (0,-256,0), amplitude 255,
                         * pulse mode, falloff 50000, frozen at 0.5 */
                        shield_InitSlotFromPalette_4A71D8(slot, shield_Palette_64C3F4 + 3, 1);
                        slot->axisZ = 0;
                        slot->axisX = 0;
                        slot->axisY = -256;
                        slot->amplitude = 255.0f;
                        maskTmp3 = slot->stateMask;
                        LOBYTE(maskTmp3) = (uint8_t)(maskTmp3 | 4);
                        slot->stateMask = maskTmp3;
                        slot->falloffThreshold = 50000.0f;
                        slot->animPhase = 0.5f;
                        slot->animSpeed = 0.0f;
                        shield->animTimer = 1.0f;
                        /* without a free slot the state stays DROP_BEGIN and retries next tick */
                        shield->stateMachine = SHIELD_STATE_DROP_SWEEP;
                    }
                    break;
                case SHIELD_STATE_DROP_SWEEP:
                    for ( i = 0; i < 4; ++i )
                    {
                        /* ring slot (axisY == -256, movsx): falloff shrinks with animTimer */
                        if ( shield->animator.slot[i].stateMask && shield->animator.slot[i].axisY == -256 )
                        {
                            shield->animator.slot[i].falloffThreshold = shield->animTimer * 50000.0f;
                            break;
                        }
                    }
                    shield->animTimer = shield->animTimer - dt;
                    /* animTimer < -1.0f OR NaN. If no ring slot was found i == 4:
                     * the store lands at shield_state +0x164 (inside
                     * attachmentMatrix, unused by the level variant). */
                    if ( !(shield->animTimer >= -1.0f) )
                    {
                        shield->animator.slot[i].animSpeed = 0.5f;
                        shield->stateMachine = SHIELD_STATE_FADEOUT;
                    }
                    break;
                default:
                    for ( i = 0; i < 4 && !shield->animator.slot[i].stateMask; ++i )
                        ;
                    if ( i < 4 )
                        break;
                    goto LABEL_15;
            }
            shield_AdvanceAnimSlots_4A6FBE(&shield->animator, dt);
            return 1;
        case MSG_EVENT_RENDER:
            view = data;                             /* hal_scene_view ** */
            if ( object_IsVisible_4719A6(*view, (int)(intptr_t)shield->inst, &shield->xform.position,
                                         shield->boundingRadiusScaled) )
            {
                shield_RasterizeColorsToMesh_4A6B8A(&shield->animator);
                shield->inst->part0.links[0] = (*view)->sceneRoot;
                if ( shield->inst->part0.links[0] )
                    ((struct object_part *)shield->inst->part0.links[0])->links[1] = &shield->inst->part0;
                shield->inst->part0.links[1] = 0;
                (*view)->sceneRoot = (struct hal_scene_node *)&shield->inst->part0;
            }
            return 1;
        case MSG_EVENT_HIT:
            hit = (struct shield_damage_event *)data;
            /* weaponClass is the WORD at payload+4 (`66 8b 51 04` at 0x4A6850). */
            if ( hit->weaponClass != 7 && hit->impactOrigin )
            {
                /* i has two roles: slot loop counter in TICK, here a palette
                 * index in 4-byte units (lea [pal+i*4]): 12 -> palette[6],
                 * 14 -> palette[7] */
                i = 12;
                switch ( hit->weaponClass )
                {
                    case 0:
                    case 1:
                    case 3:
                    case 5:
                    case 6:
                        colorOverride = &shield_TintDefault_5FEBF8;
                        break;
                    case 2:
                    case 4:
                        colorOverride = &shield_TintIon_5FEBFC;
                        i = 14;
                        break;
                    default:
                        colorOverride = 0;
                        break;
                }
                explosions_SpawnIonFlashLarge_4C3534(&hit->impactOrigin->position, 0.2f, 1.4f, colorOverride);
                /* ecx = NULL callerSlot; maxDist 16.0f, falloff 0.8f (0x3F4CCCCD),
                 * flags 0, sound 12, volume 127..80 */
                snd_PlayOneShot3D_58A6E3(0, &shield->xform.position, &shield->xform.velocity, 16.0f, 0.80000001f, 0, 12, 0x7Fu, 0x50u);
                if ( shield->stateMachine == SHIELD_STATE_UP )
                {
                    slot = shield_FindFreeSlot_4A7191(&shield->animator);
                    if ( slot )
                    {
                        math_InvertMatrix4x3_568400(&invInstMatrix, &shield->inst->part0.matrix);
                        /* hit direction = impactOrigin->normal (+0xC) in instance space */
                        math_TransformVector_5689D0(&invInstMatrix, &hit->impactOrigin->normal, &hitDirLocal);
                        math_Vec3Normalize_568A80(&hitDirLocal);
                        shield_InitSlotFromPalette_4A71D8(slot, (struct shield_palette_entry *)((char *)shield_Palette_64C3F4 + 4 * i), 1);
                        slot->falloffThreshold = shield_HitFalloffThreshold_5FEBF4;
                        slot->axisX = (int16_t)(int32_t)(hitDirLocal.x * -256.0);
                        slot->axisY = (int16_t)(int32_t)(hitDirLocal.y * -256.0);
                        slot->axisZ = (int16_t)(int32_t)(hitDirLocal.z * -256.0);
                    }
                }
            }
            /* projectileMsgId (WORD at +0, zero-extended: `33 c9 / 66 8b 08 /
             * 81 f9 ff ff 00 00` at 0x4A6990) destroyed unless 0xFFFF, also for
             * weaponClass 7 */
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            return 1;
        default:
            return 1;
    }
}

/*----- (004A69E5) --------------------------------------------------------*/
void __cdecl shield_AllocAndPopulateIlist_4A69E5(struct shield_animator *animator, struct object_simple_instance *inst)
{
    struct hal_object *mesh;                     // [esp+0h] [ebp-20h]
    struct hob_face_chain_node *faceChain;       // [esp+4h] [ebp-1Ch]
    int corner;                                  // [esp+8h] [ebp-18h]
    int facesLeft;                               // [esp+Ch] [ebp-14h]
    int slotIdx;                                 // [esp+Ch] [ebp-14h]
    struct hob_face_header *face;                // [esp+10h] [ebp-10h]
    unsigned int vertexIdx;                      // [esp+14h] [ebp-Ch]
    uint16_t *faceVertexIdx;                     // [esp+18h] [ebp-8h]
    uint32_t **itemOut;                          // [esp+1Ch] [ebp-4h]

    mesh = inst->part0.extras->indirectObject;
    animator->cmesh = mesh;
    /* first face-chain node of the compiled mesh; ->next is never followed */
    faceChain = (struct hob_face_chain_node *)inst->part0.extras->indirectObject->meshGroupList;
    /* 4 * (vertexCount terminators + up to 4 corners per face) */
    itemOut = gsys_Malloc_5846F0(4 * (mesh->vertexCount + 4 * faceChain->faceCount), 0);
    animator->items = itemOut;
    if ( !itemOut )
        _assert(ILIST_NEQ_NULL_5FECC0, SHIELD_C_5FEC90, 113);
    for ( vertexIdx = 0; vertexIdx < (unsigned int)mesh->vertexCount; ++vertexIdx )
    {
        facesLeft = (int)faceChain->faceCount;
        face = faceChain->faceData;
        while ( facesLeft > 0 )
        {
            if ( (face->flags & 8) != 0 && (face->flags & 0x10) != 0 )
            {
                /* quad with vertex colours: layoutWord bits 18..23 = vertex-index
                 * block (u16 per corner), offset in dwords */
                faceVertexIdx = (uint16_t *)((char *)face + ((face->layoutWord & 0xFC0000u) >> 16));
                for ( corner = 0; corner < 4; ++corner )
                {
                    /* address of this corner colour dword (layoutWord bits 12..17 =
                     * colour block offset in dwords) */
                    if ( faceVertexIdx[corner] == vertexIdx )
                        *itemOut++ = (uint32_t *)((char *)&face->flags + 4 * corner + ((face->layoutWord & 0x3F000u) >> 10));
                }
            }
            /* layoutWord bits 24..29 = face record size in dwords */
            face = (struct hob_face_header *)((char *)face + ((face->layoutWord & 0x3F000000u) >> 22));
            --facesLeft;
        }
        *itemOut++ = 0;                          /* NULL ends the colour-slot run of this vertex */
    }
    for ( slotIdx = 0; slotIdx < 4; ++slotIdx )
        animator->slot[slotIdx].stateMask = 0;
    mesh->flags |= 0x9010008u;                   /* flag bits not decoded */
}

/*----- (004A6B8A) --------------------------------------------------------*/
void __cdecl shield_RasterizeColorsToMesh_4A6B8A(struct shield_animator *animator)
{
    double radialLen;                            // st7
    double bandWide;                             // st7
    double excessWide;                           // st7
    uint32_t packAB;                             // esi
    uint32_t packABG;                            // esi
    uint32_t packABGR;                           // esi
    int clampABits;                              // [esp+Ch] [ebp-74h]
    float clampA;                                // [esp+10h] [ebp-70h]
    int clampBBits;                              // [esp+14h] [ebp-6Ch]
    float clampB;                                // [esp+18h] [ebp-68h]
    int clampGBits;                              // [esp+1Ch] [ebp-64h]
    float clampG;                                // [esp+20h] [ebp-60h]
    int clampRBits;                              // [esp+24h] [ebp-5Ch]
    float clampR;                                // [esp+28h] [ebp-58h]
    float band;                                  // [esp+44h] [ebp-3Ch]
    uint32_t packedColor;                        // [esp+54h] [ebp-2Ch]
    int slotIdx;                                 // [esp+58h] [ebp-28h]
    int verticesLeft;                            // [esp+5Ch] [ebp-24h]
    float accG;                                  // [esp+60h] [ebp-20h]
    struct hob_vertex *vertex;                   // [esp+64h] [ebp-1Ch]
    float envelope;                              // [esp+68h] [ebp-18h]
    float excess;                                // [esp+68h] [ebp-18h]
    float weight;                                // [esp+68h] [ebp-18h]
    struct shield_anim_slot *slot;               // [esp+6Ch] [ebp-14h]
    float accR;                                  // [esp+70h] [ebp-10h]
    float accB;                                  // [esp+74h] [ebp-Ch]
    float accA;                                  // [esp+78h] [ebp-8h]
    uint32_t **items;                            // [esp+7Ch] [ebp-4h]

    vertex = (struct hob_vertex *)animator->cmesh->vertexBuffer;
    items = animator->items;
    for ( verticesLeft = animator->cmesh->vertexCount; verticesLeft > 0; --verticesLeft )
    {
        accA = 0.0f;
        accB = 0.0f;
        accG = 0.0f;
        accR = 0.0f;
        slotIdx = 0;
        slot = animator->slot;
        while ( slotIdx < 4 )
        {
            if ( slot->stateMask )
            {
                if ( (slot->stateMask & 2) != 0 )
                {
                    /* azimuth mode: int sum z*z + x*x */
                    radialLen = sqrt((double)(vertex->z * vertex->z + vertex->x * vertex->x));
                    envelope = (float)radialLen;
                    /* divides by the float-rounded length; skipped when length <= 0
                     * (envelope stays 0) */
                    if ( radialLen > 0.0 )
                        envelope = (float)((double)(vertex->z * slot->axisZ + vertex->x * slot->axisX) * 256.0 / (double)envelope);
                }
                else if ( (slot->stateMask & 4) != 0 )
                {
                    /* band mode: (256 - |y - axisY|) * 256 */
                    if ( vertex->y >= slot->axisY )
                        bandWide = (256.0 - (double)(vertex->y - slot->axisY)) * 256.0;
                    else
                        bandWide = (256.0 - (double)(slot->axisY - vertex->y)) * 256.0;
                    band = (float)bandWide;
                    envelope = band;
                }
                else
                {
                    /* full mode: int dot with the length-256 axis */
                    envelope = (float)(vertex->z * slot->axisZ + vertex->y * slot->axisY + vertex->x * slot->axisX);
                }
                /* the unrounded difference is tested; only excess > 0
                 * contributes, NaN skips. The float-rounded copy feeds the weight. */
                excessWide = (double)envelope - (double)slot->falloffThreshold;
                if ( excessWide > 0.0 )
                {
                    excess = (float)excessWide;
                    weight = (float)((double)excess / (65536.0 - (double)slot->falloffThreshold));
                    accR = (float)((double)slot->r + (double)slot->dr * (double)weight + (double)accR);
                    accG = (float)((double)slot->g + (double)slot->dg * (double)weight + (double)accG);
                    accB = (float)((double)slot->b + (double)slot->db * (double)weight + (double)accB);
                    accA = (float)((double)slot->a + (double)slot->alphaPulseOut * (double)weight + (double)accA);
                }
            }
            ++slot;
            ++slotIdx;
        }
        /* accumulator < 0 or NaN -> 0, > 255 -> 255.0f (0x437F0000), else kept by integer move */
        if ( accR >= 0.0f )
        {
            if ( accR <= 255.0f )
                clampRBits = LODWORD(accR);
            else
                clampRBits = 1132396544;
            clampR = *(float *)&clampRBits;
        }
        else
        {
            clampR = 0.0f;
        }
        if ( accG >= 0.0f )
        {
            if ( accG <= 255.0f )
                clampGBits = LODWORD(accG);
            else
                clampGBits = 1132396544;
            clampG = *(float *)&clampGBits;
        }
        else
        {
            clampG = 0.0f;
        }
        if ( accB >= 0.0f )
        {
            if ( accB <= 255.0f )
                clampBBits = LODWORD(accB);
            else
                clampBBits = 1132396544;
            clampB = *(float *)&clampBBits;
        }
        else
        {
            clampB = 0.0f;
        }
        if ( accA >= 0.0f )
        {
            if ( accA <= 255.0f )
                clampABits = LODWORD(accA);
            else
                clampABits = 1132396544;
            clampA = *(float *)&clampABits;
        }
        else
        {
            clampA = 0.0f;
        }
        /* A<<24 | B<<16 | G<<8 | R; __ftol truncates; unsigned shifts (shl) */
        packAB = (uint32_t)(int32_t)clampA << 24;
        packABG = ((uint32_t)(int32_t)clampB << 16) | packAB;
        packABGR = ((uint32_t)(int32_t)clampG << 8) | packABG;
        packedColor = (uint32_t)(int32_t)clampR | packABGR;
        while ( *items )
            **items++ = packedColor;
        ++vertex;
        ++items;
    }
    animator->cmesh->flags |= 0x20u;
    animator->cmesh->flags &= 0xFFFFFE7Fu;       /* clears bits 0x80 and 0x100 after setting 0x20 */
}

/*----- (004A6FBE) --------------------------------------------------------*/
void __cdecl shield_AdvanceAnimSlots_4A6FBE(struct shield_animator *animator, float dt)
{
    double lenScaleWide;                         // st7
    double sinPhase;                             // st7
    float degX;                                  // [esp+4h] [ebp-6Ch]
    float degY;                                  // [esp+4h] [ebp-6Ch]
    float degZ;                                  // [esp+4h] [ebp-6Ch]
    double amplitude;                            // [esp+8h] [ebp-68h]
    float lenScale;                              // [esp+1Ch] [ebp-54h]
    math_matrix4x3 rot;                          // [esp+20h] [ebp-50h] BYREF
    math_vec3 axisIn;                            // [esp+50h] [ebp-20h] BYREF
    int slotIdx;                                 // [esp+5Ch] [ebp-14h]
    struct shield_anim_slot *slot;               // [esp+60h] [ebp-10h]
    math_vec3 axisOut;                           // [esp+64h] [ebp-Ch] BYREF

    slotIdx = 0;
    slot = animator->slot;
    while ( slotIdx < 4 )
    {
        if ( slot->stateMask )
        {
            /* phase stored as float before the expiry test */
            slot->animPhase = (float)((double)slot->animSpeed * (double)dt + (double)slot->animPhase);
            if ( slot->animPhase >= 1.0f )
            {
                slot->stateMask = 0;                 /* animPhase >= 1.0 (not NaN) frees the slot */
            }
            else
            {
                degX = slot->rotRateX * dt;
                math_SetRotationMatrixX_568740(&rot, degX);
                /* rotRate != 0 test also skips on NaN (test ah,40h) */
                if ( slot->rotRateY < 0.0f || slot->rotRateY > 0.0f )
                {
                    degY = slot->rotRateY * dt;
                    math_RotateMatrixY_568790(&rot, degY);
                }
                if ( slot->rotRateZ < 0.0f || slot->rotRateZ > 0.0f )
                {
                    degZ = slot->rotRateZ * dt;
                    math_RotateMatrixZ_568870(&rot, degZ);
                }
                axisIn.x = (float)slot->axisX;
                axisIn.y = (float)slot->axisY;
                axisIn.z = (float)slot->axisZ;
                math_TransformVector_5689D0(&rot, &axisIn, &axisOut);
                /* length / 256.0 (double constant); compared unrounded, divided by the float copy */
                lenScaleWide = sqrt((double)axisOut.x * (double)axisOut.x
                                  + (double)axisOut.y * (double)axisOut.y
                                  + (double)axisOut.z * (double)axisOut.z)
                             / 256.0;
                lenScale = (float)lenScaleWide;
                /* rescale to length 256 with __ftol truncation; skipped when length <= 0 or NaN */
                if ( lenScaleWide > 0.0 )
                {
                    slot->axisX = (int16_t)(int32_t)((double)axisOut.x / (double)lenScale);
                    slot->axisY = (int16_t)(int32_t)((double)axisOut.y / (double)lenScale);
                    slot->axisZ = (int16_t)(int32_t)((double)axisOut.z / (double)lenScale);
                }
                amplitude = slot->amplitude;
                /* pi is the float constant 0x40490FDB; product kept at x87 precision */
                sinPhase = sin((double)slot->animPhase * (double)3.1415927f);
                slot->alphaPulseOut = (float)(sinPhase * amplitude);
            }
        }
        ++slot;
        ++slotIdx;
    }
}

/*----- (004A7181) --------------------------------------------------------*/
void __cdecl shield_FreeIlist_4A7181(struct shield_animator *animator)
{
    gsys_free_584960(animator->items);
}

/*----- (004A7191) --------------------------------------------------------*/
struct shield_anim_slot *__cdecl shield_FindFreeSlot_4A7191(struct shield_animator *animator)
{
    int i;                                       // [esp+0h] [ebp-4h]

    for ( i = 0; i < 4; ++i )
    {
        if ( !animator->slot[i].stateMask )
            return &animator->slot[i];
    }
    return 0;
}

/*----- (004A71D8) --------------------------------------------------------*/
void __cdecl shield_InitSlotFromPalette_4A71D8(
        struct shield_anim_slot *slot,
        struct shield_palette_entry *paletteBase,
        int paletteCount)
{
    float yawDegrees;                            // [esp+0h] [ebp-44h]
    math_matrix4x3 rot;                          // [esp+14h] [ebp-30h] BYREF
    struct shield_palette_entry *entry;          // [esp+50h] [ebp+Ch]

    yawDegrees = (float)rand();
    math_SetRotationMatrixY_568820(&rot, yawDegrees);
    /* the paletteBase stack slot is reused for the chosen entry; signed rand() % paletteCount */
    entry = &paletteBase[rand() % paletteCount];
    /* original code: all three stores go to axisX (slot+0x18); axisX ends as
     * trunc(-256*sin(yaw)), axisY/axisZ unchanged */
    slot->axisX = (int16_t)(int32_t)(rot.m[0] * 256.0);
    slot->axisX = (int16_t)(int32_t)(rot.m[3] * 256.0);
    slot->axisX = (int16_t)(int32_t)(rot.m[6] * 256.0);
    slot->r = entry->startR;
    slot->g = entry->startG;
    slot->b = entry->startB;
    slot->a = 0;
    /* int difference end - start converted to float (may be negative) */
    slot->dr = (float)(entry->endR - entry->startR);
    slot->dg = (float)(entry->endG - entry->startG);
    slot->db = (float)(entry->endB - entry->startB);
    slot->alphaPulseOut = 255.0f;
    slot->falloffThreshold = 0.0f;
    slot->stateMask = 1;
    slot->rotRateX = 0.0f;
    slot->rotRateY = 0.0f;
    slot->rotRateZ = 0.0f;
    slot->animPhase = 0.0f;
    slot->animSpeed = 1.0f;
    slot->amplitude = 128.0f;
}

/*----- (004A7327) --------------------------------------------------------*/
int __cdecl shield_HandleAttachedMessage_4A7327(struct message_object *self, uint16_t eventType, void *data)
{
    math_matrix4x3 invRenderMatrix;              // [esp+14h] [ebp-168h] BYREF
    math_vec3 hitDirLocal;                       // [esp+44h] [ebp-138h] BYREF
    explosions_RGBA *colorOverride;              // [esp+50h] [ebp-12Ch]
    unsigned int paletteDwordIdx;                // [esp+54h] [ebp-128h]
    struct shield_damage_event *hit;                                    // [esp+58h] [ebp-124h]
    struct hal_scene_view **viewPtr;                // [esp+5Ch] [ebp-120h]
    int i;                                       // [esp+60h] [ebp-11Ch]
    math_pose *parentPose;                       // [esp+64h] [ebp-118h]
    math_matrix4x3 worldMatrix;                  // [esp+68h] [ebp-114h] BYREF
    math_matrix4x3 parentMatrix;                 // [esp+98h] [ebp-E4h] BYREF
    float dt;                                    // [esp+C8h] [ebp-B4h]
    math_pose *parentPoseAtInit;                 // [esp+CCh] [ebp-B0h]
    math_matrix4x3 parentRot;                    // [esp+D0h] [ebp-ACh] BYREF
    math_pose localPose;                         // [esp+100h] [ebp-7Ch] BYREF
    math_matrix4x3 invParentRot;                 // [esp+130h] [ebp-4Ch] BYREF
    struct shield_attachDef *attachDef;          // [esp+160h] [ebp-1Ch]
    math_vec3 relPos;                            // [esp+164h] [ebp-18h] BYREF
    float scaleMax;                              // [esp+170h] [ebp-Ch]
    struct shield_state *vars;                   // [esp+174h] [ebp-8h]
    struct shield_anim_slot *slot;               // [esp+178h] [ebp-4h]

    vars = self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_INIT:
            attachDef = data;                        /* shield_attachDef (68 B; worldDevastator_wshld_init in the caller) */
            vars = gsys_Malloc_5846F0(0x180u, 0);
            self->vars = vars;
            if ( !vars )
                _assert(SHIELD_NEQ_NULL_5FED00, SHIELD_C_5FECD0, 652);
            self->positionPtr = &vars->xform.position;
            qmemcpy(&vars->xform, attachDef, sizeof(vars->xform)); /* 48-byte copy: initial world pose of the panel */
            vars->stateMachine = SHIELD_STATE_UP;    /* never advanced by this handler */
            vars->inst = object_LookupAndAllocInstance_4706D7(attachDef->typeName);
            self->target = vars->inst;
            if ( !vars->inst )
                _assert(SHIELD_INST_NEQ_NULL_5FED40, SHIELD_C_5FED10, 660);
            shield_AllocAndPopulateIlist_4A69E5(&vars->animator, vars->inst);
            vars->inst->header.modelData->shapeTable = NULL;
            /* scaleMax first holds 1/alpha, then the largest scale component */
            scaleMax = 1.0f / vars->inst->header.modelData->alpha;
            vars->scale.x = scaleMax * attachDef->scale.x;
            vars->scale.y = scaleMax * attachDef->scale.y;
            vars->scale.z = scaleMax * attachDef->scale.z;
            scaleMax = vars->scale.x;
            /* assigned only when greater (NaN keeps the previous value) */
            if ( vars->scale.y > scaleMax )
                scaleMax = vars->scale.y;
            if ( vars->scale.z > scaleMax )
                scaleMax = vars->scale.z;
            vars->boundingRadiusScaled = vars->inst->header.modelData->boundingRadius * scaleMax;
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[6], self);
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[14], self);
            vars->attachObjectId = attachDef->attachObjectId;
            parentPoseAtInit = message_GetPositionById_46E438(attachDef->attachObjectId);
            math_BuildMatrix4x3FromPose_46F260(&parentRot, parentPoseAtInit, 1.0f);
            memset(&parentRot.m[9], 0, 12);          /* drop the parent translation: rotation-only frame */
            math_InvertMatrix4x3_568400(&invParentRot, &parentRot);
            relPos.x = vars->xform.position.x - parentPoseAtInit->position.x;
            relPos.y = vars->xform.position.y - parentPoseAtInit->position.y;
            relPos.z = vars->xform.position.z - parentPoseAtInit->position.z;
            /* zero translation, so TransformPoint acts as a pure rotation */
            math_TransformPoint_568950(&invParentRot, &relPos, &localPose.position);
            math_TransformPoint_568950(&invParentRot, &vars->xform.axisX, &localPose.axisX);
            math_TransformPoint_568950(&invParentRot, &vars->xform.axisY, &localPose.axisY);
            /* shield pose relative to the parent frame, composed on every TICK */
            math_BuildMatrix4x3FromPose_46F260(&vars->attachmentMatrix, &localPose, 1.0f);
            break;
        case MSG_EVENT_DESTROY:
            shield_FreeIlist_4A7181(&vars->animator);
            object_DisposeInstance_4710E0(&vars->inst->header);
            break;
        case MSG_EVENT_TICK:
            dt = *(float *)data;                     /* float *dt */
            parentPose = message_GetPositionById_46E438(vars->attachObjectId);
            math_BuildMatrix4x3FromPose_46F260(&parentMatrix, parentPose, 1.0f);
            math_MultiplyMatrix4x3_5682E0(&parentMatrix, &vars->attachmentMatrix, &worldMatrix);
            math_BuildPoseFromMatrix4x3_46F44C(&vars->xform, &worldMatrix);
            vars->xform.velocity = parentPose->velocity; /* velocity copied from the parent pose */
            shield_AdvanceAnimSlots_4A6FBE(&vars->animator, dt);
            break;
        case MSG_EVENT_RENDER:
            viewPtr = data;                          /* hal_scene_view **; drawn only when at least one slot is active */
            for ( i = 0; i < 4 && !vars->animator.slot[i].stateMask; ++i )
                ;
            if ( i < 4
              && object_IsVisible_4719A6(*viewPtr, (int)(intptr_t)vars->inst, &vars->xform.position, vars->boundingRadiusScaled) )
            {
                math_BuildMatrix4x3FromPoseScaledXYZ_46F34A(&vars->inst->part0.matrix, &vars->xform, &vars->scale);
                shield_RasterizeColorsToMesh_4A6B8A(&vars->animator);
                /* push part0 at the head of the camera visibility list */
                vars->inst->part0.links[0] = (*viewPtr)->sceneRoot;
                if ( vars->inst->part0.links[0] )
                    ((struct object_part *)vars->inst->part0.links[0])->links[1] = &vars->inst->part0;
                vars->inst->part0.links[1] = 0;
                (*viewPtr)->sceneRoot = (struct hal_scene_node *)&vars->inst->part0;
            }
            break;
        case MSG_EVENT_HIT:
            hit = (struct shield_damage_event *)data; /* weaponClass 7 skips the visual reaction */
            if ( hit->weaponClass != 7 )
            {
                paletteDwordIdx = 12;                /* palette index in dwords (2 per entry): 12 -> entry 6, 14 -> entry 7 */
                if ( hit->impactOrigin )
                {
                    switch ( hit->weaponClass )
                    {
                        case 0:
                        case 1:
                        case 3:
                        case 5:
                        case 6:
                            colorOverride = &shield_TintDefault_5FEBF8;
                            break;
                        case 2:
                        case 4:
                            colorOverride = &shield_TintIon_5FEBFC;
                            paletteDwordIdx = 14;
                            break;
                        default:
                            colorOverride = 0;
                            break;
                    }
                    explosions_SpawnIonFlashLarge_4C3534(&hit->impactOrigin->position, 0.2f, 1.4f, colorOverride);
                    snd_PlayOneShot3D_58A6E3(0, &vars->xform.position, &vars->xform.velocity, 16.0f, 0.80000001f, 0, 12, 0x7Fu, 0x50u);
                    /* no state-machine gate here (the level handler seeds only while UP) */
                    slot = shield_FindFreeSlot_4A7191(&vars->animator);
                    if ( slot )
                    {
                        math_InvertMatrix4x3_568400(&invRenderMatrix, &vars->inst->part0.matrix);
                        /* impact normal into model space (inverse render matrix, scale included) */
                        math_TransformVector_5689D0(&invRenderMatrix, &hit->impactOrigin->normal, &hitDirLocal);
                        math_Vec3Normalize_568A80(&hitDirLocal);
                        shield_InitSlotFromPalette_4A71D8(slot, &shield_Palette_64C3F4[paletteDwordIdx / 2], 1);
                        slot->falloffThreshold = shield_HitFalloffThreshold_5FEBF4;
                        /* axis = trunc(-256 * normalised model-space normal) */
                        slot->axisX = (int16_t)(int32_t)(hitDirLocal.x * -256.0);
                        slot->axisY = (int16_t)(int32_t)(hitDirLocal.y * -256.0);
                        slot->axisZ = (int16_t)(int32_t)(hitDirLocal.z * -256.0);
                    }
                }
            }
            /* projectileMsgId: WORD at +0, zero-extended */
            if ( hit->projectileMsgId != 0xFFFF )
                message_DestroyObject_46E051(hit->projectileMsgId);
            break;
        default:
            return 1;
    }
    return 1;
}

/*----- (004A79E2) --------------------------------------------------------*/
/** @brief Load the "shield_PAL" colour-pair palette and cache it in shield_Palette_64C3F4.
 *  Original: Shield.c */
struct shield_palette_entry *__cdecl shield_LoadPalette_4A79E2(void)
{
    struct shield_palette_entry *palette;        // eax

    palette = data_LoadRawDataDefault_469116(SHIELD_PAL_5FED58);
    shield_Palette_64C3F4 = palette;
    if ( !palette )
        _assert(SHIELD_COL_NEQ_NULL_5FED94, SHIELD_C_5FED64, 856);
    return palette;
}
