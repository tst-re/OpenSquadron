#pragma once

/**
 * @file title_splash_internal.h
 * @brief Internal declarations for title_splash.c (medal-light installer and
 *        the two-part craft TRS builder).
 *
 * hob_node / object_part and the HOB_NODE_FLAG_* bits come from
 * object/object_types.h.
 *
 * Internal-only header -- do not move to @c include/title/.
 *
 * Original source file: title.c (binary).
 */

#include <stdint.h>

#include "math/types.h"          /* math_matrix4x3, math_vec3 */
#include "math/quat.h"           /* math_quat, math_RotateMatrixByQuat_5690D0 */
#include "object/object_types.h" /* struct hob_node, struct object_part, HOB_NODE_FLAG_* */
