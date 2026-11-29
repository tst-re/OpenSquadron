/**
 * @file title_globals.c
 * @brief Data-segment globals owned by the title module's menu core.
 *
 * Initializers transcribed from Rogue Squadron.EXE_data.c (and, where
 * the export blanks an aggregate, from the raw PE image at the listed
 * VA). The runtime-only globals (menu state singletons, scratch
 * buffers, cursors) are seeded to their on-disk values for fidelity --
 * the menu core overwrites them on the first LoadMenuPage.
 *
 * Original source file: title.c (binary).
 */

#include <stddef.h>

#include "title_internal.h"

#include "layers/types.h"     /* struct layer (title_LogoShadowLayer_649808) */
#include "backdrop/types.h"   /* struct backdrop */

/* ------------------------------------------------------------------ */
/*  Menu-state singletons (0x6492E8 / 0x64A4A8)                         */
/* ------------------------------------------------------------------ */

/* On-disk state is 0xFF fill; the menu core fully initialises both
 * before use. Zero-init here is behaviourally identical (every field is
 * written by title_LoadMenuPage_45085A / title_PushQuitConfirmDialog
 * before it is read). */
struct title_menu_state title_MenuState_6492E8;
struct title_menu_state title_MenuStateCopy_64A4A8;

/* ------------------------------------------------------------------ */
/*  UI palette (0x5F29B8 .. 0x5F29C8)                                   */
/* ------------------------------------------------------------------ */

struct hal_color_rgba title_Color_5F29B8       = { 0u,   0u,   0u,   255u }; /* shadow black */
struct hal_color_rgba app_CopyrightColor_5F29BC = { 235u, 225u, 215u, 255u };
struct hal_color_rgba ui_PromptColor_5F29C4    = { 225u, 175u, 0u,   255u }; /* prompt amber */
struct hal_color_rgba title_Color_5F29C8       = { 160u, 125u, 0u,   255u }; /* entry gold */
struct hal_color_rgba title_Color_5F29C0       = { 255u, 255u, 255u, 255u }; /* secondary-mesh white */
struct hal_color_rgba title_FrontColor0_5F29CC = { 122u, 178u, 255u, 255u }; /* ring front vtx 0 */
struct hal_color_rgba title_FrontColor1_5F29D0 = { 20u,  74u,  165u, 255u }; /* ring front vtx 1 */

/* ------------------------------------------------------------------ */
/*  Pilot-bio table (0x5F29E8) -- 6 records of 36 B.                    */
/* ------------------------------------------------------------------ */

struct title_pilot_bio title_PilotBios_5F29E8[6] = {
    /* scriptData = 0xFFFF-terminated uint16 (little-endian) speech line-id
     * list; raw bytes transcribed from the PE image (the data export
     * dropped the 0x01 high byte of each id -- ids are 0x01A5, 0x0186, ...
     * -- which mis-aligned the 0xFFFF terminator and desynced queue_Create).*/
    { 91u, { 0, 0 }, "b_wedge",  128u, 224u, 60, 30,  -50,  70u, 145u, 170u, { '\xa5','\x01','\xa6','\x01','\xa7','\x01','\xa8','\x01','\xff','\xff',0,0 } },
    { 92u, { 0, 0 }, "b_dack",   192u, 160u, 50, 50,  -25,  66u, 200u, 105u, { '\x86','\x01','\x87','\x01','\x88','\x01','\xff','\xff',0,0,0,0 } },
    { 93u, { 0, 0 }, "b_hobbie", 192u, 160u, 50, 90,  -120, 67u, 200u, 155u, { '\x8c','\x01','\x8d','\x01','\x8e','\x01','\x8f','\x01','\xff','\xff',0,0 } },
    { 94u, { 0, 0 }, "b_zev",    128u, 224u, 60, 84,  -50,  71u, 145u, 224u, { '\xa9','\x01','\xaa','\x01','\xab','\x01','\xff','\xff',0,0,0,0 } },
    { 95u, { 0, 0 }, "b_janson", 192u, 160u, 50, 75,  -25,  68u, 200u, 145u, { '\x90','\x01','\x91','\x01','\x92','\x01','\xff','\xff',0,0,0,0 } },
    { 96u, { 0, 0 }, "b_kasan",  192u, 160u, 50, 55,  -25,  69u, 200u, 120u, { '\x9a','\x01','\x9b','\x01','\x9c','\x01','\xff','\xff',0,0,0,0 } },
};

/* ------------------------------------------------------------------ */
/*  Option table (0x5F2AC0) -- 7 records of 12 B, directly after the    */
/*  pilot bios. Bytes from the PE image:                                */
/*    64 00 65 00 00 00 00 00 03 00 00 00 ... 78 00 79 00 01 00 04 00   */
/*    06 00 00 00                                                       */
/*  Walked by title_AppendOptionEntries_452006 and                      */
/*  title_RefreshOptionEntryLabels_452DB8; toggled by the menu          */
/*  orchestrator. 0x5F2B14..0x5F2B17 are four zero bytes nothing reads. */
/* ------------------------------------------------------------------ */

struct title_option_record title_OptionTable_5F2AC0[7] = {
    /* offStr onStr isGlobal pad  bit  page  pad  lang */
    { 100u, 101u, 0u, 0u, 0u, 3u, 0u, 0u },  /* per-controller bit 0, page 3 */
    { 102u, 103u, 0u, 0u, 2u, 3u, 0u, 0u },  /* per-controller bit 2, page 3 */
    { 104u, 105u, 0u, 0u, 1u, 3u, 0u, 0u },  /* per-controller bit 1, page 3 */
    { 106u, 107u, 0u, 0u, 6u, 3u, 0u, 0u },  /* per-controller bit 6, page 3 */
    { 108u, 109u, 0u, 0u, 8u, 3u, 0u, 0u },  /* per-controller bit 8, page 3 */
    { 110u, 111u, 1u, 0u, 0u, 3u, 0u, 0u },  /* game_Options bit 0, page 3 (needs game_ExpansionPak_704253) */
    { 120u, 121u, 1u, 0u, 4u, 6u, 0u, 0u },  /* game_Options bit 4, page 6 */
};

/* ------------------------------------------------------------------ */
/*  Language -> options-page-string-id table (0x5F2B18, raw PE bytes    */
/*  7a 00 7b 00 7c 00 7d 00 7e 00 = string ids 122..126).              */
/* ------------------------------------------------------------------ */

uint16_t title_LanguageNameIds_5F2B18[5] = { 0x7A, 0x7B, 0x7C, 0x7D, 0x7E };

/* ------------------------------------------------------------------ */
/*  Concert-hall track table (0x5F2F28) -- 61 tracks + a terminating   */
/*  row whose name is the empty string at 0x64AADC. The browser in      */
/*  title_RunBonusMenu_45B880 stops at the first name whose first byte  */
/*  is 0.                                                               */
/* ------------------------------------------------------------------ */

char title_EmptyStr_64AADC[4];

struct title_music_track title_MusicTracks_5F2F28[62] = {
    { "ROGUE TITLE",                 1 },
    { "LOGOS",                       0 },
    { "STAR WARS TITLE",             2 },
    { "THE BRIEFING ROOM",           5 },
    { "THE HANGAR",                  3 },
    { "MAY THE FORCE BE WITH YOU",   4 },
    { "TATOOINE WASTELANDS",         6 },
    { "PROBE DROIDS!",               9 },
    { "LUKE SKYWALKER",              7 },
    { "SILENCE",                    45 },
    { "TIE FIGHTER ATTACK",         47 },
    { "BARKHESH CARGO DELIVERY",    12 },
    { "WHERE IS THE SHIP?",         13 },
    { "UP AND AWAY",                14 },
    { "CRIX MADINE",                15 },
    { "SAVE THE CITY",              46 },
    { "INTO THE TRAP 1",            17 },
    { "INTO THE TRAP 2",            19 },
    { "SHADOWS OVER JADE MOON",     21 },
    { "HELP ME OUT",                48 },
    { "KASAN MOOR THEME",           91 },
    { "WALKER FACTORY",             24 },
    { "HIT & RUN",                  51 },
    { "ASSAULT RUN",                26 },
    { "BOMBER MISSION",             49 },
    { "WEDGE'S RESCUE",             28 },
    { "SUSPENSE",                   44 },
    { "CITY IN THE CLOUDS",         30 },
    { "MISSION AHEAD - SEQ",        81 },
    { "TALORAAN SKY - SEQ",         82 },
    { "STANDING BY - SEQ",          83 },
    { "UPCOMING - SEQ",             84 },
    { "SPEEDER ATTACK - SEQ",       85 },
    { "THE DARK - SEQ",             86 },
    { "TATOOINE MORNING - SEQ",     87 },
    { "THE FUTURE - SEQ",           88 },
    { "SNOWSPEEDER THEME",          31 },
    { "AIR / GROUND BATTLE",        52 },
    { "VOLCANO BATTLE",             11 },
    { "SAVE THE BACTA",             34 },
    { "IMPERIAL MARCH",             95 },
    { "THE WORLD DEVASTATOR",       76 },
    { "ROGUE THEME - REPRISE",      36 },
    { "FIGHT FOR THE GALAXY",       50 },
    { "THE TRENCH RUN",             41 },
    { "SNOW BATTLE - REMIX",        43 },
    { "BLAST IT!",                  52 },
    { "STAR WARS - JINGLE",         53 },
    { "GAME OVER - JINGLE",         54 },
    { "THE LOST LIFE - JINGLE",     55 },
    { "ALL CLEAR - JINGLE",         56 },
    { "BAD NEWS - JINGLE",          57 },
    { "PRISONER SAVED - JINGLE",    58 },
    { "ROGUE - JINGLE",             59 },
    { "A NEW THREAT 1",             89 },
    { "A NEW THREAT 2",             60 },
    { "MISSION SUCCESSFUL",         80 },
    { "BEGGAR'S CANYON RACE",       37 },
    { "SANDCRAWLER SHORTCUT",       39 },
    { "FINALE / CELEBRATION",       93 },
    { "CREDITS",                    94 },
    { title_EmptyStr_64AADC,         0 },
};

/* ------------------------------------------------------------------ */
/*  Concert-hall song -> instrument program table (0x5F3118), 94 rows   */
/*  of { songId, program }, verbatim from the binary.                   */
/* ------------------------------------------------------------------ */

uint16_t title_SongPrograms_5F3118[94][2] = {
    { 92, 31 }, { 97, 35 }, { 53, 29 }, { 48, 24 }, { 46, 23 }, { 45, 22 },
    { 44, 21 }, { 33, 15 }, { 32, 15 }, { 25, 10 }, { 24, 10 }, { 22, 9 },
    { 21, 9 }, { 14, 6 }, { 13, 6 }, { 12, 5 }, { 11, 5 }, { 7, 4 },
    { 6, 4 }, { 5, 3 }, { 4, 3 }, { 3, 3 }, { 2, 2 }, { 0, 0 },
    { 35, 16 }, { 34, 16 }, { 18, 8 }, { 17, 8 }, { 16, 7 }, { 15, 7 },
    { 55, 29 }, { 54, 29 }, { 47, 23 }, { 36, 17 }, { 29, 12 }, { 28, 12 },
    { 20, 8 }, { 19, 8 }, { 10, 4 }, { 9, 4 }, { 8, 4 }, { 76, 30 },
    { 67, 30 }, { 66, 30 }, { 64, 30 }, { 63, 30 }, { 62, 30 }, { 90, 30 },
    { 89, 30 }, { 88, 30 }, { 87, 30 }, { 86, 30 }, { 85, 30 }, { 84, 30 },
    { 83, 30 }, { 82, 30 }, { 81, 30 }, { 80, 30 }, { 79, 30 }, { 78, 30 },
    { 77, 30 }, { 75, 30 }, { 74, 30 }, { 73, 30 }, { 72, 30 }, { 71, 30 },
    { 70, 30 }, { 69, 30 }, { 68, 30 }, { 65, 30 }, { 61, 30 }, { 91, 30 },
    { 93, 32 }, { 96, 34 }, { 95, 33 }, { 94, 32 }, { 30, 13 }, { 37, 18 },
    { 39, 18 }, { 1, 1 }, { 51, 27 }, { 50, 26 }, { 52, 28 }, { 49, 25 },
    { 26, 11 }, { 27, 11 }, { 31, 14 }, { 41, 19 }, { 43, 20 }, { 56, 29 },
    { 57, 29 }, { 58, 29 }, { 59, 29 }, { 60, 29 },
};

/* Concert-hall label (0x5F4030): writable data, overwritten with the
 * selected track name by title_LoadMenuPage_45085A and the bonus menu. */
char MAY_THE_FORCE_BE_WITH_YOU_5F4030[30] = "MAY THE FORCE BE WITH YOU!!!!";

/* ------------------------------------------------------------------ */
/*  Scratch buffers + cursors                                          */
/* ------------------------------------------------------------------ */

char     title_PasscodeDigits_5F4014[9] = "12345678";
char     title_Buffer_64A9A8[32];
char     title_PageTitleBuffer_649280[96];
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
char     title_BackdropStayBright_6493E8 = 0;
uint16_t title_RebelLogoMatId_64A974     = 0;

char title_CurrentPilot_649804 = 0;
char title_MusicCursor_649854  = 0;
char title_BioDirection_64A470 = 0;

/* ------------------------------------------------------------------ */
/*  Provisional cross-module globals (no owning lib ported yet).        */
/*  These belong to the text / loadsave / game subsystems; defined      */
/*  here so the menu core links until those libs are ported, matching   */
/*  the on-disk 0xFF / -1 initial values. STUB ownership.               */
/*                                                                      */
/*  The options / volume / language block (game_Options_704240,         */
/*  loadsave_Flags_70423C, game_Speech/Sfx/MusicVolume, game_Language,  */
/*  text_LanguageId_704226) now has a real owner: game.lib's            */
/*  game_settings.c. title_internal.h still externs them; they resolve  */
/*  against game.lib at link.                                           */
/* ------------------------------------------------------------------ */

/* game_StereoEnabled_704253 (0x704253) was a DUPLICATE of game_ExpansionPak_704253
 * (game.lib game_state.c) -- two C globals aliasing one original byte. Removed;
 * title now reads the single game_ExpansionPak_704253 (extern in title_internal.h).
 */
/* game_HighestLevelUnlocked_70495F relocated to game.lib (game_loadsave.c). */

/* Front-end backdrop-fade layer pool (0x6493F0). Belongs to the game
 * front-end bring-up (later slice); seeded to the on-disk -1 sentinel. */
struct layers_pool *layerPool_6493F0 = NULL; /* STUB: game frontend */

/* ------------------------------------------------------------------ */
/*  Orchestrator-owned title globals (defined here in C2).             */
/*  On-disk image is 0xFF fill (= -1 / 0xFFFFFFFF / NaN); the          */
/*  orchestrator overwrites every one before reading it, so zero-      */
/*  init (for the menu state / floats) is behaviourally identical.     */
/*  The runtime handles seed to the on-disk -1 sentinel for fidelity.  */
/* ------------------------------------------------------------------ */

struct title_text_mesh_primary *title_TL_6493E4          = NULL;
struct hal_scene_node          *title_LogoSceneRoot_64970C = NULL;
struct layers_pool             *title_GlyphLayerPool_649708 = NULL;
void                           *title_BioGlyphLayer_6493EC = NULL;
struct backdrop                *title_LogoBackdrop_6497F8 = NULL;
struct backdrop                *title_HiliteBackdrop_64A958 = NULL;
struct backdrop                *title_NextBackground_64AAC0    = NULL;
struct backdrop                *title_BioPortrait_64A97C    = NULL;
struct backdrop                *title_Background_64A474    = NULL;
unsigned int                    title_MusicVoice_64A47C  = 0;
void                           *title_TallyScroller_64A960 = NULL;

/* layer template, 0xFF fill on disk (0x649808). */
struct layer title_LogoShadowLayer_649808 = { 0 };

/* Save-slot carousel panel array (0x64A880), 3 records of 0xFF fill.
 * name[4]/loadName[32]/_unk_42[2] are brace-init'd byte-by-byte so the
 * compiler does not try to append a null terminator (the on-disk bytes
 * are full 0xFF, no terminator). */
#define TITLE_SAVE_PANEL_FF                                                   \
    { (void *)0xFFFFFFFF, -1, -1, 0.0f, (void *)0xFFFFFFFF,                   \
      { '\xff', '\xff', '\xff', '\xff' }, 255u, 255u, 255u, '\xff',          \
      0.0f, 0.0f, 255u,                                                       \
      { '\xff','\xff','\xff','\xff','\xff','\xff','\xff','\xff',              \
        '\xff','\xff','\xff','\xff','\xff','\xff','\xff','\xff',              \
        '\xff','\xff','\xff','\xff','\xff','\xff','\xff','\xff',              \
        '\xff','\xff','\xff','\xff','\xff','\xff','\xff','\xff' },            \
      255u, { '\xff', '\xff' }, -1 }
struct title_save_panel title_SavePanels_64A880[3] = { 0 };
#undef TITLE_SAVE_PANEL_FF

float title_FadeTimer_6497FC          = 0.0f;
float title_CarouselVelocity_649800   = 0.0f;
float title_CarouselPhase_64A9C8      = 0.0f;
float title_HighScoreFadeTo_649C60    = 0.0f;
float title_HighScoreFadeCur_64A95C   = 0.0f;
float title_CarouselFadeAlpha_649C68  = 0.0f;

char title_SwapTrigger_649850         = 0;
char title_OptionSubPageGate_649C64   = 0;
char title_SelectedSavePanel_64A9CC   = 0;
char title_CarouselPageCursor_649C6C  = 0;
char title_CarouselMidGate_64A968     = 0;

/* Music-room sample-cue scratch (0x5F2B24) + cue table (0x5F2E10). */
/* 0xFFFF-terminated one-line speech list handed to queue_Create_43E9A0
 * (bytes 5b 02 ff ff at 0x5F2B24). */
uint16_t title_MusicSampleCue_5F2B24[2] = { 603u, 0xFFFFu };
int16_t  title_MusicSampleCues_5F2E10[4] = { 45, 605, 66, 155 };
char    *title_RingChars_5F2D00        = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!?&";

float title_SavePageFade_64AAC4        = 0.0f;
float title_ClearSlotFade_64AAC8       = 0.0f;
unsigned char title_RenameMenuBuilt_64AACC = 0;
unsigned char title_EraseFlowActive_64AAD0 = 0;
unsigned char title_EraseFadeSkip2_64AAD4  = 0;
unsigned char title_ClearSlotState_64AAD8  = 0;

/* ------------------------------------------------------------------ */
/*  Main-menu-owned title globals (defined here in C3 for              */
/*  title_RunBonusMenu_45B880). On-disk 0xFF / -1 sentinels; the        */
/*  function overwrites each before reading it.                        */
/* ------------------------------------------------------------------ */

char         title_MusicSelected_649858 = 0;
struct layer *title_IrisLayer_6493F4        = NULL;

/* Fly-by-craft scene node (0x64A830). The binary lays this out as ONE 76-byte
 * hal_scene_node: title_CraftAnimation_45CA82 initialises its fields (firstChild
 * +0x0C, renderList +0x10 = &title_SceneCacheRef, localTransform +0x1C = camera
 * matrix) and builds the craft mesh; title_RunMainMenu aliases &node.nextSibling
 * as the scene root each frame. The reimpl previously declared only the first two
 * fields (nextSibling +0x00, prev_scene_node +0x04) as standalone globals, so the
 * scene-graph traversal read firstChild/renderList from whatever globals the
 * linker placed after them -> garbage node -> crash. Back the full region as one
 * node; while title_CraftAnimation is stubbed it stays zeroed (empty node), so
 * the traversal safely skips it and the 2D menu (incl. the concert-hall music
 * browser) renders. */
struct hal_scene_node title_FlybyNode_64A830;

/* Fly-by-craft template table (0x5F3290) -- 18 rows x 16 B. Raw pointers +
 * floats read from the PE image (the data export blanks the pointers).
 * modelPath = full HOB path (object_LoadModel preload key); modelName =
 * registered short name (object_LookupAndAllocInstance key + the shuttle
 * strcmp); scale / yOffset drive the on-screen transform. Verified 1:1
 * against selectCraft's craft roster. */
const struct title_flyby_craft title_FlybyCraftTable_5F3290[18] = {
    { "pl_crafts/snowspeeder", "snowspeeder",  1.5f, 0.0f },
    { "pl_crafts/vwing",       "vwing",        1.2f, 0.0f },
    { "imp_stuff/wskimmer",    "waveskimmer",  0.3f, 1.5f },
    { "pl_crafts/falcon",      "falcon",       0.5f, 0.0f },
    { "reb_stuff/r_combat",    "r_combat",     0.6f, 1.0f },
    { "pl_crafts/t16",         "t16",          0.6f, 0.0f },
    { "reb_stuff/r_transp",    "reb_transport",0.5f, 1.0f },
    { "pl_crafts/awing",       "awing",        1.3f, 0.0f },
    { "imp_stuff/raptor",      "raptor",       1.2f, 0.0f },
    { "imp_stuff/tie_d",       "tie_d",        1.0f, 0.0f },
    { "pl_crafts/xwing",       "xwing",        1.0f, 0.0f },
    { "imp_stuff/assboat",     "assault_boat", 1.2f, 1.0f },
    { "imp_stuff/tieinter",    "tie_inter",    1.0f, 0.0f },
    { "imp_stuff/prbdroid",    "probe_droid",  1.2f, 0.0f },
    { "pl_crafts/ywing",       "ywing",        0.9f, 0.0f },
    { "imp_stuff/shuttle",     "imp_shuttle",  1.2f, 0.0f },
    { "gnrc_stuff/cloudcar",   "v_tcc_hi",     0.7f, 0.0f },
    { "imp_stuff/tiefighter",  "tie_fighter",  1.0f, 0.0f },
};

/* Fly-by-craft per-frame scratch (0x649790 / 0x6497A8 / 0x64A9D0). Zeroed
 * on load; title_CraftAnimation_45CA82 rebuilds them every frame. */
int                     title_LightListScratch_649790[4];
struct title_scene_view title_SceneView_6497A8;
struct hal_cache_ref    title_SceneCacheRef_64A9D0;

/* ------------------------------------------------------------------ */
/*  C4 widget-owned title globals (defined here for title_widgets.c /  */
/*  title_ring.c). Initialisers from Rogue Squadron.EXE_data.c (and    */
/*  the raw PE image where the export blanks an aggregate).            */
/* ------------------------------------------------------------------ */

/* Active slider widget (0x649278), on-disk -1 sentinel; written by
 * title_SetupSlider_456BF4 before any read. */
struct title_slider *title_Slider_649278 = NULL;

/* Cheat-gated head-portrait backdrop (0x64A87C), on-disk -1 sentinel;
 * written by title_SetupTitleLogo_44ED23. */
struct backdrop *title_HeadBackdrop_64A87C = NULL;

/* Ring light-list preset (0x5F2D08) -- one 88 B hal_light_node, the size
 * hal_BuildViewportCommands_56D110 memcpy's per HAL_CMD_LIGHT_NODE record.
 * Installed into view->lightList by title_StepRing_454F92, which also
 * rewrites worldPos + colourRGB + attenRange every frame (the on-disk
 * values below are what the loader sees before the first step). The
 * single-node chain terminates immediately: next == NULL.
 *
 * The decompiler's data export renders the head as an empty string plus a stray
 * 0x02 byte at +7 because the leading eight bytes are the next/prev
 * pointers and +0x08 is the one-byte type tag (2 == point light). Field
 * values transcribed from the PE image at 0x5F2D08. */
struct hal_light_node title_RingLight_5F2D08 = {
    NULL, NULL,                               /* next / prev  0x5F2D08 */
    HAL_LIGHT_TYPE_POINT, { 0, 0, 0 },        /* type         0x5F2D10 */
    { 0.0f, 0.0f, 0.0f },                     /* worldPos     0x5F2D14 */
    { 0.0f, 0.0f, 0.0f },                     /* worldDir     0x5F2D20 */
    1.0f, 0.94999999f, 0.89999998f,           /* colour       0x5F2D2C */
    0.0f,                                     /* attenRange   0x5F2D38 */
    0.0f,                                     /* coneAngleDeg 0x5F2D3C */
    { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
};

/* Layered-overlay model instance (0x64A96C). No code in the binary writes
 * it, so it stays NULL (past the .data raw end, zero at load). */
struct object_instance_hdr *title_OverlayModel_64A96C = NULL;

/* ------------------------------------------------------------------ */
/*  C5 screen-owned title globals (credits / tally / high-score).       */
/*  Initialisers from Rogue Squadron.EXE_data.c; runtime handles seed   */
/*  to the on-disk -1 sentinel for fidelity (overwritten before read).  */
/* ------------------------------------------------------------------ */

/* Extra UI palette entries (0x5F29D4 .. 0x5F29E0). */
struct hal_color_rgba title_Color_5F29D4 = { 79u,  217u, 38u,  255u }; /* tally green */
struct hal_color_rgba title_Color_5F29D8 = { 255u, 110u, 110u, 255u }; /* tally red */
struct hal_color_rgba title_Color_5F29DC = { 255u, 200u, 0u,   255u }; /* banner gold */
struct hal_color_rgba title_Color_5F29E0 = { 102u, 173u, 243u, 128u }; /* rank highlight */

/* Tally banner string-id table (0x5F2EC8). */
int16_t title_TallyModeTitles_5F2EC8[4] = { 220, 219, 219, 221 };

/* Credits-music EQ-param block (0x64A480), on-disk 0xFF fill; rewritten
 * by title_StartCreditsMusic_45998C before the mixer submit. */
struct title_eq_params title_CreditsEqParams_64A480 = { 0 };

/* Credits-roll completion flag (0x64984C), on-disk 0xFF. */
char title_CreditsEndFlag_64984C = 0;

/* High-scores page state (0x64AA18, 168 B). On-disk 0xFF fill (past the
 * .data raw end, zero at load); title_InitHighScoreState_455DC8 resets the
 * head and the layout pass writes the rest before any read. */
struct title_highscore_state title_HighScoreState_64AA18;

/* Tally results-banner fade layer (0x64AA14), on-disk -1. */
struct layer *title_FadeLayer_64AA14 = NULL;

/* Medal foreground shadow layer + backdrop (3D-medal display path;
 * stubbed in this slice). On-disk -1. */
struct layer   *title_MedalShadowLayer_6497A0    = NULL;
struct backdrop *title_PopupBackdrop_6497F4 = NULL;

/* 3D medal model instance handle (0x649404), on-disk -1; written by the
 * (stubbed) title_SetupTallyMedalDisplay_457A21. */
struct object_simple_instance *title_Medal_649404 = NULL;

/* Tally-stats scratch values (0x6492E0 / 0x6492E4 / 0x64985C), on-disk
 * 0xFF fill; written by title_RenderTallyStats_4586BE. 0x6492E0 is a
 * float set to 5.0 and never read back. */
float   title_TallyResetValue_6492E0 = 0.0f;
int16_t title_TallyResetWord_6492E4  = 0;
int16_t title_TallyResetWord_64985C  = 0;

/* High-scores level / rank column text (0x649C70, 2 KB). The binary
 * also names the byte before it (0x649C6F) and writes through that name
 * at index strlen(text), i.e. at text[strlen - 1]; see
 * title_RenderHighScoresScreen_455DEA. */
char title_HighScoreText_649C70[2048];

/* ------------------------------------------------------------------ */
/*  Provisional cross-module globals for C5 (no owning lib ported yet). */
/*  Belong to the loadsave / game front-end subsystems; seeded to the   */
/*  on-disk values. STUB ownership -- documented for the app-wiring      */
/*  slice that will adopt them from their real owners.                  */
/* ------------------------------------------------------------------ */

/* render_FrameCounter_704FE4 relocated to game.lib (game_state.c), which is
 * where the per-frame increment lives (game_CalcDeltaTime_43D4FB). The stub
 * here was a second storage for the same 0x704FE4 global: game.lib counted
 * frames in its copy while craftFx / world / weapons / selectCraft read this
 * one, which nothing ever incremented. craftFx picks the engine-glow mesh with
 * `counter & 1`, so with the counter frozen at 0 only one of the two meshes was
 * ever jittered and half the X-wing's exhaust plumes stayed short. */
/* loadsave_UnlockFlagsAtLevelStart_704948 relocated to game.lib (game_loadsave.c). */
/* loadsave_PilotRank_704941, loadsave_ActiveSlot_704224,
 * title_medalCounts_70494C, game_PlayerLives_704940 relocated to game.lib
 * (game_loadsave.c) -- the dev exe does not link title.lib. */
/* game_MessageBuf_647C50, game_PlayerHighScoreRank_704254 and
 * title_CampaignMedalTierReached_704965 live in game.lib (game_loadsave.c),
 * declared in game/settings.h. */

/* ------------------------------------------------------------------ */
/*  Title-screen music DSP / EQ tuning blocks (0x64A808 / 0x64A980).    */
/*  On-disk 0xFF fill; title_PrimeAudioPipeline_45C786 /                 */
/*  title_StartMenuMusic_450348 fully write the fields before submit.   */
/* ------------------------------------------------------------------ */

struct title_eq_params title_AudioPipelineEqParams_64A808 = { 0 };

struct title_eq_params title_MenuEqParams_64A980 = { 0 };

/* ------------------------------------------------------------------ */
/*  Tally-screen light-list presets (0x5F2D60 and 0x5F2E18).            */
/*                                                                      */
/*  Each preset is a two-node hal_light_node chain (88 B per node, the  */
/*  size hal_BuildViewportCommands_56D110 memcpy's per HAL_CMD_LIGHT_   */
/*  NODE record) installed wholesale into view->lightList. The decompiler      */
/*  data export renders each head as a scalar / short string because */
/*  its first four bytes are the `next` pointer:                        */
/*                                                                      */
/*    title_NoMedalLights_5F2D60 = 6237624 == 0x005F2DB8             */
/*    title_VictoryLights_5F2E18 = "p._"   == 0x005F2E70             */
/*                                                                      */
/*  0x5F2D60 + 0x58 == 0x5F2DB8 and 0x5F2E18 + 0x58 == 0x5F2E70, so     */
/*  each pointer targets the second node of its own chain -- the tables */
/*  are the two-element arrays below, not the pointer bytes. Field      */
/*  values transcribed from the PE image at those VAs.                  */
/*                                                                      */
/*  The `worldDir` / colour triples of these nodes are the same storage */
/*  the binary addresses under separate names (title_TallyLightDir_     */
/*  5F2DD0, title_NoMedalDiffuse_5F2D84, ...). The render + palette     */
/*  bodies write those members directly; title_internal.h carries the   */
/*  name -> member map.                                                 */
/* ------------------------------------------------------------------ */

struct hal_light_node title_NoMedalLights_5F2D60[2] = {
    {   /* 0x5F2D60 -- key fill light. */
        &title_NoMedalLights_5F2D60[1], NULL,
        HAL_LIGHT_TYPE_DIRECTIONAL, { 0, 0, 0 },
        { 0.0f, 0.0f, 0.0f },                 /* worldPos  0x5F2D6C */
        { 0.0f, 0.0f, 1.0f },                 /* worldDir  0x5F2D78 */
        0.25f, 0.25f, 0.25f,                  /* colour    0x5F2D84 */
        0.0f, 0.0f,
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
    },
    {   /* 0x5F2DB8 -- animated rim light. */
        NULL, &title_NoMedalLights_5F2D60[0],
        HAL_LIGHT_TYPE_DIRECTIONAL, { 0, 0, 0 },
        { 0.0f, 0.0f, 0.0f },                 /* worldPos  0x5F2DC4 */
        { -0.5f, 0.5f, 4.0f },                /* worldDir  0x5F2DD0 */
        1.0f, 1.0f, 1.0f,                     /* colour    0x5F2DDC */
        0.0f, 0.0f,
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
    }
};

struct hal_light_node title_VictoryLights_5F2E18[2] = {
    {   /* 0x5F2E18 -- key fill light. */
        &title_VictoryLights_5F2E18[1], NULL,
        HAL_LIGHT_TYPE_DIRECTIONAL, { 0, 0, 0 },
        { 0.0f, 0.0f, 0.0f },                 /* worldPos  0x5F2E24 */
        { 0.0f, 0.0f, 1.0f },                 /* worldDir  0x5F2E30 */
        0.5f, 0.5f, 0.5f,                     /* colour    0x5F2E3C */
        0.0f, 0.0f,
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
    },
    {   /* 0x5F2E70 -- animated rim light. */
        NULL, &title_VictoryLights_5F2E18[0],
        HAL_LIGHT_TYPE_DIRECTIONAL, { 0, 0, 0 },
        { 0.0f, 0.0f, 0.0f },                 /* worldPos  0x5F2E7C */
        { -0.5f, 0.5f, 4.0f },                /* worldDir  0x5F2E88 */
        2.0f, 1.5f, 1.0f,                     /* colour    0x5F2E94 */
        0.0f, 0.0f,
        { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f
    }
};

/* ------------------------------------------------------------------ */
/*  3D medal / rebel-logo display state (0x6493F8 / 0x649404 /          */
/*  0x649840 / 0x64A478). On-disk 0xFF fill (past the .data raw-data    */
/*  end, so the loader zero-fills); title_SetupTallyMedalDisplay_457A21 */
/*  and title_LoadRebelLogos_457B6F write them before any read.         */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct hal_light_node) == 0x58, "hal_light_node must be 88 bytes");

struct object_simple_instance *title_RebelLogo_6493F8[3] = { NULL, NULL, NULL };

/* Rotating title-logo model instance (0x64A5A0). No code in the binary
 * writes it, so it stays NULL (zero at load); title_BuildLogoSceneNodes_4503E5
 * reads it. */
struct object_instance_hdr    *title_LogoModel_64A5A0 = NULL;
/* Scene view of the title screens (0x64A5A8): the splash, menu, credits,
 * bonus and tally loops fill it and pass it to the hal Build* dispatchers. */
struct hal_scene_view          title_SceneContext_64A5A8;
struct hal_object             *title_MedalLayerObjects_649840[3] = { NULL, NULL, NULL };
struct object_mesh_dir_entry  *title_RebelRefFaceNode_64A478 = NULL;

/* ------------------------------------------------------------------ */
/*  Erase-confirm dialog state (0x64A964 / 0x64A970 / 0x649838).        */
/*  On-disk 0xFF / NaN; title_HandleEraseConfirm_455A08 resets them on  */
/*  the reset entry before reading.                                     */
/* ------------------------------------------------------------------ */

char  title_EraseStage_64A964  = 0;
char  title_EraseState_64A970 = 0;
float title_EraseFade_649838               = 0.0f;  /* on-disk NaN; reset to 0 on dialog entry */
