/**
 * @file iforce.c
 * @brief No-op stubs for the Immersion I-Force / FeelIt SDK entry points.
 *
 * Link-satisfying placeholders for the four `__stdcall` I-Force runtime imports
 * that pcCifr calls. All report failure / no support (return 0) so the
 * force-feedback effect-project path degrades gracefully on a build without the
 * Immersion runtime. See iforce.h.
 */

#include "iforce/iforce.h"

int __stdcall IFLoadProjectFile(const char *path, void *device)
{
    (void)path; (void)device;
    return 0; /* STUB: no I-Force runtime -- no project handle. */
}

int __stdcall IFCreateEffects(void *projectHandle, const char *effectName, void *slot)
{
    (void)projectHandle; (void)effectName; (void)slot;
    return 0; /* STUB: no effects created. */
}

int __stdcall IFReleaseEffects(int projectHandle, void *effects)
{
    (void)projectHandle; (void)effects;
    return 0; /* STUB. */
}

int __stdcall IFReleaseProject(void *projectHandle)
{
    (void)projectHandle;
    return 0; /* STUB. */
}
