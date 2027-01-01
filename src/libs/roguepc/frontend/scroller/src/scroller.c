/**
 * @file scroller.c
 * @brief scroller.lib helpers of the mission briefing: camera / render-state
 *        setup, the 3D text-crawl geometry builder (one HAL object per row,
 *        one HOB quad face per glyph), the logo and fly-by craft scene, and
 *        the 3D briefing audio.
 *
 * The frame-loop driver scroller_BeginBriefing_43EC30 lives in
 * scroller_briefing.c.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include "internal/scroller_internal.h"

#include "rogue/menu_screen.h"

/** Value of a font for a character without a material. */
#define SCROLLER_NO_MATERIAL 0xFFFF

/** Width of the gap for a character the font lacks, at size 1: about that of a letter. */
#define SCROLLER_MISSING_GLYPH_WIDTH 0.4f

/** Number of spaces of a row that take part in its justification. */
#define SCROLLER_MAX_ROW_SPACES 16

void scroller_SetupCamera_43F809(void)
{
    scroller_camera_6480C8.lightList = 0;
    scroller_camera_6480C8.overlayPass1 = 0;
    scroller_camera_6480C8.overlayPass0 = 0;
    scroller_camera_6480C8.viewportWidth = MENU_SCREEN_WIDTH;
    scroller_camera_6480C8.viewportHeight = MENU_SCROLL_VIEW_HEIGHT;
    scroller_camera_6480C8.centerX = MENU_SCREEN_CENTER_X;
    scroller_camera_6480C8.centerY = MENU_SCROLL_VIEW_HEIGHT / 2;
    scroller_camera_6480C8.fov = 45.0f;
    scroller_camera_6480C8.nearClip = 0.1171875f;
    scroller_camera_6480C8.farClip = 78.125f;
    hal_SetDitherMode_56E9C0(0);
    hal_SetFogColor_56EA30(0, 0, 0);
    hal_SetFogEnabled_56EA60(1u);
    scroller_layersPool_647D24 = layers_CreatePool_43A5B0(8u);
    scroller_backdropFadePool_647D20 = layers_CreatePool_43A5B0(8u);
    fonts_LoadDefinition_432E5A(scroller_layersPool_647D24, 3u, 1u, 0x10u);
    scroller_level_648034 = (struct l3d_LevelData *)l3d_LoadLevelData_4CAB56(FRONTEND_STARWARS_PATH_5F1660);
    if (!scroller_level_648034)
    {
        _assert(SCROLLER_LEVEL_NEQ_NULL_5F16A8, SCROLLER_C_5F1674, 478);
    }
}

void scroller_FreeResources_43F8EF(void)
{
    gsys_free_584960(scroller_level_648034);
    fonts_ResetDefinition_433C1B(3u);
    gsys_free_584960(scroller_backdropFadePool_647D20);
    gsys_free_584960(scroller_layersPool_647D24);
}

math_matrix4x3 *__cdecl scroller_SetTextPerspective_43F921(float cameraY)
{
    math_SetScaleMatrix_568670(&scroller_cameraMatrix_647D28, 0.625f, 0.625f, 1.0f);
    math_TranslateMatrix_568580(&scroller_cameraMatrix_647D28, 0.0f, cameraY, 0.0f);
    math_InvertMatrix4x3_568400(&scroller_camera_6480C8.matrix, &scroller_cameraMatrix_647D28);
    return &scroller_cameraMatrix_647D28;
}

float __cdecl scroller_BuildTextRows_43F965(uint8_t crawlIdx, struct hal_scene_node *sceneNode)
{
    int lastGlyphVert;
    math_vec3 *rowVerts;
    double gapCalc;
    uint16_t materialSel;
    float gapTmp;
    struct scroller_trow *trow;
    float glyphH;
    uint16_t letterCount;
    float glyphW;
    math_vec3 verts[512];
    uint8_t spaceVert[SCROLLER_MAX_ROW_SPACES];
    float gap;
    uint16_t k;
    float rowY;
    uint8_t ch;
    uint16_t i;
    int rowLetterStart;
    uint8_t centered;
    char *text;
    int letterIdx;
    uint16_t alphaMatId;
    uint8_t spaceCount;
    uint16_t solidMatId;
    int vertIdx;
    uint8_t *cursor;
    float penX;
    uint8_t *wrapAt;
    uint8_t *rowStart;
    float rowWidth;

    text = text_GetString_48CD2A(scroller_briefingTextKeys_5F1498[crawlIdx]);
    /* Letter slots: every byte except LF and '*' (spaces, '{' and '}' included). */
    letterCount = 0;
    for (i = 0; i < strlen(text); ++i)
    {
        if (text[i] != '\n' && text[i] != '*')
        {
            ++letterCount;
        }
    }
    scroller_lettersTable_648038 = (struct scroller_letter *)gsys_Malloc_5846F0(56 * letterCount, 0);
    if (!scroller_lettersTable_648038)
    {
        _assert(LETTERS_5F16F4, SCROLLER_C_5F16C0, 568);
    }
    cursor = (uint8_t *)text;
    rowY = 0.0f;
    wrapAt = 0;
    letterIdx = 0;
    memset(sceneNode, 0, 0x4Cu);
    do
    {
        trow = (struct scroller_trow *)gsys_Malloc_5846F0(0x48u, 0);
        if (!trow)
        {
            _assert(TROW_5F1730, SCROLLER_C_5F16FC, 581);
        }
        while (1)
        {
            /* Row (re)start: an overflowing row is rebuilt here in the same trow. */
            trow->Verts = 0;
            memset(trow, 0, 0x44u);
            trow->base.flags = 393225;
            penX = 0.0f;
            spaceCount = 0;
            vertIdx = 0;
            centered = 0;
            glyphW = 1.0f;
            glyphH = 1.0f;
            rowStart = cursor;
            rowLetterStart = letterIdx;
            while (1)
            {
                ch = *cursor++;
                if (ch == '\n' || !ch || wrapAt == cursor || (penX > 7.6999998f && ch == ' '))
                {
                    break;
                }
                switch (ch)
                {
                    case ' ':
                        /* Guard: further spaces keep their width and take no part in the justification. */
                        if (spaceCount < SCROLLER_MAX_ROW_SPACES)
                        {
                            /* Justification point: vertex count before the next word, stored as a byte. */
                            spaceVert[spaceCount++] = (uint8_t)vertIdx;
                        }

                        penX = penX + 0.28f;
                        break;
                    case '*':
                        centered = 1;
                        break;
                    case '{':
                        glyphW = 1.2f;
                        glyphH = 1.8f;
                        penX = 1.2f / 2.0f - 0.5f;
                        break;
                    case '}':
                        glyphW = 0.86956525f;
                        glyphH = 0.76923078f;
                        penX = 0.86956525f / 2.0f - 0.5f;
                        break;
                    default:
                        alphaMatId = fonts_GetAlphaMatId_435FE9(3u, ch);
                        solidMatId = fonts_GetSolidMatId_435F43(3u, ch);
                        materialSel = alphaMatId == SCROLLER_NO_MATERIAL ? solidMatId : alphaMatId;

                        /* Guard: a character the font lacks leaves a gap. The original draws it with a material
                         * outside the material table. */
                        if (materialSel == SCROLLER_NO_MATERIAL)
                        {
                            penX += SCROLLER_MISSING_GLYPH_WIDTH * glyphW;
                            break;
                        }

                        scroller_BuildTextQuad_440135(&scroller_lettersTable_648038[letterIdx], materialSel, penX, rowY,
                                                      glyphW, glyphH, &verts[vertIdx], (int16_t)vertIdx,
                                                      &scroller_starWarsLogoColor_5F1520);
                        vertIdx += 4;
                        if ((unsigned int)vertIdx >= 0x200)
                        {
                            _assert(VERT_INDEX_LT_SCROLLER_NUM_TEMP_VERTS_5F17AC, SCROLLER_C_5F1778, 687);
                        }
                        scroller_AppendListAtOffset32_440346(trow, &scroller_lettersTable_648038[letterIdx]);
                        penX = (float)((double)fonts_GetCharWidth_4360DC(3u, ch) / 64.0 * glyphW + penX);
                        ++letterIdx;
                        break;
                }
            }
            wrapAt = 0;
            if (vertIdx)
            {
                trow->base.vertexBuffer = gsys_Malloc_5846F0(12 * vertIdx, 0);
                trow->Verts = (math_vec3 *)trow->base.vertexBuffer;
                if (!trow->Verts)
                {
                    _assert(TROW_VERTS_5F176C, SCROLLER_C_5F1738, 608);
                }
                memcpy(trow->Verts, verts, 12 * vertIdx);
            }
            trow->base.vertexCount = vertIdx;
            /* hal_ClearCacheRef_56E960 nulls +0x2C (hal_object.cacheFlags). */
            hal_ClearCacheRef_56E960(&trow->base);
            if (!vertIdx)
            {
                break;
            }
            lastGlyphVert = vertIdx - 4;
            rowVerts = trow->Verts;
            /* Right edge: left edge of the last glyph + width of char 0. The
             * byte holding the character for this lookup is zeroed at the head
             * of every loop iteration, so it is always 0. */
            rowWidth = (float)((double)fonts_GetCharWidth_4360DC(3u, 0) / 64.0 * glyphW + rowVerts[lastGlyphVert].x);
            if (centered)
            {
                gap = (8.6999998f - rowWidth) / 2.0f;
                for (i = 0; (unsigned int)i < (unsigned int)vertIdx; ++i)
                {
                    trow->Verts[i].x = trow->Verts[i].x + gap;
                }
                for (i = 0; (unsigned int)i < (unsigned int)vertIdx; ++i)
                {
                    trow->Verts[i].x = trow->Verts[i].x - 4.3499999f;
                }
                break;
            }
            if (spaceCount)
            {
                gapCalc = ((double)8.6999998f - rowWidth) / (double)spaceCount;
            }
            else
            {
                gapCalc = ((double)8.6999998f - rowWidth) / 2.0;
            }
            gapTmp = (float)gapCalc;
            memcpy(&gap, &gapTmp, sizeof(gap)); /* integer-mov copy */

            /* Where the row can end: after its last space, or rowStart when it has none. */
            for (wrapAt = cursor - 1; wrapAt > rowStart && wrapAt[-1] != ' '; --wrapAt)
            {
            }

            /* Guard: a word wider than a row stays whole and sticks out. The original looks for a space in front of
             * the row and builds the row without end. */
            if (gapTmp >= -0.1f || wrapAt == rowStart)
            {
                wrapAt = 0;

                if (ch != '\n' && ch)
                {
                    /* Full justification: the text after the k-th space moves by k * gap. */
                    for (i = 0; i < (int)spaceCount; ++i)
                    {
                        for (k = spaceVert[i]; (unsigned int)k < (unsigned int)vertIdx; ++k)
                        {
                            trow->Verts[k].x = trow->Verts[k].x + gap;
                        }
                    }
                }
                for (i = 0; (unsigned int)i < (unsigned int)vertIdx; ++i)
                {
                    trow->Verts[i].x = trow->Verts[i].x - 4.3499999f;
                }
                break;
            }
            /* Row overflows (gap < -0.1 or NaN): rebuild it, ending at the last space. */
            gsys_free_584960(trow->Verts);
            cursor = rowStart;
            letterIdx = rowLetterStart;
        }
        scroller_AppendListAtOffset16_44038E(sceneNode, trow);
        rowY = rowY + 1.2f;
    } while (ch);
    sceneNode->field_14 = 0;
    math_SetIdentity_568550(&sceneNode->localTransform);

    return rowY;
}

void __cdecl scroller_BuildTextQuad_440135(struct scroller_letter *letter, uint16_t materialId, float cx, float cy,
                                           float w, float h, math_vec3 *vbuf, int16_t baseIdx,
                                           struct hal_color_rgba *color)
{
    unsigned int faceFlags;
    int vertOut;
    int row;
    int col;

    letter->prev = 0;
    letter->next = 0;
    letter->faceData = &letter->face;
    letter->faceCount = 1;
    letter->face.flags = 12;
    letter->face.layoutWord = 168595461; /* 0x0A0C9005 */
    /* dword store at +0x18: reserved08 (low word) + materialIdx (high word) */
    letter->face.reserved08 = 0;
    letter->face.materialIdx = 0;
    faceFlags = letter->face.flags;
    faceFlags = (faceFlags & ~0xFFu) | (uint8_t)(faceFlags | 0x82);
    letter->face.flags = faceFlags;
    /* dword store materialId << 16 */
    letter->face.reserved08 = 0;
    letter->face.materialIdx = materialId;
    letter->vertIdx[0] = baseIdx;
    letter->vertIdx[1] = (int16_t)(baseIdx + 1);
    letter->vertIdx[2] = (int16_t)(baseIdx + 3);
    letter->vertIdx[3] = (int16_t)(baseIdx + 2);
    letter->uv[3][0] = 0;
    letter->uv[1][1] = 0;
    letter->uv[0][1] = 0;
    letter->uv[0][0] = 0;
    letter->uv[3][1] = 4032;
    letter->uv[2][1] = 4032;
    letter->uv[2][0] = 4032;
    letter->uv[1][0] = 4032;
    letter->color = *color;
    vertOut = 0;
    for (row = 0; row < 2; ++row)
    {
        for (col = 0; col < 2; ++col)
        {
            vbuf[vertOut].x = (float)(((double)col + -0.5) * w + cx);
            vbuf[vertOut].y = (float)(((double)row + -0.5) * h + cy);
            vbuf[vertOut++].z = 0.0f;
        }
    }
}

void __cdecl scroller_UncacheObjectChain_4402CB(struct hal_scene_node *node)
{
    struct hal_object *object;

    for (object = node->renderList; object; object = object->next)
    {
        hal_UncacheObject_56E970(object);
    }
}

void __cdecl scroller_FreeObjectChain_4402F4(struct hal_scene_node *sceneNode)
{
    struct scroller_trow *trow;
    struct scroller_trow *next;

    next = (struct scroller_trow *)sceneNode->renderList;
    while (next)
    {
        trow = next;
        next = (struct scroller_trow *)next->base.next;
        if (trow->Verts)
        {
            gsys_free_584960(trow->Verts);
        }
        gsys_free_584960(trow);
    }
    gsys_free_584960(scroller_lettersTable_648038);
}

void __cdecl scroller_AppendListAtOffset32_440346(struct scroller_trow *trow, struct scroller_letter *letter)
{
    struct scroller_letter *i;

    if (trow->base.meshGroupList)
    {
        for (i = (struct scroller_letter *)trow->base.meshGroupList; i->next; i = i->next)
            ;
        i->next = letter;
        letter->prev = i;
    }
    else
    {
        trow->base.meshGroupList = letter;
    }
}

void __cdecl scroller_AppendListAtOffset16_44038E(struct hal_scene_node *sceneNode, struct scroller_trow *trow)
{
    struct hal_object *i;

    if (sceneNode->renderList)
    {
        for (i = sceneNode->renderList; i->next; i = i->next)
            ;
        i->next = &trow->base;
        trow->base.prev = i;
    }
    else
    {
        sceneNode->renderList = &trow->base;
    }
}

void __cdecl scroller_InitAudio_4403D6(uint8_t crawlIdx)
{
    void *data;
    math_vec3 zeroVel;
    math_vec3 *srcPos;
    math_vec3 up;
    uint8_t i;
    math_vec3 pos;
    math_vec3 heading;
    math_vec3 *textXform;

    textXform = 0;
    memset(&zeroVel, 0, sizeof(zeroVel));
    audio_SetInstrument_45D488(2u);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 2);
    snd_SendCommand_5933DA(0x7Fu, 0x32u, 0xFEu);
    snd_SendCommand_5933DA(0x78u, 0x32u, 0xFDu);
    scroller_audioConfig_648008.cfg00_word = 160;
    scroller_audioConfig_648008.cfg1A_byte = 1;
    scroller_audioConfig_648008.cfg02_word = 160;
    scroller_audioConfig_648008.cfg12_byte = 120;
    scroller_audioConfig_648008.cfg1B_byte = 50;
    scroller_audioConfig_648008.cfg1C_byte = 1;
    scroller_audioConfig_648008.cfg1E_word = 1310;
    scroller_audioConfig_648008.cfg20_word = 3932;
    scroller_audioConfig_648008.cfg22_word = 6553;
    scroller_audioConfig_648008.cfg24_word = 2048;
    snd_Cleanup_593B8D(&scroller_audioConfig_648008);
    data = audio_GetSongData_45D6C0(2);
    scroller_audioConfig_648008.pageHandle = snd_StartSongPageLocked_597258(2u, 2u, data, 0);
    for (i = 0; i < (int)scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        srcPos = &scroller_flyObjs_647DC8[i].posCurrent;
        /* Camera matrix viewed as 4 rows of vec3 (rows 0..2 basis, row 3
         * translation); only the last pass's value is used after the loop. */
        textXform = (math_vec3 *)scroller_SetTextPerspective_43F921(0.0f);
        if (!scroller_ActiveCraftAssets_5F14A0[crawlIdx][i])
        {
            break;
        }
        switch (*scroller_ActiveCraftAssets_5F14A0[crawlIdx][i])
        {
            case 'a':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 10.0f, 0.30000001f,
                                         15, 15, 0, 0);
                scroller_flyObjs_647DC8[i].volume = 120;
                break;
            case 'f':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 12.0f, 0.60000002f,
                                         15, 46, 0x78u, 0);
                scroller_flyObjs_647DC8[i].volume = 120;
                break;
            case 'k':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 10.0f, 0.69999999f,
                                         15, 111, 0x5Au, 0);
                scroller_flyObjs_647DC8[i].volume = 110;
                break;
            case 's':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 10.0f, 0.0f, 15, 19,
                                         0x78u, 0);
                scroller_flyObjs_647DC8[i].volume = 90;
                break;
            case 't':
                /* TIE Interceptor: the only looping engine source (loopFlags 1). */
                snd_StartLoopSource3D_58AD55(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 21.0f,
                                             0.60000002f, 15, 7, 1u, 0x7Fu, 0x28u);
                scroller_flyObjs_647DC8[i].volume = 127;
                break;
            case 'v':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 10.0f, 0.30000001f,
                                         15, 18, 0x78u, 0);
                scroller_flyObjs_647DC8[i].volume = 100;
                break;
            case 'x':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 10.0f, 0.5f, 15, 14,
                                         0, 0);
                scroller_flyObjs_647DC8[i].volume = 120;
                break;
            case 'y':
                snd_PlayOneShot3D_58A6E3(&scroller_flyObjs_647DC8[i].snd3dSource, srcPos, &zeroVel, 10.0f, 0.30000001f,
                                         15, 17, 0x78u, 0);
                scroller_flyObjs_647DC8[i].volume = 100;
                break;
            default:
                continue;
        }
    }
    pos = textXform[3];
    heading.x = textXform->z;
    heading.y = textXform[1].z;
    heading.z = textXform[2].z;
    up.x = -textXform->y;
    up.y = -textXform[1].y;
    up.z = -textXform[2].y;
    snd_AddListener_58B021(&scroller_sndListener_648040, &pos, &heading, &heading, &up, 2.0f, 2.0f, 50.0f, 0, 0x7Fu);
}

void __cdecl scroller_UpdateAudio_44089D(float deltaTime, float textY, uint8_t crawlIdx)
{
    math_vec3 *p_posCurrent;
    math_vec3 *p_posPrevious;
    uint8_t vol;
    float fade;
    math_vec3 srcVel;
    math_vec3 up;
    uint16_t i;
    math_vec3 pos;
    math_vec3 heading;
    math_vec3 vel;
    math_vec3 *textXform;

    /* test ah,40h: textY == 0 OR NaN restarts the fade */
    if (textY == 0.0f || textY != textY)
    {
        fade = 0.0f;
    }
    else
    {
        fade = deltaTime / 5.0f + scroller_audioFadeIn_648124;
    }
    scroller_audioFadeIn_648124 = fade;
    /* test ah,1: clamp only when fade >= 1.0 (NaN not clamped) */
    if (fade >= 1.0f)
    {
        scroller_audioFadeIn_648124 = 1.0f;
    }
    textXform = (math_vec3 *)scroller_SetTextPerspective_43F921(textY);
    pos = textXform[3];
    /* test ah,41h: zero velocity when deltaTime <= 0 OR NaN */
    if (!(deltaTime > 0.0f))
    {
        memset(&vel, 0, sizeof(vel));
    }
    else
    {
        vel.x = (pos.x - scroller_prevListenerPos_647DB8.x) / deltaTime;
        vel.y = (pos.y - scroller_prevListenerPos_647DB8.y) / deltaTime;
        vel.z = (pos.z - scroller_prevListenerPos_647DB8.z) / deltaTime;
    }
    scroller_prevListenerPos_647DB8 = pos;
    heading.x = textXform->z;
    heading.y = textXform[1].z;
    heading.z = textXform[2].z;
    up.x = -textXform->y;
    up.y = -textXform[1].y;
    up.z = -textXform[2].y;
    snd_UpdateListener_58AEB7(&scroller_sndListener_648040, &pos, &vel, &heading, &up, 0x7Fu);
    for (i = 0; i < (int)scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        /* Per-frame displacement, not divided by deltaTime. */
        srcVel.x = scroller_flyObjs_647DC8[i].posCurrent.x - scroller_flyObjs_647DC8[i].posPrevious.x;
        srcVel.y = scroller_flyObjs_647DC8[i].posCurrent.y - scroller_flyObjs_647DC8[i].posPrevious.y;
        srcVel.z = scroller_flyObjs_647DC8[i].posCurrent.z - scroller_flyObjs_647DC8[i].posPrevious.z;
        p_posCurrent = &scroller_flyObjs_647DC8[i].posCurrent;
        p_posPrevious = &scroller_flyObjs_647DC8[i].posPrevious;
        *p_posPrevious = *p_posCurrent; /* three integer-mov dword copies */
        vol = (uint8_t)(int32_t)((double)scroller_flyObjs_647DC8[i].volume * scroller_audioFadeIn_648124);
        snd_Update3DSource_58A620(&scroller_flyObjs_647DC8[i].snd3dSource, &scroller_flyObjs_647DC8[i].posCurrent,
                                  &srcVel, vol);
    }
}

void __cdecl scroller_TickShareSnd_440B36(void)
{
    snd_LecShareTick_593BAB();
}

void __cdecl scroller_BuildScene_440B40(uint8_t crawlIdx)
{
    char *modelKey;
    struct object_simple_instance *logoInst;
    struct l3d_object *placementRaw;
    struct object_simple_instance *flyInst;
    struct craftFx_state *fx;
    math_vec3 *p_origin;
    math_vec3 *p_routeOrigin;
    float tintRGB[3];
    math_matrix4x3 *m;
    uint16_t i;
    struct l3d_object *g;
    char routeName[64];
    struct scroller_obj *obj;
    struct l3d_routeBox *sp;

    scroller_objs_647D58[0].hobPath = STAR_WARS_5F17D4;
    i = 1;
    scroller_objs_647D58[1].hobPath = STARWARS_LOGO_5F17E0;
    if ((uint16_t)(i + 1) != 2)
    {
        _assert(I_EQ_SCROLLER_MAX_OBJ_5F1824, SCROLLER_C_5F17F0, 992);
    }
    for (i = 0; i < 2u; ++i)
    {
        modelKey = selectCraft_ExtractModelKey_441360(scroller_objs_647D58[i].hobPath);
        logoInst = object_LookupAndAllocInstance_4706D7(modelKey);
        scroller_objs_647D58[i].Inst = logoInst;
        if (!scroller_objs_647D58[i].Inst)
        {
            _assert(SCROLLER_OBJS_I_INST_NEQ_NULL_5F1870, SCROLLER_C_5F183C, 997);
        }
        if (i == 1)
        {
            tintRGB[0] = (float)((double)scroller_starWarsLogoColor_5F1520.r / 256.0);
            tintRGB[1] = (float)((double)scroller_starWarsLogoColor_5F1520.g / 256.0);
            tintRGB[2] = (float)((double)scroller_starWarsLogoColor_5F1520.b / 256.0);
            object_ApplyColorTint_4729D4(scroller_objs_647D58[i].Inst->header.modelData->sceneRoot->meshdef0, tintRGB);
        }
        /* path + 1 skips the '+' / '-' marker; the record is an l3d_object placement */
        placementRaw =
            (struct l3d_object *)l3d_HashTableLookup_4CBA60(scroller_level_648034, scroller_objs_647D58[i].hobPath + 1);
        scroller_objs_647D58[i].placement = placementRaw;
        g = scroller_objs_647D58[i].placement;
        if (!g)
        {
            _assert(G_NEQ_NULL_5F18C4, SCROLLER_C_5F1890, 1013);
        }
        /* Dword copies (no float conversion): struct assignment copies the bits. */
        scroller_objs_647D58[i].translate = g->spawnPosition;
        scroller_objs_647D58[i].rotation = g->spawnEulerXYZ;
        scroller_objs_647D58[i].scale = g->scaleXYZ;
        m = &scroller_objs_647D58[i].Inst->part0.matrix; /* Inst + 0x28 */
        obj = &scroller_objs_647D58[i];
        math_SetScaleMatrix_568670(m, obj->scale.x, obj->scale.y, obj->scale.z);
        math_RotateMatrixX_5686B0(m, obj->rotation.x);
        math_RotateMatrixY_568790(m, obj->rotation.y);
        math_RotateMatrixZ_568870(m, obj->rotation.z);
        math_TranslateMatrix_568580(m, obj->translate.x, obj->translate.y, obj->translate.z);
    }
    /* Sets mesh flag bits 0x60000 on the LOD0 tree. */
    object_SetFlags_471D89(&scroller_objs_647D58[0].Inst->header, 0, 0x60000u, 0);
    object_SetFlags_471D89(&scroller_objs_647D58[1].Inst->header, 0, 0x60000u, 0);
    /* Preload every model path registered for this crawl; stops at the first NULL. */
    for (i = 0; i < 4u && scroller_RegisteredCraftPaths_5F14E0[crawlIdx][i]; ++i)
    {
        object_LoadModel_46FA6C(scroller_RegisteredCraftPaths_5F14E0[crawlIdx][i], 0, 1, 0x10000);
    }
    for (i = 0; i < (int)scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        flyInst = object_LookupAndAllocInstance_4706D7(scroller_ActiveCraftAssets_5F14A0[crawlIdx][i]);
        scroller_flyObjs_647DC8[i].Inst = flyInst;
        scroller_flyObjs_647DC8[i].Inst->header.lodDepths = scroller_flyLodDepths_5F1528;
        /* fild i * -0.05f (0xBD4CCCCD), rounded to float once */
        scroller_flyObjs_647DC8[i].alpha = (float)((double)i * (double)-0.05f);
        fx = craftFx_AllocState_4155AD(scroller_flyObjs_647DC8[i].Inst);
        scroller_flyObjs_647DC8[i].craftFx = fx;
        if (!scroller_flyObjs_647DC8[i].craftFx)
        {
            _assert(FLY_OBJS_I_CRAFTFX_5F1904, SCROLLER_C_5F18D0, 1050);
        }
        sprintf(routeName, "route_%d", i % 3);
        /* outDims (int[3]) is written over routeSpline (12 bytes) */
        sp = l3d_QueryBoxDimensions_4CBB36(scroller_level_648034, &scroller_flyObjs_647DC8[i].routeSpline.field_0,
                                           routeName);
        if (!sp)
        {
            _assert(SP_5F1958, SCROLLER_C_5F1924, 1055);
        }
        /* Route box origin (+0x10), dword copy. */
        p_origin = &sp->origin;
        p_routeOrigin = &scroller_flyObjs_647DC8[i].routeOrigin;
        *p_routeOrigin = *p_origin;
        mathUtility_ComputeSplineOrientationNoBank_43D5F5(
            &scroller_flyObjs_647DC8[i].routeSpline, &scroller_flyObjs_647DC8[i].routeOrigin,
            &scroller_flyObjs_647DC8[i].posCurrent, &scroller_flyObjs_647DC8[i].eulerAngles, 0.0f);
        scroller_flyObjs_647DC8[i].posPrevious.x = 0.0f;
        scroller_flyObjs_647DC8[i].posPrevious.y = 0.0f;
        scroller_flyObjs_647DC8[i].posPrevious.z = 0.0f;
    }
}

void __cdecl scroller_DisposeObjects_44112F(uint8_t crawlIdx)
{
    uint8_t i;
    uint8_t j;

    for (i = 0; i < 2u; ++i)
    {
        if (scroller_objs_647D58[i].Inst)
        {
            object_DisposeInstance_4710E0(&scroller_objs_647D58[i].Inst->header);
        }
    }
    for (j = 0; j < (int)scroller_crawlFlyCount_5F149C[crawlIdx]; ++j)
    {
        object_DisposeInstance_4710E0(&scroller_flyObjs_647DC8[j].Inst->header);
    }
}

void __cdecl scroller_RegisterCraftAsset_4411CF(uint8_t crawlIdx)
{
    uint8_t idx;
    char *assetPath;
    char *hobKey;

    switch (game_PlayerCraftKind_704221)
    {
        case CRAFT_XWING:
            assetPath = (char *)PL_CRAFTS_XWING_PATH_5F195C;
            hobKey = (char *)XWING_5F196C;
            goto LABEL_11;
        case CRAFT_YWING:
            assetPath = (char *)PL_CRAFTS_YWING_PATH_5F1974;
            hobKey = (char *)YWING_5F1984;
            goto LABEL_11;
        case CRAFT_AWING:
            assetPath = (char *)PL_CRAFTS_AWING_PATH_5F198C;
            hobKey = (char *)AWING_5F199C;
            goto LABEL_11;
        case CRAFT_VWING:
            assetPath = (char *)PL_CRAFTS_VWING_PATH_5F19A4;
            hobKey = (char *)VWING_5F19B4;
            goto LABEL_11;
        case CRAFT_SNOWSPEEDER:
            assetPath = (char *)PL_CRAFTS_SNOWSPEEDER_PATH_5F19BC;
            hobKey = (char *)SNOWSPEEDER_5F19D4;
            goto LABEL_11;
        case CRAFT_FALCON:
            assetPath = (char *)PL_CRAFTS_FALCON_PATH_5F19E0;
            hobKey = (char *)FALCON_5F19F4;
            goto LABEL_11;
        case CRAFT_TIE:
            assetPath = (char *)IMP_STUFF_TIEINTER_PATH_5F19FC;
            hobKey = (char *)TIE_INTER_5F1A10;
            goto LABEL_11;
        case CRAFT_T16:
            assetPath = (char *)PL_CRAFTS_T16_PATH_5F1A1C;
            hobKey = (char *)T16_5F1A2C;
            goto LABEL_11;
        case CRAFT_KOELSCH:
            assetPath = (char *)KOELSCH_5F1A30;
            hobKey = (char *)KOELSCH_5F1A38;
        LABEL_11:
            /* Only entry [crawlIdx][0] is replaced; entries 1..3 keep the static defaults. */
            scroller_ActiveCraftAssets_5F14A0[crawlIdx][0] = hobKey;
            idx = 0;
            break;
        default:
            return;
    }
    while (idx < 4u)
    {
        if (!scroller_RegisteredCraftPaths_5F14E0[crawlIdx][idx])
        {
            /* First free entry; the table is never cleared. */
            scroller_RegisteredCraftPaths_5F14E0[crawlIdx][idx] = assetPath;
            return;
        }
        if (!strcmp(scroller_RegisteredCraftPaths_5F14E0[crawlIdx][idx], assetPath))
        {
            return;
        }
        ++idx;
    }
}
