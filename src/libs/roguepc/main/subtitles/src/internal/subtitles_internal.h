#pragma once

/**
 * @file subtitles_internal.h
 * @brief Module-private state, cross-module struct mirrors, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        subtitles.lib translation unit.
 *
 * subtitles.lib is the in-game voice-line subtitle overlay: it owns the
 * subtitles_state block (allocated on the gsys heap), drives font slot 11
 * (the dedicated subtitle font layer) through the fonts module, and installs
 * the resulting layer into a hal_scene_view's overlay slot once per frame.
 *
 * math.lib is the only ProjectReference -- this module does not use math
 * directly, but the dependency is kept for build-graph consistency with
 * sibling leaf libs. Every callee -- text, fonts, app, gsys -- is declared
 * @c extern here and resolves at the final EXE link.
 *
 * Original source file: subtitles.c (D:\Scoundrel\Code\RoguePC\src\).
 */

#include <stdint.h>
#include <stddef.h>

#include <assert.h>

#include "subtitles/subtitles.h"
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* decompiler pseudocode assertion primitive. Original: _assert (CRT). */
/** @brief Faithful stand-in for the binary's _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ================================================================== */
/*  Foundation struct mirrors (layout-faithful; not owned here)       */
/* ================================================================== */

/** @brief RGBA byte quad. Original: hal_color_rgba. */
struct hal_color_rgba
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");

/** @brief Per-tile pixel offset relative to a layer's grid origin. Original: layer_tile_offset. */
struct layer_tile_offset
{
    int16_t x;
    int16_t y;
};
_Static_assert(sizeof(struct layer_tile_offset) == 4, "layer_tile_offset must be 4 bytes");

/** @brief Layer pool (opaque; only ever passed as NULL by subtitles). Original: layers_pool. */
struct layers_pool;

/**
 * @brief Minimal backdrop mirror -- subtitles only touches the nibblesPerPixel
 *        slot as a raw back-link pointer punned over the int16 field pair
 *        (dual-purpose slot documented in layers/types.h).
 *
 * Original: backdrop.
 */
struct backdrop
{
    int16_t tileWidth;
    int16_t tileHeight;
    int16_t nibblesPerPixel;
    int16_t _pad06;

    uint8_t  _guardpad[48];        /* +0x8: opaque remainder to the real 56 B record */
};
_Static_assert(sizeof(struct backdrop) == 56, "backdrop must be 56 bytes");

/**
 * @brief 2D composition layer -- a grid of tiles, each referencing a 16-bit
 *        material ID. @c next (+0x00) and @c prev (+0x04) are the render-list
 *        links; subtitles splices its layer in front of the camera's
 *        overlayPass1.
 *
 * Original: layer.
 */
struct layer
{
    struct layer              *next; /* +0x00 */
    struct layer               *prev;      /* +0x04 */
    uint16_t                    xTileCount; /* +0x08 */
    uint16_t                    yTileCount; /* +0x0A */
    uint16_t                   *layerMap;   /* +0x0C */
    struct layer_tile_offset   *offsets;    /* +0x10 */
    int                         properties; /* +0x14 */
    float                       left;       /* +0x18 */
    float                       top;        /* +0x1C */
    float                       field_20;   /* +0x20 */
    float                       xScale;     /* +0x24 */
    float                       yScale;     /* +0x28 */
    struct hal_color_rgba       color;      /* +0x2C */
};
_Static_assert(sizeof(struct layer) == 48, "layer must be 48 bytes");

/** @brief Object instance header (opaque; only pointer-passed). Original: object_instance_hdr. */
struct object_instance_hdr;

#include "hal/view.h"           /* struct hal_scene_view */

/** @brief Font-slot pixel mapping table (opaque here). Original: font_mapping. */
struct font_mapping
{
    uint8_t value[256];            /* character -> glyph index, 255 = no glyph */
};
_Static_assert(sizeof(struct font_mapping) == 256, "font_mapping must be 256 bytes");

/** @brief Per-font-slot definition record (opaque here; return value discarded by callers). Original: font_definition. */
struct font_definition;

/* ================================================================== */
/*  subtitles-owned per-module state (0x20 B; gsys-heap allocated)    */
/* ================================================================== */

/** @brief Subtitle overlay state (32 B). Original: subtitles_state. */
struct subtitles_state
{
    uint16_t currentStringId;      /* +0x00: 0xFFFF sentinel = hidden */
    uint8_t  layoutCached;         /* +0x02 */
    uint8_t  playbackBegun;        /* +0x03 */
    uint8_t  totalLines;           /* +0x04 */
    uint8_t  lineHeight;           /* +0x05 */
    int16_t  yBaseOffset;          /* +0x06 */
    void    *voiceStream;          /* +0x08 */
    int16_t  top;                  /* +0x0C */
    uint16_t lineCursor;           /* +0x0E */
    uint16_t totalTileCount;       /* +0x10 */
    int16_t  xScreenPos;           /* +0x12 */
    int16_t  yScreenPos;           /* +0x14 */
    int16_t  wrapWidth;            /* +0x16 */
    float    playbackTimer;        /* +0x18 */
    float    currentLineDurationMs; /* +0x1C */
};
_Static_assert(sizeof(struct subtitles_state) == 32, "subtitles_state must be 32 bytes");

/* ================================================================== */
/*  subtitles-owned data globals (subtitles_globals.c)                 */
/* ================================================================== */

extern struct subtitles_state *subtitles_State_7041C8;
extern uint16_t                 subtitles_FontSlotId_7041CC;

/* subtitles-owned string / rodata constants (subtitles_globals.c). */
extern char VOICE_TXT_5FC420[];
extern char SUBTITLES_C_5FC42C[];
extern char SUB_NEQ_NULL_5FC45C[];
extern char AA_5FC468[];

/* ================================================================== */
/*  Upper / same-layer callees (resolved at final EXE link; no ref)   */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

/* text */
void __cdecl text_LoadSayResource_48CD17(char *resourceName);
void __cdecl text_DecodeSayEntry_48CD69(int sayIndex);

/* fonts */
void __cdecl fonts_LoadDefinition_432E5A(struct layers_pool *layersPool,
                                         uint16_t fontId,
                                         uint16_t numLayers,
                                         uint16_t poolSize);
void __cdecl fonts_ResetDefinition_433C1B(uint16_t fontId);
void __cdecl fonts_SetLayoutFlags_434B08(char flags, int16_t alignWidth, int16_t wrapWidth);
void __cdecl fonts_SetLayerColor_433C82(uint16_t fontId, uint16_t layerIndex, struct hal_color_rgba *rgb);
void __cdecl fonts_SetupLayer_43432A(uint16_t fontId, char *text, uint16_t layerIndex, int16_t x, int16_t y);
struct layer *__cdecl fonts_GetLayer_434254(uint16_t fontId, uint16_t layerIndex);

struct font_mapping *fonts_GetMapping_432E3A(uint8_t fontIndex);

/* text */
char *__cdecl text_FindCurrentSayEntry_48CE1A(void);

/* snd */
float __fastcall snd_StreamGetPosition_59D9A3(void *streamHandle, float *outDurationSec);

/* app */
uint16_t __cdecl app_GetXResolution_46CA7A(void);
uint16_t __cdecl app_GetYResolution_46CA85(void);

#ifdef __cplusplus
}
#endif
