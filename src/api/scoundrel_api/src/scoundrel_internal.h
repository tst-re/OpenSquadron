/**
 * @file scoundrel_internal.h
 * @brief State shared between the scoundrel_api groups (not part of the public API).
 */
#ifndef SCOUNDREL_INTERNAL_H
#define SCOUNDREL_INTERNAL_H

/**
 * @brief Make sure the gsys heap (gsys_Malloc_5846F0 / gsys_free_584960) is initialised.
 *
 * The game initialises the heap at start-up; a host of scoundrel_api has no start-up, so the groups that allocate
 * from the gsys heap (particle) call this on first use. Idempotent.
 */
void scoundrel_internal_AcquireHeap(void);

/** @brief Shut the gsys heap down when it was initialised by scoundrel_internal_AcquireHeap (frees all blocks). */
void scoundrel_internal_ReleaseHeap(void);

#endif /* SCOUNDREL_INTERNAL_H */
