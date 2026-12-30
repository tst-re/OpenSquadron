/**
 * @file weapons_module.c
 * @brief Weapons module globals plus the init / shutdown lifecycle and the
 *        TIE-bomb sprite loader.
 *
 * Original source file: weapons.c (D:\Scoundrel\Code\RoguePC\src\weapons\weapons.c)
 */

#include "internal/weapons_internal.h"

#include "object/object.h"

/* ------------------------------------------------------------------ */
/*  Module-owned .data                                                */
/* ------------------------------------------------------------------ */

/**
 * First lights_PAL row of the laser tile-light animation per projectile
 * type (rows band .. band + 16).
 */
uint8_t weapons_LightPaletteBand_601CD0[16] =
{
    32u, 32u, 16u, 32u, 16u, 32u, 32u, 0u, 48u, 48u, 80u, 64u, 48u, 96u, 32u, 0u
};

/** Per-type model names (index = weapons_ProjectileType). NULL = no model. */
char *weapons_ModelName_601CE0[15] =
{
    "red_laser",
    "red_laser",
    "green_laser",
    "red_laser",
    "green_laser",
    "red_laser",
    "red_laser",
    NULL,
    NULL,
    NULL,
    "i_missile",
    "i_missile",
    "ion_laser",
    "ph_torp",
    "i_missile"
};

/**
 * weapons_LaserLodDistances_601D20 (laser LOD distance table read by
 * object_QueueIfVisible_4715B2) and weapons_WorldDown_601D30 (world down
 * axis, Y is down). One object so the player's table at
 * weapons_LaserLodDistances_601D20[2] reads {2.0, 4.0, 0.0, 1.0} as in the
 * original memory layout.
 */
struct weapons_LaserLodBlock weapons_LaserLodBlock_601D20 =
{
    { 0.7f, 1.2f, 2.0f, 4.0f },
    { 0.0f, 1.0f, 0.0f }
};

/* ------------------------------------------------------------------ */
/*  Module-owned .bss                                                 */
/* ------------------------------------------------------------------ */

uint8_t                         weapons_LaserChannelStackTop_64C460;
/** Ray of weapons_TestCraftForwardRay_4C64E4 (craft forward * 0.5). */
math_vec3                       weapons_ProbeRayDir_64C468;
uint8_t                         weapons_LaserChannelStack_64C474[4];
struct weapons_WeaponInfoTable *weapons_WeaponInfo_64C478;
/** Sphere-test result of weapons_TestCraftForwardRay_4C64E4. */
struct world_query_result       weapons_ProbeHitResult_64C480;
struct snd_3dSource             weapons_LaserSources_64C4A8[4];
struct hob_object              *weapons_ModelData_64C5B8[15];
uint8_t                         weapons_LaserPhaseCounter_64C5F4;
int16_t                         weapons_TieBombSpriteId_64C5F8;
void                           *weapons_LightsPalette_704070;

/** @brief Load the TIE-bomb sprite material ("weapon_spr/tie_bomb") and store its handle in
 *  weapons_TieBombSpriteId_64C5F8. */
void __cdecl weapons_LoadTieBombSprite_4C6313(void)
{
    weapons_TieBombSpriteId_64C5F8 = halHelper_LoadAsMaterial_46C343(WEAPON_SPR_TIE_BOMB_601EE8, 0, 0);
}

/* Size of the light palette: 256 colors of 4 bytes. */
#define WEAPONS_LIGHTS_PALETTE_SIZE 1024

/* Loads "lights_PAL". The caller owns the memory. */
static void *weapons_LoadLightsPalette(void)
{
    void *palette;
    int size;
    enum gsys_load_file_result result;

    /* Port change: the file itself is the palette. The original copies 1024 bytes of it through the cache. */
    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, LIGHTS_PAL_601F50, 0, &palette, &size);

    if (result != GSYS_LOAD_FILE_OK)
    {
        data_EndForBadFile(LIGHTS_PAL_601F50, gsys_GetLoadFileResultText(result));
    }

    /* Guard: the original goes on with a palette that is not filled. */
    if (size < WEAPONS_LIGHTS_PALETTE_SIZE)
    {
        data_EndForBadFile(LIGHTS_PAL_601F50, "too short");
    }

    return palette;
}

void __cdecl weapons_InitModule_4C632F(void)
{
    int i;
    int j;

    object_LoadModel_46FA6C(WEAPONS_601EFC, 0, 0, 0);
    for (i = 0; i < 15; ++i)
    {
        if (weapons_ModelName_601CE0[i])
        {
            weapons_ModelData_64C5B8[i] = object_LookupSimpleModel_47136C(weapons_ModelName_601CE0[i]);
            weapons_ModelData_64C5B8[i]->sceneRoot->meshdef0->flags |= 0x10000u;
        }
        else
        {
            weapons_ModelData_64C5B8[i] = 0;
        }
    }
    weapons_LoadTieBombSprite_4C6313();
    explosions_Init_4C38CA();
    weapons_LightsPalette_704070 = weapons_LoadLightsPalette();

    for (j = 0; j < 4; ++j)
        weapons_LaserChannelStack_64C474[j] = (uint8_t)j;
    weapons_LaserChannelStackTop_64C460 = 4;
    wpnMissile_InitChannelPool_4C81CD();
    weapons_WeaponInfo_64C478 = (struct weapons_WeaponInfoTable *)data_LoadRawDataDefault_469116(WEAPON_INFO_601F5C);
    if (!weapons_WeaponInfo_64C478)
        gsys_ReportFatalAssert(WEAPONPOWERTAB_NEQ_NULL_601F98, WEAPONS_C_601F68, 1364);
    mission_TieLaserTurnRate_70406C = 0.5f;
    weapons_LaserPhaseCounter_64C5F4 = 0;
}

void __cdecl weapons_ShutdownModule_4C64C8(void)
{
    gsys_free_584960(weapons_WeaponInfo_64C478);
    gsys_free_584960(weapons_LightsPalette_704070);
}
