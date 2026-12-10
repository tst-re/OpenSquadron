/**
 * @file test_rect.c
 * @brief Unit tests of the rect library: bounding box, intersection and the half-open point test on
 *        {x, y, width, height} rectangles.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include "rect/rect.h"

static void assert_rect(const struct rect_xywh *r, int x, int y, int width, int height)
{
    assert_int_equal(r->x, x);
    assert_int_equal(r->y, y);
    assert_int_equal(r->width, width);
    assert_int_equal(r->height, height);
}

/* Type layout */

static void test_rect_xywh_layout_is_x_y_width_height(void **state)
{
    (void)state;
    assert_int_equal(sizeof(struct rect_xywh), 16);
    assert_int_equal(offsetof(struct rect_xywh, x), 0);
    assert_int_equal(offsetof(struct rect_xywh, y), 4);
    assert_int_equal(offsetof(struct rect_xywh, width), 8);
    assert_int_equal(offsetof(struct rect_xywh, height), 12);
}

/* rect_UnionRect_5506F0 */

static void test_rect_UnionRect_disjoint_gives_bounding_box(void **state)
{
    struct rect_xywh a = {0, 0, 10, 10};
    struct rect_xywh b = {20, 30, 5, 5};
    struct rect_xywh out;

    (void)state;
    assert_ptr_equal(rect_UnionRect_5506F0(&out, &a, &b), &out);
    assert_rect(&out, 0, 0, 25, 35);
}

static void test_rect_UnionRect_nested_returns_outer(void **state)
{
    struct rect_xywh outer = {-5, -5, 100, 80};
    struct rect_xywh inner = {10, 10, 4, 4};
    struct rect_xywh out;

    (void)state;
    rect_UnionRect_5506F0(&out, &outer, &inner);
    assert_rect(&out, -5, -5, 100, 80);
    rect_UnionRect_5506F0(&out, &inner, &outer);
    assert_rect(&out, -5, -5, 100, 80);
}

static void test_rect_UnionRect_zero_size_input_still_contributes_origin(void **state)
{
    struct rect_xywh a = {10, 10, 5, 5};
    struct rect_xywh point = {0, 0, 0, 0};
    struct rect_xywh out;

    (void)state;
    rect_UnionRect_5506F0(&out, &a, &point);
    assert_rect(&out, 0, 0, 15, 15);
}

static void test_rect_UnionRect_output_may_alias_either_input(void **state)
{
    struct rect_xywh a = {0, 0, 10, 10};
    struct rect_xywh b = {5, 7, 20, 3};
    struct rect_xywh a2 = a;
    struct rect_xywh b2 = b;

    (void)state;
    rect_UnionRect_5506F0(&a, &a, &b);
    assert_rect(&a, 0, 0, 25, 10);
    rect_UnionRect_5506F0(&b2, &a2, &b2);
    assert_rect(&b2, 0, 0, 25, 10);
}

/* rect_IntersectRect_5507E3 */

static void test_rect_IntersectRect_overlap_returns_zero_and_overlap(void **state)
{
    struct rect_xywh a = {0, 0, 10, 10};
    struct rect_xywh b = {5, 4, 10, 10};
    struct rect_xywh out;

    (void)state;
    assert_int_equal(rect_IntersectRect_5507E3(&out, &a, &b), 0);
    assert_rect(&out, 5, 4, 5, 6);
}

static void test_rect_IntersectRect_touching_edges_is_empty(void **state)
{
    struct rect_xywh a = {0, 0, 10, 10};
    struct rect_xywh b = {10, 0, 10, 10};
    struct rect_xywh out;

    (void)state;
    assert_int_equal(rect_IntersectRect_5507E3(&out, &a, &b), -1);
    assert_int_equal(out.width, 0);
}

static void test_rect_IntersectRect_disjoint_is_empty_and_result_still_written(void **state)
{
    struct rect_xywh a = {0, 0, 10, 10};
    struct rect_xywh b = {30, 40, 5, 5};
    struct rect_xywh out = {99, 99, 99, 99};

    (void)state;
    assert_int_equal(rect_IntersectRect_5507E3(&out, &a, &b), -1);
    /* x: left = max(0, 30) = 30, right = min(10, 35) = 10 -> width -20; y: 40 and 10 -> height -30. */
    assert_rect(&out, 30, 40, -20, -30);
}

static void test_rect_IntersectRect_output_may_alias_input_for_in_place_clip(void **state)
{
    struct rect_xywh r = {-10, -10, 100, 100};
    struct rect_xywh clip = {0, 0, 640, 480};
    struct rect_xywh small = {0, 0, 50, 50};
    struct rect_xywh big = {-5, -5, 200, 200};

    (void)state;
    assert_int_equal(rect_IntersectRect_5507E3(&r, &r, &clip), 0);
    assert_rect(&r, 0, 0, 90, 90);
    assert_int_equal(rect_IntersectRect_5507E3(&big, &small, &big), 0);
    assert_rect(&big, 0, 0, 50, 50);
}

static void test_rect_IntersectRect_chained_clips_narrow_progressively(void **state)
{
    struct rect_xywh r = {0, 0, 100, 100};
    struct rect_xywh clip1 = {10, 10, 80, 80};
    struct rect_xywh clip2 = {50, 0, 100, 30};

    (void)state;
    assert_int_equal(rect_IntersectRect_5507E3(&r, &r, &clip1), 0);
    assert_int_equal(rect_IntersectRect_5507E3(&r, &r, &clip2), 0);
    assert_rect(&r, 50, 10, 40, 20);
}

/* rect_PointInRect_5508FB */

static void test_rect_PointInRect_is_half_open(void **state)
{
    struct rect_xywh r = {10, 20, 5, 4};

    (void)state;
    assert_int_equal(rect_PointInRect_5508FB(&r, 10, 20), 1); /* top-left corner is inside */
    assert_int_equal(rect_PointInRect_5508FB(&r, 14, 23), 1); /* last point inside */
    assert_int_equal(rect_PointInRect_5508FB(&r, 15, 20), 0); /* right edge is outside */
    assert_int_equal(rect_PointInRect_5508FB(&r, 10, 24), 0); /* bottom edge is outside */
    assert_int_equal(rect_PointInRect_5508FB(&r, 9, 20), 0);
    assert_int_equal(rect_PointInRect_5508FB(&r, 10, 19), 0);
}

static void test_rect_PointInRect_zero_size_contains_nothing(void **state)
{
    struct rect_xywh r = {5, 5, 0, 0};

    (void)state;
    assert_int_equal(rect_PointInRect_5508FB(&r, 5, 5), 0);
}

static void test_rect_PointInRect_negative_origin(void **state)
{
    struct rect_xywh r = {-10, -10, 20, 20};

    (void)state;
    assert_int_equal(rect_PointInRect_5508FB(&r, -10, -10), 1);
    assert_int_equal(rect_PointInRect_5508FB(&r, 0, 0), 1);
    assert_int_equal(rect_PointInRect_5508FB(&r, 10, 0), 0);
}

int main(void)
{
    const struct CMUnitTest rect_tests[] = {
        cmocka_unit_test(test_rect_xywh_layout_is_x_y_width_height),
        cmocka_unit_test(test_rect_UnionRect_disjoint_gives_bounding_box),
        cmocka_unit_test(test_rect_UnionRect_nested_returns_outer),
        cmocka_unit_test(test_rect_UnionRect_zero_size_input_still_contributes_origin),
        cmocka_unit_test(test_rect_UnionRect_output_may_alias_either_input),
        cmocka_unit_test(test_rect_IntersectRect_overlap_returns_zero_and_overlap),
        cmocka_unit_test(test_rect_IntersectRect_touching_edges_is_empty),
        cmocka_unit_test(test_rect_IntersectRect_disjoint_is_empty_and_result_still_written),
        cmocka_unit_test(test_rect_IntersectRect_output_may_alias_input_for_in_place_clip),
        cmocka_unit_test(test_rect_IntersectRect_chained_clips_narrow_progressively),
        cmocka_unit_test(test_rect_PointInRect_is_half_open),
        cmocka_unit_test(test_rect_PointInRect_zero_size_contains_nothing),
        cmocka_unit_test(test_rect_PointInRect_negative_origin),
    };

    return cmocka_run_group_tests(rect_tests, NULL, NULL);
}
