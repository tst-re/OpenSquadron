/**
 * @file convoy_globals.c
 * @brief convoy.lib-owned data: the module render-params blob, per-type shadow
 *        params, muzzle offsets, hardpoint anchor tables, model/anchor name
 *        literals, the shared max-angular-step constant, the taunt-cooldown
 *        timestamp, and the assertion source-file + condition-message strings.
 *
 * Faithful 1:1 port of Convoy.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Convoy.c). Numeric tables are
 * byte-exact from the shipped EXE .rdata. Empty-in-export condition-message
 * texts are reconstructed from the symbol names.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/convoy_internal.h"

/* ================================================================== */
/*  Module render-params + tuning tables (byte-exact from .rdata)     */
/* ================================================================== */

/** @brief Convoy instance render params. Original: unk_5FDB30 = {19.0, 0.0}. */
float convoy_LodDepths_5FDB30[2] = { 19.0f, 0.0f };

/** @brief Convoy local forward axis. Original: convoy_LocalForwardAxis_5FDB38. */
math_vec3 convoy_LocalForwardAxis_5FDB38 = { 0.0f, 0.0f, 1.0f };

/** @brief Per-type shadow / params. Original: convoy_TypeParams_5FDB48. */
struct convoy_type_params convoy_TypeParams_5FDB48[3] =
{
    { 1.0f, 1.0f, 42.0f, 8.0f, -1.0f, 0.8500000238418579f, 10, 0 },
    { 1.0f, 1.0f, 42.0f, 8.0f, -1.0f, 0.8500000238418579f, 10, 0 },
    { 1.0f, 1.0f, 18.0f, 8.0f,  0.0f, 0.8500000238418579f, 11, 0 }
};

/** @brief Per-type single-turret muzzle offsets. Original: convoy_MuzzleOffsets_5FDBA0. */
struct convoy_muzzle_offsets convoy_MuzzleOffsets_5FDBA0[3] =
{
    { { 0.5f, 0.5f, 1.0f }, 10.0f },
    { { 0.5f, 0.5f, 1.0f }, 10.0f },
    { { 1.0f, 1.0f, 1.5f }, 10.0f }
};

/** @brief Dual-turret shared muzzle offset. Original: convoy_DualTurretMuzzleOffset_5FDBD0. */
math_vec3 convoy_DualTurretMuzzleOffset_5FDBD0 = { 0.5f, 0.5f, 0.5f };

/** @brief Projectile speed of the dual-turret hardpoint (4th muzzle record). Original: convoy_DualTurretSpeed_5FDBDC. */
float convoy_DualTurretSpeed_5FDBDC = 10.0f;

/** @brief Per-type hardpoint anchors + aim limits. Original: convoy_TypeAnchors_5FDBE0. */
struct convoy_type_anchors convoy_TypeAnchors_5FDBE0[3] =
{
    {
        { "top_tran", NULL, "rohr_tra", NULL },
        { { 0.0f, 8.133330345153809f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { 181.0f, 0.0f },
        { -181.0f, 0.0f },
        { 45.0f, 0.0f },
        { 0.0f, 0.0f },
        { 1.2000000476837158f, 0.0f }
    },
    {
        { "top_tran", NULL, "rohr_tra", NULL },
        { { 0.0f, 8.133330345153809f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
        { 181.0f, 0.0f },
        { -181.0f, 0.0f },
        { 45.0f, 0.0f },
        { 0.0f, 0.0f },
        { 1.2000000476837158f, 0.0f }
    },
    {
        { "top_tran", "top_tr2", "barrel_t", "rohr_tr2" },
        { { 0.0f, 7.690000057220459f, 0.0f }, { 0.0f, 12.15999984741211f, 0.0f } },
        { 100.0f, 181.0f },
        { -100.0f, -181.0f },
        { 45.0f, 45.0f },
        { 0.0f, 0.0f },
        { 1.2000000476837158f, 1.2000000476837158f }
    }
};

/* ================================================================== */
/*  Model / anchor name literals                                      */
/* ================================================================== */

const char REB_TRANSPORT_5FDDC4[] = "reb_transport";
const char CARGO_V01_5FDDD4[]     = "cargo_v01";
const char R_COMBAT_5FDDE0[]      = "r_combat";

char convoy_TurretAnchor_A7_5FDF10[4]  = "a";
char convoy_TurretAnchor_A8_5FDF14[4]  = "a";
char convoy_DualTurretAnchorA_5FDF18[4] = "a_b";
char convoy_DualTurretAnchorB_5FDF1C[4] = "a_b";
char convoy_TurretAnchor_A24_5FDF20[4] = "a";

/* ================================================================== */
/*  Taunt-cooldown timestamp (uninitialised .data; raw 0xFFFFFFFF)    */
/*  reset to 0.0 by convoy_ResetTauntCooldown between missions.        */
/* ================================================================== */

/** @brief Last taunt-speech timestamp. Original: convoy_LastTauntTime_64C3F0
 *  (shipped raw bytes 0xFFFFFFFF == -NaN; zero-initialised here -- reset to
 *  0.0 at level start before first use, so the seed value never observed). */
float convoy_LastTauntTime_64C3F0 = 0.0f;

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

const char CONVOY_C_5FDD2C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";
const char SIZEOF_CONVOY_OBJECT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_5FDD5C[] =
    "sizeof(convoy_object_vars) <= OBJ_UMEM_SMALL_SIZE";
const char CONVOY_C_5FDD90[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";
const char ZERO_5FDDC0[]                     = "0";
const char CONVOY_C_5FDDEC[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";
const char CONVOY_INST_NEQ_NULL_5FDE1C[]     = "convoy->inst != NULL";
const char CONVOY_C_5FDE34[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";
const char SPLINE_NEQ_NULL_5FDE64[]          = "Spline != NULL";
const char CONVOY_C_5FDE74[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";
const char CONVOY_MOVESPEED_GT_ZERO_5FDEA4[] = "convoy->MoveSpeed > 0.0f";
const char CONVOY_C_5FDEC0[]                 = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";
const char CONVOY_TRACKINGSPEED_GT_ZERO_5FDEF0[] = "convoy->TrackingSpeed > 0.0f";
