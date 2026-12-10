/**
 * @file game_builtin_stubs.c
 * @brief Placeholder translation unit; holds no builtin stubs.
 *
 * Every FCode builtin handler has a real body elsewhere in game.lib.
 * The file defines a single placeholder symbol so its @c <ClCompile>
 * entry in @c game.vcxproj stays valid; the file and the project entry
 * can be dropped together.
 */

#ifdef _MSC_VER
#pragma warning(disable: 4100)
#endif

/* Placeholder so the TU isn't empty (some MSVC linker configs warn
 * on empty .obj files). Single int constant; takes no space at run
 * time after dead-code elimination. */
const int game_builtin_stubs_M12_5c_empty = 0;
