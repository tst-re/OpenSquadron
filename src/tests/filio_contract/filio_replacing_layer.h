#pragma once

/**
 * @file filio_replacing_layer.h
 * @brief A FILIO layer that puts files before those of the bundles.
 *
 * It stands between ZFilio or the cache and bundle, and has the least that such a layer needs: a file opened for
 * reading is looked up under its full path (bundle_GetFullPath), and everything else goes to the next layer.
 *
 * The files are those of the layer in memory (filio_test_layers.h) in the folder TEST_REPLACING_FOLDER. Their names
 * match the full path exactly, case included.
 */

#include "insane/filio.h"

/** Folder of the replacing files. The full path follows it. */
#define TEST_REPLACING_FOLDER "FILES"

/** The table of the layer. Its next layer is the bundle layer. */
extern struct insane_filio_vtable test_replacing_Filio;
