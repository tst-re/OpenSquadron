/**
 * @file scoundrel_api_gsys.h
 * @brief scoundrel_api gsys group. Included by scoundrel_api.h.
 */
#ifndef SCOUNDREL_API_GSYS_H
#define SCOUNDREL_API_GSYS_H

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Platform identifier reported by gsys: 1 = N64, 3 = PC (always 3 in this build). */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_gsys_GetPlatformId(void);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_GSYS_H */
