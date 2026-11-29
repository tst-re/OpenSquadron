#pragma once

/*
 * texAnim internal declarations: slot / frame-buffer / frame-record layouts,
 * the x87 _ftol conversion, assertion-message globals and cross-module
 * symbols resolved at final-executable link time.
 */

#include <stddef.h>
#include <stdint.h>

#include <hal/texture.h>   /* struct hal_texture_update_state, struct hal_tex_info, hal_* */
#include <gsys/log.h>      /* gsys_ReportFatalAssert */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Texture-animation slot table                                       */
/* ------------------------------------------------------------------ */

/** @brief texAnim_slot.flags: slot holds a loaded animation. */
#define TEXANIM_SLOT_OCCUPIED  0x8000u
/** @brief texAnim_slot.flags: slot advances in texAnim_Update_48C52A. */
#define TEXANIM_SLOT_ANIMATING 0x4000u

/**
 * @brief Frame buffer owned by a slot: the material texture's update state
 *        followed by frameCount frames of state.byteSize bytes each.
 *
 * Original: texAnim_frame_buffer (tex_anim.c).
 */
struct texAnim_frame_buffer
{
    struct hal_texture_update_state state; /**< +0x00: captured by hal_BeginTextureUpload_569B90. */
    uint8_t frames[];                      /**< +0x14: pre-converted frames. */
};
_Static_assert(sizeof(struct hal_texture_update_state) == 20, "hal_texture_update_state must be 20 bytes");
_Static_assert(offsetof(struct hal_texture_update_state, byteSize) == 0x0C, "hal_texture_update_state.byteSize @ +0x0C");
_Static_assert(offsetof(struct texAnim_frame_buffer, state) == 0x00, "texAnim_frame_buffer.state @ +0x00");
_Static_assert(offsetof(struct texAnim_frame_buffer, frames) == 0x14, "texAnim_frame_buffer.frames @ +0x14");

/**
 * @brief One texture-animation slot, 16 bytes.
 *
 * phase and rate are unsigned 8.8 fixed point (frames * 256, frames per dt
 * unit * 256).
 *
 * Original: texAnim_slot (tex_anim.c).
 */
struct texAnim_slot
{
    struct texAnim_frame_buffer *buf; /**< +0x00: owned frame buffer (valid while occupied). */
    int16_t  frameCount;              /**< +0x04: number of frames (sign-extended in every use). */
    uint16_t flags;                   /**< +0x06: TEXANIM_SLOT_* | caller bits. */
    uint32_t phase;                   /**< +0x08: 8.8 playback position. */
    uint32_t rate;                    /**< +0x0C: 8.8 frames per dt unit. */
};
_Static_assert(sizeof(struct texAnim_slot) == 16, "texAnim_slot must be 16 bytes");
_Static_assert(offsetof(struct texAnim_slot, buf) == 0x00, "texAnim_slot.buf @ +0x00");
_Static_assert(offsetof(struct texAnim_slot, frameCount) == 0x04, "texAnim_slot.frameCount @ +0x04");
_Static_assert(offsetof(struct texAnim_slot, flags) == 0x06, "texAnim_slot.flags @ +0x06");
_Static_assert(offsetof(struct texAnim_slot, phase) == 0x08, "texAnim_slot.phase @ +0x08");
_Static_assert(offsetof(struct texAnim_slot, rate) == 0x0C, "texAnim_slot.rate @ +0x0C");

/**
 * @brief One frame record of an animation resource.
 *
 * payloadSize counts the bytes from texInfo through the NUL of the embedded
 * name; the next record starts at the following 4-byte boundary. The
 * texInfo pointers are offsets relative to texInfo until relocated by
 * halHelper_FixupTexInfoPointers_46C2D0.
 *
 * Original: texAnim_frame_header (tex_anim.c).
 */
struct texAnim_frame_header
{
    int                 payloadSize; /**< +0x00. */
    struct hal_tex_info texInfo;     /**< +0x04. */
};
_Static_assert(sizeof(struct texAnim_frame_header) == 56, "texAnim_frame_header must be 56 bytes");
_Static_assert(offsetof(struct texAnim_frame_header, texInfo) == 0x04, "texAnim_frame_header.texInfo @ +0x04");
_Static_assert(offsetof(struct texAnim_frame_header, texInfo.palette_offset) == 0x24,
               "texAnim_frame_header.texInfo.palette_offset @ +0x24");

/* ------------------------------------------------------------------ */
/*  _ftol                                                              */
/* ------------------------------------------------------------------ */

/** @brief The CRT _ftol conversion: x87 fistp qword with truncation, low dword kept. */
static __inline uint32_t texAnim_ftol_59E130(double x)
{
    return (uint32_t)(int64_t)x;
}

/* ------------------------------------------------------------------ */
/*  Assertion string constants (tex_anim.c)                            */
/* ------------------------------------------------------------------ */

extern char TEX_ANIM_C_5FC46C[];     /* "D:\Scoundrel\Code\RoguePC\src\main\tex_anim.c" */
extern char TANIM_TAB_NULL_5FC49C[]; /* "tanim_tab != NULL" */
extern char TEX_ANIM_C_5FC4B0[];     /* "D:\Scoundrel\Code\RoguePC\src\main\tex_anim.c" */
extern char DATA_NEQ_NULL_5FC4E0[];  /* "data != NULL" */
extern char TEX_ANIM_C_5FC4F0[];     /* "D:\Scoundrel\Code\RoguePC\src\main\tex_anim.c" */
extern char TA_BUF_NULL_5FC520[];    /* "ta->buf != NULL" */

/* ------------------------------------------------------------------ */
/*  Cross-module symbols (resolved at final .exe link)                 */
/* ------------------------------------------------------------------ */

/* game.lib -- data archive resource id + streaming thread index. */
extern int game_DataResourceId_7051F0;
extern int game_ThreadIndex_704FF0;

/* halHelper.lib -- relocate a tex_info's embedded offsets into pointers.
   Forward-declared here (not via halHelper.h) to avoid a project-reference
   cycle: halHelper -> game -> texAnim. */
void __cdecl halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo,
                                                   struct hal_tex_info *relocBase);

#ifdef __cplusplus
}
#endif
