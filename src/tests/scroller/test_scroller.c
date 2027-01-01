/**
 * @file test_scroller.c
 * @brief Unit tests of the text crawl before a mission: the rows that scroller.c builds from a text.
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
    };

    return cmocka_run_group_tests(scroller_tests, NULL, NULL);
}
