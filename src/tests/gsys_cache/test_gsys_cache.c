/**
 * @file test_gsys_cache.c
 * @brief Unit tests of the cache of the gsys library, alone on a block of memory.
 *
 * A test whose name ends in _known_fault pins down a fault of the engine, so that a change of it is noticed. After such
 * a fault the next allocation may not end, so these tests stop there or read the header of a block instead.
 */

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

/* The largest request that leaves room for the header of the remaining free block. */
#define TEST_LARGEST_REQUEST (TEST_USABLE_SIZE - 2 * GSYS_CACHE_HEADER_SIZE)

/* Payload and block size of most allocations. */
#define TEST_PAYLOAD 112
#define TEST_BLOCK (TEST_PAYLOAD + GSYS_CACHE_HEADER_SIZE)

static void *g_memory;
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

/* Known fault: a block that fills a gap exactly still gets a free block of size 0 behind it. Its header lands on the
 * header of the next block, which points to itself from then on: the next search that reaches it does not end. */
static void test_gsys_cache_exact_fit_overwrites_the_next_block_known_fault(void **state)
{
    const struct gsys_cache *next;

    (void)state;
    allocate(0, TEST_PAYLOAD);
    allocate(1, TEST_PAYLOAD);
    allocate(2, TEST_PAYLOAD);
    next = header_of(g_block[2]);
    assert_int_equal(next->size, TEST_BLOCK);

    gsys_CacheFree_589110(g_block[1]);
    assert_non_null(allocate(1, TEST_PAYLOAD));
    assert_int_equal(next->size, 0);
    assert_null(next->data);
    assert_ptr_equal(next->next, next);
}

/* Known fault: the same at the end of the memory, where the epilogue is overwritten. */
static void test_gsys_cache_exact_fit_overwrites_the_epilogue_known_fault(void **state)
{
    const struct gsys_cache *epilogue = (const struct gsys_cache *)((const char *)g_memory + TEST_USABLE_SIZE);

    (void)state;
    assert_null(epilogue->next);
    assert_non_null(allocate(0, TEST_USABLE_SIZE - GSYS_CACHE_HEADER_SIZE));
    assert_ptr_equal(epilogue->next, epilogue);
}

/* Known fault: after a split the block behind the free rest does not know that rest, so freeing it does not join the
 * two. The cache is empty at the end and still refuses its largest block. */
static void test_gsys_cache_split_leaves_free_blocks_apart_known_fault(void **state)
{
    int free_size = gsys_GetCacheFreeSize_6E03D8();

    (void)state;
    allocate(0, TEST_PAYLOAD);
    allocate(1, TEST_PAYLOAD);
    gsys_CacheFree_589110(g_block[0]);
    allocate(0, 16);
    gsys_CacheFree_589110(g_block[1]);
    gsys_CacheFree_589110(g_block[0]);

    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
    assert_null(allocate(0, TEST_LARGEST_REQUEST));
}

/* Known fault: when a block joins with the free block behind it, the block after both still points back to the one that
 * is gone. Freeing it joins it with that old header, so the free blocks stay apart. */
static void test_gsys_cache_join_leaves_an_old_link_known_fault(void **state)
{
    int free_size = gsys_GetCacheFreeSize_6E03D8();

    (void)state;
    allocate(0, TEST_PAYLOAD);
    allocate(1, TEST_PAYLOAD);
    allocate(2, TEST_PAYLOAD);
    gsys_CacheFree_589110(g_block[1]);
    gsys_CacheFree_589110(g_block[0]);
    gsys_CacheFree_589110(g_block[2]);

    assert_int_equal(gsys_GetCacheFreeSize_6E03D8(), free_size);
    assert_null(allocate(0, TEST_LARGEST_REQUEST));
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
        cmocka_unit_test_setup_teardown(test_gsys_cache_exact_fit_overwrites_the_next_block_known_fault, setup_cache,
                                        free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_exact_fit_overwrites_the_epilogue_known_fault, setup_cache,
                                        free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_split_leaves_free_blocks_apart_known_fault, setup_cache,
                                        free_cache),
        cmocka_unit_test_setup_teardown(test_gsys_cache_join_leaves_an_old_link_known_fault, setup_cache, free_cache),
    };

    return cmocka_run_group_tests(gsys_cache_tests, NULL, NULL);
}
