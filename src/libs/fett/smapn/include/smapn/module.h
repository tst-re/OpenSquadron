#pragma once

/**
 * @file module.h
 * @brief swe_mapnode module registrar and LECMODULE lifecycle, plus the two
 *        SCROBJECT type-driver vtables (mapnode_node = "Map Node",
 *        mapnode_map = "Nav Map").
 *
 * Both drivers are editor objects: a Map Node is a named point with up to eight
 * links to other nodes, a Nav Map draws every node of the view at 2x zoom
 * around a current node and turns the nodes linked to it into explicit links.
 *
 * Namespace prefix: smapn_
 * Original source file: D:\Scoundrel\Code\Fett\source\O_map.c
 */

#include "swe/sobj.h"            /* struct scrobject_vtable */
#include "lecshare/types.h"      /* struct lec_share, lec_module_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* Registered vtable globals (defined in smapn_module.c). */
extern struct lec_module_vtable smapn_ModuleVtable_612FD0;
extern struct scrobject_vtable  smapn_NodeVtable_612FE0;
extern struct scrobject_vtable  smapn_MapVtable_613030;

/**
 * @brief Module vtable slot 0 (Init): registers LECMODULE=swe_mapnode plus the SCROBJECT=mapnode_node
 *        and SCROBJECT=mapnode_map type drivers.
 * @param share LecShare service registry.
 * @param config Module parameter (stored, never read).
 * @return 0.
 */
int __cdecl smapn_Init_4F5BB0(struct lec_share *share, void *config);

/**
 * @brief Module vtable slot 1 (Shutdown): unregisters both SCROBJECT drivers and the LECMODULE.
 * @return Result of the last UnregisterService call.
 */
int __cdecl smapn_Shutdown_4F5C06(void);

/**
 * @brief Module vtable slot 2 (Startup): initialises the two instance track lists and zeroes the
 *        instance counters.
 * @return 0.
 */
int __cdecl smapn_Startup_4F5C3D(void);

/**
 * @brief Module vtable slot 3 (Cleanup): empty.
 */
void __cdecl smapn_Cleanup_4F5C72(void);

#ifdef __cplusplus
}
#endif
