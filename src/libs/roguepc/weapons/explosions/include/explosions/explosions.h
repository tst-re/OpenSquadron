#pragma once

/**
 * @file explosions.h
 * @brief Public API for explosions.lib -- fire-burst, ion-flash and smoke
 *        sprite particles plus their message handlers, the material-id tables
 *        and the two per-level RGBA palettes.
 *
 * Each spawner creates a small message object whose handler owns one HAL
 * billboard sprite: INIT fills the sprite from the spawn arguments, TICK
 * animates / fades it and destroys the object at the end of its life, RENDER
 * frustum-tests the sprite and pushes it onto the render bucket's sprite list.
 * explosions_Init_4C38CA loads the material lists and builds the palettes
 * (explosions_PaletteGround_7040E0 for ground / dust impacts,
 * explosions_PaletteWater_704080 for water impacts) for the current level.
 *
 * Original source file: explosions.c (D:\Scoundrel\Code\RoguePC\src\weapons\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls for cross-module structs consumers pass by pointer. */
struct math_vec3;
struct message_object;

/* ================================================================== */
/*  Public types                                                      */
/* ================================================================== */

/** @brief Packed RGBA colour (palette entry, sprite tint). Original: explosions_RGBA. */
typedef struct explosions_RGBA
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} explosions_RGBA;
_Static_assert(sizeof(explosions_RGBA) == 4, "explosions_RGBA must be 4 bytes");

/**
 * @brief Ion-flash variant selector (stored as one byte). Original: explosions_IonFlashMode.
 *
 * Only EXPLOSIONS_FLASH_LARGE selects the large variant; every other value
 * takes the small (normal) path.
 */
enum explosions_IonFlashMode
{
    EXPLOSIONS_FLASH_SMALL = 0x0,   /**< 6-frame cycle at 20 fps, fades after 0.5 s. */
    EXPLOSIONS_FLASH_LARGE = 0x1,   /**< 8 frames over 0.5 s, linear fade, double growth. */
};
/** @brief One-byte storage type of enum explosions_IonFlashMode. */
typedef uint8_t explosions_IonFlashMode;

/* ================================================================== */
/*  Owned globals (definitions in explosions_globals.c)               */
/* ================================================================== */

/** @brief Water-impact palette: 16 steps, level RGB, alpha 255 - 16*i. */
extern explosions_RGBA explosions_PaletteWater_704080[16];
/** @brief Small ion-flash material ids (ionexp_IMGS, 6 used). */
extern uint16_t        explosions_IonMats_7040C0[16];
/** @brief Ground / dust impact palette: 16 steps, level RGB, alpha 255 - 16*i. */
extern explosions_RGBA explosions_PaletteGround_7040E0[16];
/** @brief Fire-burst flipbook material ids (explo2_IMGS, 20 used). */
extern uint16_t        explosions_Explo2Mats_704120[32];
/** @brief Fire-burst in-between frame material ids (explo2hi_IMGS, 19 used). */
extern uint16_t        explosions_Explo2HiMats_704160[24];
/** @brief Large ion-flash material ids (ionex2_IMGS, 8 used). */
extern uint16_t        explosions_Ion2Mats_704190[8];
/** @brief Smoke material ids (smkexp_IMGS, 1 used: only [0] is read). */
extern uint16_t        explosions_SmokeMats_7041A0[8];

/* ================================================================== */
/*  Public API                                                        */
/* ================================================================== */

/**
 * @brief Spawns a fire-burst sprite with size scale 1.0.
 * @param origin World-space spawn position; copied by the handler on INIT.
 * @return Message id of the new object, or 0xFFFF (NODE_NIL) when no object could be allocated.
 *
 * Original: explosions.c
 */
uint16_t __cdecl explosions_SpawnFireBurst_4C2D50(const struct math_vec3 *origin);
/**
 * @brief Message handler of one fire-burst sprite (explosions_FireSparkState): a 20-frame translucent
 *        flipbook played over one second.
 * @param self Owning message object; self->vars is the explosions_FireSparkState.
 * @param eventType Message event (compared as 16 bits).
 * @param data Per-event payload, see above.
 * @return Always 1.
 */
int      __cdecl explosions_FireBurstHandler_4C2DA8(struct message_object *self, uint16_t eventType, void *data);
/**
 * @brief Spawns a fire-burst sprite with a caller-chosen size scale.
 * @param origin World-space spawn position; copied by the handler on INIT.
 * @param sizeScale Sprite size scale (sizeX = sizeY = 0.25 * sizeScale * (2.5 + rand/255)).
 *
 * Original: explosions.c
 */
void     __cdecl explosions_SpawnFireBurstSized_4C300B(const struct math_vec3 *origin, float sizeScale);
/**
 * @brief Spawns a small ion flash (EXPLOSIONS_FLASH_SMALL) in the default white colour.
 * @param origin World-space spawn position; copied by the handler on INIT.
 * @param scale Overall size factor: initial size scale * 0.4, growth scale * 0.85.
 *
 * Original: explosions.c
 */
void     __cdecl explosions_SpawnIonFlashSmall_4C3068(const struct math_vec3 *origin, float scale);
/**
 * @brief Message handler of one ion-flash sprite (explosions_IonFlashState): an animated,
 *        vertex-coloured billboard that grows and fades out.
 * @param self Owning message object; self->vars is the explosions_IonFlashState.
 * @param eventType Message event (compared as 16 bits).
 * @param data Per-event payload, see above.
 * @return Always 1.
 */
int      __cdecl explosions_IonFlashHandler_4C30DC(struct message_object *self, uint16_t eventType, void *data);
/**
 * @brief Spawns a large ion flash (EXPLOSIONS_FLASH_LARGE) with explicit scales and an optional colour.
 * @param origin World-space spawn position; copied by the handler on INIT.
 * @param intensity Initial size scale (before the random 0.625..0.875 factor).
 * @param scale Growth scale (handler: 0.875 * scale - initial size).
 * @param colorOverride Optional tint (r,g,b used); NULL keeps white.
 *
 * Original: explosions.c
 */
void     __cdecl explosions_SpawnIonFlashLarge_4C3534(const struct math_vec3 *origin, float intensity, float scale,
                                                      const explosions_RGBA *colorOverride);
/**
 * @brief Spawns a smoke sprite tinted by a palette entry.
 * @param origin World-space spawn position; copied by the handler on INIT.
 * @param intensity Sprite size scale (sizeX = sizeY = 0.25 * intensity * (2.5 + rand/255)).
 * @param palette Colour source; only entry 0 is read (r,g,b and the starting alpha).
 *
 * Original: explosions.c
 */
void     __cdecl explosions_SpawnSmoke_4C359B(const struct math_vec3 *origin, float intensity,
                                              const explosions_RGBA *palette);
/**
 * @brief Message handler of one smoke sprite (explosions_SmokeState): a tinted translucent billboard
 *        that grows, rises and fades out.
 * @param self Owning message object; self->vars is the explosions_SmokeState.
 * @param eventType Message event (compared as 16 bits).
 * @param data Per-event payload, see above.
 * @return Always 1.
 */
int      __cdecl explosions_SmokeHandler_4C35F8(struct message_object *self, uint16_t eventType, void *data);
/**
 * @brief Loads the five explosion material lists and builds the ground and water palettes for the
 *        current level.
 *
 * Original: explosions.c
 */
void     __cdecl explosions_Init_4C38CA(void);

#ifdef __cplusplus
}
#endif
