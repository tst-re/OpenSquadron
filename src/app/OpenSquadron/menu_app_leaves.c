/**
 * @file menu_app_leaves.c
 * @brief App-level home for the reverse-edge leaves the SWE frame loop
 *        (swe.lib swe_loop / swe_input / swe_editor_input / sobj_render)
 *        references. It currently defines nothing: every such leaf is
 *        provided by its owning library.
 *
 * The original game resolves these at the EXE link from the rogue / snd / swe
 * .obj files. A copy defined here would collide with the library definition
 * at the exe link.
 *
 * rogueMouse_State_658784 is NOT defined here -- rogue.lib's rogueMouse.c owns
 * the single canonical instance; a second copy here would shadow it, and
 * swe.lib's rogueMouse_GetWheel_4E9F82 would read a permanently-zero value.
 *
 * rogueJoystick_JoystickX..Buttons are not defined here either: rogue.lib's
 * rogueJoystick.c owns them (rogueJoystick_Update_4E83D2 fills them each frame).
 */

#include <stdint.h>

/* rogueKeyboard_GetModifierKey_4E8D47 is defined in rogue.lib
 * (src/libs/roguepc/rogue/rogue/src/rogueKeyboard.c) -- the device-layer key
 * ring is filled by rogueKeyboard_Update each frame. */

/* swe_SoundStop_503469 / swe_PlaySound_503547 are defined in swe.lib
 * (src/libs/fett/swe/src/swe_sound.c), routing menu SFX through the
 * snd song-page key-on API. */

/* game_RunEditorInputPass_4EC2B4 is linked from the libs; this TU defines
 * no copy of it. */
