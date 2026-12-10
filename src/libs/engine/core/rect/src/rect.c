/**
 * @file rect.c
 * @brief Rectangle helpers: bounding box, intersection, point test.
 *
 * Same behaviour as the original functions. The contract is documented in @c rect/rect.h.
 */

#include "rect/rect.h"

struct rect_xywh *__cdecl rect_UnionRect_5506F0(struct rect_xywh *outRect, const struct rect_xywh *rectA,
                                                const struct rect_xywh *rectB)
{
    int left, top, right, bottom;

    if (rectA->width + rectA->x <= rectB->width + rectB->x)
    {
        right = rectB->width + rectB->x;
    }
    else
    {
        right = rectA->width + rectA->x;
    }

    if (rectA->x >= rectB->x)
    {
        left = rectB->x;
    }
    else
    {
        left = rectA->x;
    }

    outRect->width = right - left;

    if (rectA->height + rectA->y <= rectB->height + rectB->y)
    {
        bottom = rectB->height + rectB->y;
    }
    else
    {
        bottom = rectA->height + rectA->y;
    }

    if (rectA->y >= rectB->y)
    {
        top = rectB->y;
    }
    else
    {
        top = rectA->y;
    }

    outRect->height = bottom - top;
    outRect->x = left;
    outRect->y = top;

    return outRect;
}

int __cdecl rect_IntersectRect_5507E3(struct rect_xywh *result, const struct rect_xywh *rect1,
                                      const struct rect_xywh *rect2)
{
    int left, top, right, bottom;

    if (rect1->width + rect1->x >= rect2->width + rect2->x)
    {
        right = rect2->width + rect2->x;
    }
    else
    {
        right = rect1->width + rect1->x;
    }

    if (rect1->x <= rect2->x)
    {
        left = rect2->x;
    }
    else
    {
        left = rect1->x;
    }

    result->width = right - left;

    if (rect1->height + rect1->y >= rect2->height + rect2->y)
    {
        bottom = rect2->height + rect2->y;
    }
    else
    {
        bottom = rect1->height + rect1->y;
    }

    if (rect1->y <= rect2->y)
    {
        top = rect2->y;
    }
    else
    {
        top = rect1->y;
    }

    result->height = bottom - top;
    result->x = left;
    result->y = top;

    if (result->width <= 0 || result->height <= 0)
    {
        return -1;
    }
    else
    {
        return 0;
    }
}

int __cdecl rect_PointInRect_5508FB(const struct rect_xywh *rect, int x, int y)
{
    if (x < rect->x)
    {
        return 0;
    }

    if (y < rect->y)
    {
        return 0;
    }

    if (x < rect->width + rect->x)
    {
        return y < rect->height + rect->y;
    }

    return 0;
}
