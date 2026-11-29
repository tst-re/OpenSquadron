/**
 * @file scoundrel_api_input.h
 * @brief scoundrel_api input group (DirectInput keyboard, mouse, joystick, force feedback). Included by scoundrel_api.h.
 *
 * Single-instance, not thread-safe. Call scoundrel_input_Init with the host window first; scoundrel_input_Shutdown releases DirectInput.
 */
#ifndef SCOUNDREL_API_INPUT_H
#define SCOUNDREL_API_INPUT_H

#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the input subsystem.
 *
 * Stashes the caller-supplied HWND for subsequent SetCooperativeLevel
 * calls (consumed in 9.2 + 9.3), derives HINSTANCE from the HWND via
 * @c GetWindowLongPtr(GWLP_HINSTANCE), and invokes @c input_Init_586050.
 *
 * @param hwnd Top-level window handle of the caller process.
 * @return 1 on success, 0 on DirectInputCreateA failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_Init(HWND hwnd);

/**
 * @brief Release the DirectInput factory. Idempotent.
 */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_input_Shutdown(void);

/**
 * @brief Thin passthrough to @c input_RegisterDevice_5860F0.
 *
 * The C# side can pass a pinned managed byte[] here. 9.1 does
 * not verify buffer size -- that's the caller's contract.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_RegisterDevice(int deviceType, void *stateBuffer);

/**
 * @brief Call @c input_DetectDevices_5861B0 and marshal the results into
 *        C#-friendly flat buffers.
 *
 * Buffer layout:
 *   - @p keyboardName: writable char[256].
 *   - @p mouseName:    writable char[256].
 *   - @p joystickNames: flat char[4][256] = 1024 bytes.
 *   - @p joystickCount: out; 0..4.
 *
 * @return 1 always (detection can succeed with zero devices).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_DetectDevices(char *keyboardName, char *mouseName, char *joystickNames, int *joystickCount);

/**
 * @brief Thin passthrough to @c input_PollAll_586180. 9.1 is a near-no-op
 *        (all four sub-calls are stubbed); 9.2 + 9.3 will populate
 *        the per-frame state.
 *
 * @return 1 on success. 9.1 never reports failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_PollAll(void);

/**
 * @brief Poll the keyboard once, bypassing input_PollAll_586180's
 *        joystick-gated chain.
 *
 * At 9.2 the @c input_PollAll_586180 chain skips keyboard + mouse when
 * @c input_PollJoysticks (stubbed) returns 0. Direct per-device
 * exports let the InputDemo + tests exercise the live poll path
 * without waiting for the 9.3 joystick milestone.
 *
 * @return Always 1 (matches the underlying body).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_PollKeyboard(void);

/**
 * @brief Poll the mouse once, bypassing input_PollAll_586180's chain.
 *
 * @return Always 1.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_PollMouse(void);

/**
 * @brief Copy the wrapper's private keyboard state out to the
 *        caller.
 *
 * @param keyState     Out: 256 bytes = per-DIK pressed bit (1 = down).
 * @param modifiers    Out: packed bitmask -- bit 0 = LCTRL (DIK 29),
 *                     bit 1 = RCTRL (DIK 157), bit 2 = LSHIFT
 *                     (DIK 42), bit 3 = RSHIFT (DIK 54),
 *                     bit 4 = LALT (DIK 56),  bit 5 = RALT (DIK 184).
 *                     Pass NULL to skip.
 * @return 1 always.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetKeyboardState(uint8_t *keyState, uint8_t *modifiers);

/**
 * @brief Copy the wrapper's private mouse state out to the caller.
 *
 * @param dx         Out: relative X delta (this poll).
 * @param dy         Out: relative Y delta.
 * @param dz         Out: relative Z delta (wheel).
 * @param buttons    Out: packed button mask (bit i = button i down).
 * @param dataReady  Out: 1 if the last poll delivered fresh data.
 * @return 1 always.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetMouseState(int *dx, int *dy, int *dz, uint8_t *buttons, uint8_t *dataReady);

/**
 * @brief Number of detected joysticks (0..4).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetJoystickCount(void);

/**
 * @brief Copy one joystick's polled state out to the caller.
 *
 * @param index    0..@c GetJoystickCount() - 1.
 * @param axes     @c int[6]: X, Y, Z, Rx, Ry, Rz. Range +-1024.
 *                 Pass NULL to skip.
 * @param buttons  @c uint32_t: bit i = button i pressed.
 *                 Pass NULL to skip.
 * @param povs     @c uint16_t[4]: centidegrees 0..3599; @c 0xFFFF
 *                 when centered. Pass NULL to skip.
 *
 * @return 1 on success, 0 if @p index out of range.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetJoystickState(int index, int *axes, uint32_t *buttons, uint16_t *povs);

/**
 * @brief Read @c controller_DemoState_64AEC0.preferredJoystick via
 *        the input-side mirror. Range 0..3.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetPreferredJoystick(void);

/**
 * @brief Aggregate the current frame's joystick + keyboard + mouse
 *        state into a unified menu-action bitmask.
 *
 * @param controller Reserved -- 4-controller split is in the
 *                   binary's design but not exposed at this entry
 *                   point. Pass 0; non-zero is currently a no-op.
 * @return Bitmask. See @c input/menu.h for bit layout.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetMenuButtons(int controller);

/**
 * @brief Trigger a 500-ms FF rumble on the target joystick.
 *
 * Allocates a fresh FF effect slot via @c input_StartFFEffect with
 * @c effectId=500 (-> 500ms duration), then calls @c Start on the
 * underlying template effect. The slot's keyCode is returned so the
 * caller can later @c StopFFEffect.
 *
 * @param joystickIndex 0..@c GetJoystickCount() - 1.
 * @return Slot keyCode on success (>=0), or -1 on failure
 *         (no FF support / slot exhaustion / invalid index).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_TriggerFFEffect(int joystickIndex);

/**
 * @brief Stop the most recent FF effect on @p joystickIndex.
 *
 * Linear-scans @c di_ActiveKeySlots for any slot bound to the given
 * joystick; calls @c input_StopFFKey on the first one found. No-op
 * if the joystick has no active FF slot.
 */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_input_StopFFEffect(int joystickIndex);

/**
 * @brief Report the DirectInput version negotiated by @c input_Init_586050.
 *
 * M9.1 hardcodes DI5 (0x0500); so this always reports 5 / 0.
 * Exposed because the WinForms demo's status bar displays it.
 *
 * @param major Out; major version digit (5).
 * @param minor Out; minor version digit (0).
 * @return 1 always.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_input_GetVersion(int *major, int *minor);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_INPUT_H */
