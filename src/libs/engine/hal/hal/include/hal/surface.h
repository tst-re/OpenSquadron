#pragma once

/**
 * @file surface.h
 * @brief HAL surface-lock primitives + render/flip semaphore API +
 *        gamma dispatcher.
 *
 * The test-only mock-surface API is a priority-1 bypass so the rogueVideo
 * cmocka harness can drive blit / palette / sprite paths against an
 * in-memory surface.
 *
 * Dispatch hierarchy inside @ref hal_LockSurface_56EF80:
 *   1. Acquire HAL render semaphore + flip semaphore.
 *   2. If @c hal_test_SetMockSurface is active -> copy descriptor +
 *      return 1.
 *   3. Otherwise dispatch through @ref hal_backend_vtable ::LockSurface.
 *   4. No backend installed -> return 0.
 *
 * Original source file: hal.c (binary).
 */

#include <windows.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Locked-surface descriptor returned by @ref hal_LockSurface_56EF80.
 *
 * Fields match the decompiler struct verbatim (typelib index 354). Total
 * size 28 bytes on Win32 -- 25 bytes of fields plus 3 bytes of tail
 * padding to align the next struct on a 4-byte boundary (largest
 * field @c pixels is 4-byte aligned).
 *
 * Pixel format is described by the @c rShift / @c rBits triplets
 * (and the @c gShift / @c gBits / @c bShift / @c bBits / @c aShift /
 * @c aBits siblings). @c bitsPerPixel covers all channels; @c stride
 * is the byte distance between successive scanlines. @c formatFlags
 * encodes the pixel-format family (4 = RGBA, 8 = grayscale -- the
 * two values @c rogueVideo's @c InitBuffers asserts on).
 *
 * Original: hal_lock_info (typelib index 354).
 */
struct hal_lock_info {
    void    *pixels;       /**< +0x00, raw locked-surface base pointer.       */
    uint16_t width;        /**< +0x04, surface width in pixels.               */
    uint16_t height;       /**< +0x06, surface height in pixels.              */
    int      stride;       /**< +0x08, byte distance between scanlines.       */
    int      formatFlags;  /**< +0x0C, format family (4 = RGBA, 8 = gray).    */
    uint8_t  bitsPerPixel; /**< +0x10, total bits per pixel across channels.  */
    uint8_t  rShift;       /**< +0x11, red channel low-bit shift.             */
    uint8_t  rBits;        /**< +0x12, red channel bit width.                 */
    uint8_t  gShift;       /**< +0x13, green channel low-bit shift.           */
    uint8_t  gBits;        /**< +0x14, green channel bit width.               */
    uint8_t  bShift;       /**< +0x15, blue channel low-bit shift.            */
    uint8_t  bBits;        /**< +0x16, blue channel bit width.                */
    uint8_t  aShift;       /**< +0x17, alpha channel low-bit shift.           */
    uint8_t  aBits;        /**< +0x18, alpha channel bit width.               */
    /* +0x19..+0x1B: 3 bytes tail padding -> sizeof == 28. */
};
_Static_assert(sizeof(struct hal_lock_info) == 28, "hal_lock_info must be 28 bytes");

/* ------------------------------------------------------------------ */
/*  Semaphore creation (lifecycle ownership)                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create the HAL render semaphore (binary semaphore, initial count 1).
 * @details Asserts on failure.
 *
 * Original: hal.c
 */
void hal_CreateRenderSemaphore_56EBD0(void);

/**
 * @brief Create the flip/present semaphore (binary semaphore, initial count 1).
 * @details Returns the handle (no assert).
 */
HANDLE hal_CreateFlipSemaphore_56EF50(void);

/**
 * @brief Close the HAL render semaphore handle.
 */
void __cdecl hal_CloseRenderSemaphore_56EEC0(void);

/**
 * @brief Close the flip/present semaphore handle.
 */
void __cdecl hal_CloseFlipSemaphore_56EF70(void);

/* ------------------------------------------------------------------ */
/*  Semaphore primitives                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Acquire the HAL render semaphore (infinite wait).
 */
DWORD hal_Lock_56E930(void);

/**
 * @brief Release the HAL render semaphore.
 */
BOOL hal_Unlock_56E940(void);

/**
 * @brief Acquire the flip/present semaphore (infinite wait).
 */
DWORD hal_LockFlip_56EFC0(void);

/**
 * @brief Release the flip/present semaphore.
 */
BOOL hal_UnlockFlip_56F020(void);

/**
 * @brief Wait for the backend GPU to finish all pending work.
 */
void hal_WaitForIdle_56E7C0(void);

/* ------------------------------------------------------------------ */
/*  Surface lock / unlock                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Lock a display surface and fill the pixel-format descriptor.
 * @param useBackBuffer 0 = primary surface, 1 = back buffer. Passed through to the backend.
 * @param lockInfo Output descriptor. Untouched on failure.
 * @return 1 on success, 0 on failure.
 * @details Always acquires the HAL render + flip semaphores first. Then: 1. If @ref
 *          hal_test_SetMockSurface installed a descriptor, copy it into @c lockInfo and return 1. 2.
 *          Otherwise dispatch through @ref hal_backend_vtable ::LockSurface. 3. No backend -> return 0
 *          (semaphores stay held until the caller issues a corresponding @ref
 *          hal_UnlockSurface_56EFD0).
 */
char __fastcall hal_LockSurface_56EF80(char useBackBuffer, struct hal_lock_info *lockInfo);

/**
 * @brief Unlock the display surface previously locked by Lock.
 * @return 1 on backend success or mock-active, 0 otherwise.
 */
char hal_UnlockSurface_56EFD0(void);

/* ------------------------------------------------------------------ */
/*  Test-only API -- mock surface (priority-1 bypass)                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Test-only: install an in-memory mock locked-surface descriptor.
 *
 * With a mock surface installed, @ref hal_LockSurface_56EF80 returns
 * 1 and copies the mock into the caller's @c lockInfo; Unlock returns
 * 1. This takes priority over any installed backend vtable, so
 * rogueVideo cmocka tests can continue to drive blit paths through
 * a deterministic in-memory surface.
 *
 * Passing NULL is an alias for @ref hal_test_ClearMockSurface.
 */
void hal_test_SetMockSurface(const struct hal_lock_info *info);

/** @brief Test-only: revert to the default backend-dispatched path. */
void hal_test_ClearMockSurface(void);

/**
 * @brief Capture the current framebuffer into a freshly allocated RGB buffer.
 * @param outBuffer Receives a @c gsys_Malloc'd pixel buffer (caller frees).
 * @param outWidth Receives the captured width in pixels.
 * @param outHeight Receives the captured height in pixels.
 * @param outBpp Receives the captured bits-per-pixel.
 * @return Non-zero on success, 0 if no framebuffer is available.
 */
char __fastcall hal_CaptureScreenshot_56F060(void     **outBuffer,
                                             uint16_t  *outWidth,
                                             uint16_t  *outHeight,
                                             uint8_t   *outBpp);

#ifdef __cplusplus
}
#endif
