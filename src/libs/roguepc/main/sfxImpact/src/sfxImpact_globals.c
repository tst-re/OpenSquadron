/**
 * @file sfxImpact_globals.c
 * @brief sfxImpact.lib owned rodata: shock-model resource-name lookup table.
 *
 * Indexed by (sfxImpact_shock_ring_type & 0xFF) in the shock-ring handler to
 * select the HOB model deep-copied for each ring variant.
 *
 * Original source file: sfxImpact.c (D:\Scoundrel\Code\RoguePC\src\sfx\).
 */

/** @brief Shock-model resource names per ring type. Original: shockResourceNames_5FA808. */
char *shockResourceNames_5FA808[4] = { "shock_sml", "shock_big", "shock_sph", "shock_sph" };

/** @brief Debris object resource name. Original: DEBRIS1_5FACF8. */
char DEBRIS1_5FACF8[] = "debris1";
