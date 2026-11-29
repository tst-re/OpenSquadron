/**
 * @file scoundrel_api.h
 * @brief Public C ABI of scoundrel_api.dll (skeleton).
 *
 * scoundrel_api.dll is the single DLL that the C# tools will use instead of the old per-library wrappers.
 * It only provides a skeleton: the ABI version and one
 * exported function. The real API surface (flat extern "C" functions with opaque handles, the engine
 * linked statically once) is designed and approved in phase 3.
 *
 * Rules for every function added later: plain C types only, no C++ exceptions across the boundary,
 * __cdecl calling convention, opaque handles instead of struct pointers, and any incompatible change
 * raises SCOUNDREL_API_ABI_VERSION.
 */
#ifndef SCOUNDREL_API_H
#define SCOUNDREL_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  if defined(SCOUNDREL_API_EXPORTS)
#    define SCOUNDREL_API_EXPORT __declspec(dllexport)
#  else
#    define SCOUNDREL_API_EXPORT __declspec(dllimport)
#  endif
#else
#  define SCOUNDREL_API_EXPORT
#endif

/** @brief Version of the binary interface. Raised on every incompatible change of the exported API. */
#define SCOUNDREL_API_ABI_VERSION 1u

/**
 * @brief Return the ABI version the DLL was built with.
 *
 * A host (for example a C# tool) calls this first and refuses to continue when the value differs from
 * the version it was written against.
 *
 * @return SCOUNDREL_API_ABI_VERSION.
 */
SCOUNDREL_API_EXPORT uint32_t __cdecl scoundrel_api_get_version(void);

/** @name Capability bits of scoundrel_api_get_capabilities() */
/**@{*/
#define SCOUNDREL_CAP_MATH    0x01u
#define SCOUNDREL_CAP_GSYS    0x02u
#define SCOUNDREL_CAP_INSANE  0x04u
#define SCOUNDREL_CAP_READGIF 0x08u
#define SCOUNDREL_CAP_SND     0x10u
#define SCOUNDREL_CAP_PARTICLE 0x20u
#define SCOUNDREL_CAP_INPUT   0x40u
#define SCOUNDREL_CAP_MEDIA   0x80u
#define SCOUNDREL_CAP_CUTSCENE 0x100u
/**@}*/

/**
 * @brief Return the bit mask of the function groups this DLL provides (SCOUNDREL_CAP_*).
 *
 * A host checks that every group it uses is present. Replaces the old per-wrapper Ping exports.
 *
 * @return OR of the SCOUNDREL_CAP_* bits.
 */
SCOUNDREL_API_EXPORT uint32_t __cdecl scoundrel_api_get_capabilities(void);

/**
 * @brief Release the state of every group (particle, snd, input) and the shared gsys heap.
 *
 * Groups initialise lazily on first use; this returns the DLL to its start state (tests call it between cases).
 */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_api_Shutdown(void);

#ifdef __cplusplus
}
#endif

/* Function groups (each header has its own extern "C" block). */
#include "scoundrel_api_math.h"
#include "scoundrel_api_gsys.h"
#include "scoundrel_api_insane.h"
#include "scoundrel_api_readgif.h"
#include "scoundrel_api_snd.h"
#include "scoundrel_api_particle.h"
#include "scoundrel_api_input.h"
#include "scoundrel_api_media.h"
#include "scoundrel_api_cutscene.h"

#endif /* SCOUNDREL_API_H */
