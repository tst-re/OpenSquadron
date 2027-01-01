/**
 * @file test_scroller.c
 * @brief Unit tests of the screen before a mission: the rows that scroller.c builds from a text, the squadron and its
 *        sound.
 *
 * scroller.c is built here with the letter table of the real font. The materials are those of the test: one for each
 * letter of the font.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <string.h>

#include "fonts/fonts.h"
#include "internal/scroller_internal.h"

#define TEST_CRAWL_FONT 3
#define TEST_FIRST_MATERIAL 100
#define TEST_MAX_LETTERS 128
#define TEST_NO_MATERIAL 0xFFFF

/* A text of a few rows takes far fewer blocks: more of them mean that a row is built again and again. */
#define TEST_MAX_BLOCKS 200

/* The layout: a row is 8.7 wide with its middle at 0, a letter is a square of 1 around its position. The width of a row
 * counts from the position of the first letter to the left edge of the last one. */
#define TEST_ROW_START (-4.35f)
#define TEST_ROW_END (4.35f + TEST_HALF_LETTER)
#define TEST_HALF_LETTER 0.5f
#define TEST_SPACE 0.28f
#define TEST_GAP 0.4f
#define TEST_TOLERANCE 0.001f

/* A character the font lacks (O with acute accent). */
#define MISSING "\xD3"
#define TEN_MISSING MISSING MISSING MISSING MISSING MISSING MISSING MISSING MISSING MISSING MISSING

struct game_level_state game_LevelState_704220;

static const char *g_text;
static struct hal_scene_node g_node;
static uint16_t g_alpha_materials[TEST_MAX_LETTERS];
static uint16_t g_solid_materials[TEST_MAX_LETTERS];
static int g_blocks_taken;
static int g_blocks_freed;

/* What the rows take from the rest of the game */

char *__cdecl text_GetString_48CD2A(int stringId)
{
    assert_int_equal(stringId, scroller_briefingTextKeys_5F1498[0]);

    return (char *)(uintptr_t)g_text;
}

void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags)
{
    (void)flags;

    if (++g_blocks_taken > TEST_MAX_BLOCKS)
    {
        fail_msg("the same row is built without end");
    }

    return malloc(size);
}

void __stdcall gsys_free_584960(void *ptr)
{
    ++g_blocks_freed;
    free(ptr);
}

char __fastcall hal_ClearCacheRef_56E960(struct hal_object *object)
{
    (void)object;

    return 1;
}

/* Sound: the last listener and the source of each craft */

#define TEST_CRAFT_COUNT 4
#define TEST_SONG_PAGE 77

struct test_source
{
    int starts;
    int sound;
    unsigned int flags;
    int group; /* 0: the group of its sound */
    int volume;
    math_vec3 velocity;
};

static struct test_source g_sources[TEST_CRAFT_COUNT];
static math_vec3 g_listener_velocity;

static struct test_source *source_of(const snd_3dSource *slot)
{
    int i = 0;

    while (i < TEST_CRAFT_COUNT - 1 && slot != &scroller_flyObjs_647DC8[i].snd3dSource)
    {
        ++i;
    }

    assert_ptr_equal(slot, &scroller_flyObjs_647DC8[i].snd3dSource);

    return &g_sources[i];
}

static int start_source(const snd_3dSource *slot, unsigned int flags, int sound, int group)
{
    struct test_source *source = source_of(slot);

    ++source->starts;
    source->sound = sound;
    source->flags = flags;
    source->group = group;

    return -1;
}

int __fastcall snd_PlayOneShot3D_58A6E3(snd_3dSource *callerSlot, const math_vec3 *position, const math_vec3 *velocity,
                                        float maxDistance, float falloffCurve, unsigned int sourceFlags,
                                        int16_t soundId, uint8_t volNear127, uint8_t volFar127)
{
    (void)position;
    (void)velocity;
    (void)maxDistance;
    (void)falloffCurve;
    (void)volNear127;
    (void)volFar127;

    return start_source(callerSlot, sourceFlags, soundId, 0);
}

int __fastcall snd_StartLoopSource3D_58AD55(snd_3dSource *callerSlot, const math_vec3 *position,
                                            const math_vec3 *velocity, float maxDistance, float falloffCurve,
                                            unsigned int sourceFlags, int16_t soundId, uint16_t groupKey,
                                            uint8_t volNear127, uint8_t volFar127)
{
    (void)position;
    (void)velocity;
    (void)maxDistance;
    (void)falloffCurve;
    (void)volNear127;
    (void)volFar127;

    return start_source(callerSlot, sourceFlags, soundId, groupKey);
}

char __fastcall snd_Update3DSource_58A620(snd_3dSource *sourceHandle, const math_vec3 *position,
                                          const math_vec3 *velocity, uint8_t volume127)
{
    struct test_source *source = source_of(sourceHandle);

    (void)position;
    source->velocity = *velocity;
    source->volume = volume127;

    return 1;
}

char __fastcall snd_AddListener_58B021(snd_Listener *listener, const math_vec3 *pos, const math_vec3 *vel,
                                       const math_vec3 *heading, const math_vec3 *up, float surroundFrontDepth,
                                       float surroundBackDepth, float dopplerSpeedOfSound, unsigned int initFlags,
                                       uint8_t vol127)
{
    (void)listener;
    (void)pos;
    (void)vel;
    (void)heading;
    (void)up;
    (void)surroundFrontDepth;
    (void)surroundBackDepth;
    (void)dopplerSpeedOfSound;
    (void)initFlags;
    (void)vol127;

    return 1;
}

char __fastcall snd_UpdateListener_58AEB7(snd_Listener *listener, const math_vec3 *pos, const math_vec3 *vel,
                                          const math_vec3 *heading, const math_vec3 *up, uint8_t vol127)
{
    (void)listener;
    (void)pos;
    (void)heading;
    (void)up;
    (void)vol127;
    g_listener_velocity = *vel;

    return 1;
}

int __cdecl audio_SetInstrument_45D488(uint16_t program)
{
    (void)program;

    return 1;
}

int __cdecl audio_LoadSong_45D4B4(int threadId, int songId)
{
    (void)threadId;
    (void)songId;

    return 1;
}

void *__cdecl audio_GetSongData_45D6C0(int songId)
{
    (void)songId;

    return NULL;
}

void __fastcall snd_SendCommand_5933DA(uint8_t targetValue, uint16_t durationQ, uint8_t slot)
{
    (void)targetValue;
    (void)durationQ;
    (void)slot;
}

void __fastcall snd_Cleanup_593B8D(void *self)
{
    (void)self;
}

unsigned int __fastcall snd_StartSongPageLocked_597258(uint16_t program, uint16_t pageId, void *songData,
                                                       snd_PageActivateOpts *optsBlock)
{
    (void)program;
    (void)pageId;
    (void)songData;
    (void)optsBlock;

    return TEST_SONG_PAGE;
}

/* Rows */

static const struct scroller_trow *row_at(int index)
{
    const struct hal_object *row = g_node.renderList;

    while (row != NULL && index-- > 0)
    {
        row = row->next;
    }

    assert_non_null(row);

    return (const struct scroller_trow *)row;
}

static int row_count(void)
{
    int count = 0;

    for (const struct hal_object *row = g_node.renderList; row != NULL; row = row->next)
    {
        ++count;
    }

    return count;
}

/* Position of a letter in its row: the middle of its square. */
static float letter_x(int row, int letter)
{
    const struct scroller_trow *trow = row_at(row);

    assert_in_range(letter, 0, trow->base.vertexCount / 4 - 1);

    return (trow->Verts[4 * letter].x + trow->Verts[4 * letter + 1].x) / 2.0f;
}

static float width_of(char letter)
{
    return (float)fonts_GetCharWidth_4360DC(TEST_CRAWL_FONT, (uint8_t)letter) / 64.0f;
}

/* The letters of a row, read back from the materials of its faces. */
static void assert_row(int row, const char *letters)
{
    const struct scroller_trow *trow = row_at(row);
    const struct scroller_letter *letter = (const struct scroller_letter *)trow->base.meshGroupList;
    int count = 0;

    for (; letter != NULL; letter = letter->next)
    {
        assert_int_not_equal(letter->face.materialIdx, TEST_NO_MATERIAL);
        assert_int_equal(letter->face.materialIdx,
                         fonts_GetAlphaMatId_435FE9(TEST_CRAWL_FONT, (uint8_t)letters[count]));
        assert_int_equal(letter->vertIdx[0], 4 * count);
        ++count;
    }

    assert_int_equal(count, strlen(letters));
    assert_int_equal(trow->base.vertexCount, 4 * count);
}

static void build(const char *text)
{
    g_text = text;
    scroller_BuildTextRows_43F965(0, &g_node);
}

static int setup(void **state)
{
    struct font_definition *font = fonts_Definitions_5EF920[TEST_CRAWL_FONT];

    (void)state;

    for (int i = 0; i < TEST_MAX_LETTERS; ++i)
    {
        g_alpha_materials[i] = (uint16_t)(TEST_FIRST_MATERIAL + i);
        g_solid_materials[i] = TEST_NO_MATERIAL;
    }

    font->materialIdsAlpha = g_alpha_materials;
    font->materialIdsSolid = g_solid_materials;
    memset(&g_node, 0, sizeof(g_node));
    g_blocks_taken = 0;
    g_blocks_freed = 0;

    return 0;
}

static int teardown(void **state)
{
    (void)state;
    scroller_FreeObjectChain_4402F4(&g_node);

    return g_blocks_taken == g_blocks_freed ? 0 : -1;
}

/* Texts with all their characters in the font */

static void test_scroller_letters_follow_each_other(void **state)
{
    (void)state;
    build("AB C");

    assert_int_equal(row_count(), 1);
    assert_row(0, "ABC");
    assert_float_equal(letter_x(0, 0), TEST_ROW_START, TEST_TOLERANCE);
    assert_float_equal(letter_x(0, 1), TEST_ROW_START + width_of('A'), TEST_TOLERANCE);
    assert_float_equal(letter_x(0, 2), TEST_ROW_START + width_of('A') + width_of('B') + TEST_SPACE, TEST_TOLERANCE);
}

static void test_scroller_long_text_is_wrapped_and_justified(void **state)
{
    (void)state;
    build("AAAAA BBBBB CCCCC DDDDD EEEEE");

    assert_int_equal(row_count(), 2);
    assert_row(0, "AAAAABBBBBCCCCCDDDDD");
    assert_row(1, "EEEEE");
    assert_float_equal(letter_x(0, 0), TEST_ROW_START, TEST_TOLERANCE);
    assert_float_equal(letter_x(0, 19), TEST_ROW_END, TEST_TOLERANCE);
    assert_float_equal(letter_x(1, 0), TEST_ROW_START, TEST_TOLERANCE);
}

/* Characters the font lacks */

static void test_scroller_missing_character_leaves_a_gap(void **state)
{
    (void)state;
    build("A" MISSING "B");

    assert_int_equal(row_count(), 1);
    assert_row(0, "AB");
    assert_float_equal(letter_x(0, 1), TEST_ROW_START + width_of('A') + TEST_GAP, TEST_TOLERANCE);
}

static void test_scroller_missing_character_at_the_start_and_end(void **state)
{
    (void)state;
    build(MISSING "AB" MISSING);

    assert_int_equal(row_count(), 1);
    assert_row(0, "AB");
    assert_float_equal(letter_x(0, 0), TEST_ROW_START + TEST_GAP, TEST_TOLERANCE);
}

static void test_scroller_gap_follows_the_size_of_the_row(void **state)
{
    (void)state;
    build("{A" MISSING "B");

    assert_row(0, "AB");
    assert_float_equal(letter_x(0, 1) - letter_x(0, 0), (width_of('A') + TEST_GAP) * 1.2f, TEST_TOLERANCE);
}

static void test_scroller_centered_row_with_a_missing_character(void **state)
{
    (void)state;
    build("*A" MISSING "B");

    assert_row(0, "AB");
    assert_float_equal(letter_x(0, 0) + letter_x(0, 1), TEST_HALF_LETTER, TEST_TOLERANCE);
}

static void test_scroller_row_of_missing_characters_is_empty(void **state)
{
    (void)state;
    build("A\n" MISSING MISSING "\nB");

    assert_int_equal(row_count(), 3);
    assert_row(0, "A");
    assert_row(1, "");
    assert_row(2, "B");
}

/* Words wider than a row */

static void test_scroller_word_wider_than_a_row_stays_whole(void **state)
{
    (void)state;
    build("WWWWWWWWWWWWWWWWWWWWWWWW A");

    assert_int_equal(row_count(), 2);
    assert_row(0, "WWWWWWWWWWWWWWWWWWWWWWWW");
    assert_row(1, "A");
    assert_float_equal(letter_x(0, 0), TEST_ROW_START, TEST_TOLERANCE);
}

static void test_scroller_word_wider_than_a_row_gets_its_own_row(void **state)
{
    (void)state;
    build("A WWWWWWWWWWWWWWWWWWWWWWWW");

    assert_int_equal(row_count(), 2);
    assert_row(0, "A");
    assert_row(1, "WWWWWWWWWWWWWWWWWWWWWWWW");
}

static void test_scroller_wide_word_after_a_leading_space(void **state)
{
    (void)state;
    build(" WWWWWWWWWWWWWWWWWWWWWWWW");

    assert_int_equal(row_count(), 2);
    assert_row(0, "");
    assert_row(1, "WWWWWWWWWWWWWWWWWWWWWWWW");
}

static void test_scroller_centered_wide_word_sticks_out_on_both_sides(void **state)
{
    (void)state;
    build("*WWWWWWWWWWWWWWWWWWWWWWWW");

    assert_int_equal(row_count(), 1);
    assert_row(0, "WWWWWWWWWWWWWWWWWWWWWWWW");
    assert_float_equal(letter_x(0, 0) + letter_x(0, 23), TEST_HALF_LETTER, TEST_TOLERANCE);
    assert_true(letter_x(0, 0) < TEST_ROW_START);
}

static void test_scroller_gaps_can_make_a_word_wider_than_a_row(void **state)
{
    (void)state;
    build("A " TEN_MISSING TEN_MISSING TEN_MISSING "B C");

    assert_int_equal(row_count(), 3);
    assert_row(0, "A");
    assert_row(1, "B");
    assert_row(2, "C");
}

/* More spaces in a row than it keeps places for */

static void test_scroller_many_spaces_in_a_row(void **state)
{
    (void)state;
    build("A                        B C\nD");

    assert_int_equal(row_count(), 2);
    assert_row(0, "ABC");
    assert_row(1, "D");
}

static void test_scroller_justified_row_with_many_spaces(void **state)
{
    (void)state;
    build("A                    BBBB CCCCCCCCCC");

    assert_int_equal(row_count(), 2);
    assert_row(0, "ABBBB");
    assert_row(1, "CCCCCCCCCC");
    assert_float_equal(letter_x(0, 0), TEST_ROW_START, TEST_TOLERANCE);
    assert_float_equal(letter_x(0, 4), TEST_ROW_END, TEST_TOLERANCE);
}

static void test_scroller_justified_row_with_16_spaces(void **state)
{
    (void)state;
    build("A                B CCCCCCCCCCCCCCCCCCCC");

    assert_int_equal(row_count(), 2);
    assert_row(0, "AB");
    assert_row(1, "CCCCCCCCCCCCCCCCCCCC");
    assert_float_equal(letter_x(0, 1), TEST_ROW_END, TEST_TOLERANCE);
}

static void test_scroller_justified_row_with_17_spaces(void **state)
{
    (void)state;
    build("A                 B CCCCCCCCCCCCCCCCCCCC");

    assert_int_equal(row_count(), 2);
    assert_row(0, "AB");
    assert_float_equal(letter_x(0, 1), TEST_ROW_END, TEST_TOLERANCE);
}

/* The squadron and its sound */

static char *g_craft_names[TEST_CRAFT_COUNT][TEST_CRAFT_COUNT];
static char *g_craft_paths[TEST_CRAFT_COUNT][TEST_CRAFT_COUNT];

static int squadron_setup(void **state)
{
    (void)state;
    memcpy(g_craft_names, scroller_ActiveCraftAssets_5F14A0, sizeof(g_craft_names));
    memcpy(g_craft_paths, scroller_RegisteredCraftPaths_5F14E0, sizeof(g_craft_paths));
    memset(scroller_flyObjs_647DC8, 0, sizeof(scroller_flyObjs_647DC8));
    memset(g_sources, 0, sizeof(g_sources));
    scroller_audioFadeIn_648124 = 0.0f;
    memset(&scroller_prevListenerPos_647DB8, 0, sizeof(scroller_prevListenerPos_647DB8));

    return 0;
}

static int squadron_teardown(void **state)
{
    (void)state;
    memcpy(scroller_ActiveCraftAssets_5F14A0, g_craft_names, sizeof(g_craft_names));
    memcpy(scroller_RegisteredCraftPaths_5F14E0, g_craft_paths, sizeof(g_craft_paths));

    return 0;
}

static void test_scroller_player_leads_the_squadron(void **state)
{
    (void)state;
    game_PlayerCraftKind_704221 = CRAFT_TIE;
    scroller_RegisterCraftAsset_4411CF(1);

    assert_string_equal(scroller_ActiveCraftAssets_5F14A0[1][0], "tie_inter");
    assert_string_equal(scroller_ActiveCraftAssets_5F14A0[1][1], "xwing");
    assert_string_equal(scroller_RegisteredCraftPaths_5F14E0[1][0], "pl_crafts/xwing");
    assert_string_equal(scroller_RegisteredCraftPaths_5F14E0[1][1], "imp_stuff/tieinter");
    assert_null(scroller_RegisteredCraftPaths_5F14E0[1][2]);
}

static void test_scroller_model_is_registered_once(void **state)
{
    (void)state;
    game_PlayerCraftKind_704221 = CRAFT_XWING;
    scroller_RegisterCraftAsset_4411CF(0);
    scroller_RegisterCraftAsset_4411CF(0);

    assert_string_equal(scroller_RegisteredCraftPaths_5F14E0[0][0], "pl_crafts/xwing");
    assert_null(scroller_RegisteredCraftPaths_5F14E0[0][1]);
}

static void test_scroller_unknown_craft_changes_nothing(void **state)
{
    (void)state;
    game_PlayerCraftKind_704221 = CRAFT_KOELSCH + 1;
    scroller_RegisterCraftAsset_4411CF(0);

    assert_memory_equal(scroller_ActiveCraftAssets_5F14A0, g_craft_names, sizeof(g_craft_names));
    assert_memory_equal(scroller_RegisteredCraftPaths_5F14E0, g_craft_paths, sizeof(g_craft_paths));
}

static void test_scroller_each_craft_has_its_sound(void **state)
{
    static const struct
    {
        uint8_t craft;
        int sound;
        int group;
        int volume;
    } expected[] = {
        {CRAFT_XWING, 14, 0, 120}, {CRAFT_YWING, 17, 0, 100},      {CRAFT_AWING, 15, 0, 120},
        {CRAFT_VWING, 18, 0, 100}, {CRAFT_SNOWSPEEDER, 19, 0, 90}, {CRAFT_FALCON, 46, 0, 120},
        {CRAFT_TIE, 7, 1, 127},    {CRAFT_KOELSCH, 111, 0, 110},
    };

    (void)state;

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
    {
        memset(g_sources, 0, sizeof(g_sources));
        game_PlayerCraftKind_704221 = expected[i].craft;
        scroller_RegisterCraftAsset_4411CF(1);
        scroller_InitAudio_4403D6(1);

        assert_int_equal(g_sources[0].sound, expected[i].sound);
        assert_int_equal(g_sources[0].group, expected[i].group);
        assert_int_equal(g_sources[0].flags, 15);
        assert_int_equal(scroller_flyObjs_647DC8[0].volume, expected[i].volume);
        assert_int_equal(g_sources[3].starts, 1);
        assert_int_equal(g_sources[3].sound, 14);
    }

    assert_int_equal(scroller_audioConfig_648008.pageHandle, TEST_SONG_PAGE);
}

/* The model of the T-16 has the first letter of the TIE interceptor, and so its sound. */
static void test_scroller_t16_sounds_like_the_tie_interceptor(void **state)
{
    (void)state;
    game_PlayerCraftKind_704221 = CRAFT_T16;
    scroller_RegisterCraftAsset_4411CF(0);
    scroller_InitAudio_4403D6(0);

    assert_int_equal(g_sources[0].sound, 7);
    assert_int_equal(g_sources[3].starts, 0);
}

static void test_scroller_squadron_fades_in_when_the_camera_rises(void **state)
{
    (void)state;
    scroller_flyObjs_647DC8[0].volume = 100;

    scroller_UpdateAudio_44089D(1.0f, 0.0f, 0);
    assert_int_equal(g_sources[0].volume, 0);

    scroller_UpdateAudio_44089D(2.5f, 1.0f, 0);
    assert_int_equal(g_sources[0].volume, 50);

    scroller_UpdateAudio_44089D(10.0f, 1.0f, 0);
    assert_int_equal(g_sources[0].volume, 100);

    scroller_UpdateAudio_44089D(1.0f, 0.0f, 0);
    assert_int_equal(g_sources[0].volume, 0);
}

static void test_scroller_velocities_of_listener_and_craft(void **state)
{
    (void)state;
    scroller_flyObjs_647DC8[2].posCurrent.x = 3.0f;
    scroller_flyObjs_647DC8[2].posPrevious.x = 1.0f;

    scroller_UpdateAudio_44089D(0.5f, 2.0f, 0);
    assert_float_equal(g_listener_velocity.y, 4.0f, TEST_TOLERANCE);
    assert_float_equal(g_sources[2].velocity.x, 2.0f, TEST_TOLERANCE);

    scroller_UpdateAudio_44089D(0.0f, 5.0f, 0);
    assert_float_equal(g_listener_velocity.y, 0.0f, TEST_TOLERANCE);
    assert_float_equal(g_sources[2].velocity.x, 0.0f, TEST_TOLERANCE);
}

#define SQUADRON_TEST(name) cmocka_unit_test_setup_teardown(name, squadron_setup, squadron_teardown)
#define SCROLLER_TEST(name) cmocka_unit_test_setup_teardown(name, setup, teardown)

int main(void)
{
    const struct CMUnitTest scroller_tests[] = {
        SCROLLER_TEST(test_scroller_letters_follow_each_other),
        SCROLLER_TEST(test_scroller_long_text_is_wrapped_and_justified),
        SCROLLER_TEST(test_scroller_missing_character_leaves_a_gap),
        SCROLLER_TEST(test_scroller_missing_character_at_the_start_and_end),
        SCROLLER_TEST(test_scroller_gap_follows_the_size_of_the_row),
        SCROLLER_TEST(test_scroller_centered_row_with_a_missing_character),
        SCROLLER_TEST(test_scroller_row_of_missing_characters_is_empty),
        SCROLLER_TEST(test_scroller_word_wider_than_a_row_stays_whole),
        SCROLLER_TEST(test_scroller_word_wider_than_a_row_gets_its_own_row),
        SCROLLER_TEST(test_scroller_wide_word_after_a_leading_space),
        SCROLLER_TEST(test_scroller_centered_wide_word_sticks_out_on_both_sides),
        SCROLLER_TEST(test_scroller_gaps_can_make_a_word_wider_than_a_row),
        SCROLLER_TEST(test_scroller_many_spaces_in_a_row),
        SCROLLER_TEST(test_scroller_justified_row_with_many_spaces),
        SCROLLER_TEST(test_scroller_justified_row_with_16_spaces),
        SCROLLER_TEST(test_scroller_justified_row_with_17_spaces),
        SQUADRON_TEST(test_scroller_player_leads_the_squadron),
        SQUADRON_TEST(test_scroller_model_is_registered_once),
        SQUADRON_TEST(test_scroller_unknown_craft_changes_nothing),
        SQUADRON_TEST(test_scroller_each_craft_has_its_sound),
        SQUADRON_TEST(test_scroller_t16_sounds_like_the_tie_interceptor),
        SQUADRON_TEST(test_scroller_squadron_fades_in_when_the_camera_rises),
        SQUADRON_TEST(test_scroller_velocities_of_listener_and_craft),
    };

    return cmocka_run_group_tests(scroller_tests, NULL, NULL);
}
