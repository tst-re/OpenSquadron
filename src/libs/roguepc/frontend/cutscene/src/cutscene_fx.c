/**
 * @file cutscene_fx.c
 * @brief cutscene.lib effects layer: hi->destruction texture remap, the scripted
 *        SCRIPT_FX set-piece dispatcher, named-message lookup, the fx-event ring
 *        (clear / queue / tick), the procedural fire palettes, the craft-fx
 *        emitter spawner + per-frame position/kill maintenance, and the LEC-logo
 *        / Corellia-medal per-frame drivers.
 *
 * Faithful 1:1 port of cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

char __cdecl cutscene_RemapHiTextureToDst_42EDB4(const char *srcPath, char *outDestPath, math_vec3 *spawnPos, char buildingId)
{
    math_vec3 worldDir;
    int v6;
    int v7;
    int v8;

    /* v6/v7/v8 are boolean flags the binary keeps in byte slots and masks
     * with `and 0xff` on read; the decompiler writes them as LOBYTE() on bare ints.
     * The later full-width reads (`!v8`, `if (v6)`, `... && v7`, `return v8`)
     * would otherwise pick up stack garbage in the upper 3 bytes, so store
     * the whole int. */
    v8 = 0;
    v6 = 0;
    if ( cutscene_RemapHiToDstFlag_6475C8 )
    {
        if ( !strcmp(I_GTU_HI_5EE390, srcPath) )
        {
            if ( outDestPath )
                strcpy(outDestPath, I_GTU_HI_DST_5EE39C);
            v8 = 1;
        }
        if ( !strcmp(I_MTU_HI_5EE3AC, srcPath) )
        {
            if ( outDestPath )
                strcpy(outDestPath, I_GTU_HI_DST_5EE3B8);
            v8 = 1;
        }
        if ( !strcmp(MEGATURRET_5EE3C8, srcPath) )
        {
            if ( outDestPath )
                strcpy(outDestPath, MEGATURDST_5EE3D4);
            v8 = 1;
        }
        if ( !strcmp(R_TUR_HI_5EE3E0, srcPath) )
        {
            if ( outDestPath )
                strcpy(outDestPath, R_TUR_DST_5EE3EC);
            v8 = 1;
        }
        if ( !strcmp(B_TTU_HI_5EE3F8, srcPath) )
        {
            if ( outDestPath )
                strcpy(outDestPath, B_TTU_DST_5EE404);
            v8 = 1;
        }
        if ( game_LevelState_704220.currentLevel == GAME_LV_KILE_II && !v8 )
        {
            switch ( buildingId )
            {
                case 1:
                    if ( outDestPath )
                        strcpy(outDestPath, BLD_A_DST_5EE410);
                    v6 = 1;
                    v8 = 1;
                    break;
                case 2:
                    if ( outDestPath )
                        strcpy(outDestPath, BLD_B_DST_5EE41C);
                    v6 = 1;
                    v8 = 1;
                    break;
                case 3:
                    if ( outDestPath )
                        strcpy(outDestPath, BLD_C_DST_5EE428);
                    v6 = 1;
                    v8 = 1;
                    break;
                case 4:
                    if ( outDestPath )
                        strcpy(outDestPath, FUELTNK_DST_5EE434);
                    v6 = 1;
                    v8 = 1;
                    break;
                default:
                    break;
            }
        }
    }
    v7 = 1;
    if ( v6 )
        v7 = (++cutscene_RemapAltCounter_646828 & 1) == 0;
    if ( v8 && spawnPos && v7 )
    {
        worldDir.x = 0.30000001f;
        worldDir.y = 1.0f;
        worldDir.z = 0.2f;
        sfxImpact_ScaleVecByRandomFactor_47F95D(&worldDir, 0.80000001f, 1.5f);
        cutscene_SpawnCraftFx_430956(0, CUTSCENE_CRAFTFX_EXPLO_TRAIL_LARGE, spawnPos, &worldDir);
    }
    return (char)v8;
}

void __cdecl cutscene_RunSpecialFx_42F171(struct cutscene_entry *entry)
{
    float spawnRate_4;
    float X;
    float X_4;
    float case3EmitterSize;
    int case3RngTemp_v5;
    float case3EmitterCount;
    int case3RngTemp_v7;
    float case3EmitterIntensity;
    int case3RngTemp_v9;
    math_vec3 outScaled;
    struct cutscene_fx_event src48;
    math_vec3 origin;
    struct cutscene_fx_event src;
    /* STACK-ALIASING: messageTargetOrigin / upAxis / v16 / v17 / v18 /
     * case3PwrtranTexName are one contiguous 40-byte run at [ebp-60h] ..
     * [ebp-3Ch], and its address travels to the HIT receivers as the
     * damage_event's impactOrigin. powerGenerator_HandleMessage_4A10E0 reads
     * `*(char **)(impactOrigin + 36)` -- which is case3PwrtranTexName -- and
     * matches it against "cb_", taking the cannonball index from byte 7, so
     * case 3 aims the hit at a specific cb_trns slot by setting that pointer
     * to CB_TRNS8. As separate locals the +36 slot held whatever the frame
     * had; on the Sullust extro that was a non-NULL garbage pointer, which
     * sailed past powerGenerator's null check and faulted on the deref. */
    struct cutscene_fx_hit_origin
    {
        math_vec3 origin;      /* [ebp-60h] +0x00 */
        math_vec3 upAxis;      /* [ebp-54h] +0x0C */
        int       field18;     /* [ebp-48h] +0x18 -- decomp v16 */
        int       field1C;     /* [ebp-44h] +0x1C -- decomp v17 */
        float     field20;     /* [ebp-40h] +0x20 -- decomp v18 */
        char     *partName;    /* [ebp-3Ch] +0x24 -- decomp case3PwrtranTexName */
    } hitOrigin;
    uint16_t matchedMessageId[2];
    struct message_object *message;
    char *vars;
    int burstIndex;
    math_vec3 worldDir;
    int colorWord;
    math_vec3 worldPos;
    /* STACK-ALIASING: the decomp's pingArg / v28 / v29 / p_messageTargetOrigin
     * are one contiguous 12-byte run at [ebp-0Ch], [ebp-08h], [ebp-06h],
     * [ebp-04h], and the three MSG_EVENT_HIT pings below hand `&pingArg` to
     * message_PingTarget -- the receiver reads that run as a damage_event:
     *   +0 projectileMsgId  = LOWORD(pingArg)        = 0xFFFF
     *   +2 senderTargetMsgId= HIWORD(pingArg)        = 0xFFFF
     *   +4 weaponClass      = v28                    = 7
     *   +6 damageAmount     = v29                    = 10000
     *   +8 impactOrigin     = p_messageTargetOrigin  = &hitOrigin.origin
     * See struct damage_event in cutscene_internal.h. */
    struct damage_event pingArg;

    colorWord = -2130706433;
    pingArg.projectileMsgId   = (uint16_t)-1;
    pingArg.senderTargetMsgId = (uint16_t)-1;
    pingArg.weaponClass       = 7;
    pingArg.damageAmount      = 10000;
    pingArg.impactOrigin      = (struct world_query_result *)&hitOrigin;
    hitOrigin.field18 = 0;
    hitOrigin.field1C = 0x40000000;
    hitOrigin.field20 = 10.0f;
    hitOrigin.partName = 0;
    hitOrigin.upAxis.x = 0.0f;
    hitOrigin.upAxis.y = 1.0f;
    hitOrigin.upAxis.z = 0.0f;
    switch ( entry->scriptFx.effectId )
    {
        case 0u:
            message = cutscene_FindMessageByName_42FE81(B_FAC_HI_5EE468, 14, 0);
            if ( message )
            {
                vars = message->vars;
                src48.type = CUTSCENE_FXEVT_FIRE_BURST;
                src48.burstSize = (float)(sqrt(*(float *)(*(char **)*(char **)(vars + 48) + 72)) / 4.0);
                src48.burstSizeJitter = 6.0f;
                src48.origin.x = *(float *)vars;
                src48.origin.y = (float)(*(float *)(vars + 4) - (double)src48.burstSize / 2.0f * *(float *)(*(char **)(vars + 52) + 40));
                src48.origin.z = *(float *)(vars + 8);
                src48.lifetime = 6.0f;
                src48.param1 = 3;
                src48.scale.x = 4.0f;
                src48.scale.y = 5.0f;
                src48.scale.z = 4.0f;
                cutscene_QueueFxEvent_42FF4B(&src48);
            }
            return;
        case 1u:
            message = cutscene_FindMessageByName_42FE81(B_FAC_HI_5EE474, 14, matchedMessageId);
            if ( message )
            {
                hitOrigin.origin = *message->positionPtr;
                hitOrigin.origin.y = hitOrigin.origin.y - 3.0f;
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 15.0f, 1.5f, 0.69999999f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 14.0f, 1.5f, 1.4f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 13.0f, 1.5f, 2.0999999f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 12.0f, 0.75f, 0.25f);
                message_PingTarget_46D80A(matchedMessageId[0], MSG_EVENT_HIT, &pingArg);
            }
            goto LABEL_7;
        case 3u:
LABEL_7:
            message = cutscene_FindMessageByName_42FE81(B_PWRTRAN_HI_5EE480, 14, matchedMessageId);
            if ( message )
            {
                hitOrigin.origin = *message->positionPtr;
                hitOrigin.origin.y = hitOrigin.origin.y - 6.0f;
                hitOrigin.partName = (char *)CB_TRNS8_5EE490;
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 15.0f, 1.5f, 0.69999999f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 14.0f, 1.5f, 1.4f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 13.0f, 1.5f, 2.0999999f);
                /* burstIndex is a word-slot loop counter (`and 0xffff` reads in
                 * the binary); zero the full int and mask the increment so the
                 * full-width `burstIndex < 0xC` bound cannot see garbage. */
                burstIndex = 0;
                while ( burstIndex < 0xCu )
                {
                    sfxImpact_BuildRandomDirVec_47F7D4(&worldPos, &worldDir, 1.5f, 120, 0, 0);
                    worldPos.x = hitOrigin.origin.x + worldPos.x;
                    worldPos.y = hitOrigin.origin.y + worldPos.y;
                    worldPos.z = hitOrigin.origin.z + worldPos.z;
                    sfxImpact_ScaleVecByRandomFactor_47F95D(&worldDir, 2.0f, 4.0f);
                    /* The fabs results meet double constants (dbl_5BF9C8 /
                     * 5BF9B0 / 5BF9D8 / 5BF9E0 / 5BF9E8 / 5BF9F0). */
                    case3RngTemp_v9 = rand() & 0x7F;
                    case3EmitterIntensity = (float)((fabs(((double)case3RngTemp_v9 - 64.0f) / 320.0f) + 0.6000000238418579) * 1.5);
                    case3RngTemp_v7 = rand() & 0x7F;
                    case3EmitterCount = (float)((fabs(((double)case3RngTemp_v7 - 64.0f) / 128.0f) + 1.0) * 3.0 + 6.0);
                    case3RngTemp_v5 = rand() & 0x7F;
                    case3EmitterSize = (float)(fabs(((double)case3RngTemp_v5 - 64.0f) / 12.8f) + 12.0);
                    sfxImpact_SpawnDebrisChunk_47F124(&worldPos, &worldDir, case3EmitterSize, case3EmitterCount, case3EmitterIntensity);
                    burstIndex = (uint16_t)(burstIndex + 1);
                }
                message_PingTarget_46D80A(matchedMessageId[0], MSG_EVENT_HIT, &pingArg);
            }
            goto LABEL_12;
        case 4u:
LABEL_12:
            message = cutscene_FindMessageByName_42FE81(B_20SB_HI_5EE49C, 14, matchedMessageId);
            if ( message )
            {
                hitOrigin.origin = *message->positionPtr;
                hitOrigin.origin.y = hitOrigin.origin.y - 7.0f;
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 15.0f, 1.5f, 0.69999999f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 14.0f, 1.5f, 1.4f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 13.0f, 1.5f, 2.0999999f);
                sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &hitOrigin.origin, &hitOrigin.upAxis, (const struct hal_color_rgba *)&colorWord, 0.5f, 8.0f, 0.75f, 0.34999999f);
                message_PingTarget_46D80A(matchedMessageId[0], MSG_EVENT_HIT, &pingArg);
                worldDir.x = 0.0f;
                worldDir.y = 1.0f;
                worldDir.z = 0.0f;
                worldPos.x = hitOrigin.origin.x + -3.2f;
                worldPos.y = hitOrigin.origin.y + 4.0f;
                worldPos.z = hitOrigin.origin.z + -1.2f;
                cutscene_SpawnCraftFx_430956(0, CUTSCENE_CRAFTFX_EXPLO_TRAIL_HUGE, &worldPos, &worldDir);
                worldPos.x = hitOrigin.origin.x + 2.5f;
                worldPos.y = hitOrigin.origin.y + 4.0f;
                worldPos.z = hitOrigin.origin.z + -0.80000001f;
                cutscene_SpawnCraftFx_430956(0, CUTSCENE_CRAFTFX_EXPLO_TRAIL_HUGE, &worldPos, &worldDir);
                worldPos.x = hitOrigin.origin.x + -1.0f;
                worldPos.y = hitOrigin.origin.y + 4.0f;
                worldPos.z = hitOrigin.origin.z + 1.2f;
                cutscene_SpawnCraftFx_430956(0, CUTSCENE_CRAFTFX_EXPLO_TRAIL_HUGE, &worldPos, &worldDir);
                worldPos.x = hitOrigin.origin.x + 2.8f;
                worldPos.y = hitOrigin.origin.y + 4.0f;
                worldPos.z = hitOrigin.origin.z + 1.7f;
                cutscene_SpawnCraftFx_430956(0, CUTSCENE_CRAFTFX_EXPLO_TRAIL_HUGE, &worldPos, &worldDir);
            }
            break;
        case 5u:
            origin.x = 191.92999f;
            origin.y = 4.04f;
            origin.z = 152.96001f;
            origin.x = origin.x * 0.25f;
            origin.y = origin.y * 0.25f;
            origin.z = origin.z * 0.25f;
            burstIndex = 0;
            while ( burstIndex < 0xCu )
            {
                sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &worldDir, 2.0f, 25, 96, -2);
                sfxImpact_ScaleVecByRandomFactor_47F95D(&worldDir, 2.0f, 8.0f);
                X_4 = (float)(((double)(rand() & 0x7F) - 64.0f) / 320.0f + 0.60000002f);
                X = (float)(((double)(rand() & 0x7F) - 64.0f) / 256.0f + 1.25f);
                spawnRate_4 = (float)(((double)(rand() & 0x7F) - 64.0f) / 8.0f + 11.0f);
                sfxImpact_SpawnDebrisChunk_47F124(&origin, &worldDir, spawnRate_4, X, X_4);
                LOWORD(burstIndex) = (uint16_t)(burstIndex + 1);
            }
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.69999999f, 0.84000003f, 1.0f, 0.55000001f);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 1.26f, 1.0f, 0.5f);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.30000001f, 1.6800001f, 1.0f, 0.44999999f);
            /* Quirk: the SMOKE_RING record goes out with only type, origin and
             * lifetime set. */
            src.type = CUTSCENE_FXEVT_SMOKE_RING;
            src.origin = origin;
            src.lifetime = 3.0f;
            cutscene_QueueFxEvent_42FF4B(&src);
            src.type = CUTSCENE_FXEVT_FIRE_BURST;
            src.burstSize = 1.7f;
            src.burstSizeJitter = 0.80000001f;
            src.scale.x = 0.40000001f;
            src.scale.y = 0.40000001f;
            src.scale.z = 0.40000001f;
            src.lifetime = 1.5f;
            src.param1 = 1;
            cutscene_QueueFxEvent_42FF4B(&src);
            break;
        case 6u:
            origin.x = cutscene_Objects_647630[36].position.x - 1.25f;
            origin.y = cutscene_Objects_647630[36].position.y;
            origin.z = cutscene_Objects_647630[36].position.z + 0.5f;
            src.origin = origin;
            src.lifetime = 3.5f;
            src.scale.x = 0.0f;
            src.type = CUTSCENE_FXEVT_SHOCK_RING;
            cutscene_QueueFxEvent_42FF4B(&src);
            src.type = CUTSCENE_FXEVT_FIRE_BURST;
            src.burstSize = 5.0f;
            src.burstSizeJitter = 2.0f;
            src.scale.x = 9.0f;
            src.scale.y = 0.0099999998f;
            src.scale.z = 4.5f;
            src.lifetime = 2.5f;
            src.param1 = 2;
            cutscene_QueueFxEvent_42FF4B(&src);
            src.lifetime = 2.0f;
            src.param1 = 1;
            src.scale.x = src.scale.x * 0.70770001f;
            src.scale.y = src.scale.y * 0.70770001f;
            src.scale.z = src.scale.z * 0.70770001f;
            cutscene_QueueFxEvent_42FF4B(&src);
            worldDir.x = 1.0f;
            worldDir.y = 0.1f;
            worldDir.z = 0.1f;
            math_Vec3Normalize_568A80(&worldDir);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 22.0f, 1.5f, 1.2f);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 21.0f, 1.5f, 2.4000001f);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 20.0f, 1.5f, 3.5999999f);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 19.0f, 1.5f, 4.8000002f);
            break;
        case 7u:
            origin.x = cutscene_Objects_647630[36].position.x - 1.25f;
            origin.y = cutscene_Objects_647630[36].position.y;
            origin.z = cutscene_Objects_647630[36].position.z + 0.5f;
            origin.y = origin.y + 2.9000001f;
            sfxJens_SpawnImpactStreak_484FD5(&origin, 0xFFFF, 10.0f, 20.0f, 1.0f, 3.0f, 2.0f, 0.44999999f, 0.5f, 0.2f);
            origin.y = origin.y - 2.9000001f;
            colorWord = 1075715724;
            worldDir.x = 1.0f;
            worldDir.y = 0.1f;
            worldDir.z = 0.1f;
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_BIG, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 6.0f, 6.5f, 1.5f);
            sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_BIG, &origin, &worldDir, (const struct hal_color_rgba *)&colorWord, 0.5f, 5.0f, 5.0f, 1.0f);
            break;
        case 8u:
            src.lifetime = 6.0f;
            src.stateTimer = 0;
            src.origin.x = 82.5f;
            src.origin.y = -1.6f;
            src.origin.z = 77.5f;
            src.scale.x = 1.6f;
            src.scale.y = 0.30000001f;
            src.scale.z = 1.6f;
            src.type = CUTSCENE_FXEVT_PERIODIC_EMIT;
            cutscene_QueueFxEvent_42FF4B(&src);
            break;
        case 9u:
            src.lifetime = 20.0f;
            src.stateTimer = 0;
            src.origin.x = 144.3f;
            src.origin.y = -12.5f;
            src.origin.z = 73.0f;
            src.scale.x = 1.6f;
            src.scale.y = 0.80000001f;
            src.scale.z = 1.6f;
            src.type = CUTSCENE_FXEVT_PERIODIC_EMIT;
            cutscene_QueueFxEvent_42FF4B(&src);
            break;
        default:
            return;
    }
}

struct message_object *__cdecl cutscene_FindMessageByName_42FE81(char *targetName, int category, uint16_t *outMsgId)
{
    uint16_t id;
    struct message_object *v5;
    const char **target;
    uint16_t iterState[4];

    for ( id = message_FirstByCategory_46E464(message_GroupIds_7071A0[category], iterState);
          ;
          id = message_NextByCategory_46E537(iterState) )
    {
        if ( id == 0xFFFF )
            return 0;
        v5 = message_GetById_46E422(id);
        if ( v5 )
        {
            target = (const char **)v5->target;
            if ( target )
            {
                if ( !strcmp(targetName, *target) )
                    break;
            }
        }
    }
    if ( outMsgId )
        *outMsgId = id;
    return v5;
}

void cutscene_ClearFxEvents_42FF1A(void)
{
    unsigned int i;

    for ( i = 0; i < 64; ++i )
        cutscene_FxEventRing_6468B8[i].type = CUTSCENE_FXEVT_EMPTY;
}

void __cdecl cutscene_QueueFxEvent_42FF4B(struct cutscene_fx_event *src)
{
    unsigned int i;

    for ( i = 0; i < 0x40; ++i )
    {
        if ( cutscene_FxEventRing_6468B8[i].type == CUTSCENE_FXEVT_EMPTY )
        {
            memcpy(&cutscene_FxEventRing_6468B8[i], src, 0x30u);
            return;
        }
    }
}

void __cdecl cutscene_TickFxEvents_42FF98(struct hal_scene_view *sceneView, float dt)
{
    uint16_t param1;
    struct object_simple_instance *missileInstance;
    int missileLaunchSampleId;
    float spawnRate;
    float X;
    float X_4;
    float X_4a;
    float X_4b;
    float X_4c;
    double y;
    int lifetime_low;
    math_vec3 worldDir;
    float colorWord[2];   /* [0] holds RGBA bytes, [1] a float */
    float shockRingLifetimeClamp;
    unsigned int i;
    math_vec3 position;
    unsigned int slotIndex;
    math_vec3 origin;
    math_vec3 outUnitDir;
    struct cutscene_fx_event src48;
    math_vec3 velocity;
    struct cutscene_fx_event *ev;

    memset(&velocity, 0, sizeof(velocity));
    slotIndex = 0;
    while ( slotIndex < 0x40 )
    {
        ev = &cutscene_FxEventRing_6468B8[slotIndex];
        if ( ev->type )
        {
            ev->lifetime = ev->lifetime - dt;
            if ( ev->lifetime < 0.0f )
            {
                ev->lifetime = 0.0f;
                ev->type = CUTSCENE_FXEVT_EMPTY;
            }
        }
        switch ( ev->type )
        {
            case CUTSCENE_FXEVT_FIRE_BURST:
                if ( !(rand() % ev->param1) )
                {
                    origin.x = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->scale.x) + ev->origin.x);
                    origin.y = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->scale.y) + ev->origin.y);
                    origin.z = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->scale.z) + ev->origin.z);
                    X_4 = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->burstSizeJitter) + ev->burstSize);
                    explosions_SpawnFireBurstSized_4C300B(&origin, X_4);
                }
                goto LABEL_2;
            case CUTSCENE_FXEVT_SMOKE_RING:
                for ( i = 0; i < 3; ++i )
                {
                    if ( (rand() & 1) != 0 )
                    {
                        if ( ev->lifetime <= 1.0f )
                            lifetime_low = LODWORD(ev->lifetime);
                        else
                            lifetime_low = 1065353216;
                        shockRingLifetimeClamp = *(float *)&lifetime_low;
                        sfxImpact_BuildRandomDirVec_47F7D4(&position, &outUnitDir, 2.0f, 35, 96, -2);
                        sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 2.0f, 8.0f);
                        X_4a = (float)(((double)(rand() & 0x7F) - 64.0f) / 320.0f + 0.60000002f);
                        X = (float)((((double)(rand() & 0x7F) - 64.0f) / 256.0f + 1.25f) * shockRingLifetimeClamp);
                        spawnRate = (float)(((double)(rand() & 0x7F) - 64.0f) / 12.8f + 14.0f);
                        sfxImpact_SpawnDebrisChunk_47F124(&ev->origin, &outUnitDir, spawnRate, X, X_4a);
                    }
                }
                goto LABEL_2;
            case CUTSCENE_FXEVT_SHOCK_RING:
                ev->scale.x = ev->scale.x + dt;
                if ( ev->scale.x > 0.075000003f )
                {
                    /* RGBA bytes FF FF FF 80 (0x43028F..0x43029B). */
                    ((uint8_t *)colorWord)[0] = 0xFF;
                    ((uint8_t *)colorWord)[1] = 0xFF;
                    ((uint8_t *)colorWord)[2] = 0xFF;
                    ((uint8_t *)colorWord)[3] = 0x80;
                    position.x = ev->origin.x;
                    position.y = ev->origin.y;
                    position.z = (float)(((double)(rand() & 0x7F) - 64.0f) / 128.0f * 30.0f + ev->origin.z);
                    X_4b = ev->lifetime / 3.5f;
                    colorWord[1] = math_SmoothStep_43D9C4(X_4b);
                    outUnitDir.x = 0.0f;
                    outUnitDir.y = 1.0f;
                    outUnitDir.z = 0.0f;
                    sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SPHERE_FIRE, &position, &outUnitDir, (const struct hal_color_rgba *)colorWord, 0.5f, 3.0f, 1.0f, 0.34999999f);
                    for ( i = 0; i < 8; ++i )
                    {
                        origin.x = (float)(((double)(rand() & 0x7F) - 64.0f) / 42.666668f + position.x);
                        origin.y = position.y;
                        origin.z = (float)(((double)(rand() & 0x7F) - 64.0f) / 25.6f + position.z);
                        X_4c = (float)(((double)(rand() & 0x7F) - 64.0f) / 28.444445f + 4.0f);
                        explosions_SpawnFireBurstSized_4C300B(&origin, X_4c);
                    }
                    ev->scale.x = 0.0f;
                }
                goto LABEL_2;
            case CUTSCENE_FXEVT_MISSILE:
                param1 = ev->param1;
                if ( param1 )
                {
                    if ( param1 != 1 )
                    {
                        if ( param1 == 2 )
                        {
                            ev->stateTimer = ev->stateTimer + 1.0f;
                            if ( ev->stateTimer > 3.0f )
                            {
                                object_DisposeInstance_4710E0(&ev->missileInst->header);
                                ev->lifetime = 0.0f;
                            }
                        }
                        goto LABEL_2;
                    }
                }
                else
                {
                    missileInstance = object_LookupAndAllocInstance_4706D7(I_MISSILE_5EE4A8);
                    ev->missileInst = missileInstance;
                    ev->stateTimer = 0;
                    ev->param1 = 1;
                    position.x = ev->origin.x;
                    position.y = ev->origin.y + 1.5f;
                    position.z = ev->origin.z;
                    if ( (rand() & 1) == 0 )
                    {
                        missileLaunchSampleId = -((rand() & 1) != 0);
                        LOBYTE(missileLaunchSampleId) = missileLaunchSampleId & 0xFB;
                        snd_PlayOneShot3D_58A6E3(0, &position, &velocity, 24.0f, 0.2f, 0, (int16_t)(missileLaunchSampleId + 53), 0x55u, 0);
                    }
                }
                ev->stateTimer = (float)((double)dt * 1.1f + ev->stateTimer);
                position.x = ev->origin.x;
                y = ev->origin.y;
                /* sin() * 1.5 meets the double constant dbl_5BF9B0. */
                position.y = (float)(sin((1.0f - (double)ev->stateTimer) * 1.5707964f) * 1.5 + y);
                position.z = ev->origin.z;
                if ( ev->stateTimer <= 1.0f )
                {
                    math_SetScaleMatrix_568670(&ev->missileInst->part0.matrix, 0.1f, 0.1f, 0.1f);
                    math_RotateMatrixX_5686B0(&ev->missileInst->part0.matrix, 90.0f);
                    math_TranslateMatrix_568580(&ev->missileInst->part0.matrix, position.x, position.y, position.z);
                    ev->missileInst->part0.links[0] = sceneView->sceneRoot;
                    if ( ev->missileInst->part0.links[0] )
                        *((void **)ev->missileInst->part0.links[0] + 1) = &ev->missileInst->part0;
                    ev->missileInst->part0.links[1] = 0;
                    sceneView->sceneRoot = (struct hal_scene_node *)&ev->missileInst->part0;
                }
                else
                {
                    worldDir.x = 0.0f;
                    worldDir.y = -1.0f;
                    worldDir.z = 0.0f;
                    cutscene_SpawnCraftFx_430956(0, CUTSCENE_CRAFTFX_FIRE_SPARKS, &ev->origin, &worldDir);
                    if ( (rand() & 1) == 0 )
                        snd_PlayOneShot3D_58A6E3(0, &position, &velocity, 24.0f, 0.2f, 0, 12, 0x78u, 0);
                    ev->stateTimer = 0;
                    ev->param1 = 2;
                }
LABEL_2:
                ++slotIndex;
                break;
            case CUTSCENE_FXEVT_PERIODIC_EMIT:
                ev->stateTimer = ev->stateTimer + dt;
                if ( ev->stateTimer > 0.30000001f )
                {
                    src48.origin.x = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->scale.x) + ev->origin.x);
                    src48.origin.y = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->scale.y) + ev->origin.y);
                    src48.origin.z = (float)(((double)(rand() & 0x7F) - 64.0f) / (64.0f / (double)ev->scale.z) + ev->origin.z);
                    src48.param1 = 0;
                    src48.lifetime = 99.0f;
                    src48.stateTimer = 0;
                    src48.type = CUTSCENE_FXEVT_MISSILE;
                    cutscene_QueueFxEvent_42FF4B(&src48);
                    ev->stateTimer = 0;
                }
                goto LABEL_2;
            default:
                goto LABEL_2;
        }
    }
}

void cutscene_BuildFireColorPalettes_430780(void)
{
    char j;
    char i;
    uint8_t v2;
    uint8_t v3;
    uint8_t v4;
    uint8_t v5;

    for ( i = 0; i < 3; ++i )
    {
        cutscene_FireColors_646800[i] = gsys_Malloc_5846F0(0x80u, 256);
        if ( !cutscene_FireColors_646800[i] )
            _assert(FIRE_COLORS_I_5EE4E8, CUTSCENE_C_5EE4B4, 3647);
        for ( j = 0; j < 32; ++j )
        {
            v4 = 0;
            v2 = 0;
            v3 = 0;
            v5 = (uint8_t)-1;
            if ( (j & 1) != 0 )
            {
                if ( i )
                {
                    if ( i == 1 )
                    {
                        v2 = -1 - 7 * j;
                    }
                    else if ( i == 2 )
                    {
                        v3 = -1 - 7 * j;
                        v2 = v3 / 3;
                    }
                }
                else
                {
                    v5 = -1 - 7 * j;
                    v4 = v5;
                    v2 = v5;
                    v3 = v5;
                }
            }
            else if ( i )
            {
                if ( i == 1 )
                {
                    v5 = 0;
                    v4 = 0;
                    v2 = 0;
                    v3 = 0;
                }
                else if ( i == 2 )
                {
                    v5 = (uint8_t)-56;
                    v4 = (uint8_t)-56;
                    v2 = 80;
                    v3 = 80;
                }
            }
            else
            {
                v5 = 0;
                v4 = 0;
                v2 = 0;
                v3 = 0;
            }
            cutscene_FireColors_646800[i][j].r = v3;
            cutscene_FireColors_646800[i][j].g = v2;
            cutscene_FireColors_646800[i][j].b = v4;
            cutscene_FireColors_646800[i][j].a = v5;
        }
    }
}

void __cdecl cutscene_SpawnCraftFx_430956(uint8_t craftSlot, uint8_t fxType, math_vec3 *worldPos, math_vec3 *worldDir)
{
    uint16_t targetId;
    uint16_t emitterId;
    math_matrix4x3 baseXform;
    struct particle_emitter_init initData;

    if ( worldPos && worldDir )
    {
        baseXform.m[0] = worldPos->x;
        baseXform.m[1] = worldPos->y;
        baseXform.m[2] = worldPos->z;
        baseXform.m[3] = worldDir->x;
        baseXform.m[4] = worldDir->y;
        baseXform.m[5] = worldDir->z;
        baseXform.m[6] = 0.0f;
        baseXform.m[7] = 1.0f;
        memset(&baseXform.m[8], 0, 16);
    }
    else
    {
        if ( !cutscene_Objects_647630[craftSlot].instance )
            _assert(CUT_OBJS_ID_INSTANCE_NEQ_NULL_5EE52C, CUTSCENE_C_5EE4F8, 3702);
        math_BuildPoseFromMatrix4x3_46F44C((math_pose *)&baseXform, &cutscene_Objects_647630[craftSlot].transform);
    }
    particle_SetupForSpawn_474B52(&initData, (math_pose *)&baseXform, 0);
    switch ( fxType )
    {
        case CUTSCENE_CRAFTFX_SMOKE_TRAIL:
            initData.spriteFrameArray = particle_MaterialList_704CC4 + 12;
            initData.spriteFrameCount = 2;
            initData.colorPaletteArray = particle_ColorPalette_704CC8;
            initData.colorAnimFrameCount = 16;
            initData.baseSize = 12;
            initData.endSize = 85;
            initData.reserved58 = 1.0f;
            initData.flags |= 8u;
            initData.axisXSpreadDeg = 15;
            initData.axisSideSpreadDeg = 15;
            initData.spawnDiscRadius = 0.0099999998f;
            initData.drag = 0.94999999f;
            initData.spawnRate = 20.0f;
            initData.spawnRateDecay = initData.spawnRate / 8.0f;
            initData.baseVel.x = -baseXform.m[3];
            initData.baseVel.y = -baseXform.m[4];
            initData.baseVel.z = -baseXform.m[5];
            initData.baseVel.y = initData.baseVel.y - 0.1f;
            goto LABEL_15;
        case CUTSCENE_CRAFTFX_SMOKE_TRAIL_FAST:
            initData.spriteFrameArray = particle_MaterialList_704CC4 + 12;
            initData.spriteFrameCount = 2;
            initData.colorPaletteArray = particle_ColorPalette_704CC8;
            initData.colorAnimFrameCount = 16;
            initData.baseSize = 12;
            initData.endSize = 85;
            initData.reserved58 = 1.0f;
            initData.flags |= 8u;
            initData.axisXSpreadDeg = 15;
            initData.axisSideSpreadDeg = 15;
            initData.spawnDiscRadius = 0.0099999998f;
            initData.drag = 0.94999999f;
            initData.spawnRate = 20.0f;
            initData.spawnRateDecay = initData.spawnRate / 8.0f;
            initData.baseVel.x = -baseXform.m[3];
            initData.baseVel.y = -baseXform.m[4];
            initData.baseVel.z = -baseXform.m[5];
            initData.baseVel.y = (float)(initData.baseVel.y - 0.2);   /* double dbl_5BFA40 */
            initData.baseVel.x = initData.baseVel.x * 3.5f;
            initData.baseVel.y = initData.baseVel.y * 3.5f;
            initData.baseVel.z = initData.baseVel.z * 3.5f;
            goto LABEL_15;
        case CUTSCENE_CRAFTFX_EXPLO_TRAIL:
            initData.spriteFrameArray = explosions_Explo2Mats_704120;
            initData.spriteFrameCount = 11;
            initData.spriteFrameRate = 7680;
            initData.colorPaletteArray = &particle_ColorPalette_704CC8[16];
            initData.colorAnimFrameCount = 16;
            initData.flags |= 0x18u;
            initData.baseSize = 64;
            initData.endSize = 85;
            initData.reserved58 = 1.0f;
            initData.axisXSpreadDeg = 0;
            initData.axisSideSpreadDeg = 0;
            initData.spawnDiscRadius = 0.0f;
            initData.drag = 0.80000001f;
            initData.halObjectFlags |= 0x9000000u;
            initData.spawnRate = 8.0f;
            initData.particleLifetime = 1.0f;
            initData.particleCountdown = 100;
            initData.baseVel.x = -baseXform.m[3];
            initData.baseVel.y = -baseXform.m[4];
            initData.baseVel.z = -baseXform.m[5];
            initData.baseVel.x = initData.baseVel.x * 1.75f;
            initData.baseVel.y = initData.baseVel.y * 1.75f;
            initData.baseVel.z = initData.baseVel.z * 1.75f;
            goto LABEL_15;
        case CUTSCENE_CRAFTFX_EXPLO_TRAIL_PLAIN:
            initData.spriteFrameArray = explosions_Explo2Mats_704120;
            initData.spriteFrameCount = 20;
            initData.spriteFrameRate = 0;
            initData.colorPaletteArray = 0;
            initData.colorAnimFrameCount = 0;
            initData.flags |= 8u;
            initData.baseSize = 64;
            initData.endSize = 85;
            initData.reserved58 = 1.0f;
            initData.axisXSpreadDeg = 0;
            initData.axisSideSpreadDeg = 0;
            initData.spawnDiscRadius = 0.0f;
            initData.drag = 0.80000001f;
            initData.halObjectFlags |= 0x9000000u;
            initData.spawnRate = 8.0f;
            initData.particleLifetime = 1.0f;
            initData.particleCountdown = 100;
            initData.baseVel.x = -baseXform.m[3];
            initData.baseVel.y = -baseXform.m[4];
            initData.baseVel.z = -baseXform.m[5];
            initData.baseVel.y = (float)(initData.baseVel.y - 0.2);   /* double dbl_5BFA40 */
            initData.baseVel.x = initData.baseVel.x * 1.5f;
            initData.baseVel.y = initData.baseVel.y * 1.5f;
            initData.baseVel.z = initData.baseVel.z * 1.5f;
            goto LABEL_15;
        case CUTSCENE_CRAFTFX_EXPLO_TRAIL_HUGE:
            initData.spriteFrameArray = explosions_Explo2Mats_704120;
            initData.spriteFrameCount = 11;
            initData.spriteFrameRate = 7680;
            initData.colorPaletteArray = &particle_ColorPalette_704CC8[16];
            initData.colorAnimFrameCount = 16;
            initData.flags |= 0x18u;
            initData.baseSize = 704;
            initData.endSize = 2816;
            initData.reserved58 = 1.0f;
            initData.axisXSpreadDeg = 0;
            initData.axisSideSpreadDeg = 0;
            initData.spawnDiscRadius = 0.0f;
            initData.drag = 0.80000001f;
            initData.halObjectFlags |= 0x9000000u;
            initData.spawnRate = 8.0f;
            initData.particleLifetime = 1.0f;
            initData.particleCountdown = 100;
            initData.baseVel.x = -baseXform.m[3];
            initData.baseVel.y = -baseXform.m[4];
            initData.baseVel.z = -baseXform.m[5];
            initData.baseVel.x = initData.baseVel.x * 1.75f;
            initData.baseVel.y = initData.baseVel.y * 1.75f;
            initData.baseVel.z = initData.baseVel.z * 1.75f;
            goto LABEL_15;
        case CUTSCENE_CRAFTFX_EXPLO_TRAIL_LARGE:
            initData.spriteFrameArray = explosions_Explo2Mats_704120;
            initData.spriteFrameCount = 11;
            initData.spriteFrameRate = 7680;
            initData.colorPaletteArray = &particle_ColorPalette_704CC8[16];
            initData.colorAnimFrameCount = 16;
            initData.flags |= 0x18u;
            initData.baseSize = 560;
            initData.endSize = 2240;
            initData.reserved58 = 1.0f;
            initData.axisXSpreadDeg = 0;
            initData.axisSideSpreadDeg = 0;
            initData.spawnDiscRadius = 0.0f;
            initData.drag = 0.80000001f;
            initData.halObjectFlags |= 0x9000000u;
            initData.spawnRate = 5.0f;
            initData.particleLifetime = 1.0f;
            initData.particleCountdown = 150;
            initData.baseVel.x = -baseXform.m[3];
            initData.baseVel.y = -baseXform.m[4];
            initData.baseVel.z = -baseXform.m[5];
            initData.baseVel.x = initData.baseVel.x * 2.25f;
            initData.baseVel.y = initData.baseVel.y * 2.25f;
            initData.baseVel.z = initData.baseVel.z * 2.25f;
            goto LABEL_15;
        case CUTSCENE_CRAFTFX_FIRE_SPARKS:
            initData.spriteFrameArray = particle_MaterialList_704CC4 + 16;
            initData.spriteFrameCount = 1;
            initData.spriteFrameRate = 0;
            initData.colorPaletteArray = cutscene_FireColors_646800[rand() % 3];
            initData.colorAnimFrameCount = 32;
            initData.flags |= 8u;
            initData.baseSize = 30;
            initData.endSize = 1;
            initData.reserved58 = 1.0f;
            initData.drag = 0.0f;
            initData.halObjectFlags |= 0x9000000u;
            initData.spawnRate = 80.0f;
            initData.particleLifetime = 3.0f;
            initData.particleCountdown = 30;
            initData.baseVel.x = 0.0f;
            initData.baseVel.y = -0.25f;
            initData.baseVel.z = 0.0f;
            initData.axisX.x = 1.2f;
            memset(&initData.axisX.y, 0, 16);
            initData.axisSide.z = 1.2f;
            initData.axisXSpreadDeg = 28;
            initData.axisSideSpreadDeg = 28;
            initData.spawnDiscRadius = 0.02f;
            cutscene_FireParticleAction_6474C0.accel.x = 0.0f;
            cutscene_FireParticleAction_6474C0.accel.y = 0.25f;
            cutscene_FireParticleAction_6474C0.accel.z = 0.0f;
            cutscene_FireParticleAction_6474C0.isLocal = 0;
            emitterId = particle_SpawnEmitter_473344(&initData);
            particle_BindAction_47337B(emitterId, &cutscene_FireParticleAction_6474C0);
            return;
        default:
LABEL_15:
            if ( worldPos )
            {
                particle_SpawnEmitter_473344(&initData);
            }
            else
            {
                if ( cutscene_Objects_647630[craftSlot].fxEmitterMsgId != 0xFFFF )
                    cutscene_KillCraftFxEmitter_431201(craftSlot);
                targetId = particle_SpawnEmitter_473344(&initData);
                cutscene_Objects_647630[craftSlot].fxEmitterMsgId = message_Subscribe_46E8D2(0xFFFFu, targetId);
            }
            return;
    }
}

void __cdecl cutscene_TickEmitterPositions_43110F(struct cutscene_data *data)
{
    uint16_t emitterId;
    unsigned int i;
    uint16_t msgId;
    math_vec3 src;
    math_vec3 dst;

    for ( i = 0; i < data->objectCount; ++i )
    {
        msgId = cutscene_Objects_647630[i].fxEmitterMsgId;
        if ( msgId != 0xFFFF )
        {
            emitterId = message_GetSubscriptionTarget_46EACF(msgId);
            if ( emitterId == 0xFFFF )
            {
                message_ReleaseSubscription_46E945(msgId);
                cutscene_Objects_647630[i].fxEmitterMsgId = (uint16_t)-1;
            }
            else
            {
                src.x = 0.0f;
                src.y = -0.1f;
                src.z = -0.40000001f;
                math_TransformPoint_568950(&cutscene_Objects_647630[i].transform, &src, &dst);
                particle_SetEmitterPos_4734B1(emitterId, &dst);
            }
        }
    }
}

void __cdecl cutscene_KillCraftFxEmitter_431201(uint8_t craftSlot)
{
    uint16_t emitterId;
    uint16_t msgId;

    msgId = cutscene_Objects_647630[craftSlot].fxEmitterMsgId;
    if ( msgId != 0xFFFF )
    {
        emitterId = message_GetSubscriptionTarget_46EACF(cutscene_Objects_647630[craftSlot].fxEmitterMsgId);
        if ( emitterId != 0xFFFF )
            particle_KillEmitter_473369(emitterId);
        message_ReleaseSubscription_46E945(msgId);
        cutscene_Objects_647630[craftSlot].fxEmitterMsgId = (uint16_t)-1;
    }
}

float __cdecl cutscene_TickLecLogoBackdrops_43154A(unsigned int frame)
{
    struct layer *f5Layer;
    struct layer *BackdropLayer_43266F;
    struct layer *v3;
    double v4;
    unsigned int v5;
    float t;
    float v8;
    float v9;
    float v10;

    f5Layer = cutscene_GetBackdropLayer_43266F(cutscene_Factor5Backdrop_646710);
    f5Layer->xScale = (float)((double)cutscene_BaseXResolution_647750 * 0.34f / 240.0f);
    f5Layer->yScale = (float)((double)cutscene_BaseYResolution_6475C4 * 0.47999999f / 240.0f);
    f5Layer->left = -256.0f * f5Layer->xScale;
    f5Layer->top = (float)(-48.0f * (double)f5Layer->yScale + 5.0f);
    f5Layer->properties |= 0x2400001u;
    layers_SetVisible_43A922(cutscene_pool_647644, f5Layer, frame > 0x3E3);
    BackdropLayer_43266F = cutscene_GetBackdropLayer_43266F(cutscene_F5Backdrop_64682C);
    BackdropLayer_43266F->xScale = (float)((double)cutscene_BaseXResolution_647750 * 0.38f / 240.0f);
    BackdropLayer_43266F->yScale = (float)((double)cutscene_BaseYResolution_6475C4 * 0.47f / 240.0f);
    BackdropLayer_43266F->left = -96.0f * BackdropLayer_43266F->xScale;
    BackdropLayer_43266F->top = -128.0f * BackdropLayer_43266F->yScale;
    BackdropLayer_43266F->properties |= 0x2400001u;
    layers_SetVisible_43A922(cutscene_pool_647644, BackdropLayer_43266F, frame > 0x3E3);
    v3 = cutscene_GetBackdropLayer_43266F(cutscene_NinPcBackdrop_646714);
    v3->xScale = (float)((double)cutscene_BaseXResolution_647750 * 0.47600001f / 240.0f);
    v3->yScale = (float)((double)cutscene_BaseYResolution_6475C4 * 0.57800001f / 240.0f);
    v3->left = -192.0f * v3->xScale;
    v3->top = -64.0f * v3->yScale;
    v3->properties |= 0x2400000u;
    layers_SetVisible_43A922(cutscene_pool_647644, v3, frame < 0x5F);
    if ( frame >= 0x2E9 && frame <= 0x307 )
    {
        v8 = (float)(((double)frame - 745.0f) / 30.0f);
        t = 1.0f - v8;
        v4 = (double)math_SmoothStep_43D9C4(t) * 255.0f;
        v9 = (float)v4;
        world_ClearColor_703F88.r = (uint8_t)((int32_t)(v4));
        world_ClearColor_703F88.g = (uint8_t)((int32_t)(v9));
        world_ClearColor_703F88.b = (uint8_t)((int32_t)(v9));
    }
    if ( frame > 0x12C && frame < 0x140 )
        world_SetLODDistancePair_4D8A8C(19.75f, 19.75f);
    cutscene_RenderFreezeFrames_6474B8 = 0;
    v10 = 1.0f;
    if ( frame < 0x50 )
        v10 = 2.0f;
    if ( frame >= 0x6E && frame <= 0x78 )
        v10 = (float)(((double)frame - 110.0f) / 10.0f + 1.0f);
    if ( frame > 0x78 && frame < 0x302 )
        v10 = 2.0f;
    if ( (game_Options_704240 & 1) == 0 )
    {
        if ( frame < 0x30C || frame > 0x3E3 )
        {
            viewport_StateFlags_70512C &= 0xFFFFFFEE;
            render_StateFlags_704FE8 |= 0x11u;
        }
        else
        {
            viewport_StateFlags_70512C |= 0x11u;
            v5 = render_StateFlags_704FE8;
            LOBYTE(v5) = render_StateFlags_704FE8 & 0xEE;
            render_StateFlags_704FE8 = v5;
        }
    }
    return v10;
}

void __cdecl cutscene_TickCorelliaMedalCutscene_4318A5(unsigned int frame)
{
    int v1;
    float v2;
    math_vec3 referencePos;
    struct layer *layer;
    float v5;

    layer = cutscene_GetBackdropLayer_43266F(cutscene_Backdrop_6475CC);
    layer->xScale = (float)((double)cutscene_BaseXResolution_647750 * 0.80000001f / 240.0f);
    layer->yScale = (float)((double)cutscene_BaseYResolution_6475C4 * 1.0f / 240.0f);
    layer->left = (float)(-64.0f * (double)layer->xScale + 4.0f);
    layer->top = (float)(-64.0f * (double)layer->yScale + 5.0f);
    layer->properties |= 0x2400003u;
    /* Quirk: only the low byte is masked (and al, 24h at 0x43194A), so the
     * limit is 0xFFFFFF24 + 420 = 200 with a medal tier and 420 without. */
    v1 = -(cutscene_DifficultyTier_647620 != 0);
    LOBYTE(v1) = v1 & 0x24;
    layers_SetVisible_43A922(cutscene_pool_647644, layer, frame < (unsigned int)(v1 + 420));
    layer->color.r = (uint8_t)-1;
    layer->color.g = (uint8_t)-1;
    layer->color.b = (uint8_t)-1;
    cutscene_tintColor_647758.r = (uint8_t)-1;
    cutscene_tintColor_647758.g = (uint8_t)-1;
    cutscene_tintColor_647758.b = (uint8_t)-1;
    /* The two fade ramps use the double constants dbl_5BFA98 / 5BFAA0 /
     * 5BF9D8 / 5BFAA8. */
    v5 = 1.0f;
    cutscene_EndMedalScale_64761C = 1.34f;
    if ( frame >= 0xAA && frame <= 0xC8 )
        v5 = (float)(1.0 - ((double)frame - 170.0) / 30.0);
    if ( frame >= 0x186 && frame <= 0x1A4 )
        v5 = (float)(((double)frame - 390.0) / 30.0);
    cutscene_tintColor_647758.a = (uint8_t)((int32_t)((1.0f - (double)v5) * 255.0f));
    if ( cutscene_DifficultyTier_647620 )
        v2 = v5 * 255.0f;
    else
        v2 = 255.0f;
    layer->color.a = (uint8_t)((int32_t)(v2));
    if ( cutscene_DifficultyTier_647620 )
    {
        if ( frame >= 0xAA && frame <= 0xC8 || frame >= 0x186 && frame <= 0x1A4 )
        {
            cutscene_tintColor_647758.r = (uint8_t)((int32_t)((double)cutscene_DifficultyTints_5ECD18[cutscene_DifficultyTier_647620 - 1].r * 255.0f / 1.7f));
            cutscene_tintColor_647758.g = (uint8_t)((int32_t)((double)cutscene_DifficultyTints_5ECD18[cutscene_DifficultyTier_647620 - 1].g * 255.0f / 1.7f));
            cutscene_tintColor_647758.b = (uint8_t)((int32_t)((double)cutscene_DifficultyTints_5ECD18[cutscene_DifficultyTier_647620 - 1].b * 255.0f / 1.7f));
            object_RetintInstance_470E81(cutscene_Objects_647630[27].simpleInstance, &cutscene_tintColor_647758);
        }
        if ( frame >= 171 && frame <= 419 )
        {
            /* The trig results meet double constants (dbl_5BFAB8 / 5BFAC8). */
            referencePos.x = (float)(cos((double)cutscene_PlaybackTime_647634 * 30.0f * 1.1f * 3.1415927f / 180.0f) * 50.0);
            referencePos.y = (float)(sin((double)cutscene_PlaybackTime_647634 * 30.0f * 1.2f * 3.1415927f / 180.0f) * 50.0);
            referencePos.z = (float)(sin((double)cutscene_PlaybackTime_647634 * 30.0f * 1.3f * 3.1415927f / 180.0f) * 10.0);
            cutscene_BuildReflectionUVs_431CBB(
                (struct hob_meshdef0 *)&cutscene_Objects_647630[27].simpleInstance->extra0,
                &cutscene_Objects_647630[27].transform,
                &referencePos,
                0.89999998f);
        }
    }
    cutscene_DoubleSceneRoot_646820 = frame < 0x1A4;
}
