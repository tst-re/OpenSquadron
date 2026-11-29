#pragma once

/**
 * @file subtitles.h
 * @brief Public API for subtitles.lib -- the in-game voice-line subtitle
 *        overlay (font-layer text with per-line word wrap and playback sync).
 *
 * Original module: subtitles.c (D:\Scoundrel\Code\RoguePC\src\).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct hal_scene_view;   /* mirrored in subtitles_internal.h */

/**
 * @brief Initialise the subtitles subsystem.
 * @details Loads the voice-line SAY table (voice.txt) via the text module, allocates the subtitle state
 *          block on the gsys heap, seeds the sentinel currentStringId = 0xFFFF (no subtitle showing),
 *          loads font slot 11 with a fixed RGB tint, and stashes the per-line pixel height. One-shot
 *          per game session; pair with subtitles_Shutdown.
 *
 * Quirk: cutscene_StartupSession_42DBF1 calls this for every cutscene and nothing calls
 *        subtitles_Shutdown afterwards, so each cutscene leaks the previous 32-byte state block and
 *        reloads font slot 11.
 * Original: subtitles.c
 */
void __cdecl subtitles_Init_48BB70(void);

/**
 * @brief Set on-screen subtitle position + derive line-wrap width.
 * @param xOffset Extra x offset in 640-ref pixels (0 = default; callers use 0x24 = 36 px for
 *       cockpit-craft layouts).
 * @param y Y position in 480-ref pixels (negative = above screen centre).
 * @details Inputs are in reference-resolution (640x480) pixel space; the function scales them to the
 *          live viewport. xOffset is added to a hardcoded 24 px baseline left margin.
 *
 * Original: subtitles.c
 */
void __cdecl subtitles_SetPosition_48BC6E(int16_t xOffset, int16_t y);

/**
 * @brief Begin showing a subtitle synchronised to a voice stream.
 * @param stringId Voice-line index into the SAY table.
 * @param voiceStream Voice playback handle (snd module's stream slot) used for per-line timing. Pass
 *       NULL for the special-case stringIds 546/547 (non-voice overlays use a fixed display time).
 * @details Stores the string id + voice-stream handle into the state struct, decodes the SAY-table
 *          entry, and clears the layoutCached + playbackBegun flags so the next subtitles_Tick re-lays
 *          the glyphs and re-syncs against the voice stream's playback position.
 */
void __cdecl subtitles_Show_48BD0C(uint16_t stringId, void *voiceStream);

/**
 * @brief Mark the currently-shown subtitle as inactive.
 * @details Sets state->currentStringId = 0xFFFF. Subsequent ticks + pre-render hooks short-circuit on
 *          the sentinel. Does NOT free any resources; pair with subtitles_Show to start a new line.
 */
void __cdecl subtitles_Hide_48BD4D(void);

/**
 * @brief Install the subtitle layer into the camera's overlay slot.
 * @param camera Camera whose overlay slot to install into.
 * @details Called once per camera per frame, after the subtitle has reached its playbackBegun state.
 *          Stashes the previous overlayPass1 in the subtitle layer's backdrop slot (back-link trick;
 *          not restored later -- only one subtitle layer competes for the slot) and writes the subtitle
 *          layer at camera->overlayPass1. Final x/y origin is computed from state->{xScreenPos,
 *          yScreenPos, yBaseOffset} and the camera's viewport size. StringIds 546/547 (non-voice
 *          overlays) use a right-aligned x layout instead of the default centred layout.
 */
void __cdecl subtitles_PrepareForRender_48BD5C(struct hal_scene_view *camera);

/**
 * @brief Per-frame subtitle update.
 * @param deltaTime Frame time in seconds.
 * @details While a line is set (currentStringId != 0xFFFF) and its SAY text is found:
 */
void __cdecl subtitles_Tick_48BE89(float deltaTime);

/**
 * @brief Releases the subtitle font slot and the state block.
 */
void __cdecl subtitles_Shutdown_48BCEC(void);

#ifdef __cplusplus
}
#endif
