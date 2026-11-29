#pragma once

/**
 * @file iforce.h
 * @brief Stub for the Immersion I-Force / FeelIt force-feedback SDK entry points.
 *
 * The retail build imports these four `__stdcall` functions from the Immersion
 * I-Force runtime DLL (effect-project loader used by pcCifr). No import library
 * or headers ship with this project, so iforce.lib provides link-satisfying
 * no-op stubs that report "no I-Force project support" (all return 0). Replace
 * with the real iforce2 import library to enable authored FF effect projects.
 *
 * Parameter types are widened to void* where the real signature used
 * DirectInput COM pointers -- the __stdcall @<bytes> decoration (and therefore
 * the linker symbol) is identical, and pcCifr declares its own typed prototypes.
 */

#ifdef __cplusplus
extern "C" {
#endif

/** Load an I-Force effect project (.ifr) and bind it to a DirectInput device. */
int __stdcall IFLoadProjectFile(const char *path, void *device);

/** Instantiate the named effect(s) from a loaded project into a slot. */
int __stdcall IFCreateEffects(void *projectHandle, const char *effectName, void *slot);

/** Release the effect objects previously created into a slot. */
int __stdcall IFReleaseEffects(int projectHandle, void *effects);

/** Release a loaded effect project. */
int __stdcall IFReleaseProject(void *projectHandle);

#ifdef __cplusplus
}
#endif
