/**
 * @file game_builtin_stubs.c
 * @brief Empty after M12.5c.
 *
 * History:
 *   M12.5a -- created with 99 returning-zero stubs.
 *   M12.5b -- ~40 game_* / input / graphics handlers replaced with
 *             real bodies.
 *   M12.5c -- ~37 swe_* / sobj_* / database_* / snd_* /
 *             rogueKeyboard_ / rogueVideo_ / app_LogPrintf handlers
 *             replaced with real bodies.
 *
 * The file is retained as a TU with a single placeholder symbol so
 * the existing @c <ClCompile> entry in @c game.vcxproj remains
 * valid. A future cleanup commit can drop both the file and the
 * project entry.
 */

#ifdef _MSC_VER
#pragma warning(disable: 4100)
#endif

/* Placeholder so the TU isn't empty (some MSVC linker configs warn
 * on empty .obj files). Single int constant; takes no space at run
 * time after dead-code elimination. */
const int game_builtin_stubs_M12_5c_empty = 0;
