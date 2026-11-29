/**
 * @file downscale.c
 * @brief In-place halving of RGB24 texture blocks by decimation along a
 *        stepped source walk.
 *
 * Faithful ports of the two downscale.c routines at 0x469130 and
 * 0x46996D. Byte offsets in the binary's pointer arithmetic map to the
 * hal_tex_info typed fields:
 *   +0x00 pixel data pointer  -- ti->data
 *   +0x28 width               -- ti->width
 *   +0x2A height              -- ti->height
 *   +0x2C mip-level count     -- ti->texture_format.level
 *   +0x2E format word         -- ti->texture_format.formatWord
 *
 * Two decompiler artefacts were resolved against the 0x469130 /
 * 0x46996D disassembly and are called out at their use sites:
 *   - the sampler's output buffer is three uint16 entries, not two
 *     (the decompiler sized the caller's [ebp-8] slot from the two reads it
 *     could see and split the third entry off as a separate int);
 *   - the two step ratios are x87 divisions (fild / fidiv), not the
 *     integer divisions the pseudocode prints.
 *
 * The original's `_ftol` helper (0x59E130) truncates toward zero, which
 * is exactly what a C cast to int does, so the calls are written as
 * casts here.
 *
 * Original source file: downscale.c (RoguePC\src\main).
 */

#include <stdint.h>
#include <string.h>

#include "downscale/downscale.h"
#include "internal/downscale_internal.h"

#include "gsys/memory.h"
#include "hal/types.h"

_Static_assert(sizeof(struct hal_tex_info) == 52, "hal_tex_info must be 52 bytes");

/* ------------------------------------------------------------------ */
/*  downscale.c assert string constants (rdata)                       */
/* ------------------------------------------------------------------ */

/* The binary keeps four separate copies of the source-path literal --
 * one per assert site -- rather than pooling them; reproduced here. */
char DOWNSCALE_C_5F8378[]    = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\downscale.c";
char TI_LEVEL_EQ_ONE_5F83A8[] = "ti->level==1";
char DOWNSCALE_C_5F83B8[]    = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\downscale.c";
char W_AND_1_EQ_ZERO_5F83E8[] = "(w & 1)==0";
char DOWNSCALE_C_5F83F4[]    = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\downscale.c";
char DEST_NEQ_NULL_5F8424[]  = "dest!=NULL";
char DOWNSCALE_C_5F8430[]    = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\downscale.c";
char FALSE_5F8460[]          = "FALSE";

/* ------------------------------------------------------------------ */
/*  0x469130                                                          */
/* ------------------------------------------------------------------ */

char __cdecl downscale_HalveRGB24_469130(struct hal_tex_info *ti)
{
    /* outRGB is THREE uint16 entries at [ebp-8]: the sampler writes
     * words at +0, +2 and +4 (movzx ... ; mov word ptr [ecx+4], ax at
     * 0x4699F9) and this function reads bytes back from [ebp-8],
     * [ebp-6] and [ebp-4]. The decompiler typed the slot as uint16[2] plus a
     * separate int v63 at [ebp-4]; v63 is outRGB[2]. */
    uint16_t       outRGB[3];   /* [ebp-8]   */
    unsigned char *dest;        /* [ebp-0Ch] */
    float          stepX;       /* [ebp-14h] */
    int            w;           /* [ebp-18h] */
    int            i;           /* [ebp-1Ch] */
    int            k;           /* [ebp-1Ch] */
    int            m;           /* [ebp-1Ch] */
    int            height;      /* [ebp-20h] */
    int            j;           /* [ebp-24h] */
    void          *scratch;     /* [ebp-28h] */
    int            x;           /* [ebp-2Ch] */
    int            stepY;       /* [ebp-30h] */
    int            y;           /* [ebp-34h] */
    int            nw;          /* [ebp-38h] */
    int            nh;          /* [ebp-3Ch] */
    int            destIndex;   /* [ebp-40h] */

    if ((uint8_t)ti->texture_format.level != 1)
        _assert(TI_LEVEL_EQ_ONE_5F83A8, DOWNSCALE_C_5F8378, 63);
    w = ti->width;
    height = ti->height;
    if ((w <= 2 && height <= 2) || ((uint16_t)ti->texture_format.formatWord & 0xF) != 3)
        return 0;
    if ((w & 1) != 0)
        _assert(W_AND_1_EQ_ZERO_5F83E8, DOWNSCALE_C_5F83B8, 74);
    /* The original leaves nw / nh uninitialised on the alpha path; they
     * are seeded with the halved extents here. */
    nw = w >> 1;
    nh = height >> 1;
    /* Alpha-bearing formats (0x8000) hit a bare assert(FALSE) and skip
     * the resample entirely. _assert reports and then returns, so
     * control falls through to the shared tail below, which stores the
     * halved extents and returns 1. */
    if (((uint16_t)ti->texture_format.formatWord & 0x8000u) != 0)
    {
        _assert(FALSE_5F8460, DOWNSCALE_C_5F8430, 162);
    }
    else
    {
        dest = ti->data;
        scratch = gsys_Malloc_5846F0((unsigned int)(3 * height * w), 0);
        if (!dest)
            _assert(DEST_NEQ_NULL_5F8424, DOWNSCALE_C_5F83F4, 85);
        memcpy(scratch, dest, (size_t)(3 * height * w));
        /* fild / fidiv / fstp at 0x469239: single-precision ratio kept as a
         * float. The height ratio at 0x469254 is the same x87 division but
         * its result is truncated to int by _ftol -- the asymmetry is in
         * the binary, not a transcription slip. */
        stepX = (float)(w - 2) / (float)(nw - 2);
        stepY = (int)((double)(height - 2) / (double)(nh - 2));

        destIndex = 0;

        /* Top-left corner -- corner samples are stored unclamped. */
        downscale_SampleBox2x2_46996D(outRGB, scratch, w, 0.0f, 0.0f);
        dest[destIndex] = (unsigned char)outRGB[0];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[1];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[2];
        ++destIndex;

        /* Top row. The `>= 0xFF -> 0xFF` clamp on every interior sample is
         * dead-equivalent -- (4 * 255 + 2) >> 2 is 255 -- but preserved for
         * parity. The binary spills each clamp result to its own stack
         * temp; a single expression is identical in effect. */
        x = 1;
        for (i = 1; i < nw - 1; ++i)
        {
            downscale_SampleBox2x2_46996D(outRGB, scratch, w, (float)x, 0.0f);
            dest[destIndex] = (unsigned char)(outRGB[0] >= 0xFF ? 0xFF : outRGB[0]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[1] >= 0xFF ? 0xFF : outRGB[1]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[2] >= 0xFF ? 0xFF : outRGB[2]);
            ++destIndex;
            x = (int)((double)x + (double)stepX);
        }

        /* Top-right corner. */
        downscale_SampleBox2x2_46996D(outRGB, scratch, w, (float)(w - 1), 0.0f);
        dest[destIndex] = (unsigned char)outRGB[0];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[1];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[2];
        ++destIndex;

        /* Middle rows: left edge, interior, right edge. */
        y = 1;
        for (j = 1; j < nh - 1; ++j)
        {
            downscale_SampleBox2x2_46996D(outRGB, scratch, w, 0.0f, (float)y);
            dest[destIndex] = (unsigned char)(outRGB[0] >= 0xFF ? 0xFF : outRGB[0]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[1] >= 0xFF ? 0xFF : outRGB[1]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[2] >= 0xFF ? 0xFF : outRGB[2]);
            ++destIndex;

            x = 1;
            for (k = 1; k < nw - 1; ++k)
            {
                downscale_SampleBox2x2_46996D(outRGB, scratch, w, (float)x, (float)y);
                dest[destIndex] = (unsigned char)(outRGB[0] >= 0xFF ? 0xFF : outRGB[0]);
                ++destIndex;
                dest[destIndex] = (unsigned char)(outRGB[1] >= 0xFF ? 0xFF : outRGB[1]);
                ++destIndex;
                dest[destIndex] = (unsigned char)(outRGB[2] >= 0xFF ? 0xFF : outRGB[2]);
                ++destIndex;
                x = (int)((double)x + (double)stepX);
            }

            /* Right edge. Unlike the top / bottom rows -- which build the
             * coordinate as the integer w - 1 and then fild it -- this site
             * converts w first and subtracts a 1.0f constant (fild [ebp-18h]
             * / fsub ds:[0x5C0370] at 0x469623). Same value, different
             * source expression; kept verbatim. */
            downscale_SampleBox2x2_46996D(outRGB, scratch, w, (float)w - 1.0f, (float)y);
            dest[destIndex] = (unsigned char)(outRGB[0] >= 0xFF ? 0xFF : outRGB[0]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[1] >= 0xFF ? 0xFF : outRGB[1]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[2] >= 0xFF ? 0xFF : outRGB[2]);
            ++destIndex;

            y += stepY;
        }

        /* Bottom-left corner. */
        downscale_SampleBox2x2_46996D(outRGB, scratch, w, 0.0f, (float)(height - 1));
        dest[destIndex] = (unsigned char)outRGB[0];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[1];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[2];
        ++destIndex;

        /* Bottom row. */
        x = 1;
        for (m = 1; m < nw - 1; ++m)
        {
            downscale_SampleBox2x2_46996D(outRGB, scratch, w, (float)x, (float)(height - 1));
            dest[destIndex] = (unsigned char)(outRGB[0] >= 0xFF ? 0xFF : outRGB[0]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[1] >= 0xFF ? 0xFF : outRGB[1]);
            ++destIndex;
            dest[destIndex] = (unsigned char)(outRGB[2] >= 0xFF ? 0xFF : outRGB[2]);
            ++destIndex;
            x = (int)((double)x + (double)stepX);
        }

        /* Bottom-right corner. */
        downscale_SampleBox2x2_46996D(outRGB, scratch, w, (float)(w - 1), (float)(height - 1));
        dest[destIndex] = (unsigned char)outRGB[0];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[1];
        ++destIndex;
        dest[destIndex] = (unsigned char)outRGB[2];
        ++destIndex;

        gsys_free_584960(scratch);
    }
    ti->width = (int16_t)nw;
    ti->height = (int16_t)nh;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  0x46996D                                                          */
/* ------------------------------------------------------------------ */

void __cdecl downscale_SampleBox2x2_46996D(uint16_t *outRGB,
                                           const uint8_t *src,
                                           int       srcWidth,
                                           float     srcX,
                                           float     srcY)
{
    int xFloor;   /* [ebp-4]   */
    int xRound;   /* [ebp-8]   */
    int yFloor;   /* [ebp-0Ch] */
    int yRound;   /* [ebp-10h] */
    int offset;   /* [ebp-14h] */

    /* The +0.0f addends are real fadd ds:[0x5C0374] instructions, not
     * transcription noise; kept so the rounding behaviour of the four
     * conversions stays identical. */
    xFloor = (int)(srcX + 0.0f);
    yFloor = (int)(srcY + 0.0f);
    xRound = (int)(srcX + 0.5f);
    yRound = (int)(srcY + 0.5f);

    offset = 3 * (srcWidth * yFloor + xFloor);
    outRGB[0] = src[offset];
    outRGB[1] = src[offset + 1];
    outRGB[2] = src[offset + 2];

    offset = 3 * (srcWidth * yFloor + xRound);
    outRGB[0] = (uint16_t)(outRGB[0] + src[offset]);
    outRGB[1] = (uint16_t)(outRGB[1] + src[offset + 1]);
    outRGB[2] = (uint16_t)(outRGB[2] + src[offset + 2]);

    offset = 3 * (srcWidth * yRound + xFloor);
    outRGB[0] = (uint16_t)(outRGB[0] + src[offset]);
    outRGB[1] = (uint16_t)(outRGB[1] + src[offset + 1]);
    outRGB[2] = (uint16_t)(outRGB[2] + src[offset + 2]);

    offset = 3 * (srcWidth * yRound + xRound);
    outRGB[0] = (uint16_t)(outRGB[0] + src[offset]);
    outRGB[1] = (uint16_t)(outRGB[1] + src[offset + 1]);
    outRGB[2] = (uint16_t)(outRGB[2] + src[offset + 2]);

    outRGB[0] = (uint16_t)((outRGB[0] + 2) >> 2);
    outRGB[1] = (uint16_t)((outRGB[1] + 2) >> 2);
    outRGB[2] = (uint16_t)((outRGB[2] + 2) >> 2);
}
