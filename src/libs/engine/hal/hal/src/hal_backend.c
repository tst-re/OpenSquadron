/**
 * @file hal_backend.c
 * @brief Backend-dispatch vtable pointer, the hal_test_* backend hooks and
 *        the capability queries (hal_NeedsAlphaBlend_56B460,
 *        hal_GetAlphaTestSupported_56B490, hal_GetRendererQuirkClass_56F040).
 *
 * The original branches on rendererType and tail-calls into the D3D or Glide
 * function; here each query goes through a hal_backend_vtable slot.
 */

#include "hal/backend.h"
#include "hal/types.h"
#include "internal/hal_backend_internal.h"

/* ------------------------------------------------------------------ */
/*  Storage                                                            */
/* ------------------------------------------------------------------ */

const struct hal_backend_vtable *hal_active_backend = 0;
char                             hal_alphaTestSupported_stub = 0;

/* ------------------------------------------------------------------ */
/*  Installers                                                         */
/* ------------------------------------------------------------------ */

/** Installs the active backend; d3d_Init calls it once at start-up. */
void hal_install_backend(const struct hal_backend_vtable *backend) {
    hal_active_backend = backend;
}

void hal_test_SetMockBackend(const struct hal_backend_vtable *backend) {
    hal_active_backend = backend;
}

void hal_test_ClearMockBackend(void) {
    hal_active_backend = 0;
}

void hal_test_SetAlphaTestSupported(char supported) {
    hal_alphaTestSupported_stub = supported;
}

/* ------------------------------------------------------------------ */
/*  Capability queries                                                 */
/* ------------------------------------------------------------------ */

char __fastcall hal_NeedsAlphaBlend_56B460(uint16_t textureIndex) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->GetTextureFormat) {
        uint16_t format = backend->GetTextureFormat(textureIndex);
        return (char)((format >> 14) & 1);
    }
    return 0;
}

char hal_GetAlphaTestSupported_56B490(void) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->GetAlphaTestSupported) {
        return backend->GetAlphaTestSupported();
    }
    return hal_alphaTestSupported_stub;
}

int __cdecl hal_GetRendererQuirkClass_56F040(void) {
    const struct hal_backend_vtable *backend = hal_active_backend;
    if (backend && backend->GetRendererQuirkClass) {
        return backend->GetRendererQuirkClass();
    }
    return 0;
}
