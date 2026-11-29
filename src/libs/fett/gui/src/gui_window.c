/**
 * @file gui_window.c
 * @brief gui window-object core: creation/teardown, the bi-sentinel
 *        window tree, coordinate maths, layout, and paint/composite.
 *
 * Original: Winobj.c (F:\\btm\\INSANE\\source\\WINDOW).
 *
 * Faithful-port notes:
 *  - Service slots are reached through the canonical insane vtables, so
 *    the original's short slot names (@c Alloc / @c Create / @c Free)
 *    map to the address-suffixed canonical names.
 *  - The EBX value the original passes to CreateWindow is never read (it
 *    only flows on to @c bitmap_Fill); the port has no parameter for it.
 *  - Window bitmaps get the module default palette (@ref
 *    gui_DefaultPalette_63AAC0, 0x63AAC0); it is a byte array here because
 *    no shared hal_color_rgba definition is visible to the gui headers.
 */

#include <stdint.h>
#include <string.h>

#include "gui_internal.h"
#include "insane/bitmap.h" /* bitmap_Fill_52EDE0, IntersectRect, UnionRect */

/* Winobj.c .rdata debug/diagnostic strings. */
static const char WINOBJ_C_63AEC0[] = "F:\\btm\\INSANE\\source\\WINDOW\\Winobj.c";
static const char CANNOT_ALLOCATE_WINDOW_OBJECT_63AEE8[] = "Cannot allocate Window Object";
static const char WINOBJ_C_63AF08[] = "F:\\btm\\INSANE\\source\\WINDOW\\Winobj.c";
static const char WINOBJ_C_63AF30[] = "F:\\btm\\INSANE\\source\\WINDOW\\Winobj.c";

/* Dirty-rect working set carried on RepaintRect's stack (625 rects =
 * 0x2710 bytes at ebp-0x2714). CompositeDirtyRects only splits a rect while
 * the count is below 0x26D (621) and adds at most 4 per split, so the
 * count never exceeds 625. */
#define GUI_DIRTY_RECT_CAP 625

//----- (00566880) --------------------------------------------------------
/** @brief Allocate and insert a new window object.
 *  Original: Winobj.c */
int __cdecl gui_CreateWindow_566880(struct gui_window **outWindow, struct gui_window *parent, int x, int y,
                                    int width, int height, gui_wndproc callback, int userData, int flags,
                                    struct insane_bitmap *bitmapHandle, int extraSize)
{
    int v13;
    struct gui_window *entry;

    if (outWindow == &gui_RootWindow_72B52C)
        gui_VideoSvc_72B55C->SetPalette_4E7E11((int *)gui_DefaultPalette_63AAC0);
    if (!parent)
        parent = gui_RootWindow_72B52C;
    entry = gui_MemorySvc_72B54C->Alloc_55032D(extraSize + 164, WINOBJ_C_63AEC0, 60);
    v13 = (entry != 0) - 1;
    if (entry == 0)
        return v13;
    memset(entry, 0, (size_t)(extraSize + 164));
    entry->origX = x;
    entry->origY = y;
    entry->origW = width;
    entry->origH = height;
    if (parent)
        gui_AdjustCoords_566CF2(&x, &y, &width, &height, parent, flags);
    v13 = (flags & 3) == 0;
    if ((flags & 3) == 0) {
        v13 = gui_BitmapSvc_72B540->Create_50D2C7(&bitmapHandle, width, height, 0);
        if (!v13) {
            bitmap_Fill_52EDE0(bitmapHandle, 0);
            bitmapHandle->rSlot.palette = (struct hal_color_rgba *)gui_DefaultPalette_63AAC0;
        }
    }
    if (v13) {
        gui_Share_72B560->Printf_50C66C(CANNOT_ALLOCATE_WINDOW_OBJECT_63AEE8);
        if (entry)
            gui_MemorySvc_72B54C->Free_550477(entry, WINOBJ_C_63AF08, 119);
        return v13;
    }
    if (parent) {
        if ((flags & 0x20000) != 0)
            list_Insert_550ABD(&entry->node,
                                             (struct list_node *)&parent->children.last, 1);
        else
            list_Insert_550ABD(&entry->node,
                                             (struct list_node *)&parent->children, 0);
    }
    list_Init_550A90(&entry->children);
    entry->extraData = &entry[1];
    entry->parent = parent;
    entry->posX = x;
    entry->posY = y;
    entry->sizeW = width;
    entry->sizeH = height;
    entry->callback = callback;
    entry->userData = userData;
    entry->flags = flags;
    entry->bitmapHandle = bitmapHandle;
    *outWindow = entry;
    gui_RecalcLayout_56797F(entry, 0);
    return 0;
}

//----- (00566ABD) --------------------------------------------------------
/** @brief Mark a window for deferred destruction. */
int __cdecl gui_DestroyWindow_566ABD(struct gui_window **windowPtr)
{
    int result;

    result = (int)(intptr_t)windowPtr;
    if (windowPtr && *windowPtr) {
        ++gui_DestroyPending_6D01CC;
        (*windowPtr)->flags |= 0x10u;
        result = (int)(intptr_t)*windowPtr;
        if (*windowPtr == gui_RootWindow_72B52C)
            gui_DestroyWindowRecursive_566BD1(windowPtr);
        *windowPtr = 0;
    }
    return result;
}

//----- (00566B25) --------------------------------------------------------
/** @brief Flush all windows pending deferred destruction. */
void __cdecl gui_FlushDestroy_566B25(void)
{
    if (gui_DestroyPending_6D01CC && gui_RootWindow_72B52C) {
        gui_DestroyPending_6D01CC = 0;
        while (gui_FlushDestroyOne_566B5A(gui_RootWindow_72B52C))
            ;
    }
}

//----- (00566B5A) --------------------------------------------------------
/** @brief Find and destroy one pending (flag 0x10) window, depth-first.
 *  Original: Winobj.c */
int __cdecl gui_FlushDestroyOne_566B5A(struct gui_window *window)
{
    struct gui_window *v2;
    struct gui_window *i;

    v2 = window;
    if (!window)
        return 0;
    if ((window->flags & 0x10) != 0) {
        gui_DestroyWindowRecursive_566BD1(&window);
        return 1;
    } else {
        for (i = (struct gui_window *)window->children.first; i != (struct gui_window *)&v2->children.last; i = (struct gui_window *)i->node.next) {
            if (gui_FlushDestroyOne_566B5A(i))
                return 1;
        }
        return 0;
    }
}

//----- (00566BD1) --------------------------------------------------------
/** @brief Recursively destroy a window and all of its children.
 *  Original: Winobj.c */
void __cdecl gui_DestroyWindowRecursive_566BD1(struct gui_window **windowPtr)
{
    int i;
    struct gui_window *childListTail;

    for (i = 0; i < 50; ++i) {
        if (gui_FocusHistory_6D0100[i] == *windowPtr)
            gui_FocusHistory_6D0100[i] = 0;
    }
    if (gui_InputWindow_72B534 == *windowPtr)
        gui_InputWindow_72B534 = 0;
    if (gui_FocusWindow_72B530 == *windowPtr)
        gui_SetFocus_5675FD(0);
    while ((struct gui_window *)(*windowPtr)->children.first != (struct gui_window *)&(*windowPtr)->children.last) {
        childListTail = (struct gui_window *)(*windowPtr)->children.first;
        gui_DestroyWindowRecursive_566BD1(&childListTail);
    }
    if ((*windowPtr)->parent)
        list_Unlink_550B29(&(*windowPtr)->node);
    if (((*windowPtr)->flags & 3) == 0) {
        gui_BitmapSvc_72B540->Free_50DAE8(&(*windowPtr)->bitmapHandle);
        gui_RepaintRect_567119(0, (struct rect_xywh *)&(*windowPtr)->posX, 0);
    }
    if (*windowPtr)
        gui_MemorySvc_72B54C->Free_550477(*windowPtr, WINOBJ_C_63AF30, 244);
    *windowPtr = 0;
}

//----- (00566CF2) --------------------------------------------------------
/** @brief Resolve geometry relative to the parent.
 *  Original: Winobj.c */
int __cdecl gui_AdjustCoords_566CF2(int *pX, int *pY, int *pWidth, int *pHeight, struct gui_window *parent,
                                    int flags)
{
    int result;
    int sizeH;
    int sizeW;

    result = 0;
    if (!parent) {
        result = (int)(intptr_t)gui_RootWindow_72B52C;
        parent = gui_RootWindow_72B52C;
    }
    if (parent) {
        sizeW = parent->sizeW;
        sizeH = parent->sizeH;
        if ((flags & 0x10000) != 0) {
            sizeW -= parent->marginRight + parent->marginLeft;
            sizeH -= parent->marginBottom + parent->marginTop;
        }
        if ((flags & 0x400) != 0)
            *pWidth = *pWidth * sizeW / 1000;
        if ((flags & 0x800) != 0)
            *pHeight = *pHeight * sizeH / 1000;
        if ((flags & 0x100) != 0)
            *pX = *pX * sizeW / 1000;
        if ((flags & 0x200) != 0)
            *pY = *pY * sizeH / 1000;
        result = flags & 0x1000;
        if ((flags & 0x1000) != 0) {
            result = (int)(intptr_t)pWidth;
            *pWidth += sizeW;
        }
        if ((flags & 0x2000) != 0) {
            result = sizeH + *pHeight;
            *pHeight = result;
        }
        if ((flags & 0x4000) != 0) {
            result = sizeW - *pWidth + *pX;
            *pX = result;
        }
        if ((flags & 0x8000) != 0) {
            result = sizeH - *pHeight + *pY;
            *pY = result;
        }
        if ((flags & 0x10000) != 0) {
            *pX += parent->marginLeft;
            result = (int)(intptr_t)parent;
            *pY += parent->marginTop;
        }
    }
    return result;
}

//----- (00566E9B) --------------------------------------------------------
/** @brief Set window margins and recalculate the layout of the window and its children. */
void __cdecl gui_SetMargins_566E9B(struct gui_window *window, int top, int bottom, int left, int right)
{
    window->marginTop = top;
    window->marginBottom = bottom;
    window->marginLeft = left;
    window->marginRight = right;
    gui_RecalcLayout_56797F(window, 0);
}

//----- (00566EE7) --------------------------------------------------------
/** @brief Mark a region for repaint (widgets redraw into their bitmaps). */
void __cdecl gui_InvalidateRect_566EE7(struct gui_window *window, struct rect_xywh *rect, int paintFlags)
{
    struct rect_xywh v4;
    struct gui_window *v5;

    v5 = window;
    if (!window)
        v5 = gui_RootWindow_72B52C;
    if (v5) {
        if (rect) {
            v4 = *rect;
            v4.x += v5->screen.x - v5->local.x;
            v4.y += v5->screen.y - v5->local.y;
            rect = &v4;
        }
        gui_PaintWindow_566F70(v5, rect, paintFlags);
    }
}

//----- (00566F70) --------------------------------------------------------
/** @brief Recursively paint a window and its children (back to front).
 *  Original: Winobj.c */
void __cdecl gui_PaintWindow_566F70(struct gui_window *window, struct rect_xywh *dirtyRect, int paintFlags)
{
    int v4;
    struct rect_xywh rect2;
    struct rect_xywh result;
    struct gui_window *i;
    int doInner;

    if ((window->flags & 0x10) == 0) {
        if (window->rootBitmap) {
            result.x = 0;
            result.y = 0;
            result.width = window->rootBitmap->width;
            result.height = window->rootBitmap->height;
            if (!dirtyRect) {
                doInner = 1;
            } else {
                rect2 = *dirtyRect;
                rect2.x += window->local.x - window->screen.x;
                rect2.y += window->local.y - window->screen.y;
                doInner = !rect_IntersectRect_5507E3(&result, &result, &rect2);
            }
            if (doInner) {
                if (!rect_IntersectRect_5507E3(&result, &result, &window->local)
                    && (!window->parent || (window->flags & 0x10000) == 0
                        || !rect_IntersectRect_5507E3(&result, &result, &window->parent->clientLocal))) {
                    if (window->callback) {
                        v4 = -(window != gui_FocusWindow_72B530);
                        v4 = (v4 & ~0xFF) | (v4 & 0xFC);
                        window->callback(window, 0, 0, window->userData, (char *)&result,
                                         paintFlags | (v4 + 4) | ((window->flags & 8) != 0 ? 2 : 0), 0, 0);
                    }
                }
            }
        }
        for (i = (struct gui_window *)window->children.last; i != (struct gui_window *)&window->children; i = (struct gui_window *)i->node.prev)
            gui_PaintWindow_566F70(i, dirtyRect, paintFlags);
    }
}

//----- (00567119) --------------------------------------------------------
/** @brief Composite bitmaps to the screen for a dirty region.
 *  Original: Winobj.c */
void __cdecl gui_RepaintRect_567119(struct gui_window *window, struct rect_xywh *rect, int paintFlags)
{
    int rectCount;
    struct rect_xywh result[GUI_DIRTY_RECT_CAP];
    struct gui_window *target;

    target = window;
    rectCount = 1;
    if (gui_RootWindow_72B52C) {
        if (!target)
            target = gui_RootWindow_72B52C;
        if (rect) {
            if (rect_IntersectRect_5507E3(&result[0], rect, &target->screen))
                return;
        } else {
            result[0] = target->screen;
        }
        while (target->parent && (target->flags & 2) != 0)
            target = target->parent;
        gui_CompositeDirtyRects_5671EE(target, target, result, &rectCount, paintFlags);
    }
}

//----- (005671EE) --------------------------------------------------------
/** @brief Composite dirty rects via subdivision (front to back).
 *  Original: Winobj.c */
void __cdecl gui_CompositeDirtyRects_5671EE(struct gui_window *window, struct gui_window *target,
                                            struct rect_xywh *dirtyRects, int *rectCount, int paintFlags)
{
    struct rect_xywh *p_screen;
    struct rect_xywh *v7;
    struct rect_xywh *v8;
    struct rect_xywh *v9;
    struct gui_window *v10;
    int v11;
    int v12;
    int v13;
    int v14;
    struct rect_xywh result;
    int j;
    int v17;
    struct gui_window *v18;
    struct gui_window *i;

    v18 = window;
    if (*rectCount) {
        if (!(v18->flags & 0x10)) {
            for (i = (struct gui_window *)v18->children.first; i != (struct gui_window *)&v18->children.last; i = (struct gui_window *)i->node.next) {
                if (target == v18)
                    v10 = i;
                else
                    v10 = target;
                gui_CompositeDirtyRects_5671EE(i, v10, dirtyRects, rectCount, paintFlags);
            }
            if (v18->bitmapHandle) {
                if ((v18->flags & 2) == 0) {
                    if (v18 == target) {
                        for (j = 0; j < *rectCount; ++j) {
                            if (!rect_IntersectRect_5507E3(&result, &dirtyRects[j], &v18->screen))
                                gui_VideoSvc_72B55C->Blit_4E7BA9(v18->bitmapHandle,
                                                                 v18->screen.x - v18->local.x,
                                                                 v18->screen.y - v18->local.y, &result);
                        }
                    }
                    v17 = *rectCount;
                    while (v17) {
                        /* Unsigned compare (567337 jnb). Quirk: at 621+ rects the front rect is
                         * dropped without being split (5675E2), so parts of it may not repaint. */
                        if ((unsigned int)*rectCount < 0x26D) {
                            v11 = v18->screen.y - dirtyRects->y;
                            if (v11 > 0) {
                                dirtyRects[*rectCount] = *dirtyRects;
                                dirtyRects[*rectCount].height = v11;
                                if (!rect_IntersectRect_5507E3(&dirtyRects[*rectCount], &dirtyRects[*rectCount],
                                                                 dirtyRects))
                                    ++*rectCount;
                            }
                            v12 = dirtyRects->height + dirtyRects->y - v18->screen.y - v18->screen.height;
                            if (v12 > 0) {
                                dirtyRects[*rectCount] = *dirtyRects;
                                dirtyRects[*rectCount].y = v18->screen.height + v18->screen.y;
                                dirtyRects[*rectCount].height = v12;
                                if (!rect_IntersectRect_5507E3(&dirtyRects[*rectCount], &dirtyRects[*rectCount],
                                                                 dirtyRects))
                                    ++*rectCount;
                            }
                            v13 = v18->screen.x - dirtyRects->x;
                            if (v13 > 0) {
                                p_screen = &v18->screen;
                                v7 = &dirtyRects[*rectCount];
                                v7->x = v18->screen.x;
                                v7->y = p_screen->y;
                                v7->width = p_screen->width;
                                v7->height = p_screen->height;
                                dirtyRects[*rectCount].x = dirtyRects->x;
                                dirtyRects[*rectCount].width = v13;
                                if (!rect_IntersectRect_5507E3(&dirtyRects[*rectCount], &dirtyRects[*rectCount],
                                                                 dirtyRects))
                                    ++*rectCount;
                            }
                            v14 = dirtyRects->width + dirtyRects->x - v18->screen.x - v18->screen.width;
                            if (v14 > 0) {
                                v8 = &v18->screen;
                                v9 = &dirtyRects[*rectCount];
                                v9->x = v18->screen.x;
                                v9->y = v8->y;
                                v9->width = v8->width;
                                v9->height = v8->height;
                                dirtyRects[*rectCount].x = v18->screen.width + v18->screen.x;
                                dirtyRects[*rectCount].width = v14;
                                if (!rect_IntersectRect_5507E3(&dirtyRects[*rectCount], &dirtyRects[*rectCount],
                                                                 dirtyRects))
                                    ++*rectCount;
                            }
                        }
                        memmove(dirtyRects, &dirtyRects[1], (size_t)(16 * (*rectCount - 1)));
                        --v17;
                        *rectCount = *rectCount - 1;
                    }
                }
            }
        }
    }
}

//----- (005675F3) --------------------------------------------------------
/** @brief Get the currently focused window. */
struct gui_window *__cdecl gui_GetFocus_5675F3(void)
{
    return gui_FocusWindow_72B530;
}

//----- (00567827) --------------------------------------------------------
/** @brief Move a window and blit the union of the old and the new screen rect. */
void __cdecl gui_MoveWindow_567827(struct gui_window *window, int x, int y, char mode)
{
    struct rect_xywh outRect;

    outRect = window->screen;
    if ((mode & 2) != 0) {
        window->posX += x;
        window->posY += y;
    } else if ((mode & 1) != 0) {
        window->posX = window->screen.x + x - window->local.x;
        window->posY = window->screen.y + y - window->local.y;
    } else {
        window->posX = x;
        window->posY = y;
    }
    gui_RecalcLayout_56797F(window, 0);
    rect_UnionRect_5506F0(&outRect, &outRect, &window->screen);
    gui_RepaintRect_567119(0, &outRect, 0);
}

//----- (005678FB) --------------------------------------------------------
/** @brief Resize a window and trigger a full redraw. */
void __cdecl gui_ResizeWindow_5678FB(struct gui_window *window, int width, int height)
{
    struct rect_xywh outRect;

    outRect = window->screen;
    window->sizeW = width;
    window->sizeH = height;
    gui_RecalcLayout_56797F(window, 1);
    gui_InvalidateRect_566EE7(window, 0, 0);
    rect_UnionRect_5506F0(&outRect, &outRect, &window->screen);
    gui_RepaintRect_567119(0, &outRect, 0);
}

//----- (0056797F) --------------------------------------------------------
/** @brief Recalculate local/screen/client coordinates for a window.
 *  Original: Winobj.c */
void __cdecl gui_RecalcLayout_56797F(struct gui_window *window, int resizeBitmap)
{
    struct insane_bitmap *bitmapHandle;
    struct insane_bitmap *bitmap;
    struct gui_window *i;

    if (window) {
        if (resizeBitmap && window->bitmapHandle
            && !gui_BitmapSvc_72B540->Create_50D2C7(&bitmap, window->sizeW, window->sizeH, 0)) {
            bitmap->rSlot.palette = (struct hal_color_rgba *)gui_DefaultPalette_63AAC0;
            gui_BitmapSvc_72B540->Free_50DAE8(&window->bitmapHandle);
            window->bitmapHandle = bitmap;
        }
        window->local.x = 0;
        window->local.y = 0;
        window->local.width = window->sizeW;
        window->local.height = window->sizeH;
        window->screen.x = 0;
        window->screen.y = 0;
        window->screen.width = window->sizeW;
        window->screen.height = window->sizeH;
        for (i = window; i && (i->flags & 2) != 0; i = i->parent) {
            window->local.x += i->posX;
            window->local.y += i->posY;
            window->screen.x += i->posX;
            window->screen.y += i->posY;
        }
        if (i)
            bitmapHandle = i->bitmapHandle;
        else
            bitmapHandle = 0;
        window->rootBitmap = bitmapHandle;
        while (i) {
            window->screen.x += i->posX;
            window->screen.y += i->posY;
            i = i->parent;
        }
        window->clientScreen.x = window->marginLeft + window->screen.x;
        window->clientScreen.y = window->marginTop + window->screen.y;
        window->clientScreen.width = window->screen.width - window->marginLeft - window->marginRight;
        window->clientScreen.height = window->screen.height - window->marginTop - window->marginBottom;
        window->clientLocal.x = window->marginLeft + window->local.x;
        window->clientLocal.y = window->marginTop + window->local.y;
        window->clientLocal.width = window->local.width - window->marginLeft - window->marginRight;
        window->clientLocal.height = window->local.height - window->marginTop - window->marginBottom;
        gui_RecalcLayoutChildren_567BE3(window, resizeBitmap);
    }
}

//----- (00567BE3) --------------------------------------------------------
/** @brief Recursively recalculate layout for all children.
 *  Quirk: the re-created bitmaps are not cleared (567D62).
 *  Original: Winobj.c */
void __cdecl gui_RecalcLayoutChildren_567BE3(struct gui_window *parent, int resize)
{
    int *p_posX;
    int v3;
    struct insane_bitmap *v4;
    int sizeH;
    int sizeW;
    int pX;
    int pY;
    int pWidth;
    int pHeight;
    struct gui_window *v11;
    struct gui_window *i;

    if (parent && (parent->flags & 0x10) == 0) {
        for (i = (struct gui_window *)parent->children.first; i != (struct gui_window *)&parent->children.last; i = (struct gui_window *)i->node.next) {
            v11 = i;
            if (resize && v11->parent) {
                sizeW = v11->sizeW;
                sizeH = v11->sizeH;
                pX = v11->origX;
                pY = v11->origY;
                pWidth = v11->origW;
                pHeight = v11->origH;
                gui_AdjustCoords_566CF2(&pX, &pY, &pWidth, &pHeight, v11->parent, v11->flags);
                if (pWidth < 2)
                    pWidth = 2;
                if (pHeight < 2)
                    pHeight = 2;
                if (v11->callback)
                    /* LAYOUT passes pointers through the int argument slots of gui_wndproc. */
                    v3 = v11->callback(v11, 4, 0, v11->userData, (char *)&v11->posX, (int)(intptr_t)&pX,
                                       (int)(intptr_t)v11->parent, (int)(intptr_t)&v11->parent->posX);
                else
                    v3 = 0;
                if (v3 != 1) {
                    p_posX = &v11->posX;
                    v11->posX = pX;
                    p_posX[1] = pY;
                    p_posX[2] = pWidth;
                    p_posX[3] = pHeight;
                }
                if (v11->bitmapHandle && (v11->sizeW != sizeW || v11->sizeH != sizeH)
                    && !gui_BitmapSvc_72B540->Create_50D2C7(&v4, v11->sizeW, v11->sizeH, 0)) {
                    v4->rSlot.palette = (struct hal_color_rgba *)gui_DefaultPalette_63AAC0;
                    gui_BitmapSvc_72B540->Free_50DAE8(&v11->bitmapHandle);
                    v11->bitmapHandle = v4;
                }
            }
            v11->screen = *(struct rect_xywh *)&v11->posX;
            v11->local = v11->screen;
            v11->screen.x += parent->screen.x;
            v11->screen.y += parent->screen.y;
            if ((v11->flags & 2) != 0) {
                v11->rootBitmap = parent->rootBitmap;
                v11->local.x += parent->local.x;
                v11->local.y += parent->local.y;
            } else {
                v11->rootBitmap = v11->bitmapHandle;
                v11->local.x = 0;
                v11->local.y = 0;
            }
            v11->clientScreen.x = v11->marginLeft + v11->screen.x;
            v11->clientScreen.y = v11->marginTop + v11->screen.y;
            v11->clientScreen.width = v11->screen.width - v11->marginLeft - v11->marginRight;
            v11->clientScreen.height = v11->screen.height - v11->marginTop - v11->marginBottom;
            v11->clientLocal.x = v11->marginLeft + v11->local.x;
            v11->clientLocal.y = v11->marginTop + v11->local.y;
            v11->clientLocal.width = v11->local.width - v11->marginLeft - v11->marginRight;
            v11->clientLocal.height = v11->local.height - v11->marginTop - v11->marginBottom;
            gui_RecalcLayoutChildren_567BE3(v11, resize);
        }
    }
}

//----- (00567F40) --------------------------------------------------------
/** @brief Button height = max(minHeight, label text height). */
int __cdecl gui_CalcButtonHeight_567F40(int minHeight, char *label)
{
    int textHeight;

    if (label && (textHeight = gui_TextSvc_72B554->MeasureHeightFull_553EEA((struct text_font *)gui_Font_72B520, (unsigned char *)label), textHeight > minHeight))
        return textHeight;
    else
        return minHeight;
}

//----- (00567F78) --------------------------------------------------------
/** @brief Button width = max(minWidth, padding + label text width). */
int __cdecl gui_CalcButtonWidth_567F78(int minWidth, char *label)
{
    int padding;
    int totalWidth;

    if (label) {
        if (8 * gui_RootWindow_72B52C->screen.width / 320 >= 16)
            padding = 8 * gui_RootWindow_72B52C->screen.width / 320;
        else
            padding = 16;
        totalWidth = padding + gui_TextSvc_72B554->MeasureWidthFull_55385E((struct text_font *)gui_Font_72B520, (unsigned char *)label);
        if (totalWidth > minWidth)
            return totalWidth;
    }
    return minWidth;
}

//----- (00567FEC) --------------------------------------------------------
/** @brief Dialog button callback: sets the exit flag on CLICK (msg 5). */
int __cdecl gui_DialogButtonCallback_567FEC(struct gui_window *window, int msg, int submsg, int *exitFlag)
{
    (void)window;
    (void)submsg;
    if (msg == 5)
        *exitFlag = 1;
    return 0;
}

//----- (00568002) --------------------------------------------------------
/** @brief Dialog panel callback: sets the exit flag on the close button. */
int __cdecl gui_DialogPanelCallback_568002(struct gui_window *window, int msg, int submsg, int *exitFlag)
{
    (void)window;
    if (msg == 5 && submsg == 30)
        *exitFlag = 1;
    return 0;
}
