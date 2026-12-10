/**
 * @file pcCifr_globals.c
 * @brief pcCifr.lib owned data: effect-name table, slot id-range boundaries,
 *        per-effect-set ramp config table, current-set + ramp clamp scalars,
 *        the DirectInput device handles, the previous-axis-ramp scalars, the
 *        per-effect active-flag array, and the single force-feedback context.
 *
 * The .data tables (names, id ranges, ramp config, ramp bands, current set 9)
 * match the shipping binary; everything from 0x653130 on (device handles,
 * previous ramp values, active flags, context) is .bss and starts at zero. The
 * context is re-initialised by pcCifr_InitContext_4DD500 before first use.
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\PC_force\PC_cifr.c.
 */

#include "internal/pcCifr_internal.h"

/**
 * @brief I-Force effect-name string table, indexed by effect id. Original: 0x608F58.
 *
 * Nineteen entries, taken from the image's own relocations: 19 consecutive
 * relocated dwords at stride 4 starting at 0x608F58, terminated by a zero,
 * non-relocated word at 0x608FA4. The count agrees with the other end of the
 * mapping -- pcCifr_SlotIdRanges_608FA8 caps the last slot's effect id at 18,
 * so ids run 0..18.
 *
 * Entries 1 and 2 really are the same text stored twice (0x60910C and
 * 0x60911C); the duplication is in the image, not a transcription slip.
 */
const char *pcCifr_EffectNames_608F58[19] =
{
    "GForce",           /*  0 */
    "Acceleration2",    /*  1 */
    "Acceleration2",    /*  2 */
    "StartSpecial",     /*  3 */
    "EndSpecial",       /*  4 */
    "Special_Y",        /*  5 */
    "StartSpecial_V",   /*  6 */
    "EndSpecial_V",     /*  7 */
    "PrimaryWeapon",    /*  8 */
    "SecondaryWeapon",  /*  9 */
    "ActivateTow",      /* 10 */
    "ReleaseTow",       /* 11 */
    "EnemyFire2",       /* 12 */
    "GndCollision",     /* 13 */
    "ObjCollision",     /* 14 */
    "DevSuck",          /* 15 */
    "Shockwave",        /* 16 */
    "Crashing",         /* 17 */
    "Exploding",        /* 18 */
};

/** @brief Per-slot effect-id range-max boundary table. Original: 0x608FA8. */
int pcCifr_SlotIdRanges_608FA8[6] = { 0, 7, 8, 11, 14, 18 };

/** @brief Per-effect-set axis-ramp clamp band configuration. Original: 0x608FC0. */
pcCifr_ramp_config pcCifr_RampConfig_608FC0[9] =
{
    { -600, 600, -800, 800, -600, 600, -800, 800 },
    { -600, 600, -800, 800, -600, 600, -800, 800 },
    { -600, 600, -800, 800, -600, 500, -800, 700 },
    { -600, 600, -800, 800, -450, 450, -600, 600 },
    { -600, 600, -800, 800, -600, 600, -800, 800 },
    { -600, 600, -800, 800, -600, 600, -800, 800 },
    { -600, 600, -800, 800, -600, 600, -800, 800 },
    { -600, 600, -800, 800, -600, 600, -800, 800 },
    { -600, 600, -800, 800, -600, 600, -800, 800 }
};

/** @brief Currently-loaded effect-set id (9 == none / disabled). Original: 0x6090E0. */
unsigned char pcCifr_CurrentEffectSet_6090E0 = 9u;

/** @brief Live X-axis rise/fall clamp band (loaded from the ramp config). Original: 0x6090E4..0x609100. */
float pcCifr_RampXRiseMin_6090E4 = -600.0f;
float pcCifr_RampXRiseMax_6090E8 = 600.0f;
float pcCifr_RampXFallMin_6090EC = -800.0f;
float pcCifr_RampXFallMax_6090F0 = 800.0f;
float pcCifr_RampYRiseMin_6090F4 = -600.0f;
float pcCifr_RampYRiseMax_6090F8 = 600.0f;
float pcCifr_RampYFallMin_6090FC = -800.0f;
float pcCifr_RampYFallMax_609100 = 800.0f;

/** @brief Cached DirectInput force-feedback device (from di_JoystickData[0]). Original: 0x653130. */
IDirectInputDevice2A *pcCifr_IForceDevice_653130 = NULL;

/** @brief Cached DirectInput joystick input device (from di_JoystickData[0]). Original: 0x653134. */
IDirectInputDeviceA *pcCifr_DInputDevice_653134 = NULL;

/** @brief Previous X-axis ramp value (latched last frame). Original: 0x653138. */
float pcCifr_PrevAxisRampX_653138 = 0.0f;

/** @brief Previous Y-axis ramp value (latched last frame). Original: 0x65313C. */
float pcCifr_PrevAxisRampY_65313C = 0.0f;

/** @brief Per-effect-id active flags (indexed by effectId). Original: 0x653140. */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. The shipped load
 * image has zeros there, so they are zero-initialised here (same case as
 * fonts_emptyText_6477E8 in frontend/fonts/src/fonts_glyph.c).
 */
char pcCifr_EffectActiveFlags_653140[24] = { 0 };

/** @brief The single force-feedback loader / active context. Original: 0x653158. */
pcCifr_context pcCifr_FfContext_653158 = { 0 };

/* --- Assertion source-file + condition-message constants (PC_cifr.c) --- */
char PC_CIFR_C_608ED4[]      = "D:\\Scoundrel\\Code\\RoguePC\\src\\PC_force\\PC_cifr.c";
char SIZE_GT_ZERO_608F08[]   = "size > 0";
char PC_CIFR_C_608F14[]      = "D:\\Scoundrel\\Code\\RoguePC\\src\\PC_force\\PC_cifr.c";
char DWSIZE_GT_0_608F48[]    = "dwSize > 0";
/* Force-feedback bundle path literal. */
char BUNDLE_003_PATH_609210[] = ".\\bundle.003";
