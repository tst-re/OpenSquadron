#pragma once

/**
 * @file hal_convert_internal.h
 * @brief Private declarations shared by the HAL pixel-format converters.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Alpha inversion flag read by the Conv* converters (defined in
 *        hal_convert.c). Set by hal_SetInvertAlphaOnConv_57C8D0; default 0.
 *        The converters that read it invert the alpha texels they name; key
 *        alpha and blend-plane alpha are never inverted.
 */
extern char hal_InvertAlphaOnConv_6D26FC;

#ifdef __cplusplus
}
#endif
