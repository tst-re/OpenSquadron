/**
 * @file test_smoke.c
 * @brief Checks that the unit-test setup works: cmocka builds, links and reports results.
 *
 * Has no engine code on purpose. When this program fails, the problem is the test setup
 * (cmocka, the project settings or scripts/run-tests.ps1), not a module under test.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

static void test_smoke_assertions_pass(void **state)
{
    (void)state;
    assert_true(1);
    assert_int_equal(2 + 2, 4);
    assert_string_equal("cmocka", "cmocka");
}

static void test_smoke_target_is_32_bit(void **state)
{
    (void)state;
    /* The engine and scoundrel_api are built for Win32 (x86) only for now. */
    assert_int_equal(sizeof(void *), 4);
}

static void test_smoke_test_allocator_tracks_blocks(void **state)
{
    void *block;

    (void)state;
    /* test_malloc/test_free let cmocka report blocks a test leaks. */
    block = test_malloc(16);
    assert_non_null(block);
    test_free(block);
}

int main(void)
{
    const struct CMUnitTest smoke_tests[] = {
        cmocka_unit_test(test_smoke_assertions_pass),
        cmocka_unit_test(test_smoke_target_is_32_bit),
        cmocka_unit_test(test_smoke_test_allocator_tracks_blocks),
    };

    return cmocka_run_group_tests(smoke_tests, NULL, NULL);
}
