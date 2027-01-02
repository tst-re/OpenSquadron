/**
 * @file backdrop/backdrop.h
 * @brief Public API for the tiled-background subsystem.
 *
 * 31 functions across 5 TUs:
 *   - core (`backdrop_core.c`): id mgmt, tile-mode @c Create, default,
 *     init/fade/shutdown lifecycle, image-base alloc.
 *   - shadow (`backdrop_shadow.c`): gradient-material creation,
 *     pool insertion, shadow-layer updates.
 *   - jpeg (`backdrop_jpeg.c`): JPEG-resource pipeline (LoadFromJPEG,
 *     LoadResource, DecodeTiles, FreeResource).
 *   - native (`backdrop_native.c`): native-image pipeline.
 *   - image (`backdrop_image.c`): @c CreateFromImage / Ex (tile-grid
 *     setup over a pre-supplied raw buffer).
 *
 * The TU split exists so consumers that only need gradient backdrops
 * do not pull in JPEG-decoder or raw-image-loader symbols.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#pragma once

#include <stdint.h>

#include "backdrop/types.h"

/* Forward decls from sibling libs to avoid pulling their headers in. */
struct hal_scene_view;
struct layers_pool;

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Core (backdrop_core.c)                                             */
/* ================================================================== */

/**
 * @brief Decrement the global next-id counter.
 * @return New value of @c backdrop_NextId_646220.
 */
char backdrop_FreeId_42838D(void);

/**
 * @brief Return @c b->layer.
 */
struct layer *backdrop_GetLayer_42839E(struct backdrop *b);

/**
 * @brief Append "alpha" to @p filename and return the static buffer.
 * @param filename Source filename.
 * @return Static buffer (`backdrop_MipNameBuf_6461D8`) with `<filename>alpha`.
 */
char *backdrop_MakeMipName_4283D9(char *filename);

/**
 * @brief Create a tiled 64x16 backdrop (single 4 bpp white tile).
 * @return New backdrop pointer; asserts on allocation / bounds failure.
 * @details @p width must be multiple of 64 and @p height multiple of 16. Allocates the backdrop +
 *          materialIds[] + layer + layerMap[], creates one HAL material, replicates its ID across the
 *          grid.
 */
struct backdrop *backdrop_Create_42844C(int16_t width, int16_t height);

/**
 * @brief Create a default 64x16 backdrop and store it in @c backdrop_TheLayer_64622C.
 */
void backdrop_CreateDefault_428840(void);

/**
 * @brief One-shot init: scale the default backdrop's layer to the viewport, position centred at Z=-100,
 *        insert into @p pool, and make visible.
 * @param pool Layer pool to insert into.
 * @param view Scene view (viewport width / height at +0x10 / +0x14).
 * @param frameRate Stored as @c FrameScale @c = @c frameRate @c * @c 30.0.
 * @details No-op if @c backdrop_Active_646224 is set.
 */
void backdrop_Init_428856(struct layers_pool      *pool,
                          struct hal_scene_view   *view,
                          float                    frameRate);

/**
 * @brief Per-frame fade-in: alpha += FrameScale * deltaTime; clamps at 255; after 10 frames at full
 *        opacity returns 1.
 * @return 1 = fade complete, 0 = still fading.
 * @details The two leading parameters are ignored; only @p deltaTime is consumed.
 */
char backdrop_FadeIn_42896B(struct layers_pool *unused1, struct hal_scene_view *unused2, float deltaTime);

/**
 * @brief Remove the active backdrop's layer from @p pool, decrement the id counter, clear @c
 *        backdrop_Active_646224.
 * @details No-op if no backdrop is active.
 */
void backdrop_Shutdown_4289F1(struct layers_pool *pool);

/**
 * @brief TRUE iff a backdrop is currently active.
 */
int backdrop_IsActive_42895A(void);

/**
 * @brief Transparency of the active backdrop as a 0..1 fraction: 1.0 - layer->color.a / 255.0, or 1.0
 *        when none is active.
 * @details No code in the executable calls it.
 */
float backdrop_GetTransparency_428A2C(void);

/**
 * @brief Set the layer origin (left/top) of a backdrop.
 */
void backdrop_SetPosition_4283A9(struct backdrop *b, int16_t left, int16_t top);

/**
 * @brief Copy a tile slice from @p src into @p dst (materialIds + layerMap), repointing @p dst's grid
 *        at @p src's HAL materials.
 * @details The last tile of @p src stands for those it does not have.
 */
void backdrop_CopyTilesFromSlice_427C52(struct backdrop *dst,
                                        struct backdrop *src,
                                        uint16_t         srcStartIdx);

/**
 * @brief Exchange the materials of one tile between two backdrops.
 * @param a First backdrop.
 * @param b Second backdrop.
 * @param tile Tile index; nothing happens when one of them does not have it.
 */
void backdrop_SwapTile(struct backdrop *a, struct backdrop *b, int tile);

/**
 * @brief Material of a tile as it is drawn.
 * @param b Backdrop with a picture.
 * @param tile Tile index; the last tile stands for those the backdrop does not have.
 */
uint16_t backdrop_GetTileMaterial(const struct backdrop *b, int tile);

/**
 * @brief Binary-parity no-op (empty body in the shipping binary).
 */
void backdrop_null_428A6D(void);

/**
 * @brief Binary-parity no-op (empty body in the shipping binary).
 */
void backdrop_null_428A72(void);

/**
 * @brief Binary-parity stub: clears @p flagOut and returns 1.
 */
char backdrop_null_428A94(uint8_t *flagOut);

/**
 * @brief Capture the framebuffer and write it to a numbered 24-bit BMP.
 * @details Probes "<name>%03d.bmp" for the first unused index (0..99), emits a 26-byte OS/2
 *          BITMAPCOREHEADER, then the image bottom-up with R/B swapped to BMP's BGR byte order.
 */
void backdrop_WriteScreenshotBmp_426D20(const char *name);

/**
 * @brief Draw the memory-usage diagnostic overlay (avail phys / virt + GSYS heap used) via the HAL
 *        debug-text path.
 * @return Result of the final debug-text draw.
 */
char backdrop_DrawMemoryStatsOverlay_427007(void);

/* ================================================================== */
/*  Image-base alloc (backdrop_image.c)                                */
/* ================================================================== */

/**
 * @brief Allocate a 56 B backdrop + 16 B image descriptor; store format, tile size and @p flags (in @c
 *        data.flags), and take the next backdrop id.
 * @details Does NOT build the tile grid -- callers (LoadFromJPEG / LoadResource) populate it
 *          incrementally.
 */
struct backdrop *backdrop_CreateFromImage_42792D(int16_t  format,
                                                 int16_t  tileWidth,
                                                 int16_t  tileHeight,
                                                 int      flags);

/**
 * @brief Image backdrop with full tile grid + per-tile materialIds[] from a template.
 * @details Inherits the template's id (decrements the global counter to "free" the slot taken by
 *          CreateFromImage).
 */
struct backdrop *backdrop_CreateFromImageEx_4279F6(struct backdrop *srcTemplate,
                                                   uint16_t         imageWidth,
                                                   uint16_t         imageHeight,
                                                   int              flags,
                                                   int16_t          viewWidth,
                                                   int16_t          viewHeight);

/* ================================================================== */
/*  Shadow + gradient (backdrop_shadow.c)                              */
/* ================================================================== */

/**
 * @brief Build the GRAD1 (64x8 LR) + GRAD2 (8x64 TD) gradient materials via @c math_SmoothStep.
 * @param maxBrightness Clamps the gradient's per-pixel value.
 * @details Stores resulting material IDs in @c backdrop_ShadowLR_Mat_64621C + @c
 *          backdrop_ShadowTD_Mat_6461D0. Asserts on material creation failure.
 */
void backdrop_CreateGradientMaterials_428AA1(float maxBrightness);

/**
 * @brief Add @p b's layer to @p pool with shadow-layer accompaniments.
 * @details Forwards to @c InsertShadowLayers.
 */
void backdrop_AddToPool_428E4F(struct layers_pool *pool,
                               struct backdrop    *b,
                               float               param,
                               uint8_t             order);

/**
 * @brief Allocate two 1x1 shadow layers (LR + TD); insert both into @p pool with priority @p order.
 * @details Asserts that @c shadowLayers[0..1] are NULL on entry.
 *
 * Original: backdrop.c
 */
void backdrop_InsertShadowLayers_428EA3(struct layers_pool          *pool,
                                        struct backdrop_shadow_info *info,
                                        struct layer                *parentLayer,
                                        int16_t                      imageWidth,
                                        int16_t                      imageHeight,
                                        float                        param,
                                        uint8_t                      order);

/**
 * @brief Per-frame shadow update -- forwards to @c UpdateShadowLayers.
 */
void backdrop_UpdateShadows_428FF4(struct layers_pool *parentPool,
                                   struct layers_pool *shadowPool,
                                   struct backdrop    *b,
                                   float               offset);

/**
 * @brief Per-frame: scale + position the LR/TD shadow layers from the parent layer; inherit alpha;
 *        visible iff parent visible AND alpha > 0.
 *
 * Original: backdrop.c
 */
void backdrop_UpdateShadowLayers_42901D(struct layers_pool          *parentPool,
                                        struct layers_pool          *shadowPool,
                                        struct backdrop_shadow_info *info,
                                        float                        offset);

/* ================================================================== */
/*  JPEG path (backdrop_jpeg.c)                                        */
/* ================================================================== */

/**
 * @brief Image-mode wrapper: CreateFromImage -> LoadResource -> DecodeTiles -> populate layer grid ->
 *        FreeResource.
 * @details Pulls in @c jpeg_* from insane.lib at link time.
 */
struct backdrop *backdrop_LoadFromJPEG_427070(char    *filename,
                                              int16_t  format,
                                              int16_t  tileWidth,
                                              int16_t  tileHeight,
                                              int      flags,
                                              int      threadIndex);

/**
 * @brief LoadResource + DecodeTiles + FreeResource on @p b.
 */
void backdrop_LoadAndDecode_42719F(struct backdrop *b,
                                   const char      *filename,
                                   int              threadIndex);

/**
 * @brief Load the "backdrop/<filename>" JPEG resource; on first call allocate materialIds + layer +
 *        layerMap; build tex/material names with the @c P/Q + 'A'+id pattern; optional alpha map.
 * @details A picture that is missing or damaged ends the program; the log and @c ASSERT_FAIL.LOG name it and the reason.
 *
 * Original: backdrop.c
 */
void backdrop_LoadResource_4271E9(struct backdrop          *b,
                                  struct backdrop_resource *res,
                                  const char               *filename,
                                  int                       threadIndex);

/**
 * @brief Decode @p count JPEG tiles; create or update HAL materials per tile; store IDs in @c
 *        b->materialIds[] + the layer's @c layerMap[].
 * @details With an alpha map every tile has its alpha in the pixels (red, green, blue, alpha).
 *
 * Original: backdrop.c
 */
void backdrop_DecodeTiles_427766(struct backdrop          *b,
                                 struct backdrop_resource *res,
                                 uint16_t                  count);

/**
 * @brief Free the JPEG-resource buffers + handles in @p res.
 *
 * Original: backdrop.c
 */
void backdrop_FreeResource_4278E5(struct backdrop          *b,
                                  struct backdrop_resource *res);

/**
 * @brief Thin wrapper: @c LoadAndDecode with the default thread index (`game_ThreadIndex_704FF0`).
 * @details Always returns 0.
 */
char backdrop_Load_428A77(struct backdrop *b, const char *filename);

/* ================================================================== */
/*  Native path (backdrop_native.c)                                    */
/* ================================================================== */

/**
 * @brief Load "backdrop/<filename>" and split it into per-tile HAL materials.
 * @param filename Name of the picture in the folder "backdrop".
 * @param tileWidth Width of a tile in pixels.
 * @param tileHeight Height of a tile in pixels.
 * @param useAlpha Not 0: the intensity of a pixel is its alpha, too.
 * @return The backdrop, never NULL.
 * @details The formats are in docs/formats/texture.md. A picture that is missing, too short or not in whole tiles ends the
 *          program (@c data_LoadPicture). Frees the source buffer after material creation.
 */
struct backdrop *backdrop_CreateFromNative_427CBC(const char *filename,
                                                  int16_t     tileWidth,
                                                  int16_t     tileHeight,
                                                  char        useAlpha);

/* ================================================================== */
/*  Globals (storage in backdrop_core.c / backdrop_shadow.c)           */
/* ================================================================== */

/** @brief Next backdrop id ('A' + value used as material-name prefix). */
extern char backdrop_NextId_646220;

/** @brief Frame-rate scaled fade speed (set by @c Init). */
extern float backdrop_FrameScale_646218;

/** @brief Currently-active backdrop (set by @c Init, cleared by @c Shutdown). */
extern struct backdrop *backdrop_Active_646224;

/** @brief Frames spent at full alpha, counted by @c FadeIn (reset by @c Init). */
extern char backdrop_FullAlphaFrames_646228;

/** @brief Default backdrop slot populated by @c CreateDefault. */
extern struct backdrop *backdrop_TheLayer_64622C;

/** @brief "alpha" suffix appended by @c MakeMipName for the mip path. */
extern const char backdrop_str_Alpha_5EAE9C[6];

/** @brief LR + TD gradient material IDs created by
 *  @c CreateGradientMaterials and consumed by @c InsertShadowLayers. */
extern int16_t backdrop_ShadowLR_Mat_64621C;
extern int16_t backdrop_ShadowTD_Mat_6461D0;

#ifdef __cplusplus
}
#endif
