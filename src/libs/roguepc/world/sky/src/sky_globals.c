/**
 * @file sky_globals.c
 * @brief sky.lib-owned data: the cloud layer tilt table, the cloud tile
 *        quad, HOB model/material-name literals, and assertion-message
 *        strings.
 *
 * Faithful 1:1 port of Sky.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\Objects\Sky.c). String contents
 * recovered from the shipped EXE .rdata at the labelled virtual
 * addresses; the byte blob is transcribed verbatim from .rdata.
 */

#include <stdint.h>
#include "internal/sky_internal.h"

/* ================================================================== */
/*  Cloud layer tilt table and tile quad                              */
/* ================================================================== */

/**
 * @brief Maximum pitch (degrees) of each Taloraan cloud layer; sky_UpdateClouds
 *        scales it by the camera pitch blend. Original: sky_CloudLayerTiltDeg_602230.
 */
float sky_CloudLayerTiltDeg_602230[4] = { 5.0f, -5.0f, 21.0f, -21.0f };

/**
 * @brief Unit tile quad in the XZ plane (+-0.5 in Q8.8), the vertex buffer of
 *        every cloud mesh. Original: sky_CloudTileQuad_602210 (32 B at 0x602210).
 */
struct hob_vertex sky_CloudTileQuad_602210[4] = {
    { -128, 0, -128, 0 },
    {  128, 0, -128, 0 },
    {  128, 0,  128, 0 },
    { -128, 0,  128, 0 }
};

/* ================================================================== */
/*  HOB model / material-name literals                                */
/* ================================================================== */

char SKY_602288[]     = "sky";
char SKY_6024D8[]     = "sky";
char SKY_HORIZON_6024DC[] = "sky_horizon";

char GNRC_STUFF_TAT_SUN_PATH_602334[]  = "gnrc_stuff/tat_sun";
char TAT_SUN_602348[]                  = "tat_sun";
char TAT_SUN2_602394[]                 = "tat_sun2";
char GNRC_STUFF_BARK_MOON_PATH_6023E4[] = "gnrc_stuff/bark_moon";
char MOON_6023FC[]                     = "moon";
char GNRC_STUFF_JADE_MOON_PATH_6022CC[] = "gnrc_stuff/jade_moon";
char JADE_MOON_6022E4[]                = "jade_moon";
char GNRC_STUFF_TL_CLOUDS_PATH_602480[] = "gnrc_stuff/tl_clouds";

/* ================================================================== */
/*  Assertion source-file + condition-message constants               */
/* ================================================================== */

char SKY_C_602240[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_60228C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_602350[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_6023A0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_602404[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_6022F0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_602448[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_602498[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_6024E8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";
char SKY_C_60252C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c";

char SV_NEQ_NULL_60226C[]           = "sv != NULL";
char SV_INST_NEQ_NULL_6022B8[]      = "sv->inst != NULL";
char SV_MOONS_0_NEQ_NULL_60237C[]   = "sv->moons[0] != NULL";
char SV_MOONS_1_NEQ_NULL_6023CC[]   = "sv->moons[1] != NULL";
char SV_MOONS_0_NEQ_NULL_602430[]   = "sv->moons[0] != NULL";
char SV_MOONS_0_NEQ_NULL_60231C[]   = "sv->moons[0] != NULL";
char CV_NEQ_NULL_602474[]           = "cv != NULL";
char CV_C_MAT_NEQ_NULL_6024C4[]     = "cv->c_mat != NULL";
char PIE_FACES_I_NEQ_NULL_602514[]  = "pie_faces[i] != NULL";
char NF_NEQ_NULL_602558[]           = "nf != NULL";
