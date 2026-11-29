/**
 * @file scoundrel_api_media.h
 * @brief scoundrel_api media group (image and SANM frame decode to BGRA). Included by scoundrel_api.h.
 *
 * Buffers returned through out-parameters are owned by the caller and released with scoundrel_media_Free. Call scoundrel_media_Init once
 * first. Single-instance, not thread-safe.
 */
#ifndef SCOUNDREL_API_MEDIA_H
#define SCOUNDREL_API_MEDIA_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @name Result codes of the media functions */
/**@{*/
#define SCOUNDREL_MEDIA_OK          0
#define SCOUNDREL_MEDIA_ERR_INIT   (-1)
#define SCOUNDREL_MEDIA_ERR_OPEN   (-2)
#define SCOUNDREL_MEDIA_ERR_DECODE (-3)
#define SCOUNDREL_MEDIA_ERR_ARG    (-4)
#define SCOUNDREL_MEDIA_ERR_DELTA  (-5) /**< SANM motion-delta frame: skipped, it is not a key frame */
/**@}*/


SCOUNDREL_API_EXPORT int __cdecl scoundrel_media_Init(void);

/**
 * Decode a still image. readauto auto-detects the format by extension/magic.
 * @return MB_OK with *outBGRA / *w / *h set on success; free *outBGRA via
 *         scoundrel_media_Free. Negative MB_ERR_* on failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_media_DecodeImage(const char *path, uint8_t **outBGRA, int *w, int *h);

/**
 * Open a SANM/SMUSH movie: parse the container, record every FRME chunk, and
 * create the decode target bitmap. Returns a handle via *outHandle.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_media_SanmOpen(const char *path, void **outHandle, int *w, int *h, int *frameCount);

/**
 * Decode SANM frame @p frameIndex into a BGRA buffer.
 *
 * SANM is motion-compensated: frame 0 is a keyframe, the rest are deltas off
 * the previous frame. We therefore decode SEQUENTIALLY, advancing the codec's
 * internal state from the last-shown frame up to @p frameIndex (restarting from
 * the keyframe when seeking backwards). Each frame is snapshotted before decode
 * and restored if the (in-progress) delta kernels access-violate, so the
 * preview always holds the last fully-decoded frame and the host never crashes.
 *
 * @return MB_OK with a buffer for the furthest frame reached (frame 0 always
 *         decodes); MB_ERR_DECODE only if even the keyframe fails.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_media_SanmDecodeFrame(void *handle, int frameIndex, uint8_t **outBGRA);

/** Release a SANM handle. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_media_SanmClose(void *handle);

/** Free a pixel buffer returned by scoundrel_media_DecodeImage / scoundrel_media_SanmDecodeFrame. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_media_Free(uint8_t *buf);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_MEDIA_H */
