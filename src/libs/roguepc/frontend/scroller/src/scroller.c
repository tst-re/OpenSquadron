/**
 * @file scroller.c
 * @brief Parts of the screen before a mission: camera, text crawl, logo and squadron, sound.
 *
 * The screen itself, scroller_BeginBriefing_43EC30, is in scroller_briefing.c.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#define SCROLLER_FILE "scroller.c"

#include "internal/scroller_internal.h"

#include "rogue/menu_screen.h"

/* ------------------------------------------------------------------ */
/*  Text crawl: sizes in units of a letter at size 1                   */
/* ------------------------------------------------------------------ */

/** The font of the crawl, starwars50. */
#define SCROLLER_FONT 3

/** Width in pixels of a letter in the font that is 1 wide on the screen. */
#define SCROLLER_FONT_CELL_WIDTH 64.0f

#define SCROLLER_ROW_WIDTH 8.7f
#define SCROLLER_ROW_DISTANCE 1.2f
#define SCROLLER_SPACE_WIDTH 0.28f

/** A space ends the row once the row is wider than this. */
#define SCROLLER_ROW_FULL_WIDTH 7.7f

/** How much a row may be too wide for each of its spaces before it is built again. */
#define SCROLLER_ROW_MAX_SQUEEZE 0.1f

/** Letters of the lines that start with '{' and '}'. */
#define SCROLLER_LARGE_LETTER_WIDTH 1.2f
#define SCROLLER_LARGE_LETTER_HEIGHT 1.8f
#define SCROLLER_SMALL_LETTER_WIDTH 0.86956525f  /* 1 / 1.15 */
#define SCROLLER_SMALL_LETTER_HEIGHT 0.76923078f /* 1 / 1.3 */

/** Value of a font for a character without a material. */
#define SCROLLER_NO_MATERIAL 0xFFFF

/** Width of the gap for a character the font lacks, at size 1: about that of a letter. */
#define SCROLLER_MISSING_GLYPH_WIDTH 0.4f

/** Number of spaces of a row that take part in its justification. */
#define SCROLLER_MAX_ROW_SPACES 16

#define SCROLLER_VERTS_PER_LETTER 4
#define SCROLLER_MAX_ROW_VERTS 512

/** A letter is a face with four corners, a texture and one color. */
#define SCROLLER_LETTER_FACE_FLAGS 0x8E

/** Where the indices, texture coordinates and color of a letter are in its face, and the size of the face. */
#define SCROLLER_LETTER_FACE_LAYOUT 0x0A0C9005

/** Texture coordinate of the last pixel of a letter; 4096 is the whole texture. */
#define SCROLLER_LETTER_UV_END 4032

/** A row while it is built. */
struct scroller_row_builder
{
    struct scroller_trow *trow;
    math_vec3 verts[SCROLLER_MAX_ROW_VERTS];
    int vertCount;
    int nextLetter;                             /**< Index of the next free letter in scroller_lettersTable_648038. */
    uint8_t spaceVert[SCROLLER_MAX_ROW_SPACES]; /**< Number of vertices in front of each space. */
    int spaceCount;
    bool isCentered;
    float letterWidth;
    float letterHeight;
    float penX; /**< Position of the next letter. */
    float y;
};

/* ------------------------------------------------------------------ */
/*  Sound of the squadron                                              */
/* ------------------------------------------------------------------ */

/** Flags of the sound of each craft. */
#define SCROLLER_CRAFT_SOUND_FLAGS \
    (SND_3D_SOURCE_PRIORITY | SND_3D_SOURCE_PERSISTENT | SND_3D_SOURCE_SLEEP_WHEN_SILENT | SND_3D_SOURCE_DOPPLER)

/** Priority group of the TIE interceptor. The other craft have a group for each sound. */
#define SCROLLER_TIE_SOUND_GROUP 1

/** Seconds until the sound of the squadron has its full volume. */
#define SCROLLER_SOUND_FADE_SECONDS 5.0f

/** Sound of the engines of a craft. */
struct scroller_craft_sound
{
    char craft; /**< First letter of the model name. */
    uint8_t soundId;
    float maxDistance;
    float falloffCurve;
    uint8_t volNear; /**< Volume at the start, at distance 0. */
    uint8_t volFar;  /**< Volume at the start, at maxDistance. */
    uint8_t volume;  /**< Volume during the flight. */
};

static const struct scroller_craft_sound scroller_craftSounds[] = {
    {'a', 15, 10.0f, 0.3f, 0, 0, 120},  {'f', 46, 12.0f, 0.6f, 120, 0, 120}, {'k', 111, 10.0f, 0.7f, 90, 0, 110},
    {'s', 19, 10.0f, 0.0f, 120, 0, 90}, {'t', 7, 21.0f, 0.6f, 127, 40, 127}, {'v', 18, 10.0f, 0.3f, 120, 0, 100},
    {'x', 14, 10.0f, 0.5f, 0, 0, 120},  {'y', 17, 10.0f, 0.3f, 120, 0, 100},
};

/* ------------------------------------------------------------------ */
/*  Craft of the player                                                */
/* ------------------------------------------------------------------ */

/** Model of a craft: its files and its name in them. */
struct scroller_craft_model
{
    char *path;
    char *name;
};

/** The models by game_player_craft_kind. */
static const struct scroller_craft_model scroller_craftModels[] = {
    [CRAFT_XWING] = {"pl_crafts/xwing", "xwing"},
    [CRAFT_YWING] = {"pl_crafts/ywing", "ywing"},
    [CRAFT_AWING] = {"pl_crafts/awing", "awing"},
    [CRAFT_VWING] = {"pl_crafts/vwing", "vwing"},
    [CRAFT_SNOWSPEEDER] = {"pl_crafts/snowspeeder", "snowspeeder"},
    [CRAFT_FALCON] = {"pl_crafts/falcon", "falcon"},
    [CRAFT_TIE] = {"imp_stuff/tieinter", "tie_inter"},
    [CRAFT_T16] = {"pl_crafts/t16", "t16"},
    [CRAFT_KOELSCH] = {"koelsch", "koelsch"},
};

/* ------------------------------------------------------------------ */
/*  Camera and resources                                               */
/* ------------------------------------------------------------------ */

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
    hal_SetFogEnabled_56EA60(1);

    scroller_layersPool_647D24 = layers_CreatePool_43A5B0(8);
    scroller_backdropFadePool_647D20 = layers_CreatePool_43A5B0(8);
    fonts_LoadDefinition_432E5A(scroller_layersPool_647D24, SCROLLER_FONT, 1, 16);

    scroller_level_648034 = (struct l3d_LevelData *)l3d_LoadLevelData_4CAB56("frontend/starwars");
    SCROLLER_ASSERT(scroller_level_648034 != NULL);
}

void scroller_FreeResources_43F8EF(void)
{
    gsys_free_584960(scroller_level_648034);
    fonts_ResetDefinition_433C1B(SCROLLER_FONT);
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

/* ------------------------------------------------------------------ */
/*  Text crawl                                                         */
/* ------------------------------------------------------------------ */

/* Makes the table of the letters: one for each character that can become a letter, and some more. */
static void scroller_AllocateLetters(const char *text)
{
    uint16_t count = 0;

    for (; *text != '\0'; ++text)
    {
        if (*text != '\n' && *text != '*')
        {
            ++count;
        }
    }

    scroller_lettersTable_648038 =
        (struct scroller_letter *)gsys_Malloc_5846F0(sizeof(struct scroller_letter) * count, 0);
    SCROLLER_ASSERT(scroller_lettersTable_648038 != NULL);
}

static void scroller_StartRow(struct scroller_row_builder *row, int firstLetter)
{
    memset(row->trow, 0, sizeof(*row->trow));
    row->trow->base.flags = SCROLLER_ROW_OBJECT_FLAGS;
    row->vertCount = 0;
    row->nextLetter = firstLetter;
    row->spaceCount = 0;
    row->isCentered = false;
    row->letterWidth = 1.0f;
    row->letterHeight = 1.0f;
    row->penX = 0.0f;
}

/* The next letter goes back to the start of the row: its left edge is where that of a letter at size 1 is. */
static void scroller_SetLetterSize(struct scroller_row_builder *row, float width, float height)
{
    row->letterWidth = width;
    row->letterHeight = height;
    row->penX = width / 2.0f - 0.5f;
}

static uint16_t scroller_GetLetterMaterial(uint8_t character)
{
    uint16_t material = fonts_GetAlphaMatId_435FE9(SCROLLER_FONT, character);

    return material == SCROLLER_NO_MATERIAL ? fonts_GetSolidMatId_435F43(SCROLLER_FONT, character) : material;
}

static void scroller_AddLetter(struct scroller_row_builder *row, uint8_t character)
{
    uint16_t material = scroller_GetLetterMaterial(character);
    struct scroller_letter *letter = &scroller_lettersTable_648038[row->nextLetter];

    /* Guard: a character the font lacks leaves a gap. The original draws it with a material outside the material
     * table. */
    if (material == SCROLLER_NO_MATERIAL)
    {
        row->penX += SCROLLER_MISSING_GLYPH_WIDTH * row->letterWidth;
        return;
    }

    scroller_BuildTextQuad_440135(letter, material, row->penX, row->y, row->letterWidth, row->letterHeight,
                                  &row->verts[row->vertCount], (int16_t)row->vertCount,
                                  &scroller_starWarsLogoColor_5F1520);
    row->vertCount += SCROLLER_VERTS_PER_LETTER;
    SCROLLER_ASSERT(row->vertCount < SCROLLER_MAX_ROW_VERTS);

    scroller_AppendListAtOffset32_440346(row->trow, letter);
    row->penX =
        (float)fonts_GetCharWidth_4360DC(SCROLLER_FONT, character) / SCROLLER_FONT_CELL_WIDTH * row->letterWidth +
        row->penX;
    ++row->nextLetter;
}

static void scroller_AddCharacter(struct scroller_row_builder *row, uint8_t character)
{
    switch (character)
    {
        case ' ':
            /* Guard: further spaces keep their width and take no part in the justification. */
            if (row->spaceCount < SCROLLER_MAX_ROW_SPACES)
            {
                row->spaceVert[row->spaceCount++] = (uint8_t)row->vertCount;
            }

            row->penX += SCROLLER_SPACE_WIDTH;
            break;
        case '*':
            row->isCentered = true;
            break;
        case '{':
            scroller_SetLetterSize(row, SCROLLER_LARGE_LETTER_WIDTH, SCROLLER_LARGE_LETTER_HEIGHT);
            break;
        case '}':
            scroller_SetLetterSize(row, SCROLLER_SMALL_LETTER_WIDTH, SCROLLER_SMALL_LETTER_HEIGHT);
            break;
        default:
            scroller_AddLetter(row, character);
            break;
    }
}

/* Gives the row a copy of its vertices. */
static void scroller_StoreVertices(struct scroller_row_builder *row)
{
    struct scroller_trow *trow = row->trow;

    if (row->vertCount != 0)
    {
        size_t size = sizeof(row->verts[0]) * row->vertCount;

        trow->Verts = (math_vec3 *)gsys_Malloc_5846F0((unsigned int)size, 0);
        trow->base.vertexBuffer = trow->Verts;
        SCROLLER_ASSERT(trow->Verts != NULL);
        memcpy(trow->Verts, row->verts, size);
    }

    trow->base.vertexCount = row->vertCount;
    hal_ClearCacheRef_56E960(&trow->base);
}

/* Moves the letters of the row from a vertex to its end. */
static void scroller_MoveLetters(struct scroller_row_builder *row, int firstVert, float distance)
{
    for (int i = firstVert; i < row->vertCount; ++i)
    {
        row->trow->Verts[i].x += distance;
    }
}

/* Shares the free width among the spaces: the text after the n-th space moves by n gaps. */
static void scroller_JustifyRow(struct scroller_row_builder *row, float gap)
{
    for (int i = 0; i < row->spaceCount; ++i)
    {
        scroller_MoveLetters(row, row->spaceVert[i], gap);
    }
}

/* Where the row can end: after its last space, or its start when it has none. */
static const uint8_t *scroller_FindRowEnd(const uint8_t *rowStart, const uint8_t *next)
{
    const uint8_t *rowEnd = next - 1;

    while (rowEnd > rowStart && rowEnd[-1] != ' ')
    {
        --rowEnd;
    }

    return rowEnd;
}

/* Builds one row from the text at *cursor, moves *cursor and *nextLetter behind it and returns the character that ended
 * the row: '\0' at the end of the text. */
static uint8_t scroller_BuildRow(struct scroller_trow *trow, float y, const uint8_t **cursor, int *nextLetter)
{
    struct scroller_row_builder row;
    const uint8_t *rowStart = *cursor;
    const uint8_t *rowEnd = NULL;
    const uint8_t *next;
    uint8_t character;

    row.trow = trow;
    row.y = y;

    for (;;)
    {
        float width;
        float gap;

        scroller_StartRow(&row, *nextLetter);
        next = rowStart;

        for (;;)
        {
            character = *next++;

            if (character == '\n' || character == '\0' || next == rowEnd ||
                (row.penX > SCROLLER_ROW_FULL_WIDTH && character == ' '))
            {
                break;
            }

            scroller_AddCharacter(&row, character);
        }

        scroller_StoreVertices(&row);

        if (row.vertCount == 0)
        {
            break;
        }

        /* The last letter counts up to its left edge. */
        width = trow->Verts[row.vertCount - SCROLLER_VERTS_PER_LETTER].x;

        if (row.isCentered)
        {
            scroller_MoveLetters(&row, 0, (SCROLLER_ROW_WIDTH - width) / 2.0f);
            scroller_MoveLetters(&row, 0, -SCROLLER_ROW_WIDTH / 2.0f);
            break;
        }

        gap = (SCROLLER_ROW_WIDTH - width) / (row.spaceCount != 0 ? (float)row.spaceCount : 2.0f);
        rowEnd = scroller_FindRowEnd(rowStart, next);

        /* Guard: a word wider than a row stays whole and sticks out. The original looks for a space in front of the
         * row and builds the row without end. */
        if (gap >= -SCROLLER_ROW_MAX_SQUEEZE || rowEnd == rowStart)
        {
            if (character != '\n' && character != '\0')
            {
                scroller_JustifyRow(&row, gap);
            }

            scroller_MoveLetters(&row, 0, -SCROLLER_ROW_WIDTH / 2.0f);
            break;
        }

        /* Too wide: build it again and end it at rowEnd. */
        gsys_free_584960(trow->Verts);
    }

    *cursor = next;
    *nextLetter = row.nextLetter;

    return character;
}

float __cdecl scroller_BuildTextRows_43F965(uint8_t crawlIdx, struct hal_scene_node *sceneNode)
{
    const char *text = text_GetString_48CD2A(scroller_briefingTextKeys_5F1498[crawlIdx]);
    const uint8_t *cursor = (const uint8_t *)text;
    int nextLetter = 0;
    float rowY = 0.0f;
    uint8_t lastCharacter;

    scroller_AllocateLetters(text);
    memset(sceneNode, 0, sizeof(*sceneNode));

    do
    {
        struct scroller_trow *trow = (struct scroller_trow *)gsys_Malloc_5846F0(sizeof(struct scroller_trow), 0);

        SCROLLER_ASSERT(trow != NULL);
        lastCharacter = scroller_BuildRow(trow, rowY, &cursor, &nextLetter);
        scroller_AppendListAtOffset16_44038E(sceneNode, trow);
        rowY += SCROLLER_ROW_DISTANCE;
    } while (lastCharacter != '\0');

    math_SetIdentity_568550(&sceneNode->localTransform);

    return rowY;
}

void __cdecl scroller_BuildTextQuad_440135(struct scroller_letter *letter, uint16_t materialId, float cx, float cy,
                                           float w, float h, math_vec3 *vbuf, int16_t baseIdx,
                                           struct hal_color_rgba *color)
{
    letter->prev = 0;
    letter->next = 0;
    letter->faceData = &letter->face;
    letter->faceCount = 1;
    letter->face.flags = SCROLLER_LETTER_FACE_FLAGS;
    letter->face.layoutWord = SCROLLER_LETTER_FACE_LAYOUT;
    letter->face.reserved08 = 0;
    letter->face.materialIdx = materialId;

    /* The corners around the letter; the vertices are in rows. */
    letter->vertIdx[0] = baseIdx;
    letter->vertIdx[1] = (int16_t)(baseIdx + 1);
    letter->vertIdx[2] = (int16_t)(baseIdx + 3);
    letter->vertIdx[3] = (int16_t)(baseIdx + 2);

    memset(letter->uv, 0, sizeof(letter->uv));
    letter->uv[1][0] = SCROLLER_LETTER_UV_END;
    letter->uv[2][0] = SCROLLER_LETTER_UV_END;
    letter->uv[2][1] = SCROLLER_LETTER_UV_END;
    letter->uv[3][1] = SCROLLER_LETTER_UV_END;
    letter->color = *color;

    for (int row = 0; row < 2; ++row)
    {
        for (int col = 0; col < 2; ++col)
        {
            vbuf->x = ((float)col - 0.5f) * w + cx;
            vbuf->y = ((float)row - 0.5f) * h + cy;
            vbuf->z = 0.0f;
            ++vbuf;
        }
    }
}

void __cdecl scroller_UncacheObjectChain_4402CB(struct hal_scene_node *node)
{
    for (struct hal_object *object = node->renderList; object; object = object->next)
    {
        hal_UncacheObject_56E970(object);
    }
}

void __cdecl scroller_FreeObjectChain_4402F4(struct hal_scene_node *sceneNode)
{
    struct scroller_trow *trow = (struct scroller_trow *)sceneNode->renderList;

    while (trow)
    {
        struct scroller_trow *next = (struct scroller_trow *)trow->base.next;

        if (trow->Verts)
        {
            gsys_free_584960(trow->Verts);
        }

        gsys_free_584960(trow);
        trow = next;
    }

    gsys_free_584960(scroller_lettersTable_648038);
}

void __cdecl scroller_AppendListAtOffset32_440346(struct scroller_trow *trow, struct scroller_letter *letter)
{
    struct scroller_letter *last = (struct scroller_letter *)trow->base.meshGroupList;

    if (!last)
    {
        trow->base.meshGroupList = letter;
        return;
    }

    while (last->next)
    {
        last = last->next;
    }

    last->next = letter;
    letter->prev = last;
}

void __cdecl scroller_AppendListAtOffset16_44038E(struct hal_scene_node *sceneNode, struct scroller_trow *trow)
{
    struct hal_object *last = sceneNode->renderList;

    if (!last)
    {
        sceneNode->renderList = &trow->base;
        return;
    }

    while (last->next)
    {
        last = last->next;
    }

    last->next = &trow->base;
    trow->base.prev = last;
}

/* ------------------------------------------------------------------ */
/*  Sound                                                              */
/* ------------------------------------------------------------------ */

static const struct scroller_craft_sound *scroller_FindCraftSound(char craft)
{
    for (size_t i = 0; i < SCROLLER_COUNT_OF(scroller_craftSounds); ++i)
    {
        if (scroller_craftSounds[i].craft == craft)
        {
            return &scroller_craftSounds[i];
        }
    }

    return NULL;
}

static void scroller_StartCraftSound(struct scroller_flyObj *fly, const struct scroller_craft_sound *sound)
{
    const math_vec3 velocity = {0.0f, 0.0f, 0.0f};

    if (sound->craft == 't')
    {
        snd_StartLoopSource3D_58AD55(&fly->snd3dSource, &fly->posCurrent, &velocity, sound->maxDistance,
                                     sound->falloffCurve, SCROLLER_CRAFT_SOUND_FLAGS, sound->soundId,
                                     SCROLLER_TIE_SOUND_GROUP, sound->volNear, sound->volFar);
    }
    else
    {
        snd_PlayOneShot3D_58A6E3(&fly->snd3dSource, &fly->posCurrent, &velocity, sound->maxDistance,
                                 sound->falloffCurve, SCROLLER_CRAFT_SOUND_FLAGS, sound->soundId, sound->volNear,
                                 sound->volFar);
    }

    fly->volume = sound->volume;
}

/* Position and directions of the listener: those of the camera. */
static void scroller_GetListenerPose(float cameraY, math_vec3 *position, math_vec3 *heading, math_vec3 *up)
{
    /* The matrix as four rows: three directions and the position. */
    const math_vec3 *camera = (const math_vec3 *)scroller_SetTextPerspective_43F921(cameraY);

    *position = camera[3];
    heading->x = camera[0].z;
    heading->y = camera[1].z;
    heading->z = camera[2].z;
    up->x = -camera[0].y;
    up->y = -camera[1].y;
    up->z = -camera[2].y;
}

static void scroller_StartSong(void)
{
    audio_SetInstrument_45D488(2);
    audio_LoadSong_45D4B4(game_ThreadIndex_704FF0, 2);
    snd_SendCommand_5933DA(127, 50, 0xFE);
    snd_SendCommand_5933DA(120, 50, 0xFD);

    scroller_audioConfig_648008.unk_00 = 160;
    scroller_audioConfig_648008.unk_02 = 160;
    scroller_audioConfig_648008.unk_12 = 120;
    scroller_audioConfig_648008.unk_1A = 1;
    scroller_audioConfig_648008.unk_1B = 50;
    scroller_audioConfig_648008.unk_1C = 1;
    scroller_audioConfig_648008.unk_1E = 1310;
    scroller_audioConfig_648008.unk_20 = 3932;
    scroller_audioConfig_648008.unk_22 = 6553;
    scroller_audioConfig_648008.unk_24 = 2048;
    snd_Cleanup_593B8D(&scroller_audioConfig_648008);

    scroller_audioConfig_648008.pageHandle = snd_StartSongPageLocked_597258(2, 2, audio_GetSongData_45D6C0(2), 0);
}

void __cdecl scroller_InitAudio_4403D6(uint8_t crawlIdx)
{
    math_vec3 position;
    math_vec3 heading;
    math_vec3 up;

    scroller_StartSong();

    for (int i = 0; i < scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        const char *craft = scroller_ActiveCraftAssets_5F14A0[crawlIdx][i];
        const struct scroller_craft_sound *sound;

        if (!craft)
        {
            break;
        }

        sound = scroller_FindCraftSound(craft[0]);

        if (sound)
        {
            scroller_StartCraftSound(&scroller_flyObjs_647DC8[i], sound);
        }
    }

    /* The original passes the heading as the velocity, too. */
    scroller_GetListenerPose(0.0f, &position, &heading, &up);
    snd_AddListener_58B021(&scroller_sndListener_648040, &position, &heading, &heading, &up, 2.0f, 2.0f, 50.0f, 0, 127);
}

void __cdecl scroller_UpdateAudio_44089D(float deltaTime, float cameraY, uint8_t crawlIdx)
{
    math_vec3 position;
    math_vec3 velocity = {0.0f, 0.0f, 0.0f};
    math_vec3 heading;
    math_vec3 up;

    /* The squadron is heard from the moment the camera rises. */
    scroller_audioFadeIn_648124 =
        cameraY == 0.0f ? 0.0f : deltaTime / SCROLLER_SOUND_FADE_SECONDS + scroller_audioFadeIn_648124;

    if (scroller_audioFadeIn_648124 >= 1.0f)
    {
        scroller_audioFadeIn_648124 = 1.0f;
    }

    scroller_GetListenerPose(cameraY, &position, &heading, &up);

    if (deltaTime > 0.0f)
    {
        velocity.x = (position.x - scroller_prevListenerPos_647DB8.x) / deltaTime;
        velocity.y = (position.y - scroller_prevListenerPos_647DB8.y) / deltaTime;
        velocity.z = (position.z - scroller_prevListenerPos_647DB8.z) / deltaTime;
    }

    scroller_prevListenerPos_647DB8 = position;
    snd_UpdateListener_58AEB7(&scroller_sndListener_648040, &position, &velocity, &heading, &up, 127);

    for (int i = 0; i < scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        struct scroller_flyObj *fly = &scroller_flyObjs_647DC8[i];

        /* The way since the last frame, not divided by its time. */
        velocity.x = fly->posCurrent.x - fly->posPrevious.x;
        velocity.y = fly->posCurrent.y - fly->posPrevious.y;
        velocity.z = fly->posCurrent.z - fly->posPrevious.z;
        fly->posPrevious = fly->posCurrent;

        snd_Update3DSource_58A620(&fly->snd3dSource, &fly->posCurrent, &velocity,
                                  (uint8_t)(int32_t)((float)fly->volume * scroller_audioFadeIn_648124));
    }
}

void __cdecl scroller_TickShareSnd_440B36(void)
{
    snd_LecShareTick_593BAB();
}

/* ------------------------------------------------------------------ */
/*  Logo and squadron                                                  */
/* ------------------------------------------------------------------ */

/* Creates an object of the logo and puts it where the level has it. modelPath is its name with a mark in front. */
static void scroller_CreateLogoObject(struct scroller_obj *object, const char *modelPath)
{
    math_matrix4x3 *matrix;

    object->hobPath = modelPath;
    object->Inst = object_LookupAndAllocInstance_4706D7(selectCraft_ExtractModelKey_441360(modelPath));
    SCROLLER_ASSERT(object->Inst != NULL);

    if (object == &scroller_objs_647D58[SCROLLER_OBJECT_LOGO])
    {
        const float tint[3] = {
            (float)scroller_starWarsLogoColor_5F1520.r / 256.0f,
            (float)scroller_starWarsLogoColor_5F1520.g / 256.0f,
            (float)scroller_starWarsLogoColor_5F1520.b / 256.0f,
        };

        object_ApplyColorTint_4729D4(object->Inst->header.modelData->sceneRoot->meshdef0, tint);
    }

    object->placement = (struct l3d_object *)l3d_HashTableLookup_4CBA60(scroller_level_648034, modelPath + 1);
    SCROLLER_ASSERT(object->placement != NULL);
    object->translate = object->placement->spawnPosition;
    object->rotation = object->placement->spawnEulerXYZ;
    object->scale = object->placement->scaleXYZ;

    matrix = &object->Inst->part0.matrix;
    math_SetScaleMatrix_568670(matrix, object->scale.x, object->scale.y, object->scale.z);
    math_RotateMatrixX_5686B0(matrix, object->rotation.x);
    math_RotateMatrixY_568790(matrix, object->rotation.y);
    math_RotateMatrixZ_568870(matrix, object->rotation.z);
    math_TranslateMatrix_568580(matrix, object->translate.x, object->translate.y, object->translate.z);
}

/* Creates a craft of the squadron at the start of its route. */
static void scroller_CreateFlyObject(struct scroller_flyObj *fly, int index, const char *modelName)
{
    char routeName[64];
    struct l3d_routeBox *routeBox;

    fly->Inst = object_LookupAndAllocInstance_4706D7(modelName);
    fly->Inst->header.lodDepths = scroller_flyLodDepths_5F1528;
    fly->alpha = (float)index * -SCROLLER_FLY_DISTANCE;
    fly->craftFx = craftFx_AllocState_4155AD(fly->Inst);
    SCROLLER_ASSERT(fly->craftFx != NULL);

    sprintf(routeName, "route_%d", index % 3);
    /* The function fills the whole spline, although it takes it as ints. */
    routeBox = l3d_QueryBoxDimensions_4CBB36(scroller_level_648034, (int *)&fly->routeSpline, routeName);
    SCROLLER_ASSERT(routeBox != NULL);
    fly->routeOrigin = routeBox->origin;
    mathUtility_ComputeSplineOrientationNoBank_43D5F5(&fly->routeSpline, &fly->routeOrigin, &fly->posCurrent,
                                                      &fly->eulerAngles, 0.0f);
    memset(&fly->posPrevious, 0, sizeof(fly->posPrevious));
}

void __cdecl scroller_BuildScene_440B40(uint8_t crawlIdx)
{
    scroller_CreateLogoObject(&scroller_objs_647D58[SCROLLER_OBJECT_STARS], "+starwars");
    scroller_CreateLogoObject(&scroller_objs_647D58[SCROLLER_OBJECT_LOGO], "-starwars_logo");

    for (int i = 0; i < SCROLLER_OBJECT_COUNT; ++i)
    {
        object_SetFlags_471D89(&scroller_objs_647D58[i].Inst->header, 0, SCROLLER_LOGO_OBJECT_FLAGS, 0);
    }

    for (int i = 0; i < SCROLLER_MAX_CRAFT && scroller_RegisteredCraftPaths_5F14E0[crawlIdx][i]; ++i)
    {
        object_LoadModel_46FA6C(scroller_RegisteredCraftPaths_5F14E0[crawlIdx][i], 0, 1, 0x10000);
    }

    for (int i = 0; i < scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        scroller_CreateFlyObject(&scroller_flyObjs_647DC8[i], i, scroller_ActiveCraftAssets_5F14A0[crawlIdx][i]);
    }
}

void __cdecl scroller_DisposeObjects_44112F(uint8_t crawlIdx)
{
    for (int i = 0; i < SCROLLER_OBJECT_COUNT; ++i)
    {
        if (scroller_objs_647D58[i].Inst)
        {
            object_DisposeInstance_4710E0(&scroller_objs_647D58[i].Inst->header);
        }
    }

    for (int i = 0; i < scroller_crawlFlyCount_5F149C[crawlIdx]; ++i)
    {
        object_DisposeInstance_4710E0(&scroller_flyObjs_647DC8[i].Inst->header);
    }
}

void __cdecl scroller_RegisterCraftAsset_4411CF(uint8_t crawlIdx)
{
    const struct scroller_craft_model *model;
    char **paths = scroller_RegisteredCraftPaths_5F14E0[crawlIdx];

    if (game_PlayerCraftKind_704221 >= SCROLLER_COUNT_OF(scroller_craftModels))
    {
        return;
    }

    model = &scroller_craftModels[game_PlayerCraftKind_704221];

    /* The player flies in front; the others keep their craft. */
    scroller_ActiveCraftAssets_5F14A0[crawlIdx][0] = model->name;

    /* The list keeps the models of earlier calls. */
    for (int i = 0; i < SCROLLER_MAX_CRAFT; ++i)
    {
        if (!paths[i])
        {
            paths[i] = model->path;
            return;
        }

        if (strcmp(paths[i], model->path) == 0)
        {
            return;
        }
    }
}
