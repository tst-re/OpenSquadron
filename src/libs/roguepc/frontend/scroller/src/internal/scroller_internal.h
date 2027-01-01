#pragma once

/**
 * @file scroller_internal.h
 * @brief Types and data of the screen before a mission, and what it takes from the rest of the game.
 *
 * scroller_briefing.c runs the screen, scroller.c has its parts, scroller_globals.c its data.
 *
 * Original source file: scroller.c (D:\Scoundrel\Code\RoguePC\src\frontend\).
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include "math/types.h"
#include "math/matrix.h"
#include "math/misc.h" /* math_SmoothStep_43D9C4 */
#include "hal/types.h" /* hal_color_rgba, hal_cache_ref */
#include "hal/view.h"  /* hal_scene_view */
#include "hal/command.h" /* hal_ClearCacheRef_56E960, hal_BuildViewportCommands_56D110, hal_FlushPass_56E330, hal_EndCommandList_56E780 */
#include "object/object.h"         /* object_* API + object_simple_instance / hal_object layouts */
#include "shadows/shadows_types.h" /* hal_scene_node */
#include "view/view.h"             /* math_spline */
#include "l3d/l3d.h"               /* l3d_LevelData, l3d_object, l3d_routeBox, l3d_* lookups */
#include "snd/snd_3d.h"            /* snd_3dSource, snd_Listener, 3D source / listener API */
#include "snd/snd_songpage.h" /* snd_StartSongPageLocked_597258, snd_PageSetVolumeLocked_594EE1, snd_KeyOnPageLocked_58EE59 */
#include "snd/snd.h" /* snd_StopAll_592E45, snd_PollMixer_593788, snd_SendCommand_5933DA, snd_Cleanup_593B8D, snd_LecShareTick_593BAB */

#include "scroller/scroller.h"
#include "craftFx/craftFx.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Assertion handler of the C runtime. Declared here because assert.h leaves it out of a Release build. */
void __cdecl _assert(const char *expr, const char *file, unsigned line);

/**
 * @brief Reports a failed assertion with its text and place. The game goes on when the report is dismissed with
 *        Ignore. SCROLLER_FILE is the name of the source file, which defines it.
 */
#define SCROLLER_ASSERT(condition)                        \
    do                                                    \
    {                                                     \
        if (!(condition))                                 \
        {                                                 \
            _assert(#condition, SCROLLER_FILE, __LINE__); \
        }                                                 \
    } while (0)

#define SCROLLER_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

/* hal_object.flags bits of the objects of this screen. */
#define SCROLLER_HAL_OBJECT_FLAG_FLOAT_VERTICES 0x1u /* vertices are floats */
#define SCROLLER_HAL_OBJECT_FLAG_CACHE_COMMANDS 0x8u /* build and reuse cached draw lists */
#define SCROLLER_HAL_OBJECT_FLAG_NO_Z_WRITE 0x20000u /* leave the depth buffer as it is */
#define SCROLLER_HAL_OBJECT_FLAG_NO_Z_TEST 0x40000u  /* draw over what is there */

/** @brief The logo and the stars are behind everything else. */
#define SCROLLER_LOGO_OBJECT_FLAGS (SCROLLER_HAL_OBJECT_FLAG_NO_Z_WRITE | SCROLLER_HAL_OBJECT_FLAG_NO_Z_TEST)

/** @brief A row of the text. */
#define SCROLLER_ROW_OBJECT_FLAGS \
    (SCROLLER_LOGO_OBJECT_FLAGS | SCROLLER_HAL_OBJECT_FLAG_FLOAT_VERTICES | SCROLLER_HAL_OBJECT_FLAG_CACHE_COMMANDS)

/** @brief Objects in scroller_objs_647D58. */
#define SCROLLER_OBJECT_STARS 0
#define SCROLLER_OBJECT_LOGO 1
#define SCROLLER_OBJECT_COUNT 2

/** @brief Most craft of a squadron, and how far they fly behind each other as a part of the route. */
#define SCROLLER_MAX_CRAFT 4
#define SCROLLER_FLY_DISTANCE 0.05f

/* game_player_craft_kind (game_PlayerCraftKind_704221). */
#define CRAFT_XWING 0
#define CRAFT_YWING 1
#define CRAFT_AWING 2
#define CRAFT_VWING 3
#define CRAFT_SNOWSPEEDER 4
#define CRAFT_FALCON 5
#define CRAFT_TIE 6
#define CRAFT_T16 7
#define CRAFT_KOELSCH 8

/* ================================================================== */
/*  Types of other modules, used only by pointer                       */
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
/*  Structs                                                            */
/* ================================================================== */

/**
 * @brief The logo or the stars behind it. Original: scroller_obj.
 */
struct scroller_obj
{
    const char *hobPath;                 /* +0x00 model name with a mark in front */
    struct object_simple_instance *Inst; /* +0x04 */
    struct l3d_object *placement;        /* +0x08 level placement record (spawnPosition / spawnEulerXYZ / scaleXYZ) */
    math_vec3 translate;                 /* +0x0C */
    math_vec3 rotation;                  /* +0x18 degrees */
    math_vec3 scale;                     /* +0x24 */
};

_Static_assert(sizeof(struct scroller_obj) == 0x30, "scroller_obj must be 0x30 bytes");
_Static_assert(offsetof(struct scroller_obj, Inst) == 0x04, "scroller_obj.Inst at +0x04");
_Static_assert(offsetof(struct scroller_obj, placement) == 0x08, "scroller_obj.placement at +0x08");
_Static_assert(offsetof(struct scroller_obj, translate) == 0x0C, "scroller_obj.translate at +0x0C");
_Static_assert(offsetof(struct scroller_obj, scale) == 0x24, "scroller_obj.scale at +0x24");

/** @brief A craft of the squadron. Original: scroller_flyObj. */
struct scroller_flyObj
{
    struct object_simple_instance *Inst; /* +0x00 */
    float alpha;                         /* +0x04 part of the route that is done; below 0 before the start */
    struct snd_3dSource snd3dSource;     /* +0x08 engine sound source */
    uint8_t volume;                      /* +0x4C base volume (0..127) */
    char pad4D[3];                       /* +0x4D */
    math_vec3 posCurrent;                /* +0x50 */
    math_vec3 eulerAngles;               /* +0x5C spline-follow Euler angles (degrees) */
    math_vec3 posPrevious;               /* +0x68 */
    struct math_spline routeSpline;      /* +0x74 written by l3d_QueryBoxDimensions_4CBB36 */
    math_vec3 routeOrigin;               /* +0x80 route box origin */
    struct craftFx_state *craftFx;       /* +0x8C */
};

_Static_assert(sizeof(struct scroller_flyObj) == 0x90, "scroller_flyObj must be 0x90 bytes");
_Static_assert(offsetof(struct scroller_flyObj, snd3dSource) == 0x08, "scroller_flyObj.snd3dSource at +0x08");
_Static_assert(offsetof(struct scroller_flyObj, volume) == 0x4C, "scroller_flyObj.volume at +0x4C");
_Static_assert(offsetof(struct scroller_flyObj, eulerAngles) == 0x5C, "scroller_flyObj.eulerAngles at +0x5C");
_Static_assert(offsetof(struct scroller_flyObj, routeSpline) == 0x74, "scroller_flyObj.routeSpline at +0x74");
_Static_assert(offsetof(struct scroller_flyObj, routeOrigin) == 0x80, "scroller_flyObj.routeOrigin at +0x80");
_Static_assert(offsetof(struct scroller_flyObj, craftFx) == 0x8C, "scroller_flyObj.craftFx at +0x8C");

/**
 * @brief A letter of the text crawl. Original: scroller_letter.
 *
 * The first four fields are a hob_face_chain_node, in the list hal_object.meshGroupList of the row. The others are one
 * face as in a HOB file.
 */
struct scroller_letter
{
    struct scroller_letter *next;     /* +0x00 */
    struct scroller_letter *prev;     /* +0x04 */
    struct hob_face_header *faceData; /* +0x08 = &face */
    int faceCount;                    /* +0x0C = 1 */
    struct hob_face_header face;      /* +0x10 */
    int16_t vertIdx[4];               /* +0x1C */
    int16_t uv[4][2];                 /* +0x24 4096 is the whole texture */
    struct hal_color_rgba color;      /* +0x34 */
};

_Static_assert(sizeof(struct scroller_letter) == 0x38, "scroller_letter must be 0x38 bytes");
_Static_assert(offsetof(struct scroller_letter, face) == 0x10, "scroller_letter.face at +0x10");
_Static_assert(offsetof(struct scroller_letter, vertIdx) == 0x1C, "scroller_letter.vertIdx at +0x1C");
_Static_assert(offsetof(struct scroller_letter, uv) == 0x24, "scroller_letter.uv at +0x24");
_Static_assert(offsetof(struct scroller_letter, color) == 0x34, "scroller_letter.color at +0x34");

/**
 * @brief A row of the text crawl: an object of the renderer with its letters and their vertices. Original: scroller_trow.
 */
struct scroller_trow
{
    struct hal_object base; /* +0x00 (0x44 B) */
    math_vec3 *Verts;       /* +0x44 */
};

_Static_assert(sizeof(struct scroller_trow) == 0x48, "scroller_trow must be 0x48 bytes");
_Static_assert(offsetof(struct scroller_trow, Verts) == 0x44, "scroller_trow.Verts at +0x44");

/**
 * @brief Settings of the song. Original: scroller_audioConfig.
 *
 * snd_Cleanup_593B8D, which gets them, does nothing with them. Only pageHandle is used.
 */
struct scroller_audioConfig
{
    int16_t unk_00;
    int16_t unk_02;
    char pad04[14];
    uint8_t unk_12;
    char pad13[7];
    uint8_t unk_1A;
    uint8_t unk_1B;
    uint8_t unk_1C;
    char pad1D;
    int16_t unk_1E;
    int16_t unk_20;
    int16_t unk_22;
    int16_t unk_24;
    char pad26[2];
    unsigned int pageHandle;
};

_Static_assert(sizeof(struct scroller_audioConfig) == 44, "scroller_audioConfig must be 44 bytes");

/* ================================================================== */
/*  Data (scroller_globals.c)                                          */
/* ================================================================== */

extern uint8_t scroller_briefingTextKeys_5F1498[4];
extern uint8_t scroller_crawlFlyCount_5F149C[4];
extern char *scroller_ActiveCraftAssets_5F14A0[4][4];
extern char *scroller_RegisteredCraftPaths_5F14E0[4][4];
extern struct hal_color_rgba scroller_starWarsLogoColor_5F1520;
extern float scroller_flyLodDepths_5F1528[3];

extern struct layers_pool *scroller_backdropFadePool_647D20;
extern struct layers_pool *scroller_layersPool_647D24;
extern math_matrix4x3 scroller_cameraMatrix_647D28;
extern struct scroller_obj scroller_objs_647D58[SCROLLER_OBJECT_COUNT];
extern math_vec3 scroller_prevListenerPos_647DB8;
extern struct scroller_flyObj scroller_flyObjs_647DC8[SCROLLER_MAX_CRAFT];
extern struct scroller_audioConfig scroller_audioConfig_648008;
extern struct l3d_LevelData *scroller_level_648034;
extern struct scroller_letter *scroller_lettersTable_648038;
extern struct snd_Listener scroller_sndListener_648040;
extern struct hal_scene_view scroller_camera_6480C8;
extern float scroller_audioFadeIn_648124;

/* ================================================================== */
/*  Data of other modules                                             */
/* ================================================================== */

#include "game/level_state.h" /* game_PlayerCraftKind_704221 */

/* Index of the thread that loads files. */
extern int game_ThreadIndex_704FF0;

/* ================================================================== */
/*  Functions of other modules                                        */
/* ================================================================== */

/* gsys */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void __stdcall gsys_free_584960(void *ptr);

/* hal (state / scene / surface entry points; command-list entry points
 * come from hal/command.h) */
uint8_t __fastcall hal_SetDitherMode_56E9C0(uint8_t mode);
uint8_t __fastcall hal_SetFogColor_56EA30(char r, char g, uint8_t b);
uint8_t __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled);
char __fastcall hal_UncacheObject_56E970(struct hal_object *object);
char hal_BeginFrame_56A210(void);
void hal_WaitForIdle_56E7C0(void);
char hal_PresentFrame_56E7E0(void);
char __fastcall hal_SetFog_56E9E0(char r, char g, int b, float fogStart, float fogDensity);
char __fastcall hal_SetClearEnabled_56EA90(uint8_t enabled);

/* layers */
struct layers_pool *__cdecl layers_CreatePool_43A5B0(uint16_t capacity);
void __cdecl layers_Insert_43A665(struct layers_pool *pool, struct layer *lyr, uint8_t priority);
void __cdecl layers_SetVisible_43A922(struct layers_pool *pool, struct layer *lyr, char visible);
struct layer *__cdecl layers_BuildRenderList_43AA6F(struct layers_pool *pool);

/* fonts */
void __cdecl fonts_LoadDefinition_432E5A(struct layers_pool *layersPool, uint16_t fontId, uint16_t numLayers,
                                         uint16_t poolSize);
void __cdecl fonts_ResetDefinition_433C1B(uint16_t fontId);
uint16_t __cdecl fonts_GetSolidMatId_435F43(uint16_t fontId, uint8_t letter);
uint16_t __cdecl fonts_GetAlphaMatId_435FE9(uint16_t fontId, uint8_t letter);
int16_t __cdecl fonts_GetCharWidth_4360DC(uint16_t fontId, uint8_t letter);

/* text */
char *__cdecl text_GetString_48CD2A(int stringId);

/* selectCraft (HOB-key extraction helper) */
char *__cdecl selectCraft_ExtractModelKey_441360(const char *path);

/* mathUtility (spline samplers) */
#include "mathUtility/mathUtility.h"

/* audio */
#include "audio/audio.h"

/* snd: mixer / command entry points from snd/snd.h, 3D sources and the
 * listener from snd/snd_3d.h, song pages from snd/snd_songpage.h. */

/* backdrop */
struct backdrop *__cdecl backdrop_LoadFromJPEG_427070(char *filename, int16_t format, int16_t tileWidth,
                                                      int16_t tileHeight, int flags, int threadIndex);
char __cdecl backdrop_FreeId_42838D(void);
struct layer *__cdecl backdrop_GetLayer_42839E(struct backdrop *b);
void __cdecl backdrop_SetPosition_4283A9(struct backdrop *b, int16_t left, int16_t top);
void __cdecl backdrop_Init_428856(struct layers_pool *pool, struct hal_scene_view *view, float frameRate);
char __cdecl backdrop_IsActive_42895A(void);
char __cdecl backdrop_FadeIn_42896B(struct layers_pool *pool, struct hal_scene_view *view, float deltaTime);
void __cdecl backdrop_Shutdown_4289F1(struct layers_pool *pool);

/* texAnim */
void __cdecl texAnim_AllocTable_48C380(int count);

/* game / input / glide */
float game_CalcDeltaTime_43D4FB(void);
void game_PollFrontendInput_43E424(void);
void __cdecl game_MarkCutsceneSeen_43BCAA(uint8_t cutsceneId);
void game_PollScreenshotKey_475037(void);
_Bool input_PollAll_586180(void);
int __cdecl input_GetButtonsPressed_43E4BE(uint8_t controllerIndex);
char glide_sub_573D40(void);

#ifdef __cplusplus
}
#endif
