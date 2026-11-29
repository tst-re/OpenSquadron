/**
 * @file pageres_rle.c
 * @brief The @c rle codec: the stream decoder (rle_DecodeBytes / rle_Init /
 *        rle_Finish / rle_ReadByte, from 0x550B80) and the encoder
 *        (rle_Compress / rle_Init / rle_Flush / rle_EncodeByte,
 *        from 0x5BACF0), co-located in pageres.lib. Faithful 1:1 port.
 *
 * Neither object has a tracking string: source names unknown.
 */

#include "pageres/rle.h"

/* ------------------------------------------------------------------ */
/*  Decoder state globals (0x6CF61C..0x6CF628).                        */
/* ------------------------------------------------------------------ */

static int                  rle_Remaining_6CF61C; /* bytes left in the current run */
static int                  rle_State_6CF620;     /* 0=raw, 1=fill, 2=read-header */
static unsigned char        rle_FillByte_6CF624;  /* fill-run repeat byte */
static const unsigned char *rle_SrcPtr_6CF628;    /* source cursor */

/* ------------------------------------------------------------------ */

void __cdecl rle_DecodeBytes_550B80(unsigned char *dst, const unsigned char *src, int size)
{
    rle_Init_550BBB(src);
    while (size--)
        *dst++ = (unsigned char)rle_ReadByte_550BD7();
    rle_Finish_550BD2();
}

void __cdecl rle_Init_550BBB(const unsigned char *src)
{
    rle_SrcPtr_6CF628 = src;
    rle_State_6CF620 = 2;
}

void __cdecl rle_Finish_550BD2(void)
{
    ;
}

char __cdecl rle_ReadByte_550BD7(void)
{
    char value = 0; /* always assigned below (state is 0 or 1); zero-init for /W4 */

    if (rle_State_6CF620 == 2)
    {
        rle_Remaining_6CF61C = (*rle_SrcPtr_6CF628 >> 1) + 1;
        if (*rle_SrcPtr_6CF628++ & 1)
        {
            rle_State_6CF620 = 1;
            rle_FillByte_6CF624 = *rle_SrcPtr_6CF628++;
        }
        else
        {
            rle_State_6CF620 = 0;
        }
    }
    if (rle_State_6CF620)
    {
        if (rle_State_6CF620 == 1)
            value = (char)rle_FillByte_6CF624;
    }
    else
    {
        value = (char)*rle_SrcPtr_6CF628++;
    }
    if (!--rle_Remaining_6CF61C)
        rle_State_6CF620 = 2;
    return value;
}

/* ------------------------------------------------------------------ */
/*  Encoder state globals (0x703510..0x703528).                       */
/*                                                                    */
/*  rle_EncState: 0 = raw run open, 1 = fill run open, 2 = one byte   */
/*  pending (rle_LastByte), 3 = no pending byte.                      */
/* ------------------------------------------------------------------ */

static int            rle_EncState_703510;   /* encoder state (0..3) */
static int            rle_MaxDst_703514;      /* maximum output size */
static unsigned char *rle_DstPtr_703518;      /* output cursor */
static int            rle_DstCount_70351C;    /* bytes written so far */
static unsigned char *rle_CtrlPtr_703520;     /* current control-byte pointer */
static int            rle_MatchRun_703524;    /* consecutive-match counter */
static unsigned char  rle_LastByte_703528;    /* previous input byte */

int __cdecl rle_Compress_5BACF0(unsigned char *dst, char *src, int srcSize, int maxDst)
{
    char ch; /* [esp+1h] [ebp-1h] */

    rle_Init_5BAD44(dst, maxDst);
    while (srcSize--)
    {
        ch = *src++;
        if (rle_EncodeByte_5BADC6(ch))
            return 0;
    }
    return rle_Flush_5BAD6E();
}

int __cdecl rle_Init_5BAD44(unsigned char *dst, int maxDst)
{
    int result; /* eax */

    rle_DstCount_70351C = 0;
    result = maxDst;
    rle_MaxDst_703514 = maxDst;
    rle_DstPtr_703518 = dst;
    rle_EncState_703510 = 3;
    return result;
}

int __cdecl rle_Flush_5BAD6E(void)
{
    if (rle_EncState_703510 == 2)
    {
        if (rle_DstCount_70351C >= rle_MaxDst_703514)
            return 0;
        *rle_DstPtr_703518++ = 0;
        *rle_DstPtr_703518 = rle_LastByte_703528;
        rle_DstCount_70351C += 2;
    }
    return rle_DstCount_70351C;
}

int __cdecl rle_EncodeByte_5BADC6(unsigned char b)
{
    switch (rle_EncState_703510)
    {
        case 0:
            if (b == rle_LastByte_703528)
                ++rle_MatchRun_703524;
            else
                rle_MatchRun_703524 = 0;
            if (rle_MatchRun_703524 >= 3)
            {
                *rle_CtrlPtr_703520 -= 4;
                rle_DstPtr_703518 -= 2;
                rle_CtrlPtr_703520 = rle_DstPtr_703518++;
                *rle_CtrlPtr_703520 = 5;
                rle_EncState_703510 = 1;
                *rle_DstPtr_703518++ = b;
                goto LABEL_25;
            }
            if (rle_DstCount_70351C < rle_MaxDst_703514)
            {
                *rle_CtrlPtr_703520 += 2;
                *rle_DstPtr_703518++ = b;
                if (*rle_CtrlPtr_703520 == 254)
                    rle_EncState_703510 = 3;
                ++rle_DstCount_70351C;
                goto LABEL_25;
            }
            return -1;
        case 1:
            if (b == rle_LastByte_703528)
            {
                *rle_CtrlPtr_703520 += 2;
                if (*rle_CtrlPtr_703520 == 255)
                    rle_EncState_703510 = 3;
            }
            else
            {
                rle_EncState_703510 = 2;
            }
            goto LABEL_25;
        case 2:
            if (b == rle_LastByte_703528)
            {
                if (rle_DstCount_70351C >= rle_MaxDst_703514)
                    return -1;
                rle_CtrlPtr_703520 = rle_DstPtr_703518++;
                *rle_CtrlPtr_703520 = 3;
                rle_EncState_703510 = 1;
                *rle_DstPtr_703518++ = b;
                rle_DstCount_70351C += 2;
            }
            else
            {
                if (rle_DstCount_70351C >= rle_MaxDst_703514)
                    return -1;
                rle_CtrlPtr_703520 = rle_DstPtr_703518++;
                *rle_CtrlPtr_703520 = 2;
                rle_EncState_703510 = 0;
                *rle_DstPtr_703518++ = rle_LastByte_703528;
                *rle_DstPtr_703518++ = b;
                rle_DstCount_70351C += 3;
                rle_MatchRun_703524 = 0;
            }
LABEL_25:
            rle_LastByte_703528 = b;
            return 0;
        case 3:
            rle_EncState_703510 = 2;
            goto LABEL_25;
        default:
            goto LABEL_25;
    }
}
