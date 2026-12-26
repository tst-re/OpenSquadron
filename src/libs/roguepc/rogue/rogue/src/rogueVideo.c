/**
 * @file rogueVideo.c
 * @brief Rogue Video module -- @c VIDEO=rogue and @c SPRITE=rogue services:
 *        surface lock, palette and brightness, blits between bitmaps and the
 *        locked primary surface, and the ten-slot software sprite layer.
 *
 * Locking: Lock / Unlock wrap a Win32 mutex and a nesting counter; the first
 * level locks the HAL primary surface (LockSurface) and the last Unlock
 * releases it. A failed first-level lock returns 0 with the mutex still held;
 * the caller's Unlock releases it.
 *
 * Sprites: each slot keeps the saved background under the sprite
 * (backgroundBitmap) and a compose buffer (composeBitmap = background +
 * sprite). UpdateSprites, run by the one-shot sprite timer and by the menu
 * frame loop, applies the requested show / hide / move. Every BlitLookup that
 * is not issued by the sprite layer itself (spritePass == 0) first stores the
 * blitted pixels as the new background of each overlapped sprite and paints
 * the sprite into the source bitmap (UpdateSpriteBackgrounds), then restores
 * the source (RestoreAndUpdateSprites). Grab pastes the saved backgrounds into
 * the grabbed bitmap so a grab never contains sprites.
 *
 * Original source file: D:\Scoundrel\Libs\crazyBastard\source\videoRogue\Pcvidi.c
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "rogue/menu_screen.h"
#include "rogue/video.h"
#include "internal/rogueVideo_internal.h"

#include "lecshare/log.h"
#include "lecshare/types.h"

#include "insane/bitmap.h"
#include "insane/memory.h"
#include "insane/timer.h"

#include "hal/state.h"     /* hal_SetGammaCorrection_56EAD0 */
#include "hal/surface.h"   /* hal_LockSurface_56EF80 / hal_UnlockSurface_56EFD0 */
#include "gsys/log.h"      /* gsys_ReportFatalAssert */

/* Original _assert(msg, file, line). */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* rect_IntersectRect_5507E3 (insane support range) is used through a
 * body-identical local copy at the end of this file; rect.lib exports the
 * same function (rect/rect.h). */
static int insane_IntersectRect_5507E3_local(struct rect_xywh *result,
                                             struct rect_xywh *rect1,
                                             struct rect_xywh *rect2);
#define rect_IntersectRect_5507E3 insane_IntersectRect_5507E3_local

/* ------------------------------------------------------------------ */
/*  Module state                                                       */
/* ------------------------------------------------------------------ */

struct rogueVideo_SpriteSlot  rogueVideo_SpriteSlots_653BE0[10];
int                           rogueVideo_SpritesDirty_656750;
int                           rogueVideo_SpriteTimerId_656754;
int                           rogueVideo_SpriteTimerRefCount_656758;
struct hal_lock_info          rogueVideo_LockInfo_657B60;
uint16_t                      rogueVideo_LockedWidth_657B7C;
struct lec_share             *rogueVideo_Share_657B80;
unsigned char                 rogueVideo_BrightnessLUT_657B88[256];
uint16_t                      rogueVideo_LockedHeight_657C88;
void                         *rogueVideo_Config_657CB0;
HANDLE                        rogueVideo_Mutex_657CB4;
int                           rogueVideo_SurfaceLocked_657CB8;
char                          rogueVideo_BufferMode_657CBC;
int                           rogueVideo_LockCount_657CC4;
struct memory_buffers_vtable *rogueVideo_MemoryService_708160;
struct timer_vtable          *rogueVideo_TimerService_708164;
unsigned int                  rogueVideo_Palette_708180[256];
struct rogueVideo_screen      rogueVideo_Screen_708580;
struct insane_bitmap_vtable  *rogueVideo_BitmapService_7085E8;
int                           rogueVideo_DisplayMode_609A9C = 19;
int                           rogueVideo_InitFinalizeResult_609AA0 = 1;
int                           rogueVideo_BrightnessLevel_609AA4 = 128;

/* Storage of the game's display tile table pointer (see rogueVideo_internal.h). */
struct game_display_tile *game_DisplayTiles_703540;

/* ------------------------------------------------------------------ */
/*  String literals (one array per .rdata address; LecShare strips     */
/*  whitespace from registered names in place, so they are writable).  */
/* ------------------------------------------------------------------ */

static char LECMODULE_ROGUE_VIDEO_609AA8[] = "LECMODULE=rogue_video";
static char VIDEO_ROGUE_609AC0[]           = "VIDEO=rogue";
static char SPRITE_ROGUE_609ACC[]          = "SPRITE=rogue";
static char SPRITE_ROGUE_609ADC[]          = "SPRITE=rogue";
static char VIDEO_ROGUE_609AEC[]           = "VIDEO=rogue";
static char LECMODULE_ROGUE_VIDEO_609AF8[] = "LECMODULE=rogue_video";

static const char MEMORY_WORKSPACE_609B10[]    = "MEMORY.workspace";
static const char TIMER_SPRITE_THREAD_609B24[] = "TIMER.sprite_thread";
static const char BITMAP_WORKSPACE_609B38[]    = "BITMAP.workspace";

static const char VIDEO_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_609B4C[] =
    "Video Module: Cannot allocate memory services.";
static const char VIDEO_MODULE_CANNOT_ALLOCATE_TIMER_SERVICES_609B7C[] =
    "Video Module: Cannot allocate timer services.";
static const char VIDEO_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_609BAC[] =
    "Video Module: Cannot allocate bitmap services.";
static const char CANNOT_ALLOCATE_SPRITE_TIMER_609BDC[] = "Cannot allocate sprite timer";

static const char VID_SPRITE_HANDLER_609A14[] = "vid_sprite_handler";
static const char VID_SPRITE_HANDLER_609A28[] = "vid_sprite_handler";
static const char VIDEO_INITIALIZE_609C40[]   = "video_Initialize";
static const char VIDEO_INITIALIZE_609CE8[]   = "video_Initialize";
static const char VID_VIDEO_BLITLOOKUP_609D38[] = "vid_video_BlitLookup";
static const char VID_VIDEO_BLITLOOKUP_609D50[] = "vid_video_BlitLookup";
static const char VID_VIDEO_GRAB_609D68[]     = "vid_video_Grab";
static const char VID_VIDEO_GRAB_609D78[]     = "vid_video_Grab";
static const char VIDEO_SET_GAMMA_609DF8[]    = "video_SetGamma";
static const char VIDEO_SET_GAMMA_609E08[]    = "video_SetGamma";
static const char VIDEO_USE_BUFFER_609E18[]   = "video_useBuffer";
static const char VIDEO_USE_BUFFER_609E28[]   = "video_useBuffer";

static const char PCVIDI_C_609C54[] = "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c";
static const char PCVIDI_C_609CFC[] = "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c";
static char       PCVIDI_C_609D88[] = "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c";
static const char LOCKINFO_FORMAT_FLAGS_EQ_HAL_TEXFORM_RGBA_OR_LOCKINFO_FORMAT_FLAGS_EQ_HAL_TEXFORM_GRAY_609C90[] =
    "lockInfo.format.flags == HAL_TEXFORM_RGBA || lockInfo.format.flags == HAL_TEXFORM_GRAY";
static char _S_D_VID_PALETTESHOWRANGE_INDEX_OUT_OF_RANGE_609DC4[] =
    "%s, %d:  vid_PaletteShowRange() index out of range.";

/* ------------------------------------------------------------------ */
/*  Service vtables                                                    */
/* ------------------------------------------------------------------ */

/** Original: rogueVideo_ModuleVtable (0x609A40). */
struct lec_module_vtable rogueVideo_ModuleVtable_609A40 = {
    &rogueVideo_InitVideoModule_4E7640,
    &rogueVideo_Shutdown_4E76F3,
    &rogueVideo_Startup_4E772A,
    &rogueVideo_Cleanup_4E7821
};

/** Original: rogueVideo_VideoVtable (0x609A50). The three blit slots are
 *  installed by InitVideoModule (cdecl bridges, see below). */
struct rogueVideo_vtable rogueVideo_VideoVtable_609A50 = {
    &rogueVideo_GetBounds_4E7B79,
    &rogueVideo_GetInfo_4E7B9F,
    NULL,  /* Blit_4E7BA9 */
    NULL,  /* Grab_4E7CFE */
    &rogueVideo_SetPalette_4E7E11,
    &rogueVideo_SetPaletteRange_4E7E29,
    &rogueVideo_FillPaletteRange_4E7F12,
    &rogueVideo_GetPalette_4E7F87,
    &rogueVideo_SetBrightness_4E7F91,
    &rogueVideo_GetBrightness_4E802F,
    NULL   /* BlitLookup_4E7BC8 */
};

/** Original: rogueVideo_SpriteVtable (0x609A80). SetImage is installed by
 *  InitVideoModule (cdecl bridge, see below). */
struct rogueSprite_vtable rogueVideo_SpriteVtable_609A80 = {
    &rogueVideo_CreateSprite_4E5E00,
    &rogueVideo_SpriteFree_4E5FFD,
    NULL,  /* SetImage_4E636D */
    &rogueVideo_SpriteGetBitmap_4E6615,
    &rogueVideo_SpriteShow_4E662C,
    &rogueVideo_SpriteHide_4E6669,
    &rogueVideo_SpriteSetPosition_4E66A6
};

/* Entry bridges (not in the binary): the vtable slots are cdecl, the bodies take the
 * forwarded EBX value as a leading parameter. The bridges pass 0. */
static int __cdecl rogueVideo_Blit_vtable(struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect) {
    return rogueVideo_Blit_4E7BA9(0u, srcBitmap, dstX, dstY, clipRect);
}

static int __cdecl rogueVideo_Grab_vtable(struct insane_bitmap *dstBitmap, int screenX, int screenY, struct rect_xywh *clipRect) {
    return rogueVideo_Grab_4E7CFE(0u, dstBitmap, screenX, screenY, clipRect);
}

static int __cdecl rogueVideo_BlitLookup_vtable(struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect, int *convTable) {
    return rogueVideo_BlitLookup_4E7BC8(0u, srcBitmap, dstX, dstY, clipRect, convTable);
}

static int __cdecl rogueVideo_SpriteSetImage_vtable(int spriteId, struct insane_bitmap *srcBitmap, struct rect_xywh *srcRect) {
    return rogueVideo_SpriteSetImage_4E636D(0u, spriteId, srcBitmap, srcRect);
}

/* ------------------------------------------------------------------ */
/*  Module lifecycle                                                   */
/* ------------------------------------------------------------------ */

int __cdecl rogueVideo_InitVideoModule_4E7640(struct lec_share *share, void *param) {
    rogueVideo_Share_657B80 = share;
    rogueVideo_Config_657CB0 = param;

    /* Install the cdecl entry bridges (see above). */
    rogueVideo_VideoVtable_609A50.Blit_4E7BA9       = &rogueVideo_Blit_vtable;
    rogueVideo_VideoVtable_609A50.Grab_4E7CFE       = &rogueVideo_Grab_vtable;
    rogueVideo_VideoVtable_609A50.BlitLookup_4E7BC8 = &rogueVideo_BlitLookup_vtable;
    rogueVideo_SpriteVtable_609A80.SetImage_4E636D  = &rogueVideo_SpriteSetImage_vtable;

    share->RegisterService_50BB16(LECMODULE_ROGUE_VIDEO_609AA8, &rogueVideo_ModuleVtable_609A40);
    rogueVideo_Share_657B80->RegisterService_50BB16(VIDEO_ROGUE_609AC0, &rogueVideo_VideoVtable_609A50);
    rogueVideo_Share_657B80->RegisterService_50BB16(SPRITE_ROGUE_609ACC, &rogueVideo_SpriteVtable_609A80);
    return 0;
}

int __cdecl rogueVideo_Configure_4E7696(int command, ...) {
    va_list args;

    va_start(args, command);
    while (command) {
        if (command != 1) {
            va_end(args);
            return -1;
        }
        rogueVideo_DisplayMode_609A9C = va_arg(args, int);
        command = va_arg(args, int);
    }
    va_end(args);
    return 0;
}

int rogueVideo_Shutdown_4E76F3(void) {
    rogueVideo_Share_657B80->UnregisterService_50BBDE(SPRITE_ROGUE_609ADC);
    rogueVideo_Share_657B80->UnregisterService_50BBDE(VIDEO_ROGUE_609AEC);
    return rogueVideo_Share_657B80->UnregisterService_50BBDE(LECMODULE_ROGUE_VIDEO_609AF8);
}

int rogueVideo_Startup_4E772A(void) {
    int result;

    rogueVideo_MemoryService_708160 = (struct memory_buffers_vtable *)
        rogueVideo_Share_657B80->GetService_50BC78(MEMORY_WORKSPACE_609B10, rogueVideo_Config_657CB0);
    rogueVideo_TimerService_708164 = (struct timer_vtable *)
        rogueVideo_Share_657B80->GetService_50BC78(TIMER_SPRITE_THREAD_609B24, rogueVideo_Config_657CB0);
    rogueVideo_BitmapService_7085E8 = (struct insane_bitmap_vtable *)
        rogueVideo_Share_657B80->GetService_50BC78(BITMAP_WORKSPACE_609B38, rogueVideo_Config_657CB0);

    if (!rogueVideo_MemoryService_708160) {
        rogueVideo_Share_657B80->Printf_50C66C(VIDEO_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_609B4C);
        return -1;
    }
    if (!rogueVideo_TimerService_708164) {
        rogueVideo_Share_657B80->Printf_50C66C(VIDEO_MODULE_CANNOT_ALLOCATE_TIMER_SERVICES_609B7C);
        return -1;
    }
    if (!rogueVideo_BitmapService_7085E8) {
        rogueVideo_Share_657B80->Printf_50C66C(VIDEO_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_609BAC);
        return -1;
    }
    result = rogueVideo_Initialize_4E796D(rogueVideo_DisplayMode_609A9C);
    if (result) {
        return result;
    }
    result = rogueVideo_InitSpriteTimer_4E67B3();
    if (result) {
        rogueVideo_Share_657B80->Printf_50C66C(CANNOT_ALLOCATE_SPRITE_TIMER_609BDC);
    }
    return result;
}

void rogueVideo_Cleanup_4E7821(void) {
    rogueVideo_Share_657B80->ReleaseService_50BDBD(rogueVideo_MemoryService_708160);
    rogueVideo_Share_657B80->ReleaseService_50BDBD(rogueVideo_TimerService_708164);
    rogueVideo_Share_657B80->ReleaseService_50BDBD(rogueVideo_BitmapService_7085E8);
    rogueVideo_FreeSpriteTimer_4E681B();
    rogueVideo_FreeBuffers_4E7B45();
}

/* ------------------------------------------------------------------ */
/*  Surface lock                                                       */
/* ------------------------------------------------------------------ */

char __cdecl rogueVideo_Lock_4E7867(const char *callerName, ...) {
    (void)callerName;
    WaitForSingleObject(rogueVideo_Mutex_657CB4, INFINITE);
    if (!rogueVideo_LockCount_657CC4 && rogueVideo_LockSurface_4E78F4()) {
        return 0;
    }
    return (char)++rogueVideo_LockCount_657CC4;
}

BOOL __cdecl rogueVideo_Unlock_4E78AC(const char *callerName, ...) {
    (void)callerName;
    if (rogueVideo_LockCount_657CC4) {
        if (!--rogueVideo_LockCount_657CC4) {
            rogueVideo_UnlockSurface_4E7948();
        }
    }
    return ReleaseMutex(rogueVideo_Mutex_657CB4);
}

/** @brief Returns the surface-locked flag. */
int rogueVideo_IsSurfaceLocked_4E78EA(void) {
    return rogueVideo_SurfaceLocked_657CB8;
}

/** @brief Locks the HAL primary surface into rogueVideo_LockInfo_657B60 once. */
int rogueVideo_LockSurface_4E78F4(void) {
    if (rogueVideo_SurfaceLocked_657CB8) {
        return 0;
    }
    if (!hal_LockSurface_56EF80(0, &rogueVideo_LockInfo_657B60)) {
        return 1;
    }
    rogueVideo_LockedWidth_657B7C  = rogueVideo_LockInfo_657B60.width;
    rogueVideo_LockedHeight_657C88 = rogueVideo_LockInfo_657B60.height;
    rogueVideo_SurfaceLocked_657CB8 = 1;
    return 0;
}

/** @brief Unlocks the HAL primary surface when LockSurface locked it.
 *  Original: Pcvidi.c */
int rogueVideo_UnlockSurface_4E7948(void) {
    if (rogueVideo_SurfaceLocked_657CB8) {
        hal_UnlockSurface_56EFD0();
        rogueVideo_SurfaceLocked_657CB8 = 0;
    }
    return 0;
}

/** @brief Creates the video mutex and fills the screen descriptor from the locked surface (640 x 480,
 *  pixel size, stride, channel layout).
 *  Original: Pcvidi.c */
int rogueVideo_Initialize_4E796D(int displayMode) {
    (void)displayMode;
    rogueVideo_Mutex_657CB4 = CreateMutexA(NULL, FALSE, NULL);
    /* Not in the binary: colorModel 1 is written before the lock as well. The
     * module starts before the display surface is lockable, so the locked block
     * below can be skipped; CreateSprite reads colorModel to choose the
     * RGBA8888 image format. The value is the one the locked block writes. */
    rogueVideo_Screen_708580.bitmap.colorModel = 1;
    if (rogueVideo_Lock_4E7867(VIDEO_INITIALIZE_609C40)) {
        rogueVideo_Screen_708580.bitmap.width = MENU_SCREEN_WIDTH;
        rogueVideo_Screen_708580.bitmap.height = MENU_SCREEN_HEIGHT;
        rogueVideo_Screen_708580.bitmap.bytesPerPixel = (rogueVideo_LockInfo_657B60.bitsPerPixel + 7) / 8;
        rogueVideo_Screen_708580.bitmap.stride        = rogueVideo_LockInfo_657B60.stride;
        rogueVideo_Screen_708580.bitmap.bitsPerPixel  = rogueVideo_LockInfo_657B60.bitsPerPixel;
        if (rogueVideo_LockInfo_657B60.formatFlags != 4 && rogueVideo_LockInfo_657B60.formatFlags != 8) {
            _assert(LOCKINFO_FORMAT_FLAGS_EQ_HAL_TEXFORM_RGBA_OR_LOCKINFO_FORMAT_FLAGS_EQ_HAL_TEXFORM_GRAY_609C90,
                    PCVIDI_C_609C54, 686);
        }
        rogueVideo_Screen_708580.maxY = 4095;
        rogueVideo_Screen_708580.maxX = rogueVideo_Screen_708580.maxY;
        rogueVideo_Screen_708580.bitmap.field_1C = 0;
        rogueVideo_Screen_708580.bitmap.field_18 = 0;
        rogueVideo_Screen_708580.bitmap.colorModel   = 1;
        rogueVideo_Screen_708580.bitmap.rSlot.rBits  = rogueVideo_LockInfo_657B60.rBits;
        rogueVideo_Screen_708580.bitmap.gSlot.gBits  = rogueVideo_LockInfo_657B60.gBits;
        rogueVideo_Screen_708580.bitmap.bBits        = rogueVideo_LockInfo_657B60.bBits;
        rogueVideo_Screen_708580.bitmap.aBits        = rogueVideo_LockInfo_657B60.aBits;
        rogueVideo_Screen_708580.bitmap.rShift       = rogueVideo_LockInfo_657B60.rShift;
        rogueVideo_Screen_708580.bitmap.gShift       = rogueVideo_LockInfo_657B60.gShift;
        rogueVideo_Screen_708580.bitmap.bShift       = rogueVideo_LockInfo_657B60.bShift;
        rogueVideo_Screen_708580.bitmap.aShift       = rogueVideo_LockInfo_657B60.aShift;
        rogueVideo_Screen_708580.bitmap.rLoss        = 8 - rogueVideo_LockInfo_657B60.rBits;
        rogueVideo_Screen_708580.bitmap.gLoss        = 8 - rogueVideo_LockInfo_657B60.gBits;
        rogueVideo_Screen_708580.bitmap.bLoss        = 8 - rogueVideo_LockInfo_657B60.bBits;
        rogueVideo_Screen_708580.bitmap.aLoss        = 8 - rogueVideo_LockInfo_657B60.aBits;
        rogueVideo_Screen_708580.formatExtra         = 1;
    }
    rogueVideo_Unlock_4E78AC(VIDEO_INITIALIZE_609CE8);
    rogueVideo_SetBrightness_4E7F91(128);
    rogueVideo_InitFinalizeResult_609AA0 = rogueVideo_InitFinalizeStub_4E8039();
    rogueVideo_Screen_708580.blitNesting = 0;
    rogueVideo_Screen_708580.spritePass  = 0;
    return 0;
}

/** @brief Frees the game's display tile table through MEMORY.workspace and clears the pointer.
 *  Original: Pcvidi.c */
void rogueVideo_FreeBuffers_4E7B45(void) {
    if (game_DisplayTiles_703540) {
        rogueVideo_MemoryService_708160->Free_550477(game_DisplayTiles_703540, PCVIDI_C_609CFC, 838);
    }
    game_DisplayTiles_703540 = NULL;
}

/* ------------------------------------------------------------------ */
/*  Sprite layer                                                       */
/* ------------------------------------------------------------------ */

int __cdecl rogueVideo_CreateSprite_4E5E00(int *outHandle, int width, int height, int userParam) {
    struct insane_bitmap *screenInfo;
    int                   slot;

    screenInfo = rogueVideo_VideoVtable_609A50.GetInfo_4E7B9F();
    for (slot = 0; ; ++slot) {
        if (slot >= 10) {
            return -1;
        }
        if (!rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap) {
            break;
        }
    }
    if (!rogueVideo_BitmapService_7085E8->Create_50D2C7(
            &rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap, width, height,
            (enum bitmap_pixel_format)(screenInfo->colorModel != 0 ? 12 : -1))) {
        if (!rogueVideo_BitmapService_7085E8->Create_50D2C7(
                &rogueVideo_SpriteSlots_653BE0[slot].composeBitmap, width, height,
                (enum bitmap_pixel_format)-1)) {
            if (!rogueVideo_BitmapService_7085E8->Create_50D2C7(
                    &rogueVideo_SpriteSlots_653BE0[slot].backgroundBitmap, width, height,
                    (enum bitmap_pixel_format)-1)) {
                rogueVideo_SpriteSlots_653BE0[slot].isDrawn     = 0;
                rogueVideo_SpriteSlots_653BE0[slot].visible     = 0;
                rogueVideo_SpriteSlots_653BE0[slot].dirty       = 0;
                rogueVideo_SpriteSlots_653BE0[slot].busy        = 0;
                rogueVideo_SpriteSlots_653BE0[slot].userParam   = userParam;
                rogueVideo_SpriteSlots_653BE0[slot].rect.x      = 0;
                rogueVideo_SpriteSlots_653BE0[slot].rect.y      = 0;
                rogueVideo_SpriteSlots_653BE0[slot].rect.width  = 1;
                rogueVideo_SpriteSlots_653BE0[slot].rect.height = 1;
                rogueVideo_SpriteSlots_653BE0[slot].targetX     = 0;
                rogueVideo_SpriteSlots_653BE0[slot].targetY     = 0;
                *outHandle = slot + 1;
                return 0;
            }
            rogueVideo_BitmapService_7085E8->Free_50DAE8(&rogueVideo_SpriteSlots_653BE0[slot].composeBitmap);
        }
        rogueVideo_BitmapService_7085E8->Free_50DAE8(&rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap);
    }
    return -101;
}

int __cdecl rogueVideo_SpriteFree_4E5FFD(int *spriteHandle) {
    int result = (int)(intptr_t)spriteHandle;
    int slot;

    if (*spriteHandle) {
        slot = *spriteHandle - 1;
        if (!rogueVideo_Screen_708580.blitNesting) {
            ++rogueVideo_Screen_708580.blitNesting;
            rogueVideo_Screen_708580.spritePass = 1;
            if (rogueVideo_SpriteSlots_653BE0[slot].isDrawn) {
                rogueVideo_VideoVtable_609A50.Blit_4E7BA9(
                    rogueVideo_SpriteSlots_653BE0[slot].backgroundBitmap,
                    rogueVideo_SpriteSlots_653BE0[slot].drawnRect.x,
                    rogueVideo_SpriteSlots_653BE0[slot].drawnRect.y,
                    &rogueVideo_SpriteSlots_653BE0[slot].drawnRect);
            }
            rogueVideo_Screen_708580.spritePass = 0;
            --rogueVideo_Screen_708580.blitNesting;
        }
        rogueVideo_BitmapService_7085E8->Free_50DAE8(&rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap);
        rogueVideo_BitmapService_7085E8->Free_50DAE8(&rogueVideo_SpriteSlots_653BE0[slot].composeBitmap);
        result = rogueVideo_BitmapService_7085E8->Free_50DAE8(&rogueVideo_SpriteSlots_653BE0[slot].backgroundBitmap);
    }
    *spriteHandle = 0;
    return result;
}

/** @brief Trims fully transparent rows from the bottom and columns from the right of @p rect. */
void rogueVideo_TrimTransparentEdges_4E6128(struct rect_xywh *rect, struct insane_bitmap *bitmap) {
    unsigned char *pixel8;
    unsigned char *pixel32;
    unsigned int   row;
    unsigned int   col;

    if (bitmap->bytesPerPixel == 1) {
        pixel8 = (unsigned char *)bitmap->pixels + bitmap->stride * bitmap->height - 1;
        for (row = 0; row < (unsigned int)bitmap->height; ++row) {
            for (col = 0; col < (unsigned int)bitmap->width; ++col) {
                if (*pixel8 != 0xFF) {
                    goto trim_columns8;
                }
                --pixel8;
            }
            --rect->height;
        }
trim_columns8:
        pixel8 = (unsigned char *)bitmap->pixels + bitmap->stride - 1;
        for (col = 0; col < (unsigned int)bitmap->width; ++col) {
            for (row = 0; row < (unsigned int)bitmap->height; ++row) {
                if (*pixel8 != 0xFF) {
                    return;
                }
                pixel8 += bitmap->stride;
            }
            pixel8 -= bitmap->stride * bitmap->height + 1;
            --rect->width;
        }
    } else {
        pixel32 = (unsigned char *)bitmap->pixels + bitmap->stride * bitmap->height - 4;
        for (row = 0; row < (unsigned int)bitmap->height; ++row) {
            for (col = 0; col < (unsigned int)bitmap->width; ++col) {
                if (pixel32[3]) {
                    goto trim_columns32;
                }
                pixel32 -= 4;
            }
            --rect->height;
        }
trim_columns32:
        pixel32 = (unsigned char *)bitmap->pixels + bitmap->stride - 4;
        for (col = 0; col < (unsigned int)bitmap->width; ++col) {
            for (row = 0; row < (unsigned int)bitmap->height; ++row) {
                if (pixel32[3]) {
                    return;
                }
                pixel32 += bitmap->stride * 4;
            }
            pixel32 -= bitmap->stride * bitmap->height * 4 + 4;
            --rect->width;
        }
    }
}

int rogueVideo_SpriteSetImage_4E636D(unsigned int ebxCtx, int spriteId, struct insane_bitmap *srcBitmap, struct rect_xywh *srcRect) {
    int              slot = spriteId - 1;
    int              imageWidth;
    int              imageHeight;
    int              entry;
    struct rect_xywh spriteRect;

    (void)ebxCtx;
    ++rogueVideo_SpriteSlots_653BE0[slot].busy;
    if (srcBitmap->colorModel || !srcBitmap->rSlot.palette) {
        memcpy(rogueVideo_SpriteSlots_653BE0[slot].palette, rogueVideo_GetPalette_4E7F87(), 0x400u);
        for (entry = 0; entry < 256; ++entry) {
            rogueVideo_SpriteSlots_653BE0[slot].palette[entry] =
                ((unsigned int)((unsigned char)-(entry != 255)) << 24)
                | (rogueVideo_SpriteSlots_653BE0[slot].palette[entry] & 0xFFFFFFu);
        }
    } else {
        memcpy(rogueVideo_SpriteSlots_653BE0[slot].palette, srcBitmap->rSlot.palette, 0x400u);
    }
    bitmap_Fill_52EDE0(rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap, srcBitmap->colorModel ? 0u : 255u);
    if (srcRect) {
        spriteRect = *srcRect;
        spriteRect.y = 0;
        spriteRect.x = 0;
        bitmap_BlitUp_52EA80(rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap, &spriteRect,
                             -srcRect->x, -srcRect->y, srcBitmap,
                             (unsigned short *)rogueVideo_SpriteSlots_653BE0[slot].palette);
    } else {
        bitmap_BlitUp_52EA80(rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap, NULL, 0, 0, srcBitmap,
                             (unsigned short *)rogueVideo_SpriteSlots_653BE0[slot].palette);
    }
    imageWidth  = srcRect ? srcRect->width  : srcBitmap->width;
    imageHeight = srcRect ? srcRect->height : srcBitmap->height;
    rogueVideo_SpriteSlots_653BE0[slot].rect.width  = imageWidth;
    rogueVideo_SpriteSlots_653BE0[slot].rect.height = imageHeight;
    --rogueVideo_SpriteSlots_653BE0[slot].busy;
    ++rogueVideo_SpriteSlots_653BE0[slot].dirty;
    rogueVideo_SpritesDirty_656750 = 1;
    return slot * 1112;
}

struct insane_bitmap *__cdecl rogueVideo_SpriteGetBitmap_4E6615(int spriteId) {
    return rogueVideo_SpriteSlots_653BE0[spriteId - 1].spriteBitmap;
}

int __cdecl rogueVideo_SpriteShow_4E662C(int spriteId) {
    rogueVideo_SpriteSlots_653BE0[spriteId - 1].visible = 1;
    rogueVideo_SpritesDirty_656750 = 1;
    return rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 3977);
}

int __cdecl rogueVideo_SpriteHide_4E6669(int spriteId) {
    rogueVideo_SpriteSlots_653BE0[spriteId - 1].visible = 0;
    rogueVideo_SpritesDirty_656750 = 1;
    return rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 3977);
}

int __cdecl rogueVideo_SpriteSetPosition_4E66A6(int spriteId, int x, int y, int userParam) {
    int slot   = spriteId - 1;
    int result = rogueVideo_SpriteSlots_653BE0[slot].rect.y;

    if (rogueVideo_SpriteSlots_653BE0[slot].rect.x != x || result != y) {
        ++rogueVideo_SpriteSlots_653BE0[slot].busy;
        rogueVideo_SpriteSlots_653BE0[slot].targetX   = x;
        rogueVideo_SpriteSlots_653BE0[slot].targetY   = y;
        rogueVideo_SpriteSlots_653BE0[slot].userParam = userParam;
        --rogueVideo_SpriteSlots_653BE0[slot].busy;
        ++rogueVideo_SpriteSlots_653BE0[slot].dirty;
        rogueVideo_SpritesDirty_656750 = 1;
        return rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 3977);
    }
    return result;
}

/** @brief Takes a reference on the sprite timer; the first reference creates the one-shot timer (39772
 *  ticks, mode 2) and sets its interval to 19886 ticks.
 *  Original: Pcvidi.c */
int rogueVideo_InitSpriteTimer_4E67B3(void) {
    if (rogueVideo_SpriteTimerRefCount_656758++) {
        return 0;
    }
    /* The handler takes the forwarded EBX value where the TIMER service passes
     * (timerId, userData); it does not read either. */
    rogueVideo_SpriteTimerId_656754 = rogueVideo_TimerService_708164->Create_552C18(
        (void *)&rogueVideo_SpriteTimerCallback_4E6F13, 39772, 2, 0);
    if (!rogueVideo_SpriteTimerId_656754) {
        return -1;
    }
    rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 19886);
    return 0;
}

/** @brief Drops a sprite-timer reference; the last one destroys the timer.
 *  Original: Pcvidi.c */
void rogueVideo_FreeSpriteTimer_4E681B(void) {
    --rogueVideo_SpriteTimerRefCount_656758;
    if (!rogueVideo_SpriteTimerRefCount_656758 && rogueVideo_SpriteTimerId_656754) {
        rogueVideo_TimerService_708164->Destroy_552CD7(rogueVideo_SpriteTimerId_656754);
    }
}

/** @brief Applies the pending sprite changes, slot by slot (busy slots are skipped). */
void rogueVideo_UpdateSprites_4E6854(unsigned int ebxCtx) {
    int                     overlapResult;
    BOOL                    overlapped;
    struct rect_xywh        overlap;
    int                     slot;
    struct rogueVideo_SpriteSlot *s;

    (void)ebxCtx;
    /* Not in the binary: no composite while rogueVideo_DevSuppressHalSprites is set. */
    if (rogueVideo_DevSuppressHalSprites) {
        rogueVideo_SpritesDirty_656750 = 0;
        return;
    }
    rogueVideo_SpritesDirty_656750 = 0;
    rogueVideo_Screen_708580.spritePass = 1;
    for (slot = 0; slot < 10; ++slot) {
        s = &rogueVideo_SpriteSlots_653BE0[slot];
        if (!s->spriteBitmap || s->busy) {
            continue;
        }
        s->rect.x = s->targetX;
        s->rect.y = s->targetY;
        if (!s->isDrawn || s->visible) {
            if (s->isDrawn || !s->visible) {
                if (s->dirty && s->isDrawn) {
                    /* MOVE */
                    s->dirty = 0;
                    overlapResult = rect_IntersectRect_5507E3(&overlap, &s->drawnRect, &s->rect);
                    overlapped = overlapResult == 0;
                    if (!overlapResult) {
                        overlap.x -= s->drawnRect.x;
                        overlap.y -= s->drawnRect.y;
                        bitmap_BlitUp_52EA80(s->composeBitmap, &overlap, 0, 0, s->backgroundBitmap, NULL);
                        bitmap_Composite_52EE70(s->backgroundBitmap, &overlap,
                                                s->rect.x - s->drawnRect.x,
                                                s->rect.y - s->drawnRect.y,
                                                s->spriteBitmap, (void *)s->palette, (unsigned short)0xFFu);
                        overlap.x += s->drawnRect.x;
                        overlap.y += s->drawnRect.y;
                    }
                    rogueVideo_VideoVtable_609A50.Blit_4E7BA9(s->backgroundBitmap, s->drawnRect.x, s->drawnRect.y, &s->drawnRect);
                    rogueVideo_VideoVtable_609A50.Grab_4E7CFE(s->backgroundBitmap, s->rect.x, s->rect.y, &s->rect);
                    if (overlapped) {
                        overlap.x -= s->rect.x;
                        overlap.y -= s->rect.y;
                        bitmap_BlitUp_52EA80(s->backgroundBitmap, &overlap,
                                             s->drawnRect.x - s->rect.x,
                                             s->drawnRect.y - s->rect.y,
                                             s->composeBitmap, NULL);
                    }
                    s->drawnRect.x      = s->rect.x;
                    s->drawnRect.y      = s->rect.y;
                    s->drawnRect.width  = s->rect.width;
                    s->drawnRect.height = s->rect.height;
                    bitmap_BlitUp_52EA80(s->composeBitmap, NULL, 0, 0, s->backgroundBitmap, NULL);
                    bitmap_Composite_52EE70(s->composeBitmap, NULL, 0, 0, s->spriteBitmap,
                                            (void *)s->palette, (unsigned short)0xFFu);
                    rogueVideo_VideoVtable_609A50.Blit_4E7BA9(s->composeBitmap, s->rect.x, s->rect.y, &s->rect);
                    s->isDrawn = 1;
                }
            } else {
                /* SHOW */
                rogueVideo_VideoVtable_609A50.Grab_4E7CFE(s->backgroundBitmap, s->rect.x, s->rect.y, &s->rect);
                s->drawnRect.x      = s->rect.x;
                s->drawnRect.y      = s->rect.y;
                s->drawnRect.width  = s->rect.width;
                s->drawnRect.height = s->rect.height;
                s->rect.x = 0;
                s->rect.y = 0;
                bitmap_BlitUp_52EA80(s->composeBitmap, &s->rect, 0, 0, s->backgroundBitmap, NULL);
                bitmap_Composite_52EE70(s->composeBitmap, &s->rect, 0, 0, s->spriteBitmap,
                                        (void *)s->palette, (unsigned short)0xFFu);
                rogueVideo_VideoVtable_609A50.Blit_4E7BA9(s->composeBitmap, s->drawnRect.x, s->drawnRect.y, &s->drawnRect);
                s->isDrawn = 1;
            }
        } else {
            /* HIDE */
            rogueVideo_VideoVtable_609A50.Blit_4E7BA9(s->backgroundBitmap, s->drawnRect.x, s->drawnRect.y, &s->drawnRect);
            s->isDrawn = 0;
            s->dirty   = 0;
        }
    }
    rogueVideo_Screen_708580.spritePass = 0;
}

int rogueVideo_SpriteTimerCallback_4E6F13(unsigned int ebxCtx) {
    /* Not in the binary: while composites are suppressed, only re-arm. */
    if (rogueVideo_DevSuppressHalSprites) {
        rogueVideo_SpritesDirty_656750 = 0;
        return rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 39772);
    }
    if (rogueVideo_SpritesDirty_656750) {
        if (rogueVideo_Screen_708580.blitNesting) {
            return rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 3977);
        }
        if (!rogueVideo_BufferMode_657CBC) {
            /* The lock result is not checked. */
            rogueVideo_Lock_4E7867(VID_SPRITE_HANDLER_609A14, 0);
            rogueVideo_UpdateSprites_4E6854(ebxCtx);
            rogueVideo_Unlock_4E78AC(VID_SPRITE_HANDLER_609A28);
        }
    }
    return rogueVideo_TimerService_708164->SetInterval_552CF8(rogueVideo_SpriteTimerId_656754, 39772);
}

/* Not in the binary: 1 = sprite composite suppressed (UpdateSprites / the timer
 * handler return early). The menu frame loop clears it once the display
 * surface and the cursor sprite exist. */
int rogueVideo_DevSuppressHalSprites = 1;

/** @brief BlitLookup pre-blit hook: for every drawn sprite overlapping @p blitRect, records the overlap
 *  in blitOverlap (width 0 = none). */
void rogueVideo_UpdateSpriteBackgrounds_4E6F87(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *blitRect) {
    int                           slot;
    struct rogueVideo_SpriteSlot *s;

    (void)ebxCtx;
    if (srcBitmap->colorModel || !rogueVideo_Screen_708580.bitmap.colorModel) {
        for (slot = 0; slot < 10; ++slot) {
            s = &rogueVideo_SpriteSlots_653BE0[slot];
            if (!s->spriteBitmap || !s->isDrawn) {
                continue;
            }
            if (rect_IntersectRect_5507E3(&s->blitOverlap, &s->drawnRect, blitRect)) {
                s->blitOverlap.width = 0;
            } else {
                s->blitOverlap.x -= s->drawnRect.x;
                s->blitOverlap.y -= s->drawnRect.y;
                bitmap_BlitUp_52EA80(s->backgroundBitmap, &s->blitOverlap,
                                     dstX - s->drawnRect.x, dstY - s->drawnRect.y, srcBitmap, NULL);
                s->blitOverlap.x += s->drawnRect.x;
                s->blitOverlap.y += s->drawnRect.y;
                s->blitOverlap.x -= dstX;
                s->blitOverlap.y -= dstY;
                bitmap_Composite_52EE70(srcBitmap, &s->blitOverlap,
                                        s->drawnRect.x - dstX, s->drawnRect.y - dstY,
                                        s->spriteBitmap, (void *)s->palette, (unsigned short)0xFFu);
            }
        }
    } else {
        for (slot = 0; slot < 10; ++slot) {
            s = &rogueVideo_SpriteSlots_653BE0[slot];
            if (!s->spriteBitmap || !s->isDrawn) {
                continue;
            }
            if (rect_IntersectRect_5507E3(&s->blitOverlap, &s->drawnRect, blitRect)) {
                s->blitOverlap.width = 0;
            } else {
                ++rogueVideo_Screen_708580.spritePass;
                rogueVideo_VideoVtable_609A50.Blit_4E7BA9(s->backgroundBitmap, s->drawnRect.x, s->drawnRect.y, &s->drawnRect);
                --rogueVideo_Screen_708580.spritePass;
            }
        }
    }
}

/** @brief BlitLookup post-blit hook, slots 9..0. */
void rogueVideo_RestoreAndUpdateSprites_4E72E8(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY) {
    int                           slot;
    struct rogueVideo_SpriteSlot *s;

    if (srcBitmap->colorModel || !rogueVideo_Screen_708580.bitmap.colorModel) {
        slot = 10;
        while (slot--) {
            s = &rogueVideo_SpriteSlots_653BE0[slot];
            if (s->spriteBitmap && s->isDrawn && s->blitOverlap.width) {
                bitmap_BlitUp_52EA80(srcBitmap, &s->blitOverlap,
                                     s->drawnRect.x - dstX, s->drawnRect.y - dstY,
                                     s->backgroundBitmap, NULL);
            }
        }
        if (rogueVideo_SpritesDirty_656750) {
            rogueVideo_UpdateSprites_4E6854(ebxCtx);
        }
    } else {
        slot = 10;
        while (slot--) {
            s = &rogueVideo_SpriteSlots_653BE0[slot];
            if (s->spriteBitmap && s->isDrawn && s->blitOverlap.width) {
                ++rogueVideo_Screen_708580.spritePass;
                rogueVideo_VideoVtable_609A50.Grab_4E7CFE(s->backgroundBitmap, s->drawnRect.x, s->drawnRect.y, &s->drawnRect);
                --rogueVideo_Screen_708580.spritePass;
                ++s->dirty;
                rogueVideo_SpritesDirty_656750 = 1;
            }
        }
    }
}

/** @brief Grab post hook: pastes the saved background of every drawn sprite overlapping @p grabRect
 *  into the grabbed bitmap. */
void rogueVideo_RestoreSpriteBackgrounds_4E74B9(unsigned int ebxCtx, struct insane_bitmap *grabBitmap, int dstX, int dstY, struct rect_xywh *grabRect) {
    int              slot;
    struct rect_xywh overlap;

    (void)ebxCtx;
    for (slot = 0; slot < 10; ++slot) {
        if (rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap
            && rogueVideo_SpriteSlots_653BE0[slot].isDrawn
            && !rect_IntersectRect_5507E3(&overlap, &rogueVideo_SpriteSlots_653BE0[slot].drawnRect, grabRect)) {
            overlap.x -= dstX;
            overlap.y -= dstY;
            bitmap_BlitUp_52EA80(grabBitmap, &overlap,
                                 rogueVideo_SpriteSlots_653BE0[slot].drawnRect.x - dstX,
                                 rogueVideo_SpriteSlots_653BE0[slot].drawnRect.y - dstY,
                                 rogueVideo_SpriteSlots_653BE0[slot].backgroundBitmap, NULL);
        }
    }
}

int rogueVideo_ClearAllSprites_4E758A(unsigned int ebxCtx) {
    int result = 0;
    int slot;

    (void)ebxCtx;
    for (slot = 0; slot < 10; ++slot) {
        if (rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap) {
            bitmap_Fill_52EDE0(rogueVideo_SpriteSlots_653BE0[slot].spriteBitmap, 0);
        }
        if (rogueVideo_SpriteSlots_653BE0[slot].composeBitmap) {
            bitmap_Fill_52EDE0(rogueVideo_SpriteSlots_653BE0[slot].composeBitmap, 0);
        }
        if (rogueVideo_SpriteSlots_653BE0[slot].backgroundBitmap) {
            bitmap_Fill_52EDE0(rogueVideo_SpriteSlots_653BE0[slot].backgroundBitmap, 0);
        }
        result = slot + 1;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  VIDEO service: bounds, info, blits                                 */
/* ------------------------------------------------------------------ */

int __cdecl rogueVideo_GetBounds_4E7B79(int *outWidth, int *outHeight) {
    int result = 0;

    if (outWidth) {
        result = (int)(intptr_t)outWidth;
        *outWidth = rogueVideo_Screen_708580.bitmap.width;
    }
    if (outHeight) {
        result = rogueVideo_Screen_708580.bitmap.height;
        *outHeight = rogueVideo_Screen_708580.bitmap.height;
    }
    return result;
}

struct insane_bitmap *__cdecl rogueVideo_GetInfo_4E7B9F(void) {
    return &rogueVideo_Screen_708580.bitmap;
}

int rogueVideo_Blit_4E7BA9(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect) {
    return rogueVideo_BlitLookup_4E7BC8(ebxCtx, srcBitmap, dstX, dstY, clipRect, NULL);
}

int rogueVideo_BlitLookup_4E7BC8(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, struct rect_xywh *clipRect, int *convTable) {
    int              clipResult;
    struct rect_xywh clipped;
    struct rect_xywh screenRect;

    screenRect.x      = 0;
    screenRect.y      = 0;
    screenRect.width  = rogueVideo_Screen_708580.bitmap.width;
    screenRect.height = rogueVideo_Screen_708580.bitmap.height;
    clipped.x      = dstX;
    clipped.y      = dstY;
    clipped.width  = srcBitmap->width;
    clipped.height = srcBitmap->height;
    clipResult = rect_IntersectRect_5507E3(&clipped, &clipped, &screenRect);
    if (clipResult) {
        return clipResult;
    }
    if (clipRect) {
        clipResult = rect_IntersectRect_5507E3(&clipped, &clipped, clipRect);
        if (clipResult) {
            return clipResult;
        }
    }
    if (rogueVideo_Lock_4E7867(VID_VIDEO_BLITLOOKUP_609D38)) {
        ++rogueVideo_Screen_708580.blitNesting;
        if (!rogueVideo_Screen_708580.spritePass) {
            rogueVideo_UpdateSpriteBackgrounds_4E6F87(ebxCtx, srcBitmap, dstX, dstY, &clipped);
        }
        rogueVideo_BlitLookupRect_4E8043(ebxCtx, srcBitmap, clipped.x, clipped.y,
                                         clipped.x - dstX, clipped.y - dstY,
                                         (unsigned int)clipped.width, clipped.height, convTable);
        if (!rogueVideo_Screen_708580.spritePass) {
            rogueVideo_RestoreAndUpdateSprites_4E72E8(ebxCtx, srcBitmap, dstX, dstY);
        }
        --rogueVideo_Screen_708580.blitNesting;
    }
    return rogueVideo_Unlock_4E78AC(VID_VIDEO_BLITLOOKUP_609D50);
}

int rogueVideo_Grab_4E7CFE(unsigned int ebxCtx, struct insane_bitmap *dstBitmap, int screenX, int screenY, struct rect_xywh *clipRect) {
    int              clipResult;
    struct rect_xywh clipped;
    struct rect_xywh screenRect;

    screenRect.x      = 0;
    screenRect.y      = 0;
    screenRect.width  = rogueVideo_Screen_708580.bitmap.width;
    screenRect.height = rogueVideo_Screen_708580.bitmap.height;
    clipped.x      = screenX;
    clipped.y      = screenY;
    clipped.width  = dstBitmap->width;
    clipped.height = dstBitmap->height;
    clipResult = rect_IntersectRect_5507E3(&clipped, &clipped, &screenRect);
    if (clipResult) {
        return clipResult;
    }
    if (clipRect) {
        clipResult = rect_IntersectRect_5507E3(&clipped, &clipped, clipRect);
        if (clipResult) {
            return clipResult;
        }
    }
    if (rogueVideo_Lock_4E7867(VID_VIDEO_GRAB_609D68)) {
        ++rogueVideo_Screen_708580.blitNesting;
        rogueVideo_GrabRect_4E8198(ebxCtx, dstBitmap,
                                   clipped.x - screenX, clipped.y - screenY,
                                   clipped.x, clipped.y,
                                   (unsigned int)clipped.width, clipped.height);
        if (!rogueVideo_Screen_708580.spritePass) {
            rogueVideo_RestoreSpriteBackgrounds_4E74B9(ebxCtx, dstBitmap, screenX, screenY, &clipped);
        }
        --rogueVideo_Screen_708580.blitNesting;
    }
    return rogueVideo_Unlock_4E78AC(VID_VIDEO_GRAB_609D78);
}

/* ------------------------------------------------------------------ */
/*  Palette + brightness                                               */
/* ------------------------------------------------------------------ */

int __cdecl rogueVideo_SetPalette_4E7E11(int *palette) {
    return rogueVideo_SetPaletteRange_4E7E29(palette, 0, 256);
}

int __cdecl rogueVideo_SetPaletteRange_4E7E29(int *palette, int startIndex, int count) {
    int i;

    if (startIndex < 0 || startIndex + count > 256) {
        return lec_LogMessage_550950(_S_D_VID_PALETTESHOWRANGE_INDEX_OUT_OF_RANGE_609DC4, PCVIDI_C_609D88, 1036);
    }
    if (!palette) {
        palette = (int *)rogueVideo_Palette_708180;
    } else {
        for (i = 0; i < count; ++i) {
            rogueVideo_Palette_708180[i + startIndex] = (unsigned int)palette[i];
            rogueVideo_Palette_708180[i + startIndex] =
                (rogueVideo_Palette_708180[i + startIndex] & 0xFFFFFFu) | 0xFF000000u;
        }
        rogueVideo_Palette_708180[0] &= 0xFFFFFFu;
    }
    return rogueVideo_ApplyPalette_4E7F0B(palette, startIndex, count);
}

/** @brief Palette upload hook; does nothing.
 *  Original: Pcvidi.c */
int __cdecl rogueVideo_ApplyPalette_4E7F0B(int *palette, int startIndex, int count) {
    (void)palette;
    (void)startIndex;
    (void)count;
    return 0;
}

int *__cdecl rogueVideo_GetPalette_4E7F87(void) {
    return (int *)rogueVideo_Palette_708180;
}

int __cdecl rogueVideo_SetBrightness_4E7F91(int level) {
    int i;

    rogueVideo_BrightnessLevel_609AA4 = level;
    if (level <= 128) {
        for (i = 0; i < 256; ++i) {
            rogueVideo_BrightnessLUT_657B88[i] = (unsigned char)((int)((unsigned int)i * (unsigned int)level) >> 7);
        }
    } else {
        for (i = 0; i < 256; ++i) {
            rogueVideo_BrightnessLUT_657B88[i] = (unsigned char)(
                (int)((unsigned int)level * 255u * (unsigned int)i)
                / (int)((unsigned int)(level - 128) * (unsigned int)i + 0x7F80u));
        }
    }
    return rogueVideo_SetPalette_4E7E11(NULL);
}

int __cdecl rogueVideo_GetBrightness_4E802F(void) {
    return rogueVideo_BrightnessLevel_609AA4;
}

/* ------------------------------------------------------------------ */
/*  Rectangle copies between bitmaps and the locked surface            */
/* ------------------------------------------------------------------ */

/** @brief Copies a clipped bitmap rectangle to the locked surface.
 *  Original: Pcvidi.c */
void rogueVideo_BlitLookupRect_4E8043(unsigned int ebxCtx, struct insane_bitmap *srcBitmap, int dstX, int dstY, int srcX, int srcY, unsigned int width, int height, int *convTable) {
    unsigned char *srcRow;
    int            dstOffset;
    int            outTable[256];

    (void)ebxCtx;
    if ((unsigned char)rogueVideo_BufferMode_657CBC == 1) {
        return;
    }
    if (rogueVideo_Screen_708580.maxX >= 256) {
        srcRow = (unsigned char *)srcBitmap->pixels + srcBitmap->stride * srcY + srcBitmap->bytesPerPixel * srcX;
        dstOffset = rogueVideo_Screen_708580.bitmap.stride * dstY + rogueVideo_Screen_708580.bitmap.bytesPerPixel * dstX;
        if (!convTable && srcBitmap->bytesPerPixel == 1) {
            bitmap_BuildConvTable_52F520(srcBitmap, &rogueVideo_Screen_708580.bitmap, outTable,
                                         (unsigned short *)rogueVideo_Palette_708180);
            convTable = outTable;
        }
        while (height--) {
            if (bitmap_BlitRow_52F592(srcRow, srcBitmap, (int)width, rogueVideo_Palette_708180,
                                      (unsigned char *)rogueVideo_LockInfo_657B60.pixels + dstOffset,
                                      &rogueVideo_Screen_708580.bitmap, convTable)) {
                break;
            }
            srcRow += srcBitmap->stride;
            dstOffset += rogueVideo_Screen_708580.bitmap.stride;
        }
    } else if (srcBitmap->bytesPerPixel == 1) {
        bitmap_CopyRect_5307C0(rogueVideo_LockInfo_657B60.pixels, srcBitmap->pixels,
                               dstX, dstY, srcX, srcY, width, height,
                               rogueVideo_Screen_708580.bitmap.width, srcBitmap->stride);
    }
}

/** @brief Copies a clipped locked-surface rectangle into a bitmap.
 *  Original: Pcvidi.c */
void rogueVideo_GrabRect_4E8198(unsigned int ebxCtx, struct insane_bitmap *dstBitmap, int dstX, int dstY, int srcX, int srcY, unsigned int width, int height) {
    unsigned char *dstRow;
    int            srcOffset;
    int           *convTable = NULL;
    int            outTable[256];

    (void)ebxCtx;
    if (rogueVideo_Screen_708580.maxX >= 256) {
        dstRow = (unsigned char *)dstBitmap->pixels + dstBitmap->stride * dstY + dstBitmap->bytesPerPixel * dstX;
        srcOffset = rogueVideo_Screen_708580.bitmap.stride * srcY + rogueVideo_Screen_708580.bitmap.bytesPerPixel * srcX;
        if (rogueVideo_Screen_708580.bitmap.bytesPerPixel == 1) {
            bitmap_BuildConvTable_52F520(&rogueVideo_Screen_708580.bitmap, dstBitmap, outTable,
                                         (unsigned short *)rogueVideo_Palette_708180);
            convTable = outTable;
        }
        while (height--) {
            bitmap_BlitRow_52F592((unsigned char *)rogueVideo_LockInfo_657B60.pixels + srcOffset,
                                  &rogueVideo_Screen_708580.bitmap, (int)width, rogueVideo_Palette_708180,
                                  dstRow, dstBitmap, convTable);
            dstRow += dstBitmap->stride;
            srcOffset += rogueVideo_Screen_708580.bitmap.stride;
        }
    } else if (dstBitmap->bytesPerPixel == 1) {
        bitmap_CopyRect_5307C0(dstBitmap->pixels, rogueVideo_LockInfo_657B60.pixels,
                               dstX, dstY, srcX, srcY, width, height,
                               dstBitmap->stride, rogueVideo_LockInfo_657B60.width);
    }
}

/* ------------------------------------------------------------------ */
/*  FCode builtin + frame-loop control                                 */
/* ------------------------------------------------------------------ */

BOOL __cdecl rogueVideo_SetGamma_4E82E2(int gammaX10) {
    if (rogueVideo_Lock_4E7867(VIDEO_SET_GAMMA_609DF8)) {
        hal_SetGammaCorrection_56EAD0((float)((double)gammaX10 / 10.0));
    }
    return rogueVideo_Unlock_4E78AC(VIDEO_SET_GAMMA_609E08);
}

void __cdecl rogueVideo_UseBuffer_4E831C(char useBuffer) {
    if (rogueVideo_Lock_4E7867(VIDEO_USE_BUFFER_609E18)) {
        rogueVideo_BufferMode_657CBC = useBuffer;
    }
    rogueVideo_Unlock_4E78AC(VIDEO_USE_BUFFER_609E28);
}

/* ------------------------------------------------------------------ */
/*  Rectangle intersection                                             */
/* ------------------------------------------------------------------ */

#undef rect_IntersectRect_5507E3

/**
 * @brief Intersects two rectangles into @p result (written in the original
 *        order: width, height, x, y).
 * @return 0 when the intersection is not empty, -1 otherwise.
 *
 * Original: rect_IntersectRect (0x5507E3)
 */
static int insane_IntersectRect_5507E3_local(struct rect_xywh *result,
                                             struct rect_xywh *rect1,
                                             struct rect_xywh *rect2) {
    int bottom;
    int x;
    int y;
    int right;

    if (rect1->width + rect1->x >= rect2->width + rect2->x) {
        right = rect2->width + rect2->x;
    } else {
        right = rect1->width + rect1->x;
    }
    if (rect1->x <= rect2->x) {
        x = rect2->x;
    } else {
        x = rect1->x;
    }
    result->width = right - x;
    if (rect1->height + rect1->y >= rect2->height + rect2->y) {
        bottom = rect2->height + rect2->y;
    } else {
        bottom = rect1->height + rect1->y;
    }
    if (rect1->y <= rect2->y) {
        y = rect2->y;
    } else {
        y = rect1->y;
    }
    result->height = bottom - y;
    result->x = x;
    result->y = y;
    if (result->width <= 0 || result->height <= 0) {
        return -1;
    }
    return 0;
}
