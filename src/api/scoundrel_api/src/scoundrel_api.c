/**
 * @file scoundrel_api.c
 * @brief scoundrel_api.dll core exports: ABI version and capability mask. See scoundrel_api.h.
 */

#include "scoundrel_api.h"

uint32_t __cdecl scoundrel_api_get_version(void)
{
    return SCOUNDREL_API_ABI_VERSION;
}

uint32_t __cdecl scoundrel_api_get_capabilities(void)
{
    return SCOUNDREL_CAP_MATH | SCOUNDREL_CAP_GSYS | SCOUNDREL_CAP_INSANE | SCOUNDREL_CAP_READGIF | SCOUNDREL_CAP_SND | SCOUNDREL_CAP_PARTICLE | SCOUNDREL_CAP_INPUT | SCOUNDREL_CAP_MEDIA | SCOUNDREL_CAP_CUTSCENE;
}
