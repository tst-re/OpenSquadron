#pragma once

/**
 * @file platform.h
 * @brief GSYS platform identifier.
 *
 * Namespace prefix: gsys_
 * Original source file: gsys.c
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Platform identifier values returned by gsys_GetPlatformId.
 *
 * The original Factor 5 codebase targeted both N64 and PC. The Scoundrel
 * (Windows) build always reports GSYS_PLATFORM_PC.
 */
enum gsys_platform_id {
    GSYS_PLATFORM_N64 = 1,
    GSYS_PLATFORM_PC  = 3
};

/**
 * @brief Returns the compile-time platform identifier.
 * @return One of @ref gsys_platform_id. Always GSYS_PLATFORM_PC on Windows.
 */
char gsys_GetPlatformId_584570(void);

#ifdef __cplusplus
}
#endif
