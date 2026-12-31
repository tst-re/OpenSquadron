#pragma once

/**
 * @file modfilio.h
 * @brief FILIO layer that gives the files of mods in place of those in the BUNDLE files, and files they do not have.
 *
 * Namespace prefix: modfilio_
 *
 * The layer stands above bundle. A file opened only for reading is looked up in the active mods (mods/mods.h) under the
 * name the bundles have for it. The only exception is `.\language.tab`, the string table of the menu, which is in no
 * bundle and has a place of its own in a mod. Every other open goes to the next layer unchanged, and the handle passes
 * all calls on to it. Without mods that is every open.
 *
 * The mods have to be started before the first open. The layer neither starts nor stops them.
 *
 * Services it uses: @c FILIO.chainto (the next layer) and @c MEMORY.buffers.
 * Services it registers: @c LECMODULE=modfilio and @c FILIO=modfilio.
 *
 * docs/architecture/insane/filio.md describes the layer with the chain.
 */

#include "insane/filio.h"
#include "lecshare/types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Registers the services of the layer.
 * @param share Service table.
 * @param param Text that names the next layer, such as "FILIO=insane_bundle"; stays in use.
 * @return 0.
 */
int __cdecl modfilio_Init(struct lec_share *share, void *param);

/**
 * @brief Unregisters the services.
 * @return Result of the last call to the service table. No caller uses it.
 */
int __cdecl modfilio_Shutdown(void);

/**
 * @brief Looks up the next layer and the memory service.
 * @return 0, or -1 without one of them.
 */
int __cdecl modfilio_Startup(void);

/**
 * @brief Releases the services.
 * @note The layers above have to close their files before.
 */
void __cdecl modfilio_Cleanup(void);

/** The functions of the layer, with the contract in insane/filio.h. */
extern struct insane_filio_vtable modfilio_FilioVtable;

#ifdef __cplusplus
}
#endif
