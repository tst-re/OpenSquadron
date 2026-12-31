#pragma once

/*
 * texAnim -- texture frame animations and palette-range cycles.
 *
 * Two independent fixed tables:
 *
 *  1. Texture frame animations (texAnim_TAnimTab_64C1AC, texAnim_TAnimCount_64C1A8
 *     slots). Each slot binds a HAL material to a private buffer holding the
 *     20-byte hal_texture_update_state of the material texture followed by N
 *     pre-converted frames. An 8.8 fixed-point phase advances by rate * dt;
 *     whenever the whole frame number changes, the new frame is copied into
 *     the live material texture.
 *
 *  2. Palette cycles (texAnim_PaletteCycles_64C1B0, 8 slots). Each slot rotates
 *     a range of a material texture's palette by one entry per whole unit of
 *     its 8.8 fixed-point phase.
 *
 * Original module: D:\Scoundrel\Code\RoguePC\src\main\tex_anim.c
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Palette-cycle slot (public: texAnim_PaletteCycles_64C1B0)          */
/* ------------------------------------------------------------------ */

/** @brief texAnim_palette_cycle.flags bit 0: rotate with direction +1 (clear: -1). */
#define TEXANIM_PCYCLE_FORWARD 0x0001u

/**
 * @brief One palette-range rotation, 10 bytes.
 *
 * A slot is free while @c flags is 0. @c rate and @c phase are 8.8 fixed
 * point (rotation steps per dt unit * 256, accumulated steps * 256).
 *
 * Original: texAnim_palette_cycle (tex_anim.c).
 */
struct texAnim_palette_cycle
{
    uint16_t paletteSlot; /**< +0x00: backend palette slot (hal_GetTexturePaletteSlot_569DE0). */
    uint8_t  firstEntry;  /**< +0x02: first palette entry of the cycled range. */
    uint8_t  entryCount;  /**< +0x03: number of palette entries in the range. */
    uint16_t flags;       /**< +0x04: 0 = free; TEXANIM_PCYCLE_FORWARD = direction +1. */
    uint16_t rate;        /**< +0x06: 8.8 rotation steps per dt unit. */
    uint16_t phase;       /**< +0x08: 8.8 accumulated steps. */
};
_Static_assert(sizeof(struct texAnim_palette_cycle) == 10, "texAnim_palette_cycle must be 10 bytes");
_Static_assert(offsetof(struct texAnim_palette_cycle, paletteSlot) == 0x00, "texAnim_palette_cycle.paletteSlot @ +0x00");
_Static_assert(offsetof(struct texAnim_palette_cycle, firstEntry) == 0x02, "texAnim_palette_cycle.firstEntry @ +0x02");
_Static_assert(offsetof(struct texAnim_palette_cycle, entryCount) == 0x03, "texAnim_palette_cycle.entryCount @ +0x03");
_Static_assert(offsetof(struct texAnim_palette_cycle, flags) == 0x04, "texAnim_palette_cycle.flags @ +0x04");
_Static_assert(offsetof(struct texAnim_palette_cycle, rate) == 0x06, "texAnim_palette_cycle.rate @ +0x06");
_Static_assert(offsetof(struct texAnim_palette_cycle, phase) == 0x08, "texAnim_palette_cycle.phase @ +0x08");

/* Texture-animation slot; layout in src/internal/texAnim_internal.h. */
struct texAnim_slot;

/* ------------------------------------------------------------------ */
/*  Globals                                                            */
/* ------------------------------------------------------------------ */

/** @brief Number of slots in texAnim_TAnimTab_64C1AC (set by texAnim_AllocTable_48C380). */
extern int texAnim_TAnimCount_64C1A8;

/** @brief Texture-animation slot table (16-byte slots). */
extern struct texAnim_slot *texAnim_TAnimTab_64C1AC;

/** @brief Palette-cycle table, 8 slots. */
extern struct texAnim_palette_cycle texAnim_PaletteCycles_64C1B0[8];

/* ------------------------------------------------------------------ */
/*  Texture frame animations                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate the texture-animation slot table and mark every slot free.
 * @param count Number of slots.
 * @details Allocates 28 * @p count bytes although slots are 16 bytes apart; only the flags word of each
 *          slot is cleared. A previous table is not released. Fatal assert "tanim_tab != NULL"
 *          (tex_anim.c line 45) when the allocation fails.
 *
 * Original: tex_anim.c
 */
void __cdecl texAnim_AllocTable_48C380(int count);

/**
 * @brief Free the frame buffer of every occupied slot, then the table.
 * @details texAnim_TAnimTab_64C1AC and texAnim_TAnimCount_64C1A8 are left unchanged.
 */
void __cdecl texAnim_FreeTable_48C3EE(void);

/**
 * @brief Set a slot's playback rate and flags and start it animating.
 * @param index Slot returned by texAnim_LoadAnimation_48C617.
 * @param speed Frames per dt unit.
 * @param flags Caller flag bits merged into the slot flags word.
 * @details Ignored when @p index is not below the slot count. The rate is stored as the truncated 8.8
 *          value 256 * @p speed; the flags word becomes @p flags | 0xC000 (occupied + animating). The
 *          phase is not reset.
 */
void __cdecl texAnim_SetAnimParams_48C451(uint16_t index, float speed, uint16_t flags);

/**
 * @brief Change only a slot's playback rate.
 * @param index Slot returned by texAnim_LoadAnimation_48C617.
 * @param speed Frames per dt unit.
 * @details Ignored when @p index is not below the slot count. Stores the truncated 8.8 value 256 * @p
 *          speed; flags and phase are unchanged.
 */
void __cdecl texAnim_SetAnimSpeed_48C4B3(uint16_t index, float speed);

/**
 * @brief Return the frame a slot currently shows.
 * @param index Slot returned by texAnim_LoadAnimation_48C617.
 * @return (phase >> 8) modulo the slot's frame count; 0 when @p index is not that of a loaded animation. The original
 *         does not check it.
 */
unsigned int __cdecl texAnim_GetCurrentFrame_48C4F0(uint16_t index);

/**
 * @brief Advance every animating slot by @p deltaTime and upload changed frames.
 * @param deltaTime Elapsed time of this step, in the unit the rates are given in.
 */
void __cdecl texAnim_Update_48C52A(float deltaTime);

/**
 * @brief Load a multi-frame texture resource and bind it to a material.
 * @param materialName Name of the HAL material whose texture is animated.
 * @param resourcePath Path of the frame resource in the data archive.
 * @return Slot index, or 0xFFFF when the material is missing, has no uploadable texture, or no slot is
 *         free.
 * @details The slot is occupied but not animating; texAnim_SetAnimParams_48C451 starts playback. A file that is missing,
 *          cannot be read or has a damaged frame ends the program (halHelper_LoadTexChunks), and so does a frame with
 *          another size or format than the texture of the material. The last frame may end without padding. A missing
 *          material is logged.
 *
 * Original: tex_anim.c
 */
uint16_t __cdecl texAnim_LoadAnimation_48C617(char *materialName, char *resourcePath);

/* ------------------------------------------------------------------ */
/*  Palette cycles                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Mark all 8 palette-cycle slots free (clears only their flags).
 */
void __cdecl texAnim_ResetPaletteCycles_48C8AA(void);

/**
 * @brief Claim a free palette-cycle slot rotating a palette range of a material.
 * @param materialName HAL material name.
 * @param firstEntry First palette entry of the range.
 * @param entryCount Number of palette entries in the range.
 * @param stepRate Rotation steps per dt unit.
 * @param flags Slot flags (nonzero; TEXANIM_PCYCLE_FORWARD = direction +1).
 * @return Slot index 0..7, or -1 when no free slot accepted the material.
 */
int16_t __cdecl texAnim_RegisterPaletteCycle_48C8DB(const char *materialName,
                                                     uint8_t firstEntry,
                                                     uint8_t entryCount,
                                                     float stepRate,
                                                     uint16_t flags);

/**
 * @brief Advance every active palette cycle by @p dt and rotate its range.
 * @param dt Elapsed time of this step (same dt as texAnim_Update_48C52A).
 */
void __cdecl texAnim_UpdatePaletteCycles_48C9B0(float dt);

#ifdef __cplusplus
}
#endif
