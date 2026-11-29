/**
 * @file scoundrel_internal.c
 * @brief Lazily initialised gsys heap shared by the scoundrel_api groups, and scoundrel_api_Shutdown.
 */

#include "scoundrel_api.h"
#include "scoundrel_internal.h"
#include "gsys/memory.h"

/** Heap budget in bytes handed to gsys (about what the game reports free after start-up). */
#define SCOUNDREL_HEAP_BUDGET (64 * 1024 * 1024)

static int s_heapReady;

void scoundrel_internal_AcquireHeap(void)
{
    if (!s_heapReady)
    {
        gsys_InitializeMemoryManager_5845B0(SCOUNDREL_HEAP_BUDGET);
        s_heapReady = 1;
    }
}

void scoundrel_internal_ReleaseHeap(void)
{
    if (s_heapReady)
    {
        gsys_ShutdownMemoryManager_5845F0();
        s_heapReady = 0;
    }
}

void __cdecl scoundrel_api_Shutdown(void)
{
    scoundrel_particle_Shutdown();
    scoundrel_snd_Shutdown();
    scoundrel_input_Shutdown();
    scoundrel_cutscene_Close();
    scoundrel_internal_ReleaseHeap();
}
