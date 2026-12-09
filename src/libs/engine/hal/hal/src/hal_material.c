/**
 * @file hal_material.c
 * @brief HAL material and texture catalog (object file hal_material.c,
 *        0x5696A0..0x569E6F): texture dispatch, material slots, streaming
 *        texture upload and palette cycling.
 *
 * Storage: hal_Materials_79AE80 (2048 x 36 B) and
 * hal_FormatPreferenceTable_6D022C (1024 B, left zero: only the Glide init
 * path fills it).
 *
 * Slot 0 is reserved: hal_FreeMaterial_5697E0(0) returns 0 and
 * hal_FreeAllMaterials_569850 starts at slot 1. hal_FreeMaterial releases the
 * texture only when no other slot shares its texture index.
 *
 * Every backend-side step goes through hal_backend_vtable in place of the
 * original's rendererType branches (0 Glide, 1 D3D; no Glide backend is built).
 */

#include <string.h>

#include "gsys/memory.h"        /* gsys_Malloc_5846F0, gsys_free_584960 */

#include "hal/backend.h"
#include "hal/convert.h"
#include "hal/material.h"
#include "hal/texture.h"
#include "hal/types.h"

#include "internal/hal_material_internal.h"
#include "internal/hal_texture_internal.h"

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

/** hal_Materials_79AE80: 2048 slots x 36 B = 0x12000 B. */
struct hal_material hal_Materials_79AE80[HAL_MATERIAL_COUNT];

struct hal_format_preference_table hal_FormatPreferenceTable_6D022C;

static const char HAL_MATERIAL_C_63AFE4[]                = "hal_material.c";
static const char STRLEN_NEWMAT_NAME_LT_16_63AFC8[]      = "strlen(newmat->name)<=16";
static const char STRLEN_TEXINFO_NAME_LT_16_63AFAC[]     = "strlen(texinfo->name)<=16";

/* ------------------------------------------------------------------ */
/*  Texture dispatch                                                   */
/* ------------------------------------------------------------------ */

void hal_InitTextures_5696A0(void) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->InitTextures) {
        backend->InitTextures();
    }
}

void hal_FreeAllTextures_5696C0(void) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->FreeAllTextures) {
        backend->FreeAllTextures();
    }
}

void __fastcall hal_FreeTexture_5696E0(uint16_t textureIndex) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->FreeTexture) {
        backend->FreeTexture(textureIndex);
    }
}

int16_t hal_CreateTexture_569700(struct hal_tex_info *texInfo,
                                 uint16_t existingIndex,
                                 int unusedEdi,
                                 char *paletteData,
                                 uint16_t width,
                                 uint16_t height,
                                 uint16_t format,
                                 char mipLevels,
                                 int alphaMapScaleExp,
                                 unsigned int *colorKeySrc,
                                 const char *name) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->CreateTexture) {
        return backend->CreateTexture(texInfo, existingIndex, unusedEdi,
                                      paletteData, width, height, format,
                                      mipLevels, alphaMapScaleExp,
                                      colorKeySrc, name);
    }
    return -1;
}

void __fastcall hal_GetTexSize_569780(uint16_t texIndex,
                                      uint16_t *outWidth,
                                      uint16_t *outHeight) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->GetTexSize) {
        backend->GetTexSize(texIndex, outWidth, outHeight);
    }
}

char __fastcall hal_CheckTextureFormat_5697B0(uint16_t texIndex,
                                              uint16_t format) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->CheckTextureFormat) {
        /* The backend result is discarded; the function always returns 1. */
        (void)backend->CheckTextureFormat(texIndex, format);
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Free                                                               */
/* ------------------------------------------------------------------ */

char __fastcall hal_FreeMaterial_5697E0(uint16_t materialIndex) {
    int16_t  type;
    uint16_t index;
    uint16_t i;

    if (!materialIndex) {
        return 0;
    }
    type = hal_Materials_79AE80[materialIndex].type;
    if (!type) {
        return 0;
    }
    hal_Materials_79AE80[materialIndex].type = 0;

    /* Type bit 0 = has a texture: release it unless another slot uses it. */
    if ((type & 1) != 0) {
        index = hal_Materials_79AE80[materialIndex].index;
        i = 0;
        while (!hal_Materials_79AE80[i].type
               || hal_Materials_79AE80[i].index != index) {
            if (++i >= HAL_MATERIAL_COUNT) {
                hal_FreeTexture_5696E0(index);
                return 1;
            }
        }
    }
    return 1;
}

char hal_FreeAllMaterials_569850(void) {
    for (uint16_t i = 1; i < HAL_MATERIAL_COUNT; ++i) {
        if (hal_Materials_79AE80[i].type) {
            hal_FreeMaterial_5697E0(i);
        }
    }
    return 1;
}

char __fastcall hal_GetTextureDimensions_569880(uint16_t materialId,
                                                uint16_t *outWidth,
                                                uint16_t *outHeight) {
    if ((hal_Materials_79AE80[materialId].type & 1) == 0) {
        return 0;
    }
    hal_GetTexSize_569780(hal_Materials_79AE80[materialId].index,
                          outWidth, outHeight);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Create + Init                                                      */
/* ------------------------------------------------------------------ */

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material,
                                             struct hal_tex_info *texInfo,
                                             char useDefaults) {
    int slot = 0;
    while (slot < HAL_MATERIAL_COUNT
           && hal_Materials_79AE80[slot].type) {
        ++slot;
    }
    if (slot != HAL_MATERIAL_COUNT) {
        /* 16-bit store of 0xFFFF. */
        hal_Materials_79AE80[slot].index = (uint16_t)-1;
    }
    return hal_InitMaterial_569900(slot, material, texInfo, useDefaults, 0);
}

int16_t __fastcall hal_InitMaterial_569900(int slotIndex,
                                           struct hal_material *material,
                                           struct hal_tex_info *texInfo,
                                           char useDefaults,
                                           char reuseTexture) {
    const char *texName;
    int         nameEnd;
    size_t      nameSize;
    int         existingIndex;
    uint16_t    newTextureIndex;

    if (slotIndex != 2048 && slotIndex != 0xFFFF) {
        if (strlen(material->name) > 0x10) {
            _assert(STRLEN_NEWMAT_NAME_LT_16_63AFC8, HAL_MATERIAL_C_63AFE4, 247);
        }
        if (useDefaults) {
            material->specular       = 0;
            material->ambient = 1.0f;
            material->diffuse  = 1.0f;
            material->shininess    = 0;
            material->type       = 2;
        }
        if (texInfo) {
            texName  = texInfo->name;
            nameSize = strlen(texName) + 1;
            nameEnd  = (int)(uintptr_t)&texName[nameSize];
            if (nameSize - 1 > 0x10) {
                _assert(STRLEN_TEXINFO_NAME_LT_16_63AFAC, HAL_MATERIAL_C_63AFE4, 264);
            }
            if (reuseTexture) {
                existingIndex = hal_Materials_79AE80[slotIndex].index;
            } else {
                existingIndex = (uint16_t)-1;
            }
            /* nameEnd is the repne-scasb residue of EDI and is not read by the
             * callee. The alphaMapScaleExp argument carries alphaMapScaleExp in its
             * low byte only. */
            newTextureIndex = (uint16_t)hal_CreateTexture_569700(
                    texInfo,
                    (uint16_t)existingIndex,
                    nameEnd,
                    (char *)(uintptr_t)texInfo->palette_offset,
                    (uint16_t)texInfo->width,
                    (uint16_t)texInfo->height,
                    (uint16_t)texInfo->texture_format.formatWord,
                    (char)texInfo->texture_format.level,
                    (int)(uint8_t)texInfo->texture_format.alphaMapScaleExp,
                    (unsigned int *)&texInfo->transparentColorR,
                    texInfo->name);
            if (newTextureIndex == 0xFFFF) {
                return -1;
            }
            material->type  = (int16_t)(material->type | 1);
            material->index = newTextureIndex;
        }
        memcpy(&hal_Materials_79AE80[slotIndex], material,
               sizeof(struct hal_material));
        return (int16_t)slotIndex;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/*  Update                                                             */
/* ------------------------------------------------------------------ */

int16_t __fastcall hal_UpdateMaterial_569A20(uint16_t materialId,
                                             struct hal_material *material,
                                             struct hal_tex_info *texInfo,
                                             char useDefaults) {
    int16_t type = hal_Materials_79AE80[materialId].type;

    if (!type) {
        return -1;
    }

    if ((type & 1) != 0) {
        /* Same dimensions and an accepted format: refresh in place. */
        if (texInfo) {
            uint16_t curWidth  = 0;
            uint16_t curHeight = 0;
            hal_GetTextureDimensions_569880(materialId, &curWidth, &curHeight);
            if (curWidth == (uint16_t)texInfo->width
                && curHeight == (uint16_t)texInfo->height
                && hal_CheckTextureFormat_5697B0(
                       hal_Materials_79AE80[materialId].index,
                       (uint16_t)texInfo->texture_format.formatWord)) {
                return hal_InitMaterial_569900(materialId, material, texInfo,
                                               useDefaults, 1);
            }
        }
    } else if (!texInfo) {
        return hal_InitMaterial_569900(materialId, material, NULL,
                                       useDefaults, 0);
    }

    if (hal_FreeMaterial_5697E0(materialId)) {
        return hal_InitMaterial_569900(materialId, material, texInfo,
                                       useDefaults, 0);
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/*  Lookup, palette cycling, streaming texture upload                  */
/* ------------------------------------------------------------------ */

uint16_t __fastcall hal_FindMaterialByName_569B00(const char *name) {
    uint16_t slot = 0;
    for (;;) {
        if (hal_Materials_79AE80[slot].type) {
            if (!strncmp(hal_Materials_79AE80[slot].name, name, 0x10u)) {
                break;
            }
        }
        if (++slot >= 0x800u) {
            return (uint16_t)-1;
        }
    }
    return slot;
}

char __fastcall hal_CyclePaletteRange_569B50(uint16_t paletteSlot, uint8_t firstEntry,
                                             uint16_t entryCount, int16_t direction) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->CyclePaletteRange) {
        return backend->CyclePaletteRange(paletteSlot, firstEntry, entryCount, direction);
    }
    return 0;
}

char __fastcall hal_BeginTextureUpload_569B90(uint16_t materialIndex,
                                              struct hal_texture_update_state *state) {
    const struct hal_backend_vtable *backend;
    uint16_t index;

    if ((hal_Materials_79AE80[materialIndex].type & 1) == 0) {
        return 0;
    }
    index = hal_Materials_79AE80[materialIndex].index;
    state->matIdx = materialIndex;
    backend = hal_active_backend;
    if (backend && backend->PrepareTextureUpload) {
        backend->PrepareTextureUpload(index, &state->matIdx);
    }
    return 1;
}

char __fastcall hal_ConvertAndUploadTexture_569BE0(
        struct hal_texture_update_state *state,
        char **destBuf,
        char **srcData,
        char *paletteData) {
    const struct hal_backend_vtable *backend;
    char *stagingBuf;
    uint16_t formatFlags;
    void *colorKeyD3d;
    char srcHasAlpha;

    if (*destBuf) {
        state->flagsByte = 0;
    } else {
        stagingBuf = (char *)gsys_Malloc_5846F0((unsigned int)state->byteSize, 0);
        *destBuf = stagingBuf;
        if (!stagingBuf) {
            return 0;
        }
        state->flagsByte = 1;
    }
    backend = hal_active_backend;
    if (backend && backend->ConvertTexturePixels) {
        formatFlags = state->formatFlags;
        srcHasAlpha = (char)((formatFlags & 0x8000) != 0);
        colorKeyD3d = (formatFlags & 0x4000) != 0 ? state->paletteDescriptor : 0;
        if (backend->ConvertTexturePixels(*destBuf,
                                          hal_Materials_79AE80[state->matIdx].index,
                                          srcData, paletteData, 1u, colorKeyD3d)) {
            if ((state->formatFlags & 0xF) == 0) {
                if (backend->CopyPaletteRange) {
                    backend->CopyPaletteRange(&(*destBuf)[state->byteSize - 48],
                                              paletteData, 0, 0x10u, srcHasAlpha, 0);
                }
                return 1;
            }
            if ((state->formatFlags & 0xF) == 1) {
                if (backend->CopyPaletteRange) {
                    backend->CopyPaletteRange(&(*destBuf)[state->byteSize - 768],
                                              paletteData, 0, 0x100u, srcHasAlpha, 0);
                }
                return 1;
            }
        }
    }
    return 1;
}

char __fastcall hal_UploadTextureData_569D80(struct hal_texture_update_state *state,
                                             char *destBuf) {
    const struct hal_backend_vtable *backend;

    if ((hal_Materials_79AE80[state->matIdx].type & 1) == 0) {
        return 0;
    }
    backend = hal_active_backend;
    if (backend && backend->UploadTextureData) {
        backend->UploadTextureData(&state->matIdx, destBuf);
    }
    if ((state->flagsByte & 1) != 0) {
        gsys_free_584960(destBuf);
    }
    return 1;
}

int16_t __fastcall hal_GetTexturePaletteSlot_569DE0(uint16_t materialIndex) {
    const struct hal_backend_vtable *backend;

    if ((hal_Materials_79AE80[materialIndex].type & 1) != 0) {
        backend = hal_active_backend;
        if (backend && backend->GetTexturePaletteSlot) {
            return backend->GetTexturePaletteSlot(hal_Materials_79AE80[materialIndex].index);
        }
    }
    return -1;
}

void __fastcall hal_GetTexturePixelFormat_569E30(
        uint16_t materialIndex,
        struct hal_pixel_format_info *formatInfo) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->GetTexturePixelFormat) {
        backend->GetTexturePixelFormat(hal_Materials_79AE80[materialIndex].index,
                                       formatInfo);
    }
}
