/**
 * @file scroller_globals.c
 * @brief scroller.lib-owned data: the mission-briefing craft roster tables,
 *        camera/render-pool/scene-object state, the letters table +
 *        listener + audio-config globals, and HOB-path / assertion string
 *        constants.
 *
 * Faithful 1:1 port of scroller.c data declarations
 * (D:\Scoundrel\Code\RoguePC\src\frontend\scroller.c). String contents
 * recovered from the shipped EXE .rdata at the labelled virtual addresses
 * where available; assertion-condition text reconstructed from the symbol
 * name where the source export had blank string contents.
 */

#include <stdint.h>
#include "math/types.h"
#include "internal/scroller_internal.h"

/* ================================================================== */
/*  Briefing craft roster tables (row = crawl index 0..3)              */
/* ================================================================== */

uint8_t scroller_briefingTextKeys_5F1498[4] = { 62u, 63u, 64u, 65u };
uint8_t scroller_crawlFlyCount_5F149C[4] = { 3u, 4u, 4u, 4u };

char *scroller_ActiveCraftAssets_5F14A0[4][4] =
{
    { "xwing", "xwing", "xwing", NULL },
    { "xwing", "xwing", "xwing", "xwing" },
    { "awing", "awing", "awing", "awing" },
    { "vwing", "vwing", "vwing", "vwing" }
};

char *scroller_RegisteredCraftPaths_5F14E0[4][4] =
{
    { "pl_crafts/xwing", NULL, NULL, NULL },
    { "pl_crafts/xwing", NULL, NULL, NULL },
    { "pl_crafts/awing", NULL, NULL, NULL },
    { "pl_crafts/vwing", NULL, NULL, NULL }
};

struct hal_color_rgba scroller_starWarsLogoColor_5F1520 = { 235u, 205u, 105u, 255u };
/* LOD switch depths of the fly-by craft instances (header.lodDepths). */
float scroller_flyLodDepths_5F1528[3] = { 32000.0f, 32000.0f, 32000.0f };

/* ================================================================== */
/*  Camera / render-pool / scene-object state (.data; zero-init)      */
/* ================================================================== */

struct layers_pool     *scroller_backdropFadePool_647D20;
struct layers_pool     *scroller_layersPool_647D24;
math_matrix4x3           scroller_cameraMatrix_647D28;
struct scroller_obj      scroller_objs_647D58[2];
math_vec3                scroller_prevListenerPos_647DB8;
struct scroller_flyObj   scroller_flyObjs_647DC8[4];
struct scroller_audioConfig scroller_audioConfig_648008;
struct l3d_LevelData    *scroller_level_648034;
struct scroller_letter  *scroller_lettersTable_648038;
struct snd_Listener      scroller_sndListener_648040;
struct hal_scene_view    scroller_camera_6480C8;
float                    scroller_audioFadeIn_648124;

/* ================================================================== */
/*  HOB-path / model-name literals                                     */
/* ================================================================== */

const char FRONTEND_STARWARS_STARWARS_PATH_5F1634[] = "frontend/starwars/starwars";
const char FRONTEND_STARWARS_PATH_5F1660[]           = "frontend/starwars";
const char FRONTEND_REF_TM_PATH_5F1650[]             = "frontend/ref_TM";
const char STAR_WARS_5F17D4[]      = "+starwars";
const char STARWARS_LOGO_5F17E0[]  = "-starwars_logo";

const char PL_CRAFTS_XWING_PATH_5F195C[]       = "pl_crafts/xwing";
const char XWING_5F196C[]                       = "xwing";
const char PL_CRAFTS_YWING_PATH_5F1974[]       = "pl_crafts/ywing";
const char YWING_5F1984[]                       = "ywing";
const char PL_CRAFTS_AWING_PATH_5F198C[]       = "pl_crafts/awing";
const char AWING_5F199C[]                       = "awing";
const char PL_CRAFTS_VWING_PATH_5F19A4[]       = "pl_crafts/vwing";
const char VWING_5F19B4[]                       = "vwing";
const char PL_CRAFTS_SNOWSPEEDER_PATH_5F19BC[] = "pl_crafts/snowspeeder";
const char SNOWSPEEDER_5F19D4[]                 = "snowspeeder";
const char PL_CRAFTS_FALCON_PATH_5F19E0[]      = "pl_crafts/falcon";
const char FALCON_5F19F4[]                      = "falcon";
const char IMP_STUFF_TIEINTER_PATH_5F19FC[]    = "imp_stuff/tieinter";
const char TIE_INTER_5F1A10[]                   = "tie_inter";
const char PL_CRAFTS_T16_PATH_5F1A1C[]         = "pl_crafts/t16";
const char T16_5F1A2C[]                         = "t16";
const char KOELSCH_5F1A30[]                     = "koelsch";
const char KOELSCH_5F1A38[]                     = "koelsch";

/* ================================================================== */
/*  Assertion source-file + condition-message constants (reconstructed) */
/* ================================================================== */

/* 0x5F15F8 / 0x5F162C -- recovered verbatim from the image .data, unlike the
 * reconstructed condition strings below: scroller_BeginBriefing_43EC30's own
 * assert(planet) pair. */
char SCROLLER_C_5F15F8[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char PLANET_5F162C[] = "planet";

char SCROLLER_C_5F1674[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char SCROLLER_LEVEL_NEQ_NULL_5F16A8[] = "scroller_level != NULL";

char SCROLLER_C_5F16C0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char LETTERS_5F16F4[] = "Letters";

char SCROLLER_C_5F16FC[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char TROW_5F1730[] = "trow";

char SCROLLER_C_5F1738[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char TROW_VERTS_5F176C[] = "trow->Verts";

char SCROLLER_C_5F1778[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char VERT_INDEX_LT_SCROLLER_NUM_TEMP_VERTS_5F17AC[] = "vert_index < SCROLLER_NUM_TEMP_VERTS";

char SCROLLER_C_5F17F0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char I_EQ_SCROLLER_MAX_OBJ_5F1824[] = "i == SCROLLER_MAX_OBJ";

char SCROLLER_C_5F183C[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char SCROLLER_OBJS_I_INST_NEQ_NULL_5F1870[] = "scroller_objs[i].Inst != NULL";

char SCROLLER_C_5F1890[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char G_NEQ_NULL_5F18C4[] = "g != NULL";

char SCROLLER_C_5F18D0[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char FLY_OBJS_I_CRAFTFX_5F1904[] = "fly_objs[i].CraftFX";

char SCROLLER_C_5F1924[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\scroller.c";
char SP_5F1958[] = "sp";
