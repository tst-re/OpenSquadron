#pragma once

/**
 * @file rogueVideo_internal.h
 * @brief File-scope state and internal functions of the rogue video module
 *        (shared between rogueVideo.c, rogueVideo_ext.c and the tests).
 *
 * Original source file: D:\Scoundrel\Libs\crazyBastard\source\videoRogue\Pcvidi.c
 */

#include <stddef.h>

#include <windows.h>

#include "rogue/video.h"
#include "hal/surface.h"
#include "insane/bitmap.h"
#include "insane/memory.h"
#include "insane/timer.h"

#ifdef __cplusplus
extern "C" {
#endif

_Static_assert(offsetof(struct rogueVideo_SpriteSlot, rect) == 0x0C, "SpriteSlot.rect @ 0x0C");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, drawnRect) == 0x1C, "SpriteSlot.drawnRect @ 0x1C");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, blitOverlap) == 0x2C, "SpriteSlot.blitOverlap @ 0x2C");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, userParam) == 0x3C, "SpriteSlot.userParam @ 0x3C");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, busy) == 0x44, "SpriteSlot.busy @ 0x44");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, visible) == 0x48, "SpriteSlot.visible @ 0x48");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, dirty) == 0x4C, "SpriteSlot.dirty @ 0x4C");
_Static_assert(offsetof(struct rogueVideo_SpriteSlot, palette) == 0x58, "SpriteSlot.palette @ 0x58");

/* ------------------------------------------------------------------ */
/*  Module state (defined in rogueVideo.c)                             */
/* ------------------------------------------------------------------ */

extern struct rogueVideo_SpriteSlot  rogueVideo_SpriteSlots_653BE0[10];
extern int                           rogueVideo_SpritesDirty_656750;
extern int                           rogueVideo_SpriteTimerId_656754;
extern int                           rogueVideo_SpriteTimerRefCount_656758;
extern struct hal_lock_info          rogueVideo_LockInfo_657B60;
extern uint16_t                      rogueVideo_LockedWidth_657B7C;
extern struct lec_share             *rogueVideo_Share_657B80;
extern unsigned char                 rogueVideo_BrightnessLUT_657B88[256];
extern uint16_t                      rogueVideo_LockedHeight_657C88;
extern void                         *rogueVideo_Config_657CB0;
extern HANDLE                        rogueVideo_Mutex_657CB4;
extern int                           rogueVideo_SurfaceLocked_657CB8;
extern char                          rogueVideo_BufferMode_657CBC;
extern int                           rogueVideo_LockCount_657CC4;
extern struct memory_buffers_vtable *rogueVideo_MemoryService_708160;
extern struct timer_vtable          *rogueVideo_TimerService_708164;
extern unsigned int                  rogueVideo_Palette_708180[256];
extern struct insane_bitmap_vtable  *rogueVideo_BitmapService_7085E8;
extern int                           rogueVideo_DisplayMode_609A9C;
extern int                           rogueVideo_InitFinalizeResult_609AA0;
extern int                           rogueVideo_BrightnessLevel_609AA4;

/**
 * @brief Pointer to the game's display tile table (8-byte entries
 *        struct game_display_tile {materialHandle; dirty}, game/display.h),
 *        freed by FreeBuffers through MEMORY.workspace.
 *
 * The storage is defined in rogueVideo.c (rogue sits below game in the
 * library graph; the element type stays incomplete here); the game's display
 * code references this symbol with an extern declaration.
 *
 * Original: game_DisplayTiles_703540
 */
struct game_display_tile;
extern struct game_display_tile *game_DisplayTiles_703540;

/* ------------------------------------------------------------------ */
/*  Internal functions                                                 */
/* ------------------------------------------------------------------ */

int  rogueVideo_IsSurfaceLocked_4E78EA(void);
int  rogueVideo_LockSurface_4E78F4(void);
int  rogueVideo_UnlockSurface_4E7948(void);
int  rogueVideo_Initialize_4E796D(int displayMode);
void rogueVideo_FreeBuffers_4E7B45(void);
int  __cdecl rogueVideo_ApplyPalette_4E7F0B(int *palette, int startIndex, int count);
int  __cdecl rogueVideo_InitFinalizeStub_4E8039(void);
int  rogueVideo_InitSpriteTimer_4E67B3(void);
void rogueVideo_FreeSpriteTimer_4E681B(void);
void rogueVideo_TrimTransparentEdges_4E6128(struct rect_xywh *rect, struct insane_bitmap *bitmap);
void rogueVideo_UpdateSprites_4E6854(unsigned int ebxCtx);
void rogueVideo_UpdateSpriteBackgrounds_4E6F87(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *blitRect);
void rogueVideo_RestoreAndUpdateSprites_4E72E8(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY);
void rogueVideo_RestoreSpriteBackgrounds_4E74B9(unsigned int ebxCtx, struct insane_bitmap *grabBitmap, int dstX, int dstY, struct rect_xywh *grabRect);
void rogueVideo_BlitLookupRect_4E8043(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, int srcX, int srcY, unsigned int width, int height, int *convTable);
void rogueVideo_GrabRect_4E8198(unsigned int ebxCtx, struct insane_bitmap *dstBitmap, int dstX, int dstY, int srcX, int srcY, unsigned int width, int height);

#ifdef __cplusplus
}
#endif
