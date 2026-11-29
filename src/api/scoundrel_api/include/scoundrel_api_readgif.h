/**
 * @file scoundrel_api_readgif.h
 * @brief scoundrel_api readgif group (GIF decoding to BGRA). Included by scoundrel_api.h.
 *
 * Process-wide state (the minimal LecShare registry) is created on first use; the group is single-instance and not thread-safe.
 */
#ifndef SCOUNDREL_API_READGIF_H
#define SCOUNDREL_API_READGIF_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @name Result codes of scoundrel_readgif_Decode */
/**@{*/
#define SCOUNDREL_READGIF_OK          0
#define SCOUNDREL_READGIF_ERR_INIT   (-1)
#define SCOUNDREL_READGIF_ERR_OPEN   (-2)
#define SCOUNDREL_READGIF_ERR_DECODE (-3)
#define SCOUNDREL_READGIF_ERR_ARG    (-4)
/**@}*/

/** @brief Tests a path by .gif extension or GIF87a/GIF89a magic. Returns 1 when readable, else 0 (also for NULL). */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_readgif_CanRead(const char *path);

/**
 * @brief Decode the first frame of @p path into a freshly allocated BGRA buffer.
 *
 * On success *outBgra holds width*height ARGB32 pixels (B,G,R,A byte order), *outW / *outH the logical screen
 * dimensions and *outFrames the sequenced frame count. Release *outBgra with scoundrel_readgif_Free.
 *
 * @return SCOUNDREL_READGIF_OK or a negative SCOUNDREL_READGIF_ERR_* code.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_readgif_Decode(const char *path, uint32_t **outBgra, int *outW, int *outH, int *outFrames);

/** @brief Releases a buffer returned by scoundrel_readgif_Decode (NULL is ignored). */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_readgif_Free(uint32_t *buf);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_READGIF_H */
