#pragma once

/**
 * @file scroller_internal.h
 * @brief Module-private state, scroller-owned structs, external-callee
 *        declarations, and decompiler pseudocode compatibility shims for the
 *        scroller.lib translation units.
 *
 * scroller.lib is the frontend mission-briefing screen: the planet backdrop,
 * the receding STAR WARS logo, the 3D text crawl (one HAL object per text
 * row, one HOB quad face per glyph), the hyperspace lift, the squadron
 * fly-in along route splines, and the 3D briefing audio (song, per-craft
 * engine sources, listener).
 *
 * scroller_briefing.c holds the frame-loop driver
 * scroller_BeginBriefing_43EC30; scroller.c holds the helpers it calls;
 * scroller_globals.c holds the module data.
 *
 * Shared engine types come from their owning libraries:
 * - hal/types.h: @c hal_color_rgba, @c hal_cache_ref.
 * - hal/view.h: @c hal_scene_view.
 * - object/object_types.h: @c hal_object, @c hob_object, @c hob_node,
 *   @c hob_face_header, @c object_instance_hdr, @c object_part,
 *   @c object_simple_instance, @c hal_scene_view.
 * - shadows/shadows_types.h: @c hal_scene_node.
 * - view/view.h: @c math_spline.
 * - l3d/l3d.h: @c l3d_LevelData, @c l3d_object, @c l3d_routeBox.
 * - snd/snd_3d.h: @c snd_3dSource, @c snd_Listener.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include <assert.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/misc.h"              /* math_SmoothStep_43D9C4 */
#include "hal/types.h"              /* hal_color_rgba, hal_cache_ref */
#include "hal/view.h"               /* hal_scene_view */
#include "hal/command.h"            /* hal_ClearCacheRef_56E960, hal_BuildViewportCommands_56D110, hal_FlushPass_56E330, hal_EndCommandList_56E780 */
#include "object/object.h"          /* object_* API + object_simple_instance / hal_object layouts */
#include "shadows/shadows_types.h"  /* hal_scene_node */
#include "view/view.h"              /* math_spline */
#include "l3d/l3d.h"                /* l3d_LevelData, l3d_object, l3d_routeBox, l3d_* lookups */
#include "snd/snd_3d.h"             /* snd_3dSource, snd_Listener, 3D source / listener API */
#include "snd/snd_songpage.h"       /* snd_StartSongPageLocked_597258, snd_PageSetVolumeLocked_594EE1, snd_KeyOnPageLocked_58EE59 */
#include "snd/snd.h"                /* snd_StopAll_592E45, snd_PollMixer_593788, snd_SendCommand_5933DA, snd_Cleanup_593B8D, snd_LecShareTick_593BAB */

#include "scroller/scroller.h"
#include "craftFx/craftFx.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief MSVC CRT assertion handler (original: __assert 0x59DCF0).
 *
 * Reports the failed expression with file and line and returns when the
 * report is dismissed with Ignore, so execution continues past the check.
 * Resolved from the CRT at link time; never compiled out by NDEBUG.
 */
void __cdecl _assert(const char *expr, const char *file, unsigned line);

/* game_player_craft_kind (game_PlayerCraftKind_704221). */
#define CRAFT_XWING        0
#define CRAFT_YWING        1
#define CRAFT_AWING        2
#define CRAFT_VWING        3
#define CRAFT_SNOWSPEEDER  4
#define CRAFT_FALCON       5
#define CRAFT_TIE          6
#define CRAFT_T16          7
#define CRAFT_KOELSCH      8

/* ================================================================== */
/*  Opaque engine records (pointer-passed only)                        */
/* ================================================================== */

/** @brief Craft-fx driver state. Original: craftFx_state. */
struct craftFx_state;
/** @brief Layer pool. Original: layers_pool. */
struct layers_pool;
/** @brief Layer record. Original: layer. */
struct layer;
/** @brief Backdrop record. Original: backdrop. */
struct backdrop;

/* ================================================================== */
/*  scroller-owned structs                                             */
/* ================================================================== */

/**
 * @brief STAR WARS logo scene object (0x30 B). Original: scroller_obj.
 *
 * The instance's scene node is @c Inst->part0 (instance + 0x0C, sibling
 * links at +0x0C / +0x10, matrix at +0x28).
 */
struct scroller_obj
{
    const char                    *hobPath;    /* +0x00 "+starwars" / "-starwars_logo"; +1 skips the marker */
    struct object_simple_instance *Inst;       /* +0x04 */
    struct l3d_object             *placement;  /* +0x08 level placement record (spawnPosition / spawnEulerXYZ / scaleXYZ) */
    math_vec3                      translate;  /* +0x0C */
    math_vec3                      rotation;   /* +0x18 degrees */
    math_vec3                      scale;      /* +0x24 */
};
_Static_assert(sizeof(struct scroller_obj) == 0x30, "scroller_obj must be 0x30 bytes");
_Static_assert(offsetof(struct scroller_obj, Inst) == 0x04, "scroller_obj.Inst at +0x04");
_Static_assert(offsetof(struct scroller_obj, placement) == 0x08, "scroller_obj.placement at +0x08");
_Static_assert(offsetof(struct scroller_obj, translate) == 0x0C, "scroller_obj.translate at +0x0C");
_Static_assert(offsetof(struct scroller_obj, scale) == 0x24, "scroller_obj.scale at +0x24");

/** @brief Fly-by craft of the briefing squadron (0x90 B). Original: scroller_flyObj. */
struct scroller_flyObj
{
    struct object_simple_instance *Inst;         /* +0x00 */
    float                          alpha;        /* +0x04 spline parameter; starts at i * -0.05 */
    struct snd_3dSource            snd3dSource;  /* +0x08 engine sound source */
    uint8_t                        volume;       /* +0x4C base volume (0..127) */
    char                           pad4D[3];     /* +0x4D */
    math_vec3                      posCurrent;   /* +0x50 */
    math_vec3                      eulerAngles;  /* +0x5C spline-follow Euler angles (degrees) */
    math_vec3                      posPrevious;  /* +0x68 */
    struct math_spline             routeSpline;  /* +0x74 written by l3d_QueryBoxDimensions_4CBB36 */
    math_vec3                      routeOrigin;  /* +0x80 route box origin */
    struct craftFx_state          *craftFx;      /* +0x8C */
};
_Static_assert(sizeof(struct scroller_flyObj) == 0x90, "scroller_flyObj must be 0x90 bytes");
_Static_assert(offsetof(struct scroller_flyObj, snd3dSource) == 0x08, "scroller_flyObj.snd3dSource at +0x08");
_Static_assert(offsetof(struct scroller_flyObj, volume) == 0x4C, "scroller_flyObj.volume at +0x4C");
_Static_assert(offsetof(struct scroller_flyObj, eulerAngles) == 0x5C, "scroller_flyObj.eulerAngles at +0x5C");
_Static_assert(offsetof(struct scroller_flyObj, routeSpline) == 0x74, "scroller_flyObj.routeSpline at +0x74");
_Static_assert(offsetof(struct scroller_flyObj, routeOrigin) == 0x80, "scroller_flyObj.routeOrigin at +0x80");
_Static_assert(offsetof(struct scroller_flyObj, craftFx) == 0x8C, "scroller_flyObj.craftFx at +0x8C");

/**
 * @brief One glyph of the text crawl (0x38 B). Original: scroller_letter.
 *
 * Bytes +0x00..+0x0F have the shape of a hob_face_chain_node (next / prev /
 * faceData / faceCount) and are chained on the row's
 * hal_object.meshGroupList; +0x10..+0x37 is one 40-byte HOB face record
 * (header, four vertex indices, four UV pairs, colour).
 */
struct scroller_letter
{
    struct scroller_letter *next;       /* +0x00 */
    struct scroller_letter *prev;       /* +0x04 */
    struct hob_face_header *faceData;   /* +0x08 = &face */
    int                     faceCount;  /* +0x0C = 1 */
    struct hob_face_header  face;       /* +0x10 flags 0x8E, layoutWord 0x0A0C9005, materialIdx at +0x1A */
    int16_t                 vertIdx[4]; /* +0x1C */
    int16_t                 uv[4][2];   /* +0x24 4096 = 1.0 */
    struct hal_color_rgba   color;      /* +0x34 */
};
_Static_assert(sizeof(struct scroller_letter) == 0x38, "scroller_letter must be 0x38 bytes");
_Static_assert(offsetof(struct scroller_letter, face) == 0x10, "scroller_letter.face at +0x10");
_Static_assert(offsetof(struct scroller_letter, vertIdx) == 0x1C, "scroller_letter.vertIdx at +0x1C");
_Static_assert(offsetof(struct scroller_letter, uv) == 0x24, "scroller_letter.uv at +0x24");
_Static_assert(offsetof(struct scroller_letter, color) == 0x34, "scroller_letter.color at +0x34");

/**
 * @brief One row of the text crawl (0x48 B). Original: scroller_trow.
 *
 * @c base is the HAL object the row is drawn as: chained on the text
 * node's renderList through base.next / base.prev, flags
 * 0x60009, vertexCount = 4 per glyph, meshGroupList = the letter chain,
 * vertexBuffer = @c Verts.
 */
struct scroller_trow
{
    struct hal_object base;   /* +0x00 (0x44 B) */
    math_vec3        *Verts;  /* +0x44 */
};
_Static_assert(sizeof(struct scroller_trow) == 0x48, "scroller_trow must be 0x48 bytes");
_Static_assert(offsetof(struct scroller_trow, Verts) == 0x44, "scroller_trow.Verts at +0x44");

/** @brief Briefing-song audio config block (44 B; only .pageHandle is read elsewhere). Original: scroller_audioConfig. */
struct scroller_audioConfig
{
    int16_t  cfg00_word;
    int16_t  cfg02_word;
    char     pad04[14];
    uint8_t  cfg12_byte;
    char     pad13[7];
    uint8_t  cfg1A_byte;
    uint8_t  cfg1B_byte;
    uint8_t  cfg1C_byte;
    char     pad1D;
    int16_t  cfg1E_word;
    int16_t  cfg20_word;
    int16_t  cfg22_word;
    int16_t  cfg24_word;
    char     pad26[2];
    unsigned int pageHandle;
};
_Static_assert(sizeof(struct scroller_audioConfig) == 44, "scroller_audioConfig must be 44 bytes");

/* ================================================================== */
/*  scroller-owned data globals (scroller_globals.c)                   */
/* ================================================================== */

extern uint8_t   scroller_briefingTextKeys_5F1498[4];
extern uint8_t   scroller_crawlFlyCount_5F149C[4];
extern char     *scroller_ActiveCraftAssets_5F14A0[4][4];
extern char     *scroller_RegisteredCraftPaths_5F14E0[4][4];
extern struct hal_color_rgba scroller_starWarsLogoColor_5F1520;
extern float     scroller_flyLodDepths_5F1528[3];

extern struct layers_pool     *scroller_backdropFadePool_647D20;
extern struct layers_pool     *scroller_layersPool_647D24;
extern math_matrix4x3          scroller_cameraMatrix_647D28;
extern struct scroller_obj     scroller_objs_647D58[2];
extern math_vec3               scroller_prevListenerPos_647DB8;
extern struct scroller_flyObj  scroller_flyObjs_647DC8[4];
extern struct scroller_audioConfig scroller_audioConfig_648008;
extern struct l3d_LevelData    *scroller_level_648034;
extern struct scroller_letter  *scroller_lettersTable_648038;
extern struct snd_Listener      scroller_sndListener_648040;
extern struct hal_scene_view    scroller_camera_6480C8;
extern float                    scroller_audioFadeIn_648124;

/* scroller-owned string / rodata constants (scroller_globals.c). */
extern char SCROLLER_C_5F15F8[];
extern char PLANET_5F162C[];
extern const char FRONTEND_STARWARS_STARWARS_PATH_5F1634[];
extern const char FRONTEND_REF_TM_PATH_5F1650[];
extern const char FRONTEND_STARWARS_PATH_5F1660[];
extern char SCROLLER_C_5F1674[];
extern char SCROLLER_LEVEL_NEQ_NULL_5F16A8[];
extern char SCROLLER_C_5F16C0[];
extern char LETTERS_5F16F4[];
extern char SCROLLER_C_5F16FC[];
extern char TROW_5F1730[];
extern char SCROLLER_C_5F1738[];
extern char TROW_VERTS_5F176C[];
extern char SCROLLER_C_5F1778[];
extern char VERT_INDEX_LT_SCROLLER_NUM_TEMP_VERTS_5F17AC[];
extern const char STAR_WARS_5F17D4[];
extern const char STARWARS_LOGO_5F17E0[];
extern char SCROLLER_C_5F17F0[];
extern char I_EQ_SCROLLER_MAX_OBJ_5F1824[];
extern char SCROLLER_C_5F183C[];
extern char SCROLLER_OBJS_I_INST_NEQ_NULL_5F1870[];
extern char SCROLLER_C_5F1890[];
extern char G_NEQ_NULL_5F18C4[];
extern char SCROLLER_C_5F18D0[];
extern char FLY_OBJS_I_CRAFTFX_5F1904[];
extern char SCROLLER_C_5F1924[];
extern char SP_5F1958[];
extern const char PL_CRAFTS_XWING_PATH_5F195C[];
extern const char XWING_5F196C[];
extern const char PL_CRAFTS_YWING_PATH_5F1974[];
extern const char YWING_5F1984[];
extern const char PL_CRAFTS_AWING_PATH_5F198C[];
extern const char AWING_5F199C[];
extern const char PL_CRAFTS_VWING_PATH_5F19A4[];
extern const char VWING_5F19B4[];
extern const char PL_CRAFTS_SNOWSPEEDER_PATH_5F19BC[];
extern const char SNOWSPEEDER_5F19D4[];
extern const char PL_CRAFTS_FALCON_PATH_5F19E0[];
extern const char FALCON_5F19F4[];
extern const char IMP_STUFF_TIEINTER_PATH_5F19FC[];
extern const char TIE_INTER_5F1A10[];
extern const char PL_CRAFTS_T16_PATH_5F1A1C[];
extern const char T16_5F1A2C[];
extern const char KOELSCH_5F1A30[];
extern const char KOELSCH_5F1A38[];

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere; final EXE link)       */
/* ================================================================== */

/* game_LevelState_704220 and the game_PlayerCraftKind_704221 alias (+0x01):
 * the frontend writes the selected craft through the struct
 * (game_RunFrontend_43C230, e.g. 0x43C5B0 `mov byte ptr ds:704221h, 7`) and
 * scroller_RegisterCraftAsset_4411CF reads the same byte by name
 * (0x4411D8 `mov al, ds:704221h`). One byte, one storage. */
#include "game/level_state.h"

/* Resource-thread worker index. Defined `int` in title_globals.c, and declared
 * `int` by the other thirteen consumers; this header had it as `void *`. */
extern int     game_ThreadIndex_704FF0;

/* ================================================================== */
/*  Cross-module callees (resolved at final EXE link)                 */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);

/* hal (state / scene / surface entry points; command-list entry points
 * come from hal/command.h) */
uint8_t __fastcall hal_SetDitherMode_56E9C0(uint8_t mode);
uint8_t __fastcall hal_SetFogColor_56EA30(char r, char g, uint8_t b);
uint8_t __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled);
char    __fastcall hal_UncacheObject_56E970(struct hal_object *object);
char  hal_BeginFrame_56A210(void);
void  hal_WaitForIdle_56E7C0(void);
char  hal_PresentFrame_56E7E0(void);
char  __fastcall hal_SetFog_56E9E0(char r, char g, int b, float fogStart, float fogDensity);
char  __fastcall hal_SetClearEnabled_56EA90(uint8_t enabled);

/* layers */
struct layers_pool *__cdecl layers_CreatePool_43A5B0(uint16_t capacity);
void  __cdecl layers_Insert_43A665(struct layers_pool *pool, struct layer *lyr, uint8_t priority);
void  __cdecl layers_SetVisible_43A922(struct layers_pool *pool, struct layer *lyr, char visible);
struct layer *__cdecl layers_BuildRenderList_43AA6F(struct layers_pool *pool);

/* fonts */
void __cdecl fonts_LoadDefinition_432E5A(struct layers_pool *layersPool,
                                         uint16_t fontId,
                                         uint16_t numLayers,
                                         uint16_t poolSize);
void __cdecl fonts_ResetDefinition_433C1B(uint16_t fontId);
uint16_t __cdecl fonts_GetSolidMatId_435F43(uint16_t fontId, uint8_t letter);
uint16_t __cdecl fonts_GetAlphaMatId_435FE9(uint16_t fontId, uint8_t letter);
int16_t  __cdecl fonts_GetCharWidth_4360DC(uint16_t fontId, uint8_t letter);

/* text */
char *__cdecl text_GetString_48CD2A(int stringId);

/* selectCraft (HOB-key extraction helper) */
char *__cdecl selectCraft_ExtractModelKey_441360(const char *path);

/* mathUtility (spline samplers) */
#include "mathUtility/mathUtility.h"

/* audio */
int   __cdecl audio_SetInstrument_45D488(uint16_t program);
int   __cdecl audio_LoadSong_45D4B4(int threadId, int songId);
void *__cdecl audio_GetSongData_45D6C0(int songId);

/* snd: mixer / command entry points from snd/snd.h, 3D sources and the
 * listener from snd/snd_3d.h, song pages from snd/snd_songpage.h. */

/* backdrop */
struct backdrop *__cdecl backdrop_LoadFromJPEG_427070(char *filename, int16_t format,
                                                      int16_t tileWidth, int16_t tileHeight,
                                                      int flags, int threadIndex);
char  __cdecl backdrop_FreeId_42838D(void);
struct layer *__cdecl backdrop_GetLayer_42839E(struct backdrop *b);
void  __cdecl backdrop_SetPosition_4283A9(struct backdrop *b, int16_t left, int16_t top);
void  __cdecl backdrop_Init_428856(struct layers_pool *pool, struct hal_scene_view *view,
                                   float frameRate);
char  __cdecl backdrop_IsActive_42895A(void);
char  __cdecl backdrop_FadeIn_42896B(struct layers_pool *pool, struct hal_scene_view *view,
                                     float deltaTime);
void  __cdecl backdrop_Shutdown_4289F1(struct layers_pool *pool);

/* texAnim */
void  __cdecl texAnim_AllocTable_48C380(int count);

/* game / input / glide */
float game_CalcDeltaTime_43D4FB(void);
void  game_PollFrontendInput_43E424(void);
bool  __cdecl game_HasSeenCutscene_43BC6F(uint8_t cutsceneId);
void  __cdecl game_MarkCutsceneSeen_43BCAA(uint8_t cutsceneId);
void  game_PollScreenshotKey_475037(void);
_Bool input_PollAll_586180(void);
int   __cdecl input_GetButtonsPressed_43E4BE(uint8_t controllerIndex);
char  glide_sub_573D40(void);

#ifdef __cplusplus
}
#endif
