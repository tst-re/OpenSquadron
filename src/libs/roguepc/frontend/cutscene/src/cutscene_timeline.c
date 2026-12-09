/**
 * @file cutscene_timeline.c
 * @brief cutscene.lib timeline engine: per-frame entry dispatcher, song->program
 *        lookup + instrument/song pre-warm, wing-rotator pool (init / alloc /
 *        seed / tick / apply), and the controller-category message drain.
 *
 * Faithful 1:1 port of cutscene.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/cutscene_internal.h"

char __cdecl cutscene_TickTimeline_42CA35(
        struct cutscene_data *data,
        unsigned int frame,
        char activeShot,
        float startProgressT,
        char silentPass)
{
    int voiceHandle;
    void *songData;
    float v8;
    float endAngleDegreesa;
    float endAngleDegreesb;
    float a1;
    float a1a;
    float a2;
    float a2a;
    float velocityScalarDefault;
    unsigned int songCcVolume;
    float fxLifetimeDefault;
    unsigned int voiceKeyVelocity;
    const char *name[4];
    /* `dst` is a math_pose (position +0x00, axisX/forward +0x0C,
     * axisY/up +0x18, velocity +0x24); both producers write that layout:
     *   math_BuildPoseFromMatrix4x3_46F44C  0046F455 8b 51 24 -> out+0x00
     *   object_GetAnchorTransform_471F3F       004720C5..00472118 writes
     *     out+0x00 (TransformPoint), +0x0C, +0x18 (TransformVector+Normalize)
     *     and leaves +0x24 untouched.
     *   velocity cleared: 0x0042D24E/D255/D25C c7 45 a0/a4/a8 00000000
     *                     (dst @ ebp-0x84 -> ebp-0x60 == dst+0x24)
     *   position read:    0x0042D12B fld [ebp-0x84], 0042D13D, 0042D149
     *   axisX.y = 0.5f:   0x0042D280 c7 45 8c 00 00 00 3f  == dst+0x10
     * Verified against Rogue Squadron.EXE, image base 0x400000. */
    math_pose dst;
    float velocityScalar;
    math_vec3 modelScaleVec;
    unsigned int started;
    math_vec3 outUnitDir;
    math_vec3 outScaled;
    math_vec3 upAxis;
    unsigned int i;
    int songId;
    char currentShot;
    struct hal_color_rgba colorWord;
    int program;
    float lifetime;
    struct cutscene_entry *entry;

    upAxis.x = 0.0f;
    upAxis.y = 1.0f;
    upAxis.z = 0.0f;
    colorWord.r = 0xFF;
    colorWord.g = (uint8_t)-1;
    colorWord.b = (uint8_t)-1;
    colorWord.a = 0x80;
    currentShot = activeShot;
    do
    {
        if ( cutscene_EntryCursor_64775C >= 0xC8u || data->entries[cutscene_EntryCursor_64775C].order > frame )
            break;
        entry = &data->entries[cutscene_EntryCursor_64775C];
        switch ( entry->type )
        {
            case CUTSCENE_ENTRY_PLAY_SPEECH:
                if ( !silentPass )
                {
                    if ( entry->playSpeech.volume )
                        speech_PlayConditional_48B44B(entry->playSpeech.speechId, (char)entry->playSpeech.volume, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_DUCK_MUSIC);
                    else
                        speech_PlayConditional_48B44B(entry->playSpeech.speechId, 127, 0.0f, SPEECH_FLAG_SUBTITLES_SHOW | SPEECH_FLAG_DUCK_MUSIC);
                }
                break;
            case CUTSCENE_ENTRY_PLAY_SONG:
                entry->playSong.streamSlot &= 3u;
                if ( cutscene_SongStreamHandles_646810[entry->playSong.streamSlot] == -1 )
                {
                    /* songIndex is read whole here (no 0xFFFF mask, 0x42CF15): it
                     * relies on cutscene_PreloadSongs_42D5F0 having stripped its
                     * 0x10000 / 0x20000 preload marks again. */
                    songId = cutscene_SongPrograms_5ECE10[entry->playSong.songIndex].songId;
                    program = cutscene_LookupSongProgram_42D55F(songId);
                    songData = audio_GetSongData_45D6C0(songId);
                    started = snd_StartSongPageLocked_597258((uint16_t)program, (uint16_t)songId, songData, 0);
                    if ( started != -1 )
                    {
                        cutscene_SongStreamHandles_646810[entry->playSong.streamSlot] = started;
                        if ( entry->playSong.volume )
                            snd_PageSetVolumeLocked_594EE1((uint8_t)entry->playSong.volume, (uint16_t)cutscene_ccValue_5ECD14, cutscene_SongStreamHandles_646810[entry->playSong.streamSlot], 0);
                        else
                            snd_PageSetVolumeLocked_594EE1(0x7Fu, (uint16_t)cutscene_ccValue_5ECD14, cutscene_SongStreamHandles_646810[entry->playSong.streamSlot], 0);
                        if ( entry->playSong.volume )
                            songCcVolume = entry->playSong.volume;
                        else
                            LOBYTE(songCcVolume) = 127;
                        cutscene_LastSongVolume_646830 = (uint8_t)songCcVolume;
                    }
                }
                break;
            case CUTSCENE_ENTRY_STOP_SONG:
                entry->stopSong.streamSlot &= 3u;
                if ( cutscene_SongStreamHandles_646810[entry->stopSong.streamSlot] != -1 )
                {
                    snd_PageSetVolumeLocked_594EE1(0, (uint16_t)cutscene_ccValue_5ECD14, cutscene_SongStreamHandles_646810[entry->stopSong.streamSlot], 1);
                    cutscene_SongStreamHandles_646810[entry->stopSong.streamSlot] = 0xFFFFFFFFu;
                }
                break;
            case CUTSCENE_ENTRY_PLAY_VOICE:
                if ( !silentPass )
                {
                    entry->playVoice.voiceSlot &= 3u;
                    if ( entry->playVoice.velocity )
                        voiceKeyVelocity = entry->playVoice.velocity;
                    else
                        LOBYTE(voiceKeyVelocity) = 64;
                    if ( entry->playVoice.volume )
                        voiceHandle = snd_KeyOnPageLocked_58EE59(cutscene_PageIdTable_5ECD40[entry->playVoice.pageIndex], (uint8_t)entry->playVoice.volume, (uint8_t)voiceKeyVelocity);
                    else
                        voiceHandle = snd_KeyOnPageLocked_58EE59(cutscene_PageIdTable_5ECD40[entry->playVoice.pageIndex], 127, (uint8_t)voiceKeyVelocity);
                    cutscene_VoiceHandles_647648[entry->playVoice.voiceSlot] = voiceHandle;
                }
                break;
            case CUTSCENE_ENTRY_SWITCH_SHOT:
                currentShot = (char)entry->switchShot.shotIndex;
                cutscene_RenderFreezeFrames_6474B8 = 3;
                break;
            case CUTSCENE_ENTRY_SPAWN_FX_AT_OBJ:
                if ( entry->spawnFxAtObj.lifetimeX500 )
                    fxLifetimeDefault = (float)((double)entry->spawnFxAtObj.lifetimeX500 / 500.0f);
                else
                    fxLifetimeDefault = 1.0f;
                lifetime = fxLifetimeDefault;
                switch ( entry->spawnFxAtObj.fxKind )
                {
                    case 0u:
                        explosions_SpawnFireBurstSized_4C300B(&cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, lifetime);
                        weapons_SpawnDeathLight_4C3C64(&cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position);
                        break;
                    case 1u:
                        sfxJens_SpawnIonImpact_4844CE(&cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, 0xFFFF, lifetime, 0);
                        break;
                    case 2u:
                        sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, &upAxis, &colorWord, 0.5f, lifetime, 1.5f, 0.69999999f);
                        lifetime = lifetime * 0.89999998f;
                        sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, &upAxis, &colorWord, 0.5f, lifetime, 1.5f, 1.4f);
                        lifetime = lifetime * 0.89999998f;
                        sfxImpact_SpawnShockRingWithFf_47FE00(SHOCK_RING_SMALL, &cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, &upAxis, &colorWord, 0.5f, lifetime, 1.5f, 2.0999999f);
                        break;
                    case 3u:
                        for ( i = 0; i < 8; ++i )
                        {
                            sfxImpact_BuildRandomDirVec_47F7D4(&outScaled, &outUnitDir, 1.0f, 15, 75, 45 * i);
                            sfxImpact_ScaleVecByRandomFactor_47F95D(&outUnitDir, 0.30000001f, 0.80000001f);
                            a1 = (float)(((double)(rand() & 0x7F) - 64.0f) / 256.0f + 0.69999999f);
                            v8 = (float)(((double)(rand() & 0x7F) - 64.0f) / 12.8f + 14.0f);
                            sfxImpact_SpawnDebrisChunk_47F124(&cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, &outUnitDir, v8, a1, 0.80000001f);
                        }
                        break;
                    case 4u:
                        endAngleDegreesa = lifetime / 10.0f;
                        sfxJens_SpawnWaterImpact_4830A1(&cutscene_Objects_647630[entry->spawnFxAtObj.objectIndex].position, endAngleDegreesa, lifetime, endAngleDegreesa, lifetime, 1.0f);
                        break;
                    default:
                        goto LABEL_86;
                }
                break;
            case CUTSCENE_ENTRY_OBJECT_SHOW:
                cutscene_Objects_647630[entry->objectShow.objectIndex].state = 0;
                break;
            case CUTSCENE_ENTRY_OBJECT_HIDE:
                cutscene_Objects_647630[entry->objectHide.objectIndex].state = 1;
                if ( entry->objectHide.objectIndex < data->objectCount )
                    cutscene_KillCraftFxEmitter_431201((uint8_t)entry->objectHide.objectIndex);
                break;
            case CUTSCENE_ENTRY_SPAWN_PROJECTILE:
                if ( entry->spawnProjectile.weaponType < 0xF )
                {
                    name[0] = A_5EE2A8;
                    name[1] = B_5EE2B0;
                    name[2] = A_B_5EE2B8;
                    name[3] = C_D_5EE2C0;
                    modelScaleVec.x = 1.0f;
                    modelScaleVec.y = 1.0f;
                    modelScaleVec.z = 1.0f;
                    if ( cutscene_Objects_647630[entry->spawnProjectile.objectIndex].instance )
                    {
                        if ( entry->spawnProjectile.speedX10 )
                            velocityScalarDefault = (float)((double)entry->spawnProjectile.speedX10 / 10.0f);
                        else
                            velocityScalarDefault = 2.5f;
                        velocityScalar = velocityScalarDefault;
                        if ( entry->spawnProjectile.weaponType == 13 )
                        {
                            math_BuildPoseFromMatrix4x3_46F44C(&dst, &cutscene_Objects_647630[entry->spawnProjectile.objectIndex].transform);
                            memset(&dst.velocity, 0, 12);
                            dst.position.x = dst.position.x + 0.0f;
                            dst.position.y = dst.position.y + 0.1f;
                            dst.position.z = dst.position.z + 0.0f;
                            weapons_SpawnProjectile_4C3D33(entry->spawnProjectile.weaponType, 0xFFFFu, &dst, &modelScaleVec, 1, velocityScalar, 1.0f);
                        }
                        else
                        {
                            if ( game_levelId_704264 == 19 )
                            {
                                modelScaleVec.x = modelScaleVec.x * 2.0f;
                                modelScaleVec.y = modelScaleVec.y * 2.0f;
                                modelScaleVec.z = modelScaleVec.z * 2.0f;
                            }
                            for ( i = 0; i < 8; ++i )
                            {
                                if ( cutscene_HasNamedAnchor_42ECBB(&cutscene_Objects_647630[entry->spawnProjectile.objectIndex].instance->header, name[i >> 1], i & 1)
                                  && object_GetAnchorTransform_471F3F(cutscene_Objects_647630[entry->spawnProjectile.objectIndex].instance, name[i >> 1], i & 1, &dst.position, 0, 0) )
                                {
                                    memset(&dst.velocity, 0, 12);
                                    if ( cutscene_Objects_647630[entry->spawnProjectile.objectIndex].craftTypeIndex == 11 )
                                    {
                                        dst.axisX.y = 0.5f;
                                        math_Vec3Normalize_568A80(&dst.axisX);
                                    }
                                    weapons_SpawnProjectile_4C3D33(entry->spawnProjectile.weaponType, 0xFFFFu, &dst, &modelScaleVec, 1, velocityScalar, 1.0f);
                                }
                            }
                        }
                        if ( entry->spawnProjectile.soundPage )
                            snd_KeyOnPageLocked_58EE59((int16_t)entry->spawnProjectile.soundPage, 127, 0x40u);
                    }
                }
                break;
            case CUTSCENE_ENTRY_SET_CC_VALUE:
                cutscene_ccValue_5ECD14 = entry->setCcValue.value;
                break;
            case CUTSCENE_ENTRY_FORCE_AUTOSKIP:
                cutscene_AutoSkipFlag_64762C = 1;
                break;
            case CUTSCENE_ENTRY_SCHEDULE_TRIGGER:
                if ( entry->scheduleTrigger.durationFrames )
                {
                    /* [startProgressT, a2] is the normalised (0..1) progress
                     * window the wing interpolates across; a2 = end frame /
                     * total frames. Both must stay float (see cutscene_wing_rotator). */
                    a2 = (float)((double)(entry->scheduleTrigger.durationFrames + frame) / ((double)data->durationFraction * data->tempoScale));
                    endAngleDegreesb = (float)entry->scheduleTrigger.endAngleDegrees;
                    cutscene_AllocWingRotator_42E702((int16_t)entry->scheduleTrigger.objectIndex, endAngleDegreesb, startProgressT, a2);
                }
                break;
            case CUTSCENE_ENTRY_STOP_VOICE:
                if ( cutscene_VoiceHandles_647648[entry->stopVoice.voiceSlot] != -1 )
                {
                    snd_BroadcastKeyOffLocked_58F878(cutscene_VoiceHandles_647648[entry->stopVoice.voiceSlot]);
                    cutscene_VoiceHandles_647648[entry->stopVoice.voiceSlot] = -1;
                }
                break;
            case CUTSCENE_ENTRY_SET_ANIM_RATE:
                cutscene_Objects_647630[entry->setAnimRate.objectIndex].animRate = (float)((double)entry->setAnimRate.rateX10 / 10.0f);
                break;
            case CUTSCENE_ENTRY_SND_BROADCAST:
                snd_SendCommand_5933DA((uint8_t)entry->sndBroadcast.targetValue, (uint16_t)entry->sndBroadcast.duration, 0xFDu);
                break;
            case CUTSCENE_ENTRY_SCRIPT_FX:
                cutscene_RunSpecialFx_42F171(entry);
                break;
            case CUTSCENE_ENTRY_SPAWN_CRAFT_FX:
                cutscene_SpawnCraftFx_430956((uint8_t)entry->spawnCraftFx.objectIndex, (uint8_t)entry->spawnCraftFx.kind, 0, 0);
                break;
            case CUTSCENE_ENTRY_SET_LOD_DIST:
                a2a = (float)entry->setLodDist.dist1;
                a1a = (float)entry->setLodDist.dist0;
                world_SetLODDistancePair_4D8A8C(a1a, a2a);
                break;
            case CUTSCENE_ENTRY_SET_TIME_LOCK:
                cutscene_TimeLockFlag_647628 = (uint16_t)entry->setTimeLock.value;
                break;
            case CUTSCENE_ENTRY_FLUSH_BUTTON:
                cutscene_DestroyGroupObjects_42ED6E(3);
                break;
            case CUTSCENE_ENTRY_SET_REMAP_FLAG:
                cutscene_RemapHiToDstFlag_6475C8 = (uint16_t)entry->setRemapFlag.value;
                break;
            case CUTSCENE_ENTRY_SET_YWING_HUD:
                cutscene_YWingOverlayEnabled_647754 = entry->setYwingHud.value != 0;
                break;
            default:
                break;
        }
LABEL_86:
        ++cutscene_EntryCursor_64775C;
    }
    while ( cutscene_EntryCursor_64775C != data->entryCount );
    return currentShot;
}

int __cdecl cutscene_LookupSongProgram_42D55F(int songId)
{
    uint16_t i;
    uint16_t program;

    program = (uint16_t)-1;
    for ( i = 0; i < 0x5Eu; ++i )
    {
        if ( cutscene_SongPrograms_5ECE10[i].songId == songId )
        {
            program = cutscene_SongPrograms_5ECE10[i].program;
            break;
        }
    }
    if ( program == 0xFFFF )
        _assert(GROUP_NEQ_0XFFFF_5EE2F8, CUTSCENE_C_5EE2C4, 2395);
    return program;
}

void __cdecl cutscene_PreloadSongs_42D5F0(struct cutscene_data *data)
{
    unsigned int i;
    unsigned int k;
    struct cutscene_entry *entry;
    int songId;
    int program;

    cutscene_SongPreloadCount_6465A0 = 0;
    cutscene_InstrPreloadCount_6477A4 = 0;
    for ( i = 0; i < data->entryCount; ++i )
    {
        if ( data->entries[i].type == CUTSCENE_ENTRY_PLAY_SONG )
            data->entries[i].playSong.songIndex = (uint16_t)data->entries[i].playSong.songIndex;
    }
    for ( i = 0; i < data->entryCount; ++i )
    {
        entry = &data->entries[i];
        if ( entry->type != CUTSCENE_ENTRY_PLAY_SONG )
            continue;
        if ( (entry->playSong.songIndex & 0x10000) != 0x10000 )
        {
            program = cutscene_LookupSongProgram_42D55F(cutscene_SongPrograms_5ECE10[(uint16_t)entry->playSong.songIndex].songId);
            audio_SetInstrument_45D488((uint16_t)program);
            ++cutscene_InstrPreloadCount_6477A4;
            for ( k = i + 1; k < data->entryCount; ++k )
            {
                if ( data->entries[k].type == CUTSCENE_ENTRY_PLAY_SONG
                  && cutscene_LookupSongProgram_42D55F(cutscene_SongPrograms_5ECE10[(uint16_t)data->entries[k].playSong.songIndex].songId) == program )
                {
                    data->entries[k].playSong.songIndex |= 0x10000u;
                }
            }
        }
        if ( (entry->playSong.songIndex & 0x20000) != 0x20000 )
        {
            songId = cutscene_SongPrograms_5ECE10[(uint16_t)entry->playSong.songIndex].songId;
            audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, songId);
            cutscene_PreloadedSongIds_646258[cutscene_SongPreloadCount_6465A0++] = songId;
            for ( k = i + 1; k < data->entryCount; ++k )
            {
                if ( data->entries[k].type == CUTSCENE_ENTRY_PLAY_SONG
                  && (uint16_t)data->entries[k].playSong.songIndex == (uint16_t)entry->playSong.songIndex )
                {
                    data->entries[k].playSong.songIndex |= 0x20000u;
                }
            }
        }
    }
    snd_SendCommand_5933DA(0x7Bu, 0xFAu, 0xFEu);
    snd_SendCommand_5933DA(0x7Fu, 0xFAu, 0xFDu);
    for ( i = 0; i < data->entryCount; ++i )
    {
        if ( data->entries[i].type == CUTSCENE_ENTRY_PLAY_SONG )
            data->entries[i].playSong.songIndex = (uint16_t)data->entries[i].playSong.songIndex;
    }
}

void cutscene_InitWingRotators_42E6A9(void)
{
    uint16_t i;

    for ( i = 0; i < 0x10u; ++i )
    {
        cutscene_WingRotators_6465B0[i].active = 0;
        cutscene_WingRotators_6465B0[i].startAngleDegrees = 0.0f;
    }
    cutscene_BuildInitialWingRotators_42E792();
}

void __cdecl cutscene_AllocWingRotator_42E702(int16_t objectIndex, float endAngleDegrees, float startFrame, float endFrame)
{
    uint16_t i;
    struct cutscene_wing_rotator *v5;

    for ( i = 0; i < 0x10u; ++i )
    {
        if ( !cutscene_WingRotators_6465B0[i].active )
        {
            v5 = &cutscene_WingRotators_6465B0[i];
            v5->objectIndex = objectIndex;
            v5->active = 1;
            v5->startFrame = startFrame;
            v5->endFrame = endFrame;
            v5->endAngleDegrees = endAngleDegrees - 180.0f;
            return;
        }
    }
}

void cutscene_BuildInitialWingRotators_42E792(void)
{
    uint8_t craftTypeIndex;
    struct object_part *wingPartA;
    uint16_t objectIndex;
    struct object_part *wingPartB;
    uint16_t i;
    float rotZdegrees;
    struct hob_node *outMeshdef0Ptr;
    struct hob_node *outScenePtr;

    for ( i = 0; i < cutscene_Data_6475C0->entryCount; ++i )
    {
        if ( cutscene_Data_6475C0->entries[i].type == CUTSCENE_ENTRY_SCHEDULE_TRIGGER
          && !cutscene_Data_6475C0->entries[i].order
          && !cutscene_Data_6475C0->entries[i].scheduleTrigger.durationFrames )
        {
            objectIndex = (uint16_t)cutscene_Data_6475C0->entries[i].scheduleTrigger.objectIndex;
            craftTypeIndex = cutscene_Objects_647630[objectIndex].craftTypeIndex;
            if ( craftTypeIndex == 2 || craftTypeIndex > 0xEu && craftTypeIndex <= 0x10u )
            {
                rotZdegrees = (float)cutscene_Data_6475C0->entries[i].scheduleTrigger.endAngleDegrees;
                wingPartA = object_FindPartByName_471C50(&cutscene_Objects_647630[objectIndex].instance->header, WNGROT_A_5EE360, &outMeshdef0Ptr);
                wingPartB = object_FindPartByName_471C50(&cutscene_Objects_647630[objectIndex].instance->header, WNGROT_B_5EE36C, &outScenePtr);
                cutscene_ApplyWingRotation_42EABF(wingPartA, wingPartB, outMeshdef0Ptr, outScenePtr, rotZdegrees);
            }
        }
    }
}

void __cdecl cutscene_TickWingRotators_42E915(float t)
{
    double v1;
    double v2;
    struct object_part *wingPartA;
    struct object_part *wingPartB;
    uint16_t i;
    uint16_t craftTypeIndex;
    float rotZdegrees;
    float ta;
    float tb;
    struct hob_node *outMeshdef0Ptr;
    struct cutscene_wing_rotator *v11;
    struct hob_node *outScenePtr;

    for ( i = 0; i < 0x10u; ++i )
    {
        if ( cutscene_WingRotators_6465B0[i].active )
        {
            v11 = &cutscene_WingRotators_6465B0[i];
            craftTypeIndex = cutscene_Objects_647630[v11->objectIndex].craftTypeIndex;
            v1 = ((double)t - v11->startFrame) / ((double)v11->endFrame - v11->startFrame);
            ta = (float)v1;
            if ( v1 <= 1.0f )
            {
                if ( ta < 0.0f )
                    ta = 0.0f;
                v2 = math_SmoothStep_43D9C4(ta);
            }
            else
            {
                v11->active = 0;
                v11->startAngleDegrees = v11->endAngleDegrees;
                v2 = math_SmoothStep_43D9C4(1.0f);
            }
            if ( craftTypeIndex == 2 || craftTypeIndex > 0xEu && craftTypeIndex <= 0x10u )
            {
                tb = (float)v2;
                rotZdegrees = (float)(((double)v11->endAngleDegrees - v11->startAngleDegrees) * tb + v11->startAngleDegrees);
                wingPartA = object_FindPartByName_471C50(&cutscene_Objects_647630[v11->objectIndex].instance->header, WNGROT_A_5EE378, &outMeshdef0Ptr);
                wingPartB = object_FindPartByName_471C50(&cutscene_Objects_647630[v11->objectIndex].instance->header, WNGROT_B_5EE384, &outScenePtr);
                cutscene_ApplyWingRotation_42EABF(wingPartA, wingPartB, outMeshdef0Ptr, outScenePtr, rotZdegrees);
            }
            else
            {
                v11->active = 0;
            }
        }
    }
}

void __cdecl cutscene_ApplyWingRotation_42EABF(
        struct object_part *wingPartA,
        struct object_part *wingPartB,
        struct hob_node *wingMeshA,
        struct hob_node *wingMeshB,
        float rotZdegrees)
{
    float v5;
    float v6;
    float dy;
    float dya;
    float dz;
    float dza;
    float degrees;
    struct hob_node *mesh;
    math_matrix4x3 *p_matrix;
    uint16_t i;

    if ( wingPartA && wingPartB )
    {
        for ( i = 0; i < 2u; ++i )
        {
            if ( i )
                p_matrix = &wingPartB->matrix;
            else
                p_matrix = &wingPartA->matrix;
            if ( i )
                mesh = wingMeshB;
            else
                mesh = wingMeshA;
            math_SetIdentity_568550(p_matrix);
            if ( (mesh->flags & 1) != 0 )
            {
                dz = -mesh->translate.z;
                dy = -mesh->translate.y;
                v5 = -mesh->translate.x;
                math_TranslateMatrix_568580(p_matrix, v5, dy, dz);
            }
            if ( (mesh->flags & 2) != 0 )
                math_ScaleMatrix_5685F0(p_matrix, mesh->scale.x, mesh->scale.y, mesh->scale.z);
            if ( (mesh->flags & 4) != 0 )
                math_RotateMatrixByQuat_5690D0(p_matrix, &mesh->quat);
            if ( i )
                degrees = -rotZdegrees;
            else
                degrees = rotZdegrees;
            math_RotateMatrixZ_568870(p_matrix, degrees);
            if ( (mesh->flags & 8) != 0 && (mesh->flags & 1) != 0 )
            {
                dza = mesh->altTranslate.z + mesh->translate.z;
                dya = mesh->altTranslate.y + mesh->translate.y;
                v6 = mesh->altTranslate.x + mesh->translate.x;
                math_TranslateMatrix_568580(p_matrix, v6, dya, dza);
            }
            else if ( (mesh->flags & 8) == 0 || (mesh->flags & 1) != 0 )
            {
                if ( (mesh->flags & 1) != 0 )
                    math_TranslateMatrix_568580(p_matrix, mesh->translate.x, mesh->translate.y, mesh->translate.z);
            }
            else
            {
                math_TranslateMatrix_568580(p_matrix, mesh->altTranslate.x, mesh->altTranslate.y, mesh->altTranslate.z);
            }
        }
    }
}

void __cdecl cutscene_DestroyGroupObjects_42ED6E(int controllerCategory)
{
    uint16_t v1;
    uint16_t iterState[4];

    while ( 1 )
    {
        v1 = message_FirstByCategory_46E464(message_GroupIds_7071A0[controllerCategory], iterState);
        if ( v1 == 0xFFFF )
            break;
        message_DestroyObject_46E051(v1);
    }
}
