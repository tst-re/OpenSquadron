#pragma once

/**
 * @file rect.h
 * @brief Axis-aligned rectangle type and helpers (bounding box, intersection,
 *        point test).
 *
 * A rectangle is an origin plus a size: {x, y, width, height}. The helpers are
 * used by the SWE dirty-rectangle merge, the GUI / sprite clipping paths and
 * every renderer that clips to a caller-supplied rectangle.
 *
 * Namespace prefix: rect_
 * Original source file: not known (the executable holds no assertion string
 * for it); the three functions sit next to each other at 0x5506F0..0x550949.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Rectangle as origin + size (not left/top/right/bottom).
 *
 * Original: rect_xywh (type #212, 16 bytes).
 */
struct rect_xywh {
    int x;       /**< +0x00, left edge */
    int y;       /**< +0x04, top edge (the world is Y-down) */
    int width;   /**< +0x08 */
    int height;  /**< +0x0C */
};
_Static_assert(sizeof(struct rect_xywh) == 16, "rect_xywh must be 16 bytes");

/**
 * @brief Bounding box of two rectangles.
 * @param outRect Receives the result.
 * @param rectA First rectangle.
 * @param rectB Second rectangle.
 * @return @p outRect.
 * @details outRect = smallest rectangle containing both inputs, computed per axis from the minimum
 *          origin and the maximum far edge (x + width, y + height). There is no empty-rectangle test: a
 *          zero-size input still contributes its origin. Each axis is read completely before its fields
 *          are written, so @p outRect may alias @p rectA or @p rectB.
 */
struct rect_xywh *__cdecl rect_UnionRect_5506F0(struct rect_xywh *outRect,
                                                struct rect_xywh *rectA,
                                                struct rect_xywh *rectB);

/**
 * @brief Intersection of two rectangles.
 * @param result Receives the intersection.
 * @param rect1 First rectangle.
 * @param rect2 Second rectangle.
 * @return 0 if the intersection is non-empty (width > 0 and height > 0), -1 otherwise.
 * @details result = overlap of @p rect1 and @p rect2, per axis from the maximum origin to the minimum
 *          far edge. @p result is written even when the rectangles do not overlap (width or height is
 *          then <= 0). Each axis is read completely before its fields are written, so @p result may
 *          alias @p rect1 or @p rect2; callers chain it as IntersectRect(&r, &r, clip) to clip in
 *          place.
 */
int __cdecl rect_IntersectRect_5507E3(struct rect_xywh *result,
                                      struct rect_xywh *rect1,
                                      struct rect_xywh *rect2);

/**
 * @brief Point-in-rectangle test (half-open).
 * @param rect Rectangle {x, y, width, height}.
 * @param x Point X.
 * @param y Point Y.
 * @return 1 if the point is inside the rectangle, 0 otherwise.
 * @details True when rect->x <= x < rect->x + rect->width and rect->y <= y < rect->y + rect->height.
 */
int __cdecl rect_PointInRect_5508FB(struct rect_xywh *rect, int x, int y);

#ifdef __cplusplus
}
#endif
