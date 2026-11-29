#pragma once
/**
 * @file score.h
 * @brief Public API for the score / HUD-overlay module (score_*).
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 */

#include <windows.h>   /* BOOL */

#include "score/score_types.h"

/* enum message_event_type / struct message_object */
#include "message/message.h"
#include "game/level_state.h"   /* game_SessionState_704940 + field aliases */

#ifdef __cplusplus
extern "C" {
#endif

struct game_mission_render_payload;

/**
 * @brief Probe for a hi-res variant of an overlay asset by rewriting the first character of its
 *        basename to '0' + variantDigit.
 * @param path mutable path buffer (20 bytes at the caller).
 * @param templatePath path to copy first, or NULL to reuse path.
 * @param variantDigit digit value written as '0' + variantDigit.
 * @return 1 when the variant resource exists (path keeps it), 0 otherwise.
 */
int __cdecl score_ProbeVariantPath_47A310(char *path, const char *templatePath, char variantDigit);

/**
 * @brief Turn the single face of a 4-vertex cockpit mesh into a textured quad whose face record lives
 *        in a score_craft_icon_mesh.
 * @param quad quad record (sv->cockpitQuad[n] or a cockpit lamp slot).
 * @param meshEntry cockpit mesh directory entry of a 4-vertex, 1-face mesh.
 * @param setFaceFlag2 non-zero sets face flag 0x2.
 *
 * Original: score.c
 */
void __cdecl score_BindQuadFace_47A3AB(struct score_craft_icon_mesh *quad,
                                       struct object_mesh_dir_entry *meshEntry,
                                       char setFaceFlag2);

/**
 * @brief Show a quad with a material and colour, or hide it.
 * @param quad quad record prepared by score_BindQuadFace_47A3AB.
 * @param materialIdx HAL material slot index, or 0xFFFF to hide the quad.
 * @param color RGBA copied when a material is bound.
 */
void __cdecl score_SetQuadFaceMaterial_47A664(struct score_craft_icon_mesh *quad,
                                              uint16_t materialIdx,
                                              struct score_hud_element_color *color);

/**
 * @brief Score module message-bus handler; owns the HUD overlay lifecycle.
 * @param self the score module's message-object instance.
 * @param eventType see message_event_type enum.
 * @param data event-specific payload.
 * @return always 1.
 *
 * Original: score.c
 */
int __cdecl score_HandleMessage_47A6B5(struct message_object *self,
                                       enum message_event_type eventType,
                                       void *data);

/**
 * @brief Initialise HUD overlay slot @p slot as a 1x1-tile 2D layer.
 * @param sv the score_state buffer.
 * @param slot HUD element slot index 0..8.
 * @param tileMap pointer to the slot's material id(s).
 * @param tileOffsets per-tile pixel offsets, or NULL for a single tile.
 * @param left screen X in the 640x480 reference frame (centre-relative).
 * @param top screen Y in the 640x480 reference frame (centre-relative).
 * @param scale uniform scale before resolution scaling.
 * @param noScaleFlags bit 0 keeps the scale unscaled, bit 1 the position.
 */
void __cdecl score_InitHudElement_47BBAA(struct score_state *sv,
                                         int slot,
                                         uint16_t *tileMap,
                                         layer_tile_offset *tileOffsets,
                                         int16_t left,
                                         int16_t top,
                                         float scale,
                                         char noScaleFlags);

/**
 * @brief Per-frame colour animation of the player craft status icon (HUD slots 2 and 3).
 * @param sv the score_state buffer.
 * @param dt delta-time in seconds for this frame.
 */
void __cdecl score_AnimateCraftStatusColor_47BD10(struct score_state *sv, float dt);

/**
 * @brief Pick the secondary-weapon HUD icon (group + variant) for the player's current secondary
 *        weapon.
 * @param sv the score_state buffer.
 */
void __cdecl score_UpdateSecondaryWeaponIcons_47C1AF(struct score_state *sv);

/**
 * @brief Poll one pause-menu navigation input for a player.
 * @param deviceFilter player / controller index (row of the axes table).
 * @param eventKind navigation input 0..6 (0 up, 1 down, 2 left, 3 right, 4 back, 5 never active, 6
 *       select).
 * @return 1 if the input is active this frame, else 0.
 */
BOOL __cdecl score_QueryPauseMenuInput_47C2CC(int deviceFilter, int eventKind);

/**
 * @brief Per-frame tick of the in-mission pause menu (overlay pages, option toggles, volume sliders,
 *        mission-goal narration).
 * @param sv the score_state buffer.
 * @param dt delta-time in seconds for this frame.
 */
void __cdecl score_TickPauseMenu_47C45D(struct score_state *sv, float dt);

/**
 * @brief Build and submit the pause screen: menu text layers, the dim background quad and the spinning
 *        rebel logo.
 * @param payload MSG_EVENT_RENDER payload (camera + render lists).
 * @param sv the score_state buffer.
 */
void __cdecl score_RenderPauseScreen_47D455(struct game_mission_render_payload *payload,
                                            struct score_state *sv);

/**
 * @brief Count the level's mission objectives and create the HUD message object.
 */
void __cdecl score_Init_47EECC(void);

/**
 * @brief Tell the HUD and the radar that the player (re)spawned.
 */
void score_NotifyRespawn_47EF36(void);

/**
 * @brief Start a full-screen colour wipe on the HUD.
 * @param color wipe colour (A != 0 covers the screen, A == 0 uncovers it).
 * @param rate wipe speed in progress units per second.
 */
void __cdecl score_StartScreenWipe_47EF53(const struct score_hud_element_color *color, float rate);

/**
 * @brief Return the player craft's normalised health.
 * @param craftSlot index into world_CraftSlots_704D40.
 * @return health / maxHealth, or 0.0 when health is not positive.
 */
double __cdecl score_GetCraftHealthFraction_47EF78(int craftSlot);

/**
 * @brief Commit the live in-game option state into persistent config.
 * @details Belongs to the game module (FettMain / config); it stays in score.lib until it can be moved
 *          into game.lib.
 *
 * Original: score.c
 */
void __cdecl score_SyncOptionsToConfig_4DA4D6(void);

/* ---- Owned module globals -------------------------------------------- */

extern char *score_OverlayCraftPaths_5FA190[9];
extern char *score_OverlaySecondaryWeaponPaths_5FA1B8[4];
extern struct score_hud_element_color score_SecondaryWeaponVariantColors_5FA1C8[4];
extern struct score_hud_element_color score_SecondaryWeaponGroupColors_5FA1D8[4];
extern struct score_hud_element_color score_HealthColorKeyframes_5FA1E8[6][2];
extern uint8_t score_LevelObjectiveTextIds_5FA218[20][4];
extern uint8_t score_LevelSpeechCueTable_5FA268[22][4];
extern uint16_t score_HandlerMsgId_64BA60;
extern struct score_hud_element_color score_WipeColor_704CBC;
extern float    score_FadeAlpha_704CC0;

#ifdef __cplusplus
}
#endif
