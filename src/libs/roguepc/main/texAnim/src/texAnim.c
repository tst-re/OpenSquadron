/*
 * texAnim -- texture frame animations and palette-range cycles.
 *
 * Port of D:\Scoundrel\Code\RoguePC\src\main\tex_anim.c (EXE 0x48C380..0x48CA83).
 */

#include <stdint.h>
#include <string.h>

#include <hal/texture.h>
#include <gsys/memory.h>
#include <gsys/resource.h>

#include "texAnim/texAnim.h"
#include "internal/texAnim_internal.h"

/* ------------------------------------------------------------------ */
/*  Texture frame animations                                           */
/* ------------------------------------------------------------------ */

void __cdecl texAnim_AllocTable_48C380(int count)
{
    int i;

    texAnim_TAnimCount_64C1A8 = count;
    texAnim_TAnimTab_64C1AC = (struct texAnim_slot *)gsys_Malloc_5846F0((unsigned int)(28 * count), 0);
    if (!texAnim_TAnimTab_64C1AC)
        gsys_ReportFatalAssert(TANIM_TAB_NULL_5FC49C, TEX_ANIM_C_5FC46C, 45);
    for (i = 0; i < count; ++i)
        texAnim_TAnimTab_64C1AC[i].flags = 0;
}

void __cdecl texAnim_FreeTable_48C3EE(void)
{
    int i;

    for (i = 0; i < texAnim_TAnimCount_64C1A8; ++i)
    {
        if ((texAnim_TAnimTab_64C1AC[i].flags & TEXANIM_SLOT_OCCUPIED) != 0)
            gsys_free_584960(texAnim_TAnimTab_64C1AC[i].buf);
    }
    gsys_free_584960(texAnim_TAnimTab_64C1AC);
}

void __cdecl texAnim_SetAnimParams_48C451(uint16_t index, float speed, uint16_t flags)
{
    if ((int)index < texAnim_TAnimCount_64C1A8)
    {
        texAnim_TAnimTab_64C1AC[index].rate = texAnim_ftol_59E130(256.0f * speed);
        texAnim_TAnimTab_64C1AC[index].flags =
            (uint16_t)(flags | TEXANIM_SLOT_OCCUPIED | TEXANIM_SLOT_ANIMATING);
    }
}

void __cdecl texAnim_SetAnimSpeed_48C4B3(uint16_t index, float speed)
{
    if ((int)index < texAnim_TAnimCount_64C1A8)
        texAnim_TAnimTab_64C1AC[index].rate = texAnim_ftol_59E130(256.0f * speed);
}

unsigned int __cdecl texAnim_GetCurrentFrame_48C4F0(uint16_t index)
{
    return (texAnim_TAnimTab_64C1AC[index].phase >> 8)
         % (uint32_t)(int32_t)texAnim_TAnimTab_64C1AC[index].frameCount;
}

void __cdecl texAnim_Update_48C52A(float deltaTime)
{
    int                  slotsLeft;
    struct texAnim_slot *ta;
    uint16_t             oldFrame;
    uint16_t             frame;

    slotsLeft = texAnim_TAnimCount_64C1A8;
    ta = texAnim_TAnimTab_64C1AC;
    while (slotsLeft > 0)
    {
        if ((ta->flags & TEXANIM_SLOT_ANIMATING) != 0)
        {
            oldFrame = (uint16_t)(ta->phase >> 8);
            ta->phase = texAnim_ftol_59E130((double)ta->phase + (double)ta->rate * deltaTime);
            if ((uint32_t)oldFrame != ta->phase >> 8)
            {
                frame = (uint16_t)((ta->phase >> 8) % (uint32_t)(int32_t)ta->frameCount);
                hal_UploadTextureData_569D80(
                    &ta->buf->state,
                    (char *)&ta->buf->frames[(int)frame * ta->buf->state.byteSize]);
            }
        }
        --slotsLeft;
        ++ta;
    }
}

uint16_t __cdecl texAnim_LoadAnimation_48C617(char *materialName, char *resourcePath)
{
    uint16_t                        materialIndex;
    uint16_t                        slotIndex;
    int                             handleIndex;
    int                             allocSize;
    unsigned int                    dataSize;
    int                             frameIdx;
    struct hal_texture_update_state src;
    struct texAnim_slot            *ta;
    char                           *destBuf;
    struct texAnim_frame_header    *frame;
    void                           *data;

    materialIndex = hal_FindMaterialByName_569B00(materialName);
    if (materialIndex == 0xFFFF)
        return 0xFFFF;
    if (!hal_BeginTextureUpload_569B90(materialIndex, &src))
        return 0xFFFF;

    for (slotIndex = 0;
         (int)slotIndex < texAnim_TAnimCount_64C1A8
             && (texAnim_TAnimTab_64C1AC[slotIndex].flags & TEXANIM_SLOT_OCCUPIED) != 0;
         ++slotIndex)
    {
        ;
    }
    if ((int)slotIndex >= texAnim_TAnimCount_64C1A8)
        return 0xFFFF;

    ta = &texAnim_TAnimTab_64C1AC[slotIndex];
    ta->flags = TEXANIM_SLOT_OCCUPIED;
    ta->rate = 0;
    ta->phase = 0;

    allocSize = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, resourcePath);
    data = gsys_Malloc_5846F0((unsigned int)allocSize, 0);
    if (!data)
        gsys_ReportFatalAssert(DATA_NEQ_NULL_5FC4E0, TEX_ANIM_C_5FC4B0, 147);
    dataSize = (unsigned int)gsys_GetResourceLength_587480(game_DataResourceId_7051F0, resourcePath);
    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0, game_DataResourceId_7051F0, resourcePath, 0);
    gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex, 0, dataSize, data);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);

    frame = (struct texAnim_frame_header *)data;
    ta->frameCount = 0;
    while ((unsigned int)((char *)data + dataSize - (char *)frame) > 0x10)
    {
        frame = (struct texAnim_frame_header *)
            (((uintptr_t)frame + (uintptr_t)frame->payloadSize + 7) & ~(uintptr_t)3);
        ta->frameCount = (int16_t)(ta->frameCount + 1);
    }

    ta->buf = (struct texAnim_frame_buffer *)gsys_Malloc_5846F0(
        (unsigned int)(src.byteSize * (int)ta->frameCount + 20), 0);
    if (!ta->buf)
        gsys_ReportFatalAssert(TA_BUF_NULL_5FC520, TEX_ANIM_C_5FC4F0, 164);
    memcpy(ta->buf, &src, 0x14u);

    frame = (struct texAnim_frame_header *)data;
    for (frameIdx = 0; frameIdx < (int)ta->frameCount; ++frameIdx)
    {
        halHelper_FixupTexInfoPointers_46C2D0(&frame->texInfo, &frame->texInfo);
        destBuf = (char *)&ta->buf->frames[frameIdx * src.byteSize];
        hal_ConvertAndUploadTexture_569BE0(&ta->buf->state,
                                           &destBuf,
                                           (char **)&frame->texInfo,
                                           (char *)(intptr_t)frame->texInfo.palette_offset);
        frame = (struct texAnim_frame_header *)
            (((uintptr_t)frame + (uintptr_t)frame->payloadSize + 7) & ~(uintptr_t)3);
    }

    gsys_free_584960(data);
    return slotIndex;
}

/* ------------------------------------------------------------------ */
/*  Palette cycles                                                     */
/* ------------------------------------------------------------------ */

void __cdecl texAnim_ResetPaletteCycles_48C8AA(void)
{
    int i;

    for (i = 0; i < 8; ++i)
        texAnim_PaletteCycles_64C1B0[i].flags = 0;
}

int16_t __cdecl texAnim_RegisterPaletteCycle_48C8DB(const char *materialName,
                                                     uint8_t firstEntry,
                                                     uint8_t entryCount,
                                                     float stepRate,
                                                     uint16_t flags)
{
    int                           slotIndex;
    struct texAnim_palette_cycle *slot;
    uint16_t                      materialIndex;
    uint16_t                      paletteSlot;

    slotIndex = 0;
    slot = texAnim_PaletteCycles_64C1B0;
    while (slotIndex < 8)
    {
        if (!slot->flags)
        {
            materialIndex = hal_FindMaterialByName_569B00(materialName);
            if (materialIndex != 0xFFFF)
            {
                paletteSlot = (uint16_t)hal_GetTexturePaletteSlot_569DE0(materialIndex);
                if (paletteSlot != 0xFFFF)
                {
                    slot->paletteSlot = paletteSlot;
                    slot->firstEntry = firstEntry;
                    slot->entryCount = entryCount;
                    slot->rate = (uint16_t)texAnim_ftol_59E130(stepRate * 256.0f);
                    slot->phase = 0;
                    slot->flags = flags;
                    return (int16_t)slotIndex;
                }
            }
        }
        ++slotIndex;
        ++slot;
    }
    return -1;
}

void __cdecl texAnim_UpdatePaletteCycles_48C9B0(float dt)
{
    int                           slotIndex;
    struct texAnim_palette_cycle *slot;

    slotIndex = 0;
    slot = texAnim_PaletteCycles_64C1B0;
    while (slotIndex < 8)
    {
        if (slot->flags)
        {
            slot->phase = (uint16_t)texAnim_ftol_59E130((double)slot->phase + (double)slot->rate * dt);
            while ((slot->phase & 0xFF00) != 0)
            {
                slot->phase = (uint16_t)(slot->phase - 0x100);
                hal_CyclePaletteRange_569B50(slot->paletteSlot,
                                             slot->firstEntry,
                                             slot->entryCount,
                                             (int16_t)((slot->flags & TEXANIM_PCYCLE_FORWARD) != 0 ? 1 : -1));
            }
        }
        ++slotIndex;
        ++slot;
    }
}
