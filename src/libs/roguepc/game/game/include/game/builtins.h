#pragma once

/**
 * @file builtins.h
 * @brief FCode script builtin function + constant tables (M12.5a).
 *
 * These two tables back the @c SCRIPT module's builtin lookup. A
 * caller wires them into @c script.lib via the existing
 * @c script_ParseConfig keys 3 (funcs) and 4 (consts) at startup,
 * after which any FCode script can call the named builtins and
 * reference the named constants.
 *
 * The arrays are NUL-terminated (last entry has @c name == NULL).
 *
 * M12.5a status:
 *   - Table fully populated with 130 + 89 entries (matching the
 *     binary's @c game_BuiltinFuncs_60B470 / @c game_AppConstants_60C0B8).
 *   - Real handlers (~14): Sleep, Priority, Random, printf, log_printf,
 *     CRT wrappers (sprintf/sscanf/strcpy/strcat/strlen/memset),
 *     str_* utilities (StriCmp, StriStr, SkipTokens, SkipLines,
 *     ReadLong, ReadHexLong, ReadToken, ReadLine).
 *   - The other ~115 handlers are returning-zero stubs deferred to
 *     M12.5b (game state + graphics + input wrappers) and M12.5c
 *     (swe / sobj / database / snd deeper bodies). The stubs
 *     preserve their original signatures so the table layout matches
 *     the binary one-to-one.
 *
 * Original source files: game.c (handlers + tables), str.c (str_*).
 */

#include "script/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The constant tables below use struct script_builtin_const {name, value}
 * from script/types.h; each is NULL-name terminated. */

/**
 * @brief 131-entry builtin function table (130 names + NULL terminator).
 *
 * Original: game_BuiltinFuncs (game.c @ 0x60B470).
 */
extern struct script_builtin_func game_BuiltinFuncs_60B470[131];

/**
 * @brief 89-entry constants table (88 names + NULL terminator).
 *
 * Original: game_AppConstants (game.c @ 0x60C0B8).
 */
extern struct script_builtin_const  game_AppConstants_60C0B8[89];

/**
 * @brief CORE module consts (login/general TXT_* string-pointer table) appended
 *        by game_RegisterScriptConstants_4DAA83. 68 named entries + NULL terminator.
 *
 * Original: game_CoreConstants (game.c @ 0x602CE8).
 */
extern struct script_builtin_const  game_CoreConstants_602CE8[69];

/**
 * @brief GAME module consts (gameplay enum constants) appended by
 *        game_RegisterScriptConstants_4DAA83. 121 named entries + NULL terminator.
 *
 * Original: game_GameConstants (game.c @ 0x602F10).
 */
extern struct script_builtin_const  game_GameConstants_602F10[122];

/**
 * @brief Fill the game_CoreConstants_602CE8 TXT_* value cells with the addresses of their
 *        "/KEY/{fallback}" string literals.
 */
void game_SeedCoreModuleStrings_602CE8(void);

#ifdef __cplusplus
}
#endif
