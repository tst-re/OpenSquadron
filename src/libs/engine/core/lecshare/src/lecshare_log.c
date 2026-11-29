/**
 * @file lecshare_log.c
 * @brief LecShare message ring + default Printf slot.
 *
 * Original module: lec (source file name not recorded in the binary) -- message-buffer group @ 0x550950 / 0x5509C2.
 *
 * Slot storage and indices are plain file-scope globals -- matching the
 * original binary. No critical section in the original; threads that
 * write concurrently must serialise externally.
 */

#include <stdarg.h>
#include <stdio.h>

#include "lecshare/log.h"

/** Ring capacity (20 slots). */
#define LEC_MESSAGE_BUFFER_SLOTS       20
/** Bytes per ring slot (original: 200). */
#define LEC_MESSAGE_BUFFER_SLOT_SIZE   200
/** Maximum pending count: one less than the capacity, the original saturates here. */
#define LEC_MESSAGE_BUFFER_MAX_LIVE    19

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief 20 slot ring, 200 bytes each.
 *
 * Original: lec_MessageBuffer (@ 0x6CE670)
 */
static char lec_MessageBuffer_6CE670[LEC_MESSAGE_BUFFER_SLOTS][LEC_MESSAGE_BUFFER_SLOT_SIZE];

/**
 * @brief Next slot to write. Wraps from 19 back to 0.
 *
 * Original: lec_MessageWriteIndex (@ 0x6CF610)
 */
static int lec_MessageWriteIndex_6CF610;

/**
 * @brief Number of pending messages. Saturates at 19.
 *
 * Original: lec_MessageCount (@ 0x6CF614)
 */
static int lec_MessageCount_6CF614;

/* ------------------------------------------------------------------ */
/*  Public API.                                                       */
/* ------------------------------------------------------------------ */

int __cdecl lec_DefaultPrintf_50C66C(const char *format, ...) {
    (void)format;
    return 0;
}

int lec_LogMessage_550950(char *format, ...) {
    int result;
    va_list va;

    va_start(va, format);
    /* vsprintf matches the original: no bounds check, the output must stay
     * below 200 bytes per slot. The project-level _CRT_SECURE_NO_WARNINGS
     * silences the CRT deprecation notice. */
    result = vsprintf(lec_MessageBuffer_6CE670[lec_MessageWriteIndex_6CF610], format, va);
    va_end(va);

    if (lec_MessageWriteIndex_6CF610 == LEC_MESSAGE_BUFFER_MAX_LIVE) {
        lec_MessageWriteIndex_6CF610 = 0;
    } else {
        ++lec_MessageWriteIndex_6CF610;
    }
    if (lec_MessageCount_6CF614 < LEC_MESSAGE_BUFFER_MAX_LIVE) {
        ++lec_MessageCount_6CF614;
    }
    return result;
}

char *__cdecl lec_ReadMessage_5509C2(int flushAll) {
    int slot;

    if (!lec_MessageCount_6CF614) {
        return 0;
    }
    /* oldest pending slot = (write index - count) modulo 20 */
    for (slot = lec_MessageWriteIndex_6CF610 - lec_MessageCount_6CF614; slot < 0; slot += LEC_MESSAGE_BUFFER_SLOTS) {
    }
    if (flushAll) {
        lec_MessageCount_6CF614 = 0;
    } else {
        --lec_MessageCount_6CF614;
    }
    return lec_MessageBuffer_6CE670[slot];
}
