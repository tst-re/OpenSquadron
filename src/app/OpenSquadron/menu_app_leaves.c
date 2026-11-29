/**
 * @file menu_app_leaves.c
 * @brief Slice 5b -- app-level definitions for the reverse-edge leaves the
 *        SWE frame loop (swe.lib swe_loop / swe_input / swe_editor_input /
 *        sobj_render) references but that are not yet ported in their owning
 *        libs (rogue joystick axis layer, swe sound, sobj editor wrapper).
 *
 * The original game resolves these at the EXE link from the rogue / snd / swe
 * .obj files. In this reimpl those device/sound paths are still stubbed (the
 * rogueJoystick GetState/SetPosition slots in rogue.lib are no-ops, and the
 * menu audio slice is deferred), so the EXE needs concrete definitions to
 * satisfy the link. They are provided here at the app layer (NOT in the libs)
 * so the deferred real ports can replace them later without churning the lib
 * link surface -- the same inline-leaf pattern the build/fettrender +
 * build/fettsmoke harnesses use.
 *
 * rogueMouse_State_658784 is NOT defined here -- rogue.lib's rogueMouse.c owns
 * the single canonical instance (see project_rogue_mouse_state_split_brain);
 * this file used to shadow it with a second, permanently-zero copy that
 * swe.lib's rogueMouse_GetWheel_4E9F82 read instead of the real one.
 *
 * rogueJoystick_JoystickX..Buttons are not defined here either: rogue.lib's
 * rogueJoystick.c owns them (rogueJoystick_Update_4E83D2 fills them each frame).
 *
 * Menu hover/click SFX (swe_PlaySound) are inert (audio deferred).
 */

#include <stdint.h>

/* rogueKeyboard_GetModifierKey_4E8D47 is now a real port in rogue.lib
 * (src/libs/rogue/src/rogueKeyboard.c) -- the device-layer key ring is
 * filled by rogueKeyboard_Update each frame. The app links rogue.lib, so
 * this former leaf stub has been removed to avoid a duplicate symbol. */

/* swe_SoundStop_503469 / swe_PlaySound_503547 are now real ports in
 * swe.lib (src/libs/swe/src/swe_sound.c), routing menu SFX through the
 * snd song-page key-on API. The former app-level dev stubs were removed to
 * avoid a duplicate symbol at the exe link. */

/* game_RunEditorInputPass_4EC2B4 is linked from the libs; this TU defines
 * no copy of it. */
