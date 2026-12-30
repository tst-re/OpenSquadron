/**
 * @file app_mods.h
 * @brief Files of mods in place of files in DATA.DAT.
 */
#ifndef APP_MODS_H
#define APP_MODS_H

#include <stdbool.h>

/**
 * @brief Reads which mods are active and lets the resource manager ask them before it looks in DATA.DAT.
 *
 * Everything that goes wrong is logged, and the game then runs without mods.
 *
 * @param folder The folder that holds mods.txt and the folders of the mods. A relative path counts from the working
 *               directory.
 * @return true when mods are in use. false when there are none, which is no error, and when mods are in use already.
 * @note Call after the start of the resource manager and before the first file is loaded. No other thread may use the
 *       mods library during the call.
 */
bool app_StartMods(const char *folder);

/**
 * @brief Test hook: ends the use of mods. The game does not call it.
 *
 * Frees the files of mods that are still loaded. Does no harm when no mods are in use.
 *
 * @note Call before the stop of the resource manager, while no other thread loads files.
 */
void app_StopMods(void);

#endif /* APP_MODS_H */
