#pragma once

/**
 * @file nop.h
 * @brief Public API for nop.lib -- two release-build no-op instrumentation
 *        hooks whose bodies were compiled out for the shipping binary.
 *
 * Both functions are genuine no-ops in the release EXE (each is a single
 * @c ret). Their call sites are preserved across the codebase but produce no
 * observable effect. nop.lib has no callees, no owned globals, and takes no
 * ProjectReference toward any other library.
 *
 * Original source file: co-located with song_mgr.c (linker adjacency only;
 * not a songMgr internal).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Release-build no-op instrumentation hook (single @c ret).
 */
void __cdecl nop_StubA_48AEEA(void);
/**
 * @brief Release-build no-op instrumentation hook (single @c ret).
 */
void __cdecl nop_NonArcadeHook_48AEEF(void);

#ifdef __cplusplus
}
#endif
