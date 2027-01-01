/**
 * @file scroller_globals.c
 * @brief Data of the screen before a mission.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/scroller_internal.h"

/* ================================================================== */
/*  Tables by crawl index                                              */
/* ================================================================== */

/* Strings of front_TXT with the texts. */
uint8_t scroller_briefingTextKeys_5F1498[4] = {62u, 63u, 64u, 65u};

/* Number of craft in the squadron. */
uint8_t scroller_crawlFlyCount_5F149C[4] = {3u, 4u, 4u, 4u};

/* Models of the squadron; the first is replaced by the craft of the player. */
char *scroller_ActiveCraftAssets_5F14A0[4][4] = {{"xwing", "xwing", "xwing", NULL},
                                                 {"xwing", "xwing", "xwing", "xwing"},
                                                 {"awing", "awing", "awing", "awing"},
                                                 {"vwing", "vwing", "vwing", "vwing"}};

/* Files of the models to load. */
char *scroller_RegisteredCraftPaths_5F14E0[4][4] = {{"pl_crafts/xwing", NULL, NULL, NULL},
                                                    {"pl_crafts/xwing", NULL, NULL, NULL},
                                                    {"pl_crafts/awing", NULL, NULL, NULL},
                                                    {"pl_crafts/vwing", NULL, NULL, NULL}};

/* Color of the logo and the text. */
struct hal_color_rgba scroller_starWarsLogoColor_5F1520 = {235u, 205u, 105u, 255u};

/* The squadron always has the finest model. */
float scroller_flyLodDepths_5F1528[3] = {32000.0f, 32000.0f, 32000.0f};

/* ================================================================== */
/*  State                                                              */
/* ================================================================== */

struct layers_pool *scroller_backdropFadePool_647D20;
struct layers_pool *scroller_layersPool_647D24;
math_matrix4x3 scroller_cameraMatrix_647D28;
struct scroller_obj scroller_objs_647D58[SCROLLER_OBJECT_COUNT];
math_vec3 scroller_prevListenerPos_647DB8;
struct scroller_flyObj scroller_flyObjs_647DC8[SCROLLER_MAX_CRAFT];
struct scroller_audioConfig scroller_audioConfig_648008;
struct l3d_LevelData *scroller_level_648034;
struct scroller_letter *scroller_lettersTable_648038;
struct snd_Listener scroller_sndListener_648040;
struct hal_scene_view scroller_camera_6480C8;
float scroller_audioFadeIn_648124;
