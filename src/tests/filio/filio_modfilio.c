/**
 * @file filio_modfilio.c
 * @brief Starts the layer for files of mods (see filio_modfilio.h).
 */

#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <cmocka.h>

#include "filio_modfilio.h"
#include "filio_test_layers.h"
#include "modfilio/modfilio.h"

static bool g_modfilio_runs;

void test_filio_StartModfilio(struct insane_filio_vtable *lower)
{
    assert_int_equal(modfilio_Init(&test_filio_Share, lower), 0);
    assert_int_equal(modfilio_Startup(), 0);
    g_modfilio_runs = true;
}

void test_filio_StopModfilio(void)
{
    if (g_modfilio_runs)
    {
        modfilio_Cleanup();
        modfilio_Shutdown();
        g_modfilio_runs = false;
    }
}
