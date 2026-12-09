/**
 * @file score_scorecard.c
 * @brief In-mission pause menu: input gate, per-frame tick / state
 *        machine, and options->config commit.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 */

#include "internal/score_internal.h"

#include "math/matrix.h"

BOOL __cdecl score_QueryPauseMenuInput_47C2CC(int deviceFilter, int eventKind)
{
    BOOL selectHit;         // [esp+0h] [ebp-20h]
    BOOL downHit;           // [esp+Ch] [ebp-14h]
    BOOL upHit;             // [esp+10h] [ebp-10h]
    uint32_t menuButtons = 0; // [esp+18h] [ebp-8h]
    int active;             // [esp+1Ch] [ebp-4h]

    active = 0;
    LOWORD(menuButtons) = (uint16_t)input_GetMenuButtons_43E4D2(0);
    switch ( eventKind )
    {
        case 0:
            upHit = controller_DeviceSmoothedAxes_706920[deviceFilter][0] > 0.2f;
            active = upHit | controller_IsEventActive_46833E(deviceFilter, KEYFN_UP);
            break;
        case 1:
            /* fcomp; test ah,1: true when < -0.2f OR NaN */
            downHit = !(controller_DeviceSmoothedAxes_706920[deviceFilter][0] >= -0.2f);
            active = downHit | controller_IsEventActive_46833E(deviceFilter, KEYFN_DOWN);
            break;
        case 2:
            active = !(controller_DeviceSmoothedAxes_706920[deviceFilter][1] >= -0.2f);
            break;
        case 3:
            active = controller_DeviceSmoothedAxes_706920[deviceFilter][1] > 0.2f;
            break;
        case 4:
            active = (menuButtons & 0x4000) != 0;
            break;
        case 6:
            selectHit = controller_IsEventActive_46833E(deviceFilter, KEYFN_FIRE_MAIN) || (menuButtons & 0x8000) != 0;
            active = selectHit;
            break;
        default:
            return active != 0;
    }
    return active != 0;
}

void __cdecl score_TickPauseMenu_47C45D(struct score_state *sv, float dt)
{
    unsigned int faceFlags;   // eax
    unsigned int v3;          // eax
    unsigned int v4;          // eax
    unsigned int v5;          // eax
    unsigned int v6;          // ecx
    int rowOrdinal;           // edx
    int64_t nextCueA;         // rax
    int64_t nextCueB;         // rax
    unsigned int v10;         // eax
    unsigned int v11;         // eax
    double volumeExact;       // st7
    double stepExact;         // st7
    double loweredExact;      // st7
    double raisedExact;       // st7
    unsigned int v16;         // ecx
    unsigned int v17;         // edx
    float volumeTmp;          // [esp+4h] [ebp-54h]
    float curVolume;          // [esp+Ch] [ebp-4Ch]
    struct score_pause_menu_row *gotoTbl3;  // [esp+14h] [ebp-44h]
    struct score_pause_menu_row *gotoTbl2;  // [esp+18h] [ebp-40h]
    struct score_pause_menu_row *gotoTbl1;  // [esp+1Ch] [ebp-3Ch]
    struct score_pause_menu_row *gotoTable; // [esp+20h] [ebp-38h]
    float skipDelay;          // [esp+24h] [ebp-34h]
    float cueDelay;           // [esp+28h] [ebp-30h]
    struct score_pause_menu_row *pageTbl3;  // [esp+2Ch] [ebp-2Ch]
    struct score_pause_menu_row *pageTbl2;  // [esp+30h] [ebp-28h]
    struct score_pause_menu_row *pageTbl1;  // [esp+34h] [ebp-24h]
    struct score_pause_menu_row *pageTable; // [esp+38h] [ebp-20h]
    float volumeStep;         // [esp+3Ch] [ebp-1Ch]
    int volumeChanged;        // [esp+40h] [ebp-18h]
    float newVolume;          // [esp+44h] [ebp-14h]
    int i;                    // [esp+48h] [ebp-10h]
    int j;                    // [esp+48h] [ebp-10h]
    int k;                    // [esp+48h] [ebp-10h]
    int m;                    // [esp+48h] [ebp-10h]
    int selectableCount;      // [esp+4Ch] [ebp-Ch]
    struct score_pause_menu_row *selRow; // [esp+54h] [ebp-4h]

    if ( !sv->pauseMenuState )
    {
        if ( mission_PauseFlag_704D28 != 5 )
            return;
        sv->pauseMenuState = 1;
        sv->pauseMenuFade = 0.0f;
        sv->pauseMenuPhase = 0.0f;
        sv->menuCursorRow = 0;
        sv->menuPage = 0;
        sv->menuInputLatch = 1;
        sv->saveSettingsDelay = 0;
        sv->cursorBlinkPhaseA = 0.0f;
        sv->cursorBlinkPhaseB = 0.0f;
        sv->navRepeatTimer = 0.0f;
        sv->menuSettleTimer = 0.0f;
        /* one quad model built in place: scene node (renderList -> the HAL
           object, transform = identity + (0,0,1)), HAL object (flags
           0x2560000, 4 vertices, mesh group -> the face chain, vertex
           buffer -> pauseQuadVerts), face chain (1 face) */
        sv->pauseQuadNode.firstChild = 0;
        sv->pauseQuadNode.field_08 = 0;
        sv->pauseQuadNode.prev_scene_node = 0;
        sv->pauseQuadNode.nextSibling = 0;
        sv->pauseQuadNode.renderList = &sv->pauseQuadObject;
        sv->pauseQuadNode.field_14 = 0;
        math_SetIdentityWithTranslation_5685B0(&sv->pauseQuadNode.localTransform, 0.0f, 0.0f, 1.0f);
        sv->pauseQuadObject.prev = 0;
        sv->pauseQuadObject.next = 0;
        sv->pauseQuadObject.indirectObject = 0;
        sv->pauseQuadObject.flags = 39190528;
        sv->pauseQuadObject.distance = 0.0f;
        sv->pauseQuadObject.lightList = 0;
        sv->pauseQuadObject.vertexCount = 4;
        sv->pauseQuadObject.normalCount = 0;
        sv->pauseQuadObject.meshGroupList = &sv->pauseQuadFaceChain;
        sv->pauseQuadObject.vertexBuffer = sv->pauseQuadVerts;
        sv->pauseQuadObject.normalBuffer = 0;
        /* clears hal_object.cacheFlags (+0x2C) */
        hal_ClearCacheRef_56E960(&sv->pauseQuadObject);
        sv->pauseQuadFaceChain.prev = 0;
        sv->pauseQuadFaceChain.next = 0;
        sv->pauseQuadFaceChain.faceData = &sv->pauseQuadFace.header;
        sv->pauseQuadFaceChain.faceCount = 1;
        /* face flags 8|2 (quad), layoutWord 0x060C5140 (vertex indices at
           dword 3, face size 6 dwords), material 0; vertex indices 3,2,1,0 */
        sv->pauseQuadFace.header.flags = 8;
        sv->pauseQuadFace.header.layoutWord = 101470528;
        sv->pauseQuadFace.header.reserved08 = 0;
        sv->pauseQuadFace.header.materialIdx = 0;
        faceFlags = sv->pauseQuadFace.header.flags;
        LOBYTE(faceFlags) = (uint8_t)(faceFlags | 2);
        sv->pauseQuadFace.header.flags = faceFlags;
        sv->pauseQuadFace.vertexIdx[0] = 3;
        sv->pauseQuadFace.vertexIdx[1] = 2;
        sv->pauseQuadFace.vertexIdx[2] = 1;
        sv->pauseQuadFace.vertexIdx[3] = 0;
        sv->pauseQuadFace.color.r = 0;
        sv->pauseQuadFace.color.g = 0;
        sv->pauseQuadFace.color.b = 0;
        sv->pauseQuadFace.color.a = 0;
        /* (-256,-256,0) (256,-256,0) (256,256,0) (-256,256,0) */
        sv->pauseQuadVerts[3].x = -256;
        sv->pauseQuadVerts[1].y = -256;
        sv->pauseQuadVerts[0].y = -256;
        sv->pauseQuadVerts[0].x = -256;
        sv->pauseQuadVerts[3].y = 256;
        sv->pauseQuadVerts[2].y = 256;
        sv->pauseQuadVerts[2].x = 256;
        sv->pauseQuadVerts[1].x = 256;
        sv->pauseQuadVerts[3].z = 0;
        sv->pauseQuadVerts[2].z = 0;
        sv->pauseQuadVerts[1].z = 0;
        sv->pauseQuadVerts[0].z = 0;
        /* song pages 24/23 (menu SFX pages) -> program 10 while the menu is open */
        snd_SetSongPageProgram_58EEBC(24, 0xAu);
        snd_SetSongPageProgram_58EEBC(23, 0xAu);
        snd_SendCommand_5933DA(0x7Fu, 0, 0xAu);
        sv->goalCueTimer = 8.0f;
        sv->goalCueIdx = 0;
        for ( i = 0; i < 3; ++i )
        {
            sv->savedDeviceActiveState[i] = controller_DeviceActiveState_706C68[i];
            controller_DeviceActiveState_706C68[i] = 0;
        }
        if ( (game_Options_704240 & 1) != 0 )
        {
            viewport_StateFlags_70512C |= 0xCu;
            /* literal OR with 0xFFFFFFF3; the close path ORs 0xC back */
            render_StateFlags_704FE8 |= 0xFFFFFFF3;
        }
        else
        {
            v3 = viewport_StateFlags_70512C;
            LOBYTE(v3) = viewport_StateFlags_70512C & 0xEA | 4;
            viewport_StateFlags_70512C = v3;
            render_StateFlags_704FE8 = render_StateFlags_704FE8 & 0xFFFFFFEA | 0x11;
        }
    }
    sv->pauseMenuPhase = (float)(dt / 4.0 * (double)3.1415927f + sv->pauseMenuPhase);
    switch ( sv->pauseMenuState )
    {
        case 1u:
            sv->pauseMenuFade = (float)(dt / 1.0 + sv->pauseMenuFade);
            if ( sv->pauseMenuFade >= 1.0f )
            {
                sv->pauseMenuState = 3;
                sv->pauseMenuFade = 1.0f;
            }
            break;
        case 2u:
            sv->pauseMenuFade = (float)(sv->pauseMenuFade - dt / 1.0);
            /* closes when fade <= 0 OR NaN */
            if ( !(sv->pauseMenuFade > 0.0f) )
            {
                sv->pauseMenuState = 0;
                mission_ModeFlags_704D38 |= 0x20u;
                snd_SetSongPageProgram_58EEBC(24, 0xFEu);
                snd_SetSongPageProgram_58EEBC(23, 0xFEu);
                for ( j = 0; j < 3; ++j )
                    controller_DeviceActiveState_706C68[j] = sv->savedDeviceActiveState[j];
                if ( (game_Options_704240 & 1) != 0 )
                {
                    viewport_StateFlags_70512C &= 0xFFFFFFF3;
                    v5 = render_StateFlags_704FE8;
                    LOBYTE(v5) = (uint8_t)(render_StateFlags_704FE8 | 0xC);
                    render_StateFlags_704FE8 = v5;
                }
                else
                {
                    v4 = viewport_StateFlags_70512C;
                    LOBYTE(v4) = viewport_StateFlags_70512C & 0xEA;
                    viewport_StateFlags_70512C = v4;
                    render_StateFlags_704FE8 |= 0x15u;
                }
                score_SyncOptionsToConfig_4DA4D6();
            }
            /* fade < 0.5 OR NaN: clears l3d bit 0x100 again if
               gameLoop_EnterPause_46B1A4 recorded it as clear */
            if ( gameLoop_PauseSetsBit100_704D2C && (l3d_VisibilityFlags_704D24 & 0x100) != 0 && !(sv->pauseMenuFade >= 0.5f) )
            {
                v6 = l3d_VisibilityFlags_704D24;
                BYTE1(v6) = BYTE1(l3d_VisibilityFlags_704D24) & 0xFE;
                l3d_VisibilityFlags_704D24 = v6;
            }
            break;
        case 3u:
            if ( sv->menuPage )
            {
                if ( sv->menuPage == 1 )
                {
                    pageTbl1 = score_PauseMenuGameSettings_5FA330;
                }
                else
                {
                    if ( sv->menuPage == 2 )
                    {
                        pageTbl2 = score_PauseMenuSoundSettings_5FA388;
                    }
                    else
                    {
                        if ( sv->menuPage == 3 )
                            pageTbl3 = score_PauseMenuAbortLevel_5FA430;
                        else
                            pageTbl3 = score_PauseMenuAbortGame_5FA478;
                        pageTbl2 = pageTbl3;
                    }
                    pageTbl1 = pageTbl2;
                }
                pageTable = pageTbl1;
            }
            else
            {
                pageTable = score_PauseMenuRoot_5FA2C0;
            }
            selRow = pageTable;
            /* settings are saved 3 menu frames after the last change, only
               while on the root page */
            if ( !sv->menuPage )
            {
                if ( sv->saveSettingsDelay )
                {
                    if ( !--sv->saveSettingsDelay )
                        game_SaveSettings_43BAA8();
                }
            }
            /* selRow = the menuCursorRow-th selectable row (stays at row 0
               when out of range); selectableCount = selectable rows */
            selectableCount = 0;
            for ( k = 0; pageTable[k].flags != 0xFFFF; ++k )
            {
                if ( (pageTable[k].flags & 1) != 0 )
                {
                    rowOrdinal = selectableCount++;
                    if ( rowOrdinal == sv->menuCursorRow )
                        selRow = &pageTable[k];
                }
            }
            /* mission-goal narration on the root page while no speech plays
               and game_Options bit 3 is clear; goalCueIdx cycles 0..3, cue =
               score_LevelSpeechCueTable_5FA268[level][i] + 704 (0xFF = none;
               goals already done are skipped) */
            if ( (game_Options_704240 & 8) == 0 && !sv->menuPage && speech_GetCurrentSample_48BB10(NULL) < 0 )
            {
                sv->goalCueTimer = sv->goalCueTimer - dt;
                if ( sv->goalCueTimer > 0.0f )
                {
                    sv->goalCueSpeakingIdx = 0xFF;
                }
                else if ( score_LevelSpeechCueTable_5FA268[game_levelId_704264][sv->goalCueIdx] == 255
                       || ((1 << sv->goalCueIdx) & mission_PrimaryFlagBits_704946) != 0
                       || ((1 << sv->goalCueIdx) & mission_SecondaryFlagBits_704945) != 0 )
                {
                    nextCueB = sv->goalCueIdx + 1;
                    sv->goalCueIdx = (BYTE4(nextCueB) ^ ((BYTE4(nextCueB) ^ nextCueB) - BYTE4(nextCueB)) & 3) - BYTE4(nextCueB);
                    if ( sv->goalCueIdx )
                        skipDelay = 0.1f;
                    else
                        skipDelay = 1000.0f;
                    sv->goalCueTimer = skipDelay;
                    sv->goalCueSpeakingIdx = 0xFF;
                }
                else
                {
                    speech_PlayConditionalNext_48B5C5(
                        score_LevelSpeechCueTable_5FA268[game_levelId_704264][sv->goalCueIdx] + 704,
                        115,
                        0.0f,
                        SPEECH_FLAG_PLAY_WHILE_PAUSED);
                    sv->goalCueSpeakingIdx = sv->goalCueIdx;
                    nextCueA = sv->goalCueIdx + 1;
                    sv->goalCueIdx = (BYTE4(nextCueA) ^ ((BYTE4(nextCueA) ^ nextCueA) - BYTE4(nextCueA)) & 3) - BYTE4(nextCueA);
                    if ( sv->goalCueIdx )
                        cueDelay = 0.5f;
                    else
                        cueDelay = 1000.0f;
                    sv->goalCueTimer = cueDelay;
                }
            }
            sv->cursorBlinkPhaseA = (float)(dt * 1.0 + sv->cursorBlinkPhaseA);
            sv->cursorBlinkPhaseB = (float)(dt * 0.75 + sv->cursorBlinkPhaseB);
            sv->navRepeatTimer = sv->navRepeatTimer - dt;
            sv->menuSettleTimer = sv->menuSettleTimer - dt;
            if ( camera_PausedExceptBlend_704FED )
            {
                /* the menu ignores input and only forces the view flags */
                v10 = viewport_StateFlags_70512C;
                LOBYTE(v10) = viewport_StateFlags_70512C & 0xE2;
                viewport_StateFlags_70512C = v10;
                render_StateFlags_704FE8 |= 0x1Du;
                if ( camera_FreeLookEnableB_7064A0 )
                {
                    v11 = l3d_VisibilityFlags_704D24;
                    LOBYTE(v11) = l3d_VisibilityFlags_704D24 & 0xFE;
                    l3d_VisibilityFlags_704D24 = v11;
                }
                else
                {
                    l3d_VisibilityFlags_704D24 |= 1u;
                }
            }
            else
            {
                /* BACK (input 4) on a sub-page: return to the root page */
                if ( score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 4) && sv->menuPage && !sv->menuInputLatch )
                {
                    sv->menuInputLatch = 1;
                    sv->menuPage = 0;
                    sv->menuCursorRow = 0;
                    selectableCount = 1;
                    sv->goalCueTimer = 8.0f;
                    sv->goalCueIdx = 0;
                }
                else if ( score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 6) || score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 5) )
                {
                    /* SELECT, edge-triggered by menuInputLatch. Row flag
                       dispatch: 0x20 goto page <param>; 0x80 abort level;
                       0x10000 abort game; 0x4 / 0x8 / 0x2 toggle option bit
                       <param>; 0x40 CONTINUE (fade out) */
                    if ( !sv->menuInputLatch )
                    {
                        sv->menuInputLatch = 1;
                        if ( (selRow->flags & 0x20) != 0 )
                        {
                            if ( selRow->param )
                            {
                                if ( selRow->param == 1 )
                                {
                                    gotoTbl1 = score_PauseMenuGameSettings_5FA330;
                                }
                                else
                                {
                                    if ( selRow->param == 2 )
                                    {
                                        gotoTbl2 = score_PauseMenuSoundSettings_5FA388;
                                    }
                                    else
                                    {
                                        if ( selRow->param == 3 )
                                            gotoTbl3 = score_PauseMenuAbortLevel_5FA430;
                                        else
                                            gotoTbl3 = score_PauseMenuAbortGame_5FA478;
                                        gotoTbl2 = gotoTbl3;
                                    }
                                    gotoTbl1 = gotoTbl2;
                                }
                                gotoTable = gotoTbl1;
                            }
                            else
                            {
                                gotoTable = score_PauseMenuRoot_5FA2C0;
                            }
                            /* cursor lands on the target page row that links
                               back (flag 0x20, param == current page) */
                            selectableCount = 0;
                            for ( m = 0; gotoTable[m].flags != 0xFFFF; ++m )
                            {
                                if ( (gotoTable[m].flags & 1) != 0 )
                                {
                                    ++selectableCount;
                                    if ( (gotoTable[m].flags & 0x20) != 0 && gotoTable[m].param == sv->menuPage )
                                        break;
                                }
                            }
                            sv->menuPage = (uint8_t)selRow->param;
                            sv->menuCursorRow = (int16_t)(selectableCount - 1);
                            sv->goalCueTimer = 8.0f;
                            sv->goalCueIdx = 0;
                        }
                        else if ( (selRow->flags & 0x80) != 0 )
                        {
                            game_MenuEntryState_704944 = 0;
                            mission_ModeFlags_704D38 |= 1u;
                            score_SyncOptionsToConfig_4DA4D6();
                        }
                        else if ( (selRow->flags & 0x10000) != 0 )
                        {
                            game_MenuEntryState_704944 = 6;
                            mission_ModeFlags_704D38 |= 1u;
                            score_SyncOptionsToConfig_4DA4D6();
                        }
                        else if ( (selRow->flags & 4) != 0 )
                        {
                            loadsave_Flags_70423C[sv->craftIdx] ^= 1 << selRow->param;
                            sv->saveSettingsDelay = 3;
                        }
                        else if ( (selRow->flags & 8) != 0 )
                        {
                            game_Options_704240 ^= 1 << selRow->param;
                            sv->saveSettingsDelay = 3;
                            if ( selRow->param == 7 )
                                game_InitAudio_43BD11();
                        }
                        else if ( (selRow->flags & 2) != 0 )
                        {
                            l3d_VisibilityFlags_704D24 ^= 1 << selRow->param;
                            sv->saveSettingsDelay = 3;
                        }
                        else if ( (selRow->flags & 0x40) != 0 )
                        {
                            sv->pauseMenuState = 2;
                        }
                        snd_KeyOnPageLocked_58EE59(24, 95, 0x40u);
                    }
                }
                else
                {
                    sv->menuInputLatch = 0;
                }
                /* volume slider row (flag 0x200): param = channel (0 music,
                   1 sfx, 2 speech), range 0..127, step = dt * 32 (at least 1) */
                if ( (selRow->flags & 0x200) != 0 )
                {
                    volumeChanged = 0;
                    if ( selRow->param )
                    {
                        if ( selRow->param == 1 )
                            volumeExact = (double)game_Volumes_704250[GAME_VOLUME_SFX];
                        else
                            volumeExact = (double)game_Volumes_704250[GAME_VOLUME_SPEECH];
                        volumeTmp = (float)volumeExact;
                        curVolume = volumeTmp;
                    }
                    else
                    {
                        curVolume = (float)game_Volumes_704250[GAME_VOLUME_MUSIC];
                    }
                    newVolume = curVolume;
                    stepExact = dt * 32.0;
                    volumeStep = (float)stepExact;
                    /* < 1 OR NaN -> 1 */
                    if ( !(stepExact >= 1.0) )
                        volumeStep = 1.0f;
                    if ( score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 2) )
                    {
                        loweredExact = curVolume - volumeStep;
                        newVolume = (float)loweredExact;
                        /* < 0 OR NaN -> 0 */
                        if ( !(loweredExact >= 0.0) )
                            newVolume = 0.0f;
                        volumeChanged = 1;
                    }
                    else if ( score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 3) )
                    {
                        raisedExact = curVolume + volumeStep;
                        newVolume = (float)raisedExact;
                        if ( raisedExact > 127.0 )
                            newVolume = 127.0f;
                        volumeChanged = 1;
                    }
                    if ( volumeChanged )
                    {
                        if ( selRow->param )
                        {
                            if ( selRow->param == 1 )
                                game_Volumes_704250[GAME_VOLUME_SFX] = (uint8_t)(int32_t)newVolume;
                            else
                                game_Volumes_704250[GAME_VOLUME_SPEECH] = (uint8_t)(int32_t)newVolume;
                        }
                        else
                        {
                            game_Volumes_704250[GAME_VOLUME_MUSIC] = (uint8_t)(int32_t)newVolume;
                        }
                        sv->saveSettingsDelay = 3;
                        game_InitAudio_43BD11();
                    }
                }
                /* UP (input 0; or LEFT on the NO row, textId 50) moves the
                   cursor up with 0.5 s auto-repeat; runs when the repeat timer
                   is <= 0 OR NaN */
                if ( score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 0)
                  || selRow->textId == 50 && score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 2) )
                {
                    if ( !(sv->navRepeatTimer > 0.0f) )
                    {
                        sv->navRepeatTimer = 0.5f;
                        sv->cursorBlinkPhaseA = 0.25f;
                        if ( --sv->menuCursorRow < 0 )
                            sv->menuCursorRow = (int16_t)(selectableCount - 1);
                        snd_KeyOnPageLocked_58EE59(23, 95, 0x40u);
                    }
                }
                /* DOWN (input 1; or RIGHT on the YES row, textId 49) */
                else if ( score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 1)
                       || selRow->textId == 49 && score_QueryPauseMenuInput_47C2CC(sv->craftIdx, 3) )
                {
                    if ( !(sv->navRepeatTimer > 0.0f) )
                    {
                        sv->navRepeatTimer = 0.5f;
                        sv->cursorBlinkPhaseA = 0.25f;
                        if ( ++sv->menuCursorRow >= selectableCount )
                            sv->menuCursorRow = 0;
                        snd_KeyOnPageLocked_58EE59(23, 95, 0x40u);
                    }
                }
                else
                {
                    sv->navRepeatTimer = 0.0f;
                }
                /* player flag bit 4 (DISPLAYS option) set -> clear l3d bit 7, else set it */
                if ( (loadsave_Flags_70423C[sv->craftIdx] & 0x10) != 0 )
                {
                    v16 = l3d_VisibilityFlags_704D24;
                    LOBYTE(v16) = l3d_VisibilityFlags_704D24 & 0x7F;
                    l3d_VisibilityFlags_704D24 = v16;
                }
                else
                {
                    v17 = l3d_VisibilityFlags_704D24;
                    LOBYTE(v17) = (uint8_t)(l3d_VisibilityFlags_704D24 | 0x80);
                    l3d_VisibilityFlags_704D24 = v17;
                }
                /* pause released elsewhere -> fade out */
                if ( mission_PauseFlag_704D28 != 5 )
                    sv->pauseMenuState = 2;
            }
            break;
    }
}

void __cdecl score_SyncOptionsToConfig_4DA4D6(void)
{
    game_ConfigData_7035E0.audio[0] = game_Volumes_704250[GAME_VOLUME_MUSIC];
    game_ConfigData_7035E0.audio[1] = game_Volumes_704250[GAME_VOLUME_SFX];
    game_ConfigData_7035E0.audio[2] = game_Volumes_704250[GAME_VOLUME_SPEECH];
    game_ConfigData_7035E0.general[0] = (loadsave_Flags_70423C[0] & 2) != 0;
    game_ConfigData_7035E0.general[1] = (loadsave_Flags_70423C[0] & 4) != 0;
    game_ConfigData_7035E0.general[2] = (loadsave_Flags_70423C[0] & 0x100) != 0;
    game_ConfigData_7035E0.general[3] = (loadsave_Flags_70423C[0] & 0x10) != 0;
    game_ConfigData_7035E0.general[4] = (game_Options_704240 & 0x10) == 0;
}
