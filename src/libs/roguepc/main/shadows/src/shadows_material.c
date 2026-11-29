/**
 * @file shadows_material.c
 * @brief Shadow texture material cache and the module's static data.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 */
#include "internal/shadows_internal.h"

/* ------------------------------------------------------------------ */
/*  Module data                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief The four quad records copied into every new shadow.
 *
 * Face header {flags 0x0E, layoutWord 0x0A0C9005}, the grid indices of the
 * quad (top-left, bottom-left and top-right, bottom-right quads of the 3x3 grid) and (u, v) pairs that mirror
 * U around the centre column. reserved08/materialIdx and the colour are filled
 * at run time.
 *
 * Original: shadows_StateInteriorTemplate_5FB2B8 (0x5FB2B8, .data).
 */
struct shadows_RampElem shadows_StateInteriorTemplate_5FB2B8[4] =
{
    {
        { 0x0Eu, 0x0A0C9005u, 0u, 0u },
        { 0, 3, 4, 1 },
        { { 0, 0 }, { 0, 2048 }, { 4096, 2048 }, { 4096, 0 } },
        { 0u, 0u, 0u, 0u }
    },
    {
        { 0x0Eu, 0x0A0C9005u, 0u, 0u },
        { 1, 4, 5, 2 },
        { { 4096, 0 }, { 4096, 2048 }, { 0, 2048 }, { 0, 0 } },
        { 0u, 0u, 0u, 0u }
    },
    {
        { 0x0Eu, 0x0A0C9005u, 0u, 0u },
        { 3, 6, 7, 4 },
        { { 0, 2048 }, { 0, 4096 }, { 4096, 4096 }, { 4096, 2048 } },
        { 0u, 0u, 0u, 0u }
    },
    {
        { 0x0Eu, 0x0A0C9005u, 0u, 0u },
        { 4, 7, 8, 5 },
        { { 4096, 2048 }, { 4096, 4096 }, { 0, 4096 }, { 0, 2048 } },
        { 0u, 0u, 0u, 0u }
    }
};

/** @brief "pl_crafts/shadows_TM" -- texture blob resource path. Original: 0x5FB358. */
const char PL_CRAFTS_SHADOWS_TM_PATH_5FB358[] = "pl_crafts/shadows_TM";
/** @brief Source file name for the assertion report. Original: 0x5FB370. */
const char SHADOWS_C_5FB370[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\shadows.c";
/** @brief "sv != NULL" -- assertion text. Original: 0x5FB3A0. */
const char SV_NEQ_NULL_5FB3A0[] = "sv != NULL";

/**
 * @brief HAL material id per shadow texture class (0xFFFF = not loaded).
 *
 * Zero-initialised (.bss); shadows_ResetMaterialCache_48882E sets every
 * entry to 0xFFFF at level and cutscene setup.
 *
 * Original: 0x704CA0.
 */
uint16_t shadows_MaterialByClass_704CA0[14];

/* ------------------------------------------------------------------ */
/*  Functions                                                          */
/* ------------------------------------------------------------------ */

void __cdecl shadows_EnsureMaterialLoaded_487710(int slotIdx)
{
    struct hal_material material;
    int k;
    struct shadows_TextureChunkHeader *chunk;
    struct shadows_TextureChunkHeader *chunkBlob;

    if ( shadows_MaterialByClass_704CA0[slotIdx] == 0xFFFF )
    {
        chunkBlob = (struct shadows_TextureChunkHeader *)data_LoadRawDataDefault_469116(PL_CRAFTS_SHADOWS_TM_PATH_5FB358);
        while ( 1 )
        {
            chunk = chunkBlob;
            for ( k = 0; k < slotIdx; ++k )
            {
                /* lea eax,[chunk+offset+7]; and al,0FCh: round down to 4 bytes */
                chunk = (struct shadows_TextureChunkHeader *)
                        ((uintptr_t)((char *)chunk + chunk->nextChunkOffset + 7) & ~(uintptr_t)3);
            }
            halHelper_FixupTexInfoPointers_46C2D0(&chunk->texInfo, &chunk->texInfo);
            /* or ch, 20h on the 16-bit format word (chunk + 0x32) */
            chunk->texInfo.texture_format.formatWord =
                (int16_t)((uint16_t)chunk->texInfo.texture_format.formatWord | 0x2000u);
            material.type = 1;
            material.name[0] = 0;
            shadows_MaterialByClass_704CA0[slotIdx] = (uint16_t)hal_CreateMaterial_5698B0(&material, &chunk->texInfo, 1);
            /* then slots 9..12: every one still 0xFFFF is loaded by the next loop pass */
            slotIdx = 9;
            if ( shadows_MaterialByClass_704CA0[9] != 0xFFFF )
            {
                slotIdx = 10;
                if ( shadows_MaterialByClass_704CA0[10] != 0xFFFF )
                {
                    slotIdx = 11;
                    if ( shadows_MaterialByClass_704CA0[11] != 0xFFFF )
                    {
                        slotIdx = 12;
                        if ( shadows_MaterialByClass_704CA0[12] != 0xFFFF )
                            break;
                    }
                }
            }
        }
        gsys_free_584960(chunkBlob);
    }
}

void __cdecl shadows_ResetMaterialCache_48882E(void)
{
    int i;

    for ( i = 0; i < 14; ++i )
        shadows_MaterialByClass_704CA0[i] = 0xFFFF;
}
