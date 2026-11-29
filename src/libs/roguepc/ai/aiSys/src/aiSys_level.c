/**
 * @file aiSys_level.c
 * @brief Per-level lifecycle dispatch: the four *CurrentLevel dispatchers and
 *        the level hook table.
 *
 * Original: unnamed level-dispatch object file, linked between ai_movement.c
 * and ai_sys.c.
 *
 * Each dispatcher indexes aiSys_LevelFunctions_5E8738 with
 * game_levelId_704264 (no bounds check) and calls one hook of the row.
 */

#include "internal/aiSys_internal.h"

#include <stdarg.h>
#include <stdint.h>
#include <string.h>


/* ===================================================================== */
/*  Per-level hooks (game.lib)                                           */
/* ===================================================================== */

/* The game_LevelN_* scripts are an upward reference of the original: the
 * table binds the 20 x 4 hooks of game.lib. All are __cdecl; every Tick hook
 * takes the step time (the dispatcher passes it to all of them, four levels
 * read it). */
int __cdecl game_Level0_Initialize_4DEC60(void);
int __cdecl game_Level0_Restart_4DED52(void);
int __cdecl game_Level0_Finalize_4DF3D7(void);
int __cdecl game_Level0_Tick_4DED59(float dt);
int __cdecl game_Level1_Initialize_4DF460(void);
int __cdecl game_Level1_Restart_4DF55D(void);
int __cdecl game_Level1_Finalize_4DF564(void);
int __cdecl game_Level1_Tick_4DF5A8(float dt);
int __cdecl game_Level2_Initialize_4DF6D0(void);
int __cdecl game_Level2_Restart_4DF86A(void);
int __cdecl game_Level2_Finalize_4DF871(void);
int __cdecl game_Level2_Tick_4DF899(float dt);
int __cdecl game_Level3_Initialize_4E0270(void);
int __cdecl game_Level3_Restart_4E042D(void);
int __cdecl game_Level3_Finalize_4E0434(void);
int __cdecl game_Level3_Tick_4E046F(float dt);
int __cdecl game_Level4_Initialize_4E0B10(void);
int __cdecl game_Level4_Restart_4E0C5D(void);
int __cdecl game_Level4_Finalize_4E0C64(void);
int __cdecl game_Level4_Tick_4E0C9C(float dt);
int __cdecl game_Level5_Initialize_4E1130(void);
int __cdecl game_Level5_Restart_4E121D(void);
int __cdecl game_Level5_Finalize_4E1224(void);
int __cdecl game_Level5_Tick_4E125C(float dt);
int __cdecl game_Level6_Initialize_4E1530(void);
int __cdecl game_Level6_Restart_4E1598(void);
int __cdecl game_Level6_Finalize_4E159F(void);
int __cdecl game_Level6_Tick_4E15A6(float dt);
int __cdecl game_Level7_Initialize_4E17D0(void);
int __cdecl game_Level7_Restart_4E1816(void);
int __cdecl game_Level7_Finalize_4E181D(void);
int __cdecl game_Level7_Tick_4E1858(float dt);
int __cdecl game_Level8_Initialize_4E1D90(void);
int __cdecl game_Level8_Restart_4E1E42(void);
int __cdecl game_Level8_Finalize_4E1E70(void);
int __cdecl game_Level8_Tick_4E1E98(float dt);
int __cdecl game_Level9_Initialize_4E21E0(void);
int __cdecl game_Level9_Restart_4E2397(void);
int __cdecl game_Level9_Finalize_4E239E(void);
int __cdecl game_Level9_Tick_4E23D9(float dt);
int __cdecl game_Level10_Initialize_4E2AD0(void);
int __cdecl game_Level10_Restart_4E2CB2(void);
int __cdecl game_Level10_Finalize_4E2CB9(void);
int __cdecl game_Level10_Tick_4E2CE1(float dt);
int __cdecl game_Level11_Initialize_4E2F30(void);
int __cdecl game_Level11_Restart_4E3067(void);
int __cdecl game_Level11_Finalize_4E36E0(void);
int __cdecl game_Level11_Tick_4E306E(float dt);
int __cdecl game_Level12_Initialize_4E3910(void);
int __cdecl game_Level12_Restart_4E39FF(void);
int __cdecl game_Level12_Finalize_4E3A06(void);
int __cdecl game_Level12_Tick_4E3A2E(float dt);
int __cdecl game_Level13_Initialize_4E3DD0(void);
int __cdecl game_Level13_Restart_4E3E18(void);
int __cdecl game_Level13_Finalize_4E3E1F(void);
int __cdecl game_Level13_Tick_4E3E26(float dt);
int __cdecl game_Level14_Initialize_4E3EE0(void);
int __cdecl game_Level14_Restart_4E40F7(void);
int __cdecl game_Level14_Finalize_4E49F4(void);
int __cdecl game_Level14_Tick_4E40FE(float dt);
int __cdecl game_Level15_Initialize_4E4A30(void);
int __cdecl game_Level15_Restart_4E4B3B(void);
int __cdecl game_Level15_Finalize_4E4B42(void);
int __cdecl game_Level15_Tick_4E4B7A(float dt);
int __cdecl game_Level16_Initialize_4E4F40(void);
int __cdecl game_Level16_Restart_4E4F97(void);
int __cdecl game_Level16_Finalize_4E4F9E(void);
int __cdecl game_Level16_Tick_4E4FA5(float dt);
int __cdecl game_Level17_Initialize_4E5570(void);
int __cdecl game_Level17_Restart_4E562C(void);
int __cdecl game_Level17_Finalize_4E5633(void);
int __cdecl game_Level17_Tick_4E566E(float dt);
int __cdecl game_Level18_Initialize_4E5870(void);
int __cdecl game_Level18_Restart_4E5917(void);
int __cdecl game_Level18_Finalize_4E591E(void);
int __cdecl game_Level18_Tick_4E5925(float dt);
int __cdecl game_Level19_Initialize_4E5DE0(void);
int __cdecl game_Level19_Restart_4E5DE7(void);
int __cdecl game_Level19_Finalize_4E5DEE(void);
int __cdecl game_Level19_Tick_4E5DF5(float dt);

/**
 * @brief Per-level lifecycle hook table, one row per level id (0..19).
 *
 * Original: aiSys_LevelFunctions_5E8738 (level-dispatch object file)
 */
aiSys_LevelFunctions aiSys_LevelFunctions_5E8738[20] =
{
    { &game_Level0_Initialize_4DEC60, &game_Level0_Restart_4DED52, &game_Level0_Finalize_4DF3D7, &game_Level0_Tick_4DED59 },
    { &game_Level1_Initialize_4DF460, &game_Level1_Restart_4DF55D, &game_Level1_Finalize_4DF564, &game_Level1_Tick_4DF5A8 },
    { &game_Level2_Initialize_4DF6D0, &game_Level2_Restart_4DF86A, &game_Level2_Finalize_4DF871, &game_Level2_Tick_4DF899 },
    { &game_Level3_Initialize_4E0270, &game_Level3_Restart_4E042D, &game_Level3_Finalize_4E0434, &game_Level3_Tick_4E046F },
    { &game_Level4_Initialize_4E0B10, &game_Level4_Restart_4E0C5D, &game_Level4_Finalize_4E0C64, &game_Level4_Tick_4E0C9C },
    { &game_Level5_Initialize_4E1130, &game_Level5_Restart_4E121D, &game_Level5_Finalize_4E1224, &game_Level5_Tick_4E125C },
    { &game_Level6_Initialize_4E1530, &game_Level6_Restart_4E1598, &game_Level6_Finalize_4E159F, &game_Level6_Tick_4E15A6 },
    { &game_Level7_Initialize_4E17D0, &game_Level7_Restart_4E1816, &game_Level7_Finalize_4E181D, &game_Level7_Tick_4E1858 },
    { &game_Level8_Initialize_4E1D90, &game_Level8_Restart_4E1E42, &game_Level8_Finalize_4E1E70, &game_Level8_Tick_4E1E98 },
    { &game_Level9_Initialize_4E21E0, &game_Level9_Restart_4E2397, &game_Level9_Finalize_4E239E, &game_Level9_Tick_4E23D9 },
    { &game_Level10_Initialize_4E2AD0, &game_Level10_Restart_4E2CB2, &game_Level10_Finalize_4E2CB9, &game_Level10_Tick_4E2CE1 },
    { &game_Level11_Initialize_4E2F30, &game_Level11_Restart_4E3067, &game_Level11_Finalize_4E36E0, &game_Level11_Tick_4E306E },
    { &game_Level12_Initialize_4E3910, &game_Level12_Restart_4E39FF, &game_Level12_Finalize_4E3A06, &game_Level12_Tick_4E3A2E },
    { &game_Level13_Initialize_4E3DD0, &game_Level13_Restart_4E3E18, &game_Level13_Finalize_4E3E1F, &game_Level13_Tick_4E3E26 },
    { &game_Level14_Initialize_4E3EE0, &game_Level14_Restart_4E40F7, &game_Level14_Finalize_4E49F4, &game_Level14_Tick_4E40FE },
    { &game_Level15_Initialize_4E4A30, &game_Level15_Restart_4E4B3B, &game_Level15_Finalize_4E4B42, &game_Level15_Tick_4E4B7A },
    { &game_Level16_Initialize_4E4F40, &game_Level16_Restart_4E4F97, &game_Level16_Finalize_4E4F9E, &game_Level16_Tick_4E4FA5 },
    { &game_Level17_Initialize_4E5570, &game_Level17_Restart_4E562C, &game_Level17_Finalize_4E5633, &game_Level17_Tick_4E566E },
    { &game_Level18_Initialize_4E5870, &game_Level18_Restart_4E5917, &game_Level18_Finalize_4E591E, &game_Level18_Tick_4E5925 },
    { &game_Level19_Initialize_4E5DE0, &game_Level19_Restart_4E5DE7, &game_Level19_Finalize_4E5DEE, &game_Level19_Tick_4E5DF5 },
};

/* ===================================================================== */
/*  Dispatchers                                                          */
/* ===================================================================== */

int __cdecl aiSys_InitializeCurrentLevel_40AB20(void)
{
    return aiSys_LevelFunctions_5E8738[game_levelId_704264].Initialize();
}

int __cdecl aiSys_RestartCurrentLevel_40AB33(void)
{
    return aiSys_LevelFunctions_5E8738[game_levelId_704264].Restart();
}

int __cdecl aiSys_FinalizeCurrentLevel_40AB46(void)
{
    return aiSys_LevelFunctions_5E8738[game_levelId_704264].Finalize();
}

int __cdecl aiSys_TickCurrentLevel_40AB59(float dt)
{
    /* The original forwards dt as a raw dword (mov eax,[ebp+8]; push eax).
     * Passing the float through the x87 stack would quiet a signalling NaN,
     * so the 4 bytes are copied and pushed as an integer of the same width;
     * the __cdecl stack slot is identical. */
    {
        uint32_t dtBits;
        memcpy(&dtBits, &dt, sizeof dtBits);
        return ((int (__cdecl *)(uint32_t))
                    aiSys_LevelFunctions_5E8738[game_levelId_704264].Tick)(dtBits);
    }
}
