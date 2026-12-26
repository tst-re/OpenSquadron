/**
 * @file test_gsys_cache.c
 * @brief Unit tests of the cache of the gsys library, alone on a block of memory.
 */

#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "gsys/cache.h"
#include "internal/gsys_cache_internal.h"

#define TEST_CACHE_SIZE 4096

/* The cache keeps 16 bytes at the end of its memory for the epilogue. */
#define TEST_USABLE_SIZE (TEST_CACHE_SIZE - GSYS_CACHE_HEADER_SIZE)

/* The largest request: one block that takes everything. */
#define TEST_LARGEST_REQUEST (TEST_USABLE_SIZE - GSYS_CACHE_HEADER_SIZE)

/* Payload and block size of most allocations. */
#define TEST_PAYLOAD 112
#define TEST_BLOCK (TEST_PAYLOAD + GSYS_CACHE_HEADER_SIZE)

/* A buffer with a margin on both sides of the cache. */
#define TEST_MARGIN 4096
#define TEST_FILL 0xCC

static void *g_memory;
static _Alignas(16) uint8_t g_guarded[TEST_CACHE_SIZE + 2 * TEST_MARGIN];
static void *g_block[4]; /* The pointers the cache sets to NULL when it frees a block. */

static int setup_cache(void **state)
{
    (void)state;
    memset(g_block, 0, sizeof(g_block));
    g_memory = malloc(TEST_CACHE_SIZE);
    return g_memory != NULL && gsys_SetupCache_588FC0(g_memory, TEST_CACHE_SIZE) == 1 ? 0 : -1;
}

static int free_cache(void **state)
{
    (void)state;
    gsys_SetupCache_588FC0(NULL, 0);
    free(g_memory);
    return 0;
}

static void *allocate(int index, int size)
{
    g_block[index] = gsys_CacheAlloc_589070(size, &g_block[index]);
    return g_block[index];
}

static const struct gsys_cache *header_of(const void *payload)
{
    return (const struct gsys_cache *)payload - 1;
}

/* Walks the list: the blocks lie one behind the other up to the epilogue, point to each other, and no two free ones are
 * next to each other. */
static void assert_list_is_sound(void)
{
    const struct gsys_cache *const epilogue =
        (const struct gsys_cache *)((const char *)g_memory + gsys_GetCacheTotalSize_6E03D4());
    const struct gsys_cache *previous = NULL;
    const struct gsys_cache *block = g_memory;

    while (block != epilogue)
    {
        assert_ptr_equal(block->previous, previous);
        assert_true(block->size >= GSYS_CACHE_HEADER_SIZE);
        assert_true(block->size <= (const char *)epilogue - (const char *)block);
        assert_ptr_equal(block->next, (const char *)block + block->size);
        assert_false(previous != NULL && previous->data == NULL && block->data == NULL);
        previous = block;
        block = block->next;
    }

    assert_ptr_equal(epilogue->previous, previous);
    assert_null(epilogue->next);
    assert_null(epilogue->data);
    assert_int_equal(epilogue->size, 0);
}

static void test_gsys_cache_without_memory_is_disabled(void **state)
{
    (void)state;
    assert_int_equal(gsys_SetupCache_588FC0(NULL, TEST_CACHE_SIZE), 0);
    assert_null(allocate(0, 1));
}

static void test_gsys_cache_setup_sets_the_sizes(void **state)
{
    (void)state;
    assert_int_equal(gsys_GetCacheTotalSize_6E03D4(), TEST_USABLE_SIZE);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), TEST_USABLE_SIZE - 2 * GSYS_CACHE_HEADER_SIZE);
}

static void test_gsys_cache_blocks_are_rounded_up_to_16_bytes(void **state)
{
    static const int sizes[] = {1, 16, 17};
    static const int block_sizes[] = {32, 32, 48};
    const char *next = (const char *)g_memory + GSYS_CACHE_HEADER_SIZE;
    int free_size = gsys_GetCacheFreeSize_6E03D8();
    int i;

    (void)state;

    for (i = 0; i < 3; ++i)
    {
        assert_ptr_equal(allocate(i, sizes[i]), next);
        next += block_sizes[i];
        free_size -= block_sizes[i];
        assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
    }
}

static void test_gsys_cache_blocks_keep_their_data(void **state)
{
    uint8_t expected[TEST_PAYLOAD];
    int i;

    (void)state;

    for (i = 0; i < 4; ++i)
    {
        assert_non_null(allocate(i, TEST_PAYLOAD));
        memset(g_block[i], 0x10 + i, TEST_PAYLOAD);
    }

    gsys_CacheFree_589110(g_block[1]);

    for (i = 0; i < 4; ++i)
    {
        if (i != 1)
        {
            memset(expected, 0x10 + i, sizeof(expected));
            assert_memory_equal(g_block[i], expected, sizeof(expected));
        }
    }
}

static void test_gsys_cache_free_clears_the_pointer_and_gives_the_size_back(void **state)
{
    int free_size = gsys_GetCacheFreeSize_6E03D8();

    (void)state;
    assert_non_null(allocate(0, TEST_PAYLOAD));
    gsys_CacheFree_589110(g_block[0]);
    assert_null(g_block[0]);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
}

static void test_gsys_cache_free_of_null_does_nothing(void **state)
{
    int free_size = gsys_GetCacheFreeSize_6E03D8();

    (void)state;
    gsys_CacheFree_589110(NULL);
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
}

static void test_gsys_cache_largest_block(void **state)
{
    (void)state;
    assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
    memset(g_block[0], 0xFF, TEST_LARGEST_REQUEST);
    assert_null(allocate(1, 1));
    gsys_CacheFree_589110(g_block[0]);
    assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
}

static void test_gsys_cache_too_large_request_changes_nothing(void **state)
{
    int free_size = gsys_GetCacheFreeSize_6E03D8();

    (void)state;
    assert_null(allocate(0, TEST_USABLE_SIZE));
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
    assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
}

static void test_gsys_cache_takes_the_first_free_block_that_fits(void **state)
{
    void *first = allocate(0, TEST_PAYLOAD);

    (void)state;
    allocate(1, TEST_PAYLOAD);
    gsys_CacheFree_589110(g_block[0]);

    /* Too large for the gap, then small enough for it. */
    assert_ptr_equal(allocate(2, 2 * TEST_PAYLOAD), (char *)first + 2 * TEST_BLOCK);
    assert_ptr_equal(allocate(0, 16), first);
}

static void test_gsys_cache_joins_with_the_free_block_behind(void **state)
{
    void *first = allocate(0, TEST_PAYLOAD);

    (void)state;
    allocate(1, TEST_PAYLOAD);
    allocate(2, TEST_PAYLOAD);
    gsys_CacheFree_589110(g_block[1]);
    gsys_CacheFree_589110(g_block[0]);
    assert_ptr_equal(allocate(0, TEST_PAYLOAD + 32), first);
}

static void test_gsys_cache_joins_with_the_free_block_before(void **state)
{
    void *first = allocate(0, TEST_PAYLOAD);

    (void)state;
    allocate(1, TEST_PAYLOAD);
    allocate(2, TEST_PAYLOAD);
    gsys_CacheFree_589110(g_block[0]);
    gsys_CacheFree_589110(g_block[1]);
    assert_ptr_equal(allocate(0, TEST_PAYLOAD + 32), first);
}

static void test_gsys_cache_exact_fit_keeps_the_next_block(void **state)
{
    const struct gsys_cache *next;
    void *gap;

    (void)state;
    allocate(0, TEST_PAYLOAD);
    gap = allocate(1, TEST_PAYLOAD);
    allocate(2, TEST_PAYLOAD);
    next = header_of(g_block[2]);

    gsys_CacheFree_589110(g_block[1]);
    assert_ptr_equal(allocate(1, TEST_PAYLOAD), gap);
    assert_int_equal(next->size, TEST_BLOCK);
    assert_ptr_equal(next->data, &g_block[2]);
    assert_list_is_sound();
    assert_non_null(allocate(3, TEST_PAYLOAD));
    assert_list_is_sound();
}

static void test_gsys_cache_exact_fit_keeps_the_epilogue(void **state)
{
    (void)state;
    assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
    assert_list_is_sound();
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), -2 * GSYS_CACHE_HEADER_SIZE);
    assert_null(allocate(1, 0));

    gsys_CacheFree_589110(g_block[0]);
    assert_list_is_sound();
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), TEST_USABLE_SIZE - 2 * GSYS_CACHE_HEADER_SIZE);
}

/* The size of the region is no multiple of 16, so 8 bytes are left behind the last block. They go to it. */
static void test_gsys_cache_block_takes_a_rest_without_room_for_a_header(void **state)
{
    (void)state;
    assert_int_equal(gsys_SetupCache_588FC0(g_memory, TEST_CACHE_SIZE - 8), 1);
    assert_non_null(allocate(0, TEST_LARGEST_REQUEST - 16));
    assert_int_equal(header_of(g_block[0])->size, TEST_USABLE_SIZE - 8);
    assert_list_is_sound();

    gsys_CacheFree_589110(g_block[0]);
    assert_list_is_sound();
    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), TEST_USABLE_SIZE - 8 - 2 * GSYS_CACHE_HEADER_SIZE);
}

static void test_gsys_cache_joins_the_rest_of_a_split(void **state)
{
    (void)state;
    allocate(0, TEST_PAYLOAD);
    allocate(1, TEST_PAYLOAD);
    gsys_CacheFree_589110(g_block[0]);
    allocate(0, 16);
    assert_list_is_sound();
    gsys_CacheFree_589110(g_block[1]);
    assert_list_is_sound();
    gsys_CacheFree_589110(g_block[0]);
    assert_list_is_sound();
    assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
}

static void test_gsys_cache_joins_again_behind_a_join(void **state)
{
    /* The order in which blocks 0, 1 and 2 are freed: joined with the one behind, before, and both. */
    static const int orders[][3] = {{1, 0, 2}, {0, 1, 2}, {0, 2, 1}, {2, 1, 0}};
    size_t i;
    int k;

    (void)state;

    for (i = 0; i < sizeof(orders) / sizeof(orders[0]); ++i)
    {
        for (k = 0; k < 4; ++k)
        {
            assert_non_null(allocate(k, TEST_PAYLOAD));
        }

        for (k = 0; k < 3; ++k)
        {
            gsys_CacheFree_589110(g_block[orders[i][k]]);
            assert_list_is_sound();
        }

        gsys_CacheFree_589110(g_block[3]);
        assert_list_is_sound();
        assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
        gsys_CacheFree_589110(g_block[0]);
    }
}

/* Runs the cache in the middle of a larger buffer, so a write outside its memory is seen. */
static void setup_guarded_cache(int size, int expected)
{
    memset(g_guarded, TEST_FILL, sizeof(g_guarded));
    assert_int_equal(gsys_SetupCache_588FC0((struct gsys_cache *)(g_guarded + TEST_MARGIN), size), expected);
}

static void assert_nothing_written_outside(int size)
{
    size_t i;

    for (i = 0; i < sizeof(g_guarded); ++i)
    {
        if (i < TEST_MARGIN || i >= (size_t)(TEST_MARGIN + size))
        {
            assert_int_equal(g_guarded[i], TEST_FILL);
        }
    }
}

static void test_gsys_cache_refuses_a_negative_or_huge_size(void **state)
{
    static const int sizes[] = {-1,      -16,          -17,          -31,          -32,    -100,
                                INT_MIN, INT_MIN + 15, INT_MAX - 30, INT_MAX - 15, INT_MAX};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        int free_size;

        setup_guarded_cache(TEST_CACHE_SIZE, 1);
        free_size = gsys_GetCacheFreeSize_6E03D8();
        assert_null(allocate(0, sizes[i]));
        assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
        assert_nothing_written_outside(TEST_CACHE_SIZE);
        assert_non_null(allocate(0, TEST_LARGEST_REQUEST));
    }
}

static void test_gsys_cache_refuses_memory_without_room_for_a_block(void **state)
{
    static const int sizes[] = {INT_MIN, -1, 0, 8, 16, 31};
    size_t i;

    (void)state;

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        setup_guarded_cache(sizes[i], 0);
        assert_nothing_written_outside(0);
        assert_null(allocate(0, 0));
    }

    /* The smallest cache holds one block without data. */
    setup_guarded_cache(32, 1);
    assert_non_null(allocate(0, 0));
    assert_null(allocate(1, 0));
    assert_nothing_written_outside(32);
}

int main(void)
{
    const struct CMUnitTest gsys_cache_tests[] = {
        cmocka_unit_test_setup_teardown(test_gsys_cache_without_memory_is_disabled, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_setup_sets_the_sizes, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_blocks_are_rounded_up_to_16_bytes, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_blocks_keep_their_data, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_free_clears_the_pointer_and_gives_the_size_back, setup_cache,
                                        free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_free_of_null_does_nothing, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_largest_block, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_too_large_request_changes_nothing, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_takes_the_first_free_block_that_fits, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_joins_with_the_free_block_behind, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_joins_with_the_free_block_before, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_exact_fit_keeps_the_next_block, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_exact_fit_keeps_the_epilogue, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_block_takes_a_rest_without_room_for_a_header, setup_cache,
                                        free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_joins_the_rest_of_a_split, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_joins_again_behind_a_join, setup_cache, free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_refuses_memory_without_room_for_a_block, setup_cache,
                                        free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_refuses_a_negative_or_huge_size, setup_cache, free_cache),
    };

    return cmocka_run_group_tests(gsys_cache_tests, NULL, NULL);
}
