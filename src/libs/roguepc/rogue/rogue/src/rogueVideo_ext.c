/**
 * @file rogueVideo_ext.c
 * @brief Rogue Video module -- palette fill slot and the init-finalize helper.
 *
 * Original source file: D:\Scoundrel\Libs\crazyBastard\source\videoRogue\Pcvidi.c
 */

#include "rogue/video.h"
#include "internal/rogueVideo_internal.h"

int __cdecl rogueVideo_FillPaletteRange_4E7F12(int color, int startIndex, int count)
{
    int localPalette[256];
    int savedCount = count;
    int savedStart = startIndex;

    while (count--) {
        localPalette[startIndex] = color;
        color = (int)(((unsigned int)color & 0xFFFFFFu)
                      | ((unsigned int)((unsigned char)-(startIndex != 0)) << 24));
        ++startIndex;
    }
    return rogueVideo_ApplyPalette_4E7F0B(localPalette, savedStart, savedCount);
}

/** @brief Returns 1; Initialize stores the result in rogueVideo_InitFinalizeResult_609AA0. */
int __cdecl rogueVideo_InitFinalizeStub_4E8039(void)
{
    return 1;
}
