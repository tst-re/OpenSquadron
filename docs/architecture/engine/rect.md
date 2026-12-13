# rect: rectangle helpers

The rect library gives the engine one rectangle type and three operations on it:
bounding box, intersection and point test. The view framework, the GUI and the 2D
renderers use it to merge dirty regions and to clip drawing to a rectangle.

Source: `src/libs/engine/core/rect/` (main header: `src/libs/engine/core/rect/include/rect/rect.h`).

## Boundaries

- Uses: nothing (no other engine library, no C runtime calls).
- Used by: the view and GUI framework (`src/libs/fett`: dirty rectangles, windows, scroll
  bars, map and radar views, sprite drawing), the page and animation resources
  (`src/libs/insane/anim/pageres`), the game's 2D video output (`src/libs/roguepc/rogue`)
  and `scoundrel_api`.

## Data flow

```mermaid
flowchart LR
    a[Rectangle A] --> union[rect_UnionRect_5506F0] --> box[Bounding box]
    b[Rectangle B] --> union
    a --> inter[rect_IntersectRect_5507E3] --> clip[Overlap + empty flag]
    b --> inter
    p[Point x, y] --> pt[rect_PointInRect_5508FB] --> hit[0 or 1]
    a --> pt
```

The functions only read their inputs and write the caller's output; they keep no state.

## Key types

| Type | Purpose |
|------|---------|
| `struct rect_xywh` | Origin plus size: `x`, `y` (top-left corner, Y grows down), `width`, `height`; four `int`, 16 bytes. Owned by the caller. |

## Entry points

| Function | Purpose |
|----------|---------|
| `rect_UnionRect_5506F0` | Smallest rectangle that contains both inputs. |
| `rect_IntersectRect_5507E3` | Overlap of two rectangles; returns 0 when it is not empty, -1 otherwise. |
| `rect_PointInRect_5508FB` | 1 when a point lies inside the rectangle, 0 otherwise. |

Details of each contract are in the Doxygen comments of `rect.h`.

## Lifecycle

None: no initialisation, no per-frame work, nothing to release.

## Threading

No shared state; the functions are safe to call from any thread on rectangles the caller owns.

## Differences from the original

None.

## Tests

`src/tests/rect/test_rect.c` covers the type layout, union, intersection (including aliasing
and chained clips) and the point test.

## See also

- [README: Tests](../../../README.md#tests): how to build and run the unit tests.
