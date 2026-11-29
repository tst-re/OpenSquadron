/**
 * @file joystick.h
 * @brief Public joystick surface (M9.3): init / shutdown +
 *        per-frame poll + cluster-C support accessor.
 *
 * The detection + per-frame poll dispatchers (@c input_DetectDevices_5861B0 /
 * @c input_PollAll_586180) live behind the @c input/device.h surface; this
 * header only exposes the standalone joystick functions that
 * top-level callers (InputDemo, controller.lib) need.
 *
 * Original source file: input.c (binary).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <windows.h>

/**
 * @brief Acquire one joystick by slot index.
 * @param joystickIndex 0..@c di_JoystickCount_7ACFA9 - 1.
 * @return Non-zero on success, 0 on HRESULT failure.
 * @details Wrapper over @c IDirectInputDeviceA::Acquire.
 */
int input_AcquireJoystick_585970(int joystickIndex);

/**
 * @brief Pointer to the guidInstance of enumerated joystick @p index (for controller.lib), or NULL if
 *        out of range.
 * @param index 0..di_JoystickCount_7ACFA9 - 1.
 * @return Pointer into di_JoystickData_7ACFAC[index].deviceInfo, or NULL.
 *
 * Original: none (added at port time, no binary counterpart)
 */
const GUID *input_GetJoystickGuidInstance_585320(unsigned index);

#ifdef __cplusplus
}
#endif
