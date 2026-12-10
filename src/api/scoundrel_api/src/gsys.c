/**
 * @file gsys.c
 * @brief scoundrel_api gsys group.
 */

#include "scoundrel_api.h"
#include "gsys/gsys.h"

/**
 * @brief Returns the platform identifier reported by gsys (1 = N64, 3 = PC).
 *
 * The boundary type is int (the engine function returns char) so the caller does not deal with signed/unsigned byte quirks.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_gsys_GetPlatformId(void)
{
    return (int)(unsigned char)gsys_GetPlatformId_584570();
}
