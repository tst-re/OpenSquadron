#ifndef SCOUNDREL_PARTICLE_INTERNAL_H
#define SCOUNDREL_PARTICLE_INTERNAL_H

/**
 * @file particle_bridge_internal.h
 * @brief State shared between particle_bridge.c (exports) and
 *        particle_bridge_stubs.c (bridge-local definitions of the engine
 *        symbols the particle module calls).
 */

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>

/** Longest data directory accepted by scoundrel_particle_Init. */
#define PB_PATH_MAX 512

/**
 * @brief Fault trap for gsys_ReportFatalAssert.
 *
 * Every export that runs engine code arms @c jmp before the first engine call;
 * the stubbed gsys_ReportFatalAssert records the message and longjmps back so
 * the export returns PB_ERR_FATAL instead of aborting the host process.
 */
typedef struct pb_fault_trap
{
    jmp_buf jmp;   /**< Return point of the current export. */
    int     armed; /**< Non-zero while an export is inside engine code. */
} pb_fault_trap;

extern pb_fault_trap pb_Trap;

/** Data directory passed to scoundrel_particle_Init (no trailing separator required). */
extern char pb_DataDir[PB_PATH_MAX];

/**
 * @brief Record a printf-style message as the bridge's last error.
 */
void pb_SetError(const char *fmt, ...);

/**
 * @brief Read a resource file from @ref pb_DataDir.
 *
 * The engine names resources with an underscore before the extension
 * ("part_spr"); the extracted game tree stores them with a dot ("part.spr").
 * The dotted spelling is tried first, then the name as given.
 *
 * @param resourceName Engine resource name.
 * @param padding      Extra zeroed bytes allocated past the file contents.
 * @param outSize      Receives the file size in bytes.
 * @return Buffer from gsys_Malloc_5846F0, or NULL (error recorded).
 */
void *pb_ReadResource(const char *resourceName, size_t padding, size_t *outSize);

/**
 * @brief Next material handle the halHelper_LoadMaterialList_46C416 stub
 *        hands out.
 *
 * The HAL numbers materials in creation order across every list the game
 * loads; the stub does the same, so the lists of part_spr (loaded first by
 * particle_Init) and explo2_IMGS (loaded next by scoundrel_particle_Init, as explosions_Init
 * does in the game) share one index space without overlap. Reset to 0 by
 * scoundrel_particle_Init.
 */
extern unsigned int pb_NextMaterialHandle;

/**
 * @brief Count the chunks of a material-list resource with the HAL helper's
 *        walk, without creating materials.
 * @param resourceName Engine resource name ("explo2_IMGS").
 * @return Chunk count, or -1 when the resource cannot be read (no engine
 *         assert fires).
 */
int pb_CountMaterialChunks(const char *resourceName);

/**
 * @brief Prepare the process for a fatal engine assert inside an export: install (once) a SIGABRT handler that
 *        longjmps to the armed export and suppress the CRT abort dialog. Called by PB_TRAP before arming.
 */
void pb_ArmHook(void);

#endif /* SCOUNDREL_PARTICLE_INTERNAL_H */
