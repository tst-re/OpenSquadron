#pragma once
/**
 * @file score_internal.h
 * @brief Internal cross-module extern surface for the score / HUD module.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 *
 * Score sits high in the engine stack and reaches into radar, cockpit,
 * object, viewport/camera, craft, mission, world, fonts, text, speech,
 * snd, game and controller/input state. The owning libraries for most of
 * these callees are not yet ported, so their symbols are declared here and
 * provided (as fail-fast / no-op stubs) by score_pending_externs.c. When a
 * sibling lib later lands one of these symbols, the stub is removed and the
 * real definition is linked instead.
 */

#include <stdint.h>
#include <stddef.h>
#include <windows.h>

#include "score/score.h"

/* math_matrix4x3 / math_vec3 / math_pose */
#include "math/types.h"
/* object_simple_instance / object_mesh_dir_entry */
#include "object/object_types.h"
/* hal_light_node (score_LogoLightList_5FA4C0) */
#include "hal/lighting.h"
/* controller_IsEventActive / DeviceSmoothedAxes / DeviceActiveState */
#include "controller/controller.h"
#include "craft/craft.h"
#include "craftFx/craftFx.h"
#include "cockpit/cockpit.h"
/* enum craft_secondary_weapon_type / weapons2_GetSecondaryWeaponAmmo_4243FA */
#include "weapons2/weapons2.h"

#include <assert.h>
#include "game/settings.h"   /* game_Volumes_704250 */
#include "gsys/log.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  decompiler pseudocode compatibility shims                            */
/*                                                                     */
/*  The bodies are transcribed 1:1 from the decompiler output, which   */
/*  uses these decompiler type aliases and byte/word-extraction macros. They  */
/*  are provided here so the port stays line-for-line faithful.        */
/* ------------------------------------------------------------------ */

typedef uint32_t _DWORD;
typedef uint16_t _WORD;
typedef uint8_t  _BYTE;

/* windows.h defines LOBYTE/HIBYTE/LOWORD/HIWORD as value-casts; the
   decomp uses them as assignable byte/word lvalues, so override. */
#undef LOBYTE
#undef BYTE1
#undef HIBYTE
#undef BYTE4
#undef LOWORD
#undef HIWORD
#define LOBYTE(x)  (*((uint8_t  *)&(x)))
#define BYTE1(x)   (*((uint8_t  *)&(x) + 1))
#define HIBYTE(x)  (*((uint8_t  *)&(x) + 3))
#define BYTE4(x)   (*((uint8_t  *)&(x) + 4))
#define LOWORD(x)  (*((uint16_t *)&(x)))
#define HIWORD(x)  (*((uint16_t *)&(x) + 1))

/** Faithful stand-in for the binary's @c _assert(msg,file,line). */
#ifndef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))
#endif

/* ------------------------------------------------------------------ */
/*  Offset-faithful minimal views of camera / craft state              */
/*                                                                     */
/*  Score reads only a handful of fields from the viewport globals.    */
/*  These minimal structs reproduce the exact byte offsets of the      */
/*  accessed fields (validated by _Static_assert) so that field access */
/*  is layout-correct without pulling in the full (reverse-layer)      */
/*  camera type universe. Owned canonically by the camera module.      */
/* ------------------------------------------------------------------ */

/** Subset of struct camera_state (camera.c). Only subtype (+0x04) and
 *  matrix (+0x28) are touched by score. */
struct score_camera_state {
    uint16_t              flagWord;   /* +0x00 */
    uint16_t              type;       /* +0x02 */
    uint16_t              subtype;    /* +0x04 */
    uint16_t              pad06;      /* +0x06 */
    int                   mode;       /* +0x08 */
    int                   viewport;   /* +0x0C */
    struct math_vec3      pos;        /* +0x10 */
    struct math_vec3      hpr;        /* +0x1C */
    struct math_matrix4x3 matrix;     /* +0x28 */
};
_Static_assert(offsetof(struct score_camera_state, subtype) == 0x04, "camera subtype offset");
_Static_assert(offsetof(struct score_camera_state, matrix)  == 0x28, "camera matrix offset");

/** Subset of struct viewport_controller_state (camera.c). cv @ +0x04. */
struct score_viewport_controller_state {
    uint8_t                  deviceActive;        /* +0x00 */
    uint8_t                  pad_001;             /* +0x01 */
    uint16_t                 playerCraftMsgId;  /* +0x02 */
    struct craft_state       cv;                  /* +0x04 */
};
_Static_assert(offsetof(struct score_viewport_controller_state, cv) == 0x04, "viewport cv offset");
_Static_assert(sizeof(struct score_viewport_controller_state) == 0x2A0, "viewport state is 672 B");

/** Subset of struct viewport_state (camera.c). activeCamera @ +0x04. */
struct score_viewport_state {
    uint8_t                    activeFlag;   /* +0x00 */
    uint8_t                    pad01[3];     /* +0x01 */
    struct score_camera_state *activeCamera; /* +0x04 */
};
_Static_assert(offsetof(struct score_viewport_state, activeCamera) == 0x04, "viewport activeCamera offset");

/** Payload of MSG_EVENT_RENDER (built by the mission render loop; no
 *  public header owns it yet). Original: game_mission_render_payload. */
struct game_mission_render_payload
{
    struct hal_scene_view *camera;      /* +0x00 */
    void   **renderListBackground;   /* +0x04 */
    void   **renderListSecondary;    /* +0x08 */
    void   **renderListCockpit;      /* +0x0C */
    void   **renderListHud;          /* +0x10 */
    void    *clipRegionList;         /* +0x14 */
    math_pose cameraXform;           /* +0x18 */
    void    *renderBucket;           /* +0x48 */
    int32_t  field_4C;               /* +0x4C */
};
_Static_assert(sizeof(struct game_mission_render_payload) == 80, "game_mission_render_payload must be 80 bytes");
_Static_assert(offsetof(struct game_mission_render_payload, renderListCockpit) == 0x0C, "renderListCockpit @ +0x0C");
_Static_assert(offsetof(struct game_mission_render_payload, renderListHud) == 0x10, "renderListHud @ +0x10");

/* ------------------------------------------------------------------ */
/*  Cross-module globals (owned by other, not-yet-ported modules)      */
/* ------------------------------------------------------------------ */

#include "game/config.h"   /* struct game_config_data, game_ConfigData_7035E0, GAMECFG_* */

/* -- game / options / config (game module) -- */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern int      game_levelId_704264; /* real type int (4 bytes) in game.lib. */
extern int32_t  game_DataResourceId_7051F0;

/* -- mission / render / viewport / l3d state -- */
extern uint32_t l3d_VisibilityFlags_704D24;
extern uint8_t  gameLoop_PauseSetsBit100_704D2C;   /* byte in the original */
extern uint32_t mission_ModeFlags_704D38;
extern int      mission_PauseFlag_704D28;   /* mission.lib, canonical 4-byte int */
extern uint32_t render_StateFlags_704FE8;
extern uint32_t viewport_StateFlags_70512C;
extern uint8_t  camera_PausedExceptBlend_704FED; /* == byte_704FED */
extern uint8_t  camera_FreeLookEnableB_7064A0;
extern int16_t  game_AssetVariant_704FE0; /* game.lib game_thread.c */
extern uint16_t subtitles_FontSlotId_7041CC; /* subtitles.lib subtitles_globals.c */

/* -- craft / secondary weapon state (enum: weapons2/weapons2.h) -- */

/* -- score module's own pause-menu page tables (.rdata) --
   Rows are struct score_pause_menu_row, terminated by a row whose flags
   dword == 0xFFFF. Row counts include the terminator row.
   score_PauseMenuSoundSettings_5FA388[17].flags is the dword the decompiler names
   dword_5FA410 (SUBTITLES row), rewritten in place by the renderer. */
extern struct score_pause_menu_row score_PauseMenuRoot_5FA2C0[14];
extern struct score_pause_menu_row score_PauseMenuGameSettings_5FA330[11];
extern struct score_pause_menu_row score_PauseMenuSoundSettings_5FA388[21];
extern struct score_pause_menu_row score_PauseMenuAbortLevel_5FA430[9];
extern struct score_pause_menu_row score_PauseMenuAbortGame_5FA478[9];
/* Pause-screen logo light list (0x5FA4C0, two 88 B nodes: fill light and
 * key light). Defined in score_pending_externs.c; the head address is
 * handed to the rebel-logo window mesh by score_RenderPauseScreen_47D455,
 * which also rotates node 1's worldDir every frame. */
extern struct hal_light_node score_LogoLightList_5FA4C0[2];

/* -- .rdata string / path constants (defined in score_pending_externs.c) -- */
extern char OV_RADAR_PATH_5FA6D8[];
extern char OV_OV_PLAYER_ID_PATH_5FA6E4[];
extern char OV_OV_FONT_PATH_5FA6F4[];
extern char AA_5FA700[];
extern char AA_5FA7C0[];
extern char O_5FA7F4[];
extern char CKP_SY_5FA724[];
extern char CKP_KR_5FA72C[];
extern char CKP_N0_5FA734[];
extern char CKP_N1_5FA73C[];
extern char CKP_N3_5FA744[];
extern char CKP_LI_5FA74C[];
extern char CKP_SH_5FA754[];
extern char GNRC_STUFF_R_LOGO_REF_PATH_5FA75C[];
extern char R_LOGO_REF_5FA774[];
extern char WND_A_5FA7A0[];
extern char OV_OV_WB_PATH_5FA7A8[];
extern char OV_OV_WP_PATH_5FA7B4[];
extern char SNODE_FN_VERTEX_NUM_EQ_4_5FA634[];
extern char SNODE_FN_LIST_FACE_FACE_NUM_EQ_ONE_5FA67C[];
extern char SV_NEQ_NULL_5FA6CC[];
extern char SCORE_C_5FA608[];
extern char SCORE_C_5FA650[];
extern char SCORE_C_5FA6A0[];

/* ------------------------------------------------------------------ */
/*  Cross-module callees (unported; stubbed in score_pending_externs.c)*/
/* ------------------------------------------------------------------ */

/* CRT wrappers -> real MSVC runtime (implemented in pending externs). */

/* gsys memory + resource manager (gsys.lib). */
void  *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void   __stdcall gsys_free_584960(void *p);
/* __stdcall, matching the real gsys.lib definition. Declared __cdecl here it
 * decorated to a DIFFERENT symbol, so the assert-stub in
 * score_pending_externs.c satisfied it instead of gsys_resource.c's real
 * implementation -- the variant probe in score_bind.c always saw 0. */
int    __stdcall gsys_GetResourceType_587390(int resourceIndex, const char *path);

/* hal (hal.lib). */
char __fastcall hal_ClearCacheRef_56E960(struct hal_object *self);

/* app resolution helpers. */
uint16_t __cdecl app_GetXResolution_46CA7A(void);
uint16_t __cdecl app_GetYResolution_46CA85(void);

/* halHelper material loaders -- real definitions in halHelper.lib
 * (score.vcxproj references halHelper.vcxproj). Signatures match
 * halHelper/halHelper.h exactly. */
int16_t   __cdecl halHelper_LoadAsMaterial_46C343(const char *resourceName, char *materialName, int16_t texFlagsOR);
uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName, const char *materialNamePrefix, uint16_t *outMaterials, int16_t texFlagsOR, int groupSize);
void      __cdecl halHelper_LoadStripAsMaterials_46C68D(const char *resourceName, const char *materialNamePrefix, uint16_t sliceHeight, int16_t *outMaterials, int maxSlices, int16_t texFlagsOR);

/* radar (radar.lib, concurrently ported). */
struct radar_state *__cdecl radar_Init_475533(struct radar_geo_pool **poolOut, struct math_matrix4x3 **matrixOut);
void   __cdecl radar_Tick_477871(struct radar_state *self, float dt);
void   __cdecl radar_Render_47617B(struct radar_state *self);
char   __cdecl radar_HasCockpitAnchor_47616D(struct radar_state *self); /* radar returns char (AL) -- match ABI */
void   __cdecl radar_OnRespawn_4778B0(void);


/* object (object.lib). */
void   __cdecl object_LoadModel_46FA6C(const char *path, float *tint, char lodFlags, int meshFlagsOrMask);
struct object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void   __cdecl object_DisposeInstance_4710E0(struct object_instance_hdr *instance);
void   __cdecl object_SetFlags_471D89(struct object_instance_hdr *instance, void *mesh, unsigned int setMask, unsigned int clearMask);
struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(struct object_instance_hdr *instance, const char *name);

/* craft / world / input queries (controller: controller/controller.h). */
uint8_t    __cdecl weapons2_GetSecondaryWeaponAmmo_4243FA(void);
int    __cdecl world_GetCraftSelectedCraftIdx_4D9D56(int craftIdx);
unsigned int __cdecl input_GetMenuButtons_43E4D2(uint8_t controllerIndex);

/* fonts / text (fonts.lib / text.lib). */
void   __cdecl fonts_LayoutText_434518(uint16_t fontId, struct layer *layer, unsigned int maxLen, char *text, int16_t x, int16_t y);
char  *__cdecl text_GetString_48CD2A(int index);

#include "speech/speech.h"   /* speech_PlayConditionalNext_48B5C5, speech_GetCurrentSample_48BB10 */

/* snd. */
void   __fastcall snd_SetSongPageProgram_58EEBC(int16_t pageId, uint8_t program);
void   __fastcall snd_SendCommand_5933DA(uint8_t a1, uint16_t a2, uint8_t a3);
int    __fastcall snd_KeyOnPageLocked_58EE59(int16_t fxId, uint8_t volume, uint8_t pan);

/* game settings / audio. */
void   __cdecl game_SaveSettings_43BAA8(void);
void   __cdecl game_InitAudio_43BD11(void);

/* Typed views of the viewport global arrays (defined in pending externs). */
extern struct score_viewport_controller_state world_CraftSlots_704D40[1];
extern struct score_viewport_state            viewport_States_705000[1];

#ifdef __cplusplus
}
#endif
