/**
 * @file registry_app.h
 * @brief App-bootstrap registry helpers (pre-LecShare path).
 *
 * Two functions ported from the binary's @c app_ namespace at
 * @c 0x4D9F40 / @c 0x4DA085. Mirror of
 * @c registry_GetValue_552720 / @c registry_SetValue_5525CA in
 * the INSANE LecShare module, but use hard-coded path globals
 * (Software / LucasArts Entertainment Company LLC / Rogue Squadron
 * / v1.0) and direct Win32 calls without LecShare vtable
 * indirection. Intended for app-bootstrap callers that need
 * registry I/O before (or independently of) the LecShare service
 * registry coming up.
 *
 * Original source file: app-bootstrap section of the monolith
 * (no standalone source file; pre-LecShare layer).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <windows.h>

/**
 * @brief Read a value from @c HKLM\\Software\\LucasArts Entertainment Company LLC\\Rogue
 *        Squadron\\v1.0.
 * @param data Output buffer for the value.
 * @param valueName Registry value name to query. NULL returns -1.
 * @param maxSize Max bytes to read; passed verbatim to @c RegQueryValueExA's @c cbData.
 * @return 0, 1 or -1 as described above.
 * @details Type-agnostic at the @c RegQueryValueExA level -- the only observed caller
 *          (controller_SelectPreferredJoystick) treats the buffer as a null-terminated string, but the
 *          body does not constrain type. Returns a result byte: 0 when the value was read or a key did
 *          not open, 1 when all four keys opened but the query failed or returned zero bytes, -1 when
 *          @p data or @p valueName is NULL. The callers that store the byte never read it back.
 */
char __cdecl registry_ReadAppValue_4D9F40(
    LPBYTE  data,
    LPCSTR  valueName,
    int     maxSize);

/**
 * @brief Write a 4-byte (REG_DWORD) value to @c HKLM\\Software\\LucasArts Entertainment Company
 *        LLC\\Rogue Squadron\\v1.0.
 * @param data Pointer to value bytes (typically @c &int).
 * @param valueName Registry value name. NULL returns -1.
 * @param size Byte count for @c RegSetValueExA; always 4 in observed call sites.
 * @return 0 on success, -1 on any failure.
 * @details @c RegSetValueExA's @c dwType is hard-coded to 4 (REG_DWORD), so observed call sites pass @c
 *          cbData == 4. The parameter is preserved for ABI symmetry with @c RegSetValueExA. Creates all
 *          4 nested keys if they do not exist (KEY_ALL_ACCESS = 0xF003F). Returns -1 without touching
 *          the registry when @p valueName is NULL.
 */
int __cdecl registry_WriteAppValue_4DA085(
    BYTE   *data,
    LPCSTR  valueName,
    DWORD   size);

#ifdef __cplusplus
}
#endif
