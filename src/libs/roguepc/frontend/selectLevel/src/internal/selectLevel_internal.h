#pragma once

/**
 * @file selectLevel_internal.h
 * @brief Internal wiring for the mission-select frontend: module-owned
 *        globals, private helper prototypes, cross-module extern
 *        declarations, and the MSVC-runtime shims.
 *
 * Original source: D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>

#include "selectLevel/selectLevel.h"
#include "selectLevel/selectLevel_types.h"
#include "object/object.h"      /* object_* API + object_simple_instance layout */
#include "game/game.h"          /* game_ThreadIndex_704FF0, render_FrameCounter_704FE4, frame/input helpers, glide_sub_573D40 */
#include "math/misc.h"          /* math_SmoothStep_43D9C4 */
#include "backdrop/backdrop.h"  /* backdrop_* */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Localized front-string ids referenced by this screen (text.lib).  */
/*  Values match the binary's front-string enum.                      */
/* ------------------------------------------------------------------ */
enum {
    FRONT_STR_PRESS_LEVEL_PC = 0x37,
    FRONT_STR_SELECT_LEVEL   = 0x39,
    FRONT_STR_PRIMARY_WPN    = 0x48,
    FRONT_STR_DEFENSE        = 0x4A,
    FRONT_STR_ADVANCED       = 0x4B,
    FRONT_STR_SHIELD         = 0x4C,
    FRONT_STR_PRI_LASER      = 0x4D,
};

/* ================================================================== */
/*  Module-owned globals (definitions live in selectLevel_data.c)      */
/* ================================================================== */

extern struct hal_color_rgba selectLevel_TitleShadowColor_5F24D0;
extern struct hal_color_rgba selectLevel_ForegroundColor_5F24D4;
extern struct hal_color_rgba selectLevel_ColorEnabled_5F24D8;
extern struct hal_color_rgba selectLevel_ColorDisabled_5F24DC;
extern unsigned int          selectLevel_GlyphCueVoice_5F24E0;
extern float                 selectLevel_ShipScaleX_5F24E8[10];
extern float                 selectLevel_ShipScaleY_5F2510[10];
extern math_point16          selectLevel_CraftIconLayout_5F2538[8][8];

extern layers_pool          *selectLevel_LayerPool_6486D8;
extern float                 selectLevel_DioramaYaw_6486DC;
extern float                 selectLevel_SelectBlendRate_6486E0;
extern layer                *selectLevel_BackdropLayerPtr_6486E4;
extern hal_light_node        selectLevel_LightList_6486E8[4];
extern float                 selectLevel_SceneAnimT_648848;
extern int                   selectLevel_ResultCode_64884C;
extern uint8_t               selectLevel_DescShown_648850;
extern font_instance        *selectLevel_FontInstance_648854;
extern selectLevel_SceneElement selectLevel_SceneElements_648858[7];
extern int                   selectLevel_dword_648E94;
extern layer                *selectLevel_BackdropLayer_648E98;
extern layer                 selectLevel_ShipLayers_648EA0[9];
extern uint8_t               selectLevel_LevelIndex_649050;
extern uint8_t               selectLevel_RepromptFlag_649054;
extern float                 selectLevel_CamSwayAmp_649058;
extern struct backdrop      *selectLevel_Backdrop_64905C;
extern int                   selectLevel_MusicVoice_649060;
extern uint8_t               selectLevel_DioramaActive_649064;
extern uint8_t               selectLevel_PadId_649068;
extern float                 selectLevel_DeltaTime_64906C;
extern float                 selectLevel_PreviewReplayTimer_649070;
extern uint16_t              selectLevel_ShipImages_649078[9];
extern char                  selectLevel_FileName_649090[40];
extern uint8_t               selectLevel_byte_6490B8;
extern uint8_t               selectLevel_CurrLevel_6490BC;
extern l3d_LevelData        *selectLevel_BridgeLevel_6490C0;
extern layer                 selectLevel_BackdropLayerCopy_6490C8;
extern float                 selectLevel_CamOffsetY_6490F8;
extern float                 selectLevel_DioramaSlideX_6490FC;
extern math_point16          selectLevel_CraftIconPos_649100[9];
extern unsigned int          selectLevel_SongPage_649124;
extern font_glyph_layer     *selectLevel_PromptGlyph_649128;
extern hal_scene_view        selectLevel_halSceneView_649130;
extern float                 selectLevel_CamOffsetZ_64918C;
extern uint8_t               selectLevel_BackLatch_649190;
extern float                 selectLevel_SelectBlend_649194;
extern float                 selectLevel_FlickerTimer_649198;
extern font_instance        *selectLevel_TitleInstance_64919C;
extern uint8_t               selectLevel_PreviewCueFired_6491A0;
extern int                   selectLevel_AvailableLevelsMask_6491A4;
extern uint8_t               selectLevel_PrevLevel_6491A8;
extern uint8_t               selectLevel_SkipBackdropLoad_6491AC;
extern float                 selectLevel_AnimClock_6491B0;
extern uint8_t               selectLevel_Phase_6491B4;
extern float                 selectLevel_CamPitch_6491B8;
extern uint8_t               selectLevel_State_6491BC;
extern speech_voice_queue   *selectLevel_Queue_6491C0;
extern float                 selectLevel_TransitionT_6491C4;
extern uint8_t               selectLevel_GlyphPollActive_6491C8;
extern float                 selectLevel_ScrollAccum_6491CC;
extern float                 selectLevel_BackdropFade_6491D0;
extern uint8_t               selectLevel_PendingScroll_6491D4;
extern uint8_t               selectLevel_LaunchPending_6491D8;
extern float                 selectLevel_PhaseTimer_6491DC;
extern int8_t                selectLevel_DescAnimPhase_6491E0;
extern selectLevel_Objects   selectLevel_LevelObjs_6491E8[4];
extern float                 selectLevel_TextAlpha_649268;
extern float                 selectLevel_GlyphTimer_64926C;
extern char                  selectLevel_EmptyStr0_649270[4];
extern char                  selectLevel_EmptyStr1_649274[4];

/* ================================================================== */
/*  Private helpers (selectLevel_screen.c)                             */
/* ================================================================== */

void selectLevel_UpdateSelection_4482C6(void);
void selectLevel_UpdateSceneTransforms_448CBB(void);
void selectLevel_HandleBackButton_44923E(void);
void selectLevel_TeardownPreview_449399(void);
void selectLevel_PollGlyphIdle_44944A(void);
void __cdecl selectLevel_AnimateLevelObjects_44953F(float deltaTime);
void __cdecl selectLevel_InitSceneElements_449D5D(void);
void __cdecl selectLevel_LoadCraftBlueprints_44A0E4(layers_pool *pool);
void __cdecl selectLevel_LayoutCraftLayers_44A2F2(layers_pool *pool, uint8_t level);
void __cdecl selectLevel_UpdateQueue_44A4C7(float dt);
void __cdecl selectLevel_BuildCraftPrompt_44A4FC(uint8_t level, int unusedArg);
void __cdecl selectLevel_UpdatePreviewAudio_44A6BC(float dt);
void __cdecl selectLevel_SetupMedalLayers_44A855(uint8_t unusedLevel);
void __cdecl selectLevel_UpdateMedalLayers_44A9AA(uint8_t currentLevel, uint8_t prevLevel, float blend);

/* ================================================================== */
/*  Cross-module externs (owned by sibling libs, resolved at link time) */
/* ================================================================== */

/* --- MSVC assertion (crt): reports and returns --- */
void __cdecl _assert(const char *expr, const char *file, unsigned line);

/* --- shared globals in other modules --- */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */

/* --- string / assertion-message constants (.rdata) --- */
extern char CURR_LEVEL_NEQ_0XFF_5F2670[];
extern char SELECT_LEVEL_C_5F2638[];
extern char BRIDGE_LEVEL_NEQ_NULL_5F26CC[];
extern char SELECT_LEVEL_C_5F2694[];
extern char FRONTEND_BRIDGE_PATH_5F2684[];
extern char BRIDGE_5F26E4[];
extern char CONSOLE_5F26EC[];
extern char STEPS_5F26F8[];
extern char LIGHTS_5F2700[];
extern char FRONTEND_BRIDGE_BRIDGE_PATH_5F2754[];
extern char LEVEL_OBJS_I_INST_NEQ_NULL_5F27A4[];
extern char SELECT_LEVEL_C_5F276C[];
extern char G_NEQ_NULL_5F27F8[];
extern char SELECT_LEVEL_C_5F27C0[];
extern char FALSE_5F284C[];
extern char SELECT_LEVEL_C_5F2814[];
extern char XWING_5F285C[];
extern char YWING_5F286C[];
extern char AWING_5F287C[];
extern char VWING_5F288C[];
extern char SPEEDER_5F289C[];
extern char FALCON_5F28AC[];
extern char INTERCEPTOR_5F28C0[];
extern char T16_5F28D0[];
extern char XWING_5F28DC[];
extern char TMP_5F292C[];
extern char SELECT_LEVEL_C_5F28F4[];
extern char SHIPIMAGES_I_NEQ_HAL_MATERR_5F2968[];
extern char SELECT_LEVEL_C_5F2930[];
extern char XX_5F299C[];
extern char XX_5F29A0[];
extern char asc_5F29A4[];
extern char asc_5F29A8[];
extern char asc_5F29AC[];
extern char asc_5F29B0[];

/* --- speech / audio / snd --- */
#include "speech/speech.h"
int  __cdecl audio_SetInstrument_45D488(uint16_t program);
int  __cdecl audio_LoadSong_45D4B4(int threadId, int songId);
void *__cdecl audio_GetSongData_45D6C0(int songId);
/* snd song-page + key-on/off entry points: snd/snd_songpage.h */
#include "snd/snd_songpage.h"
/* snd mixer / command entry points: snd/snd.h */
#include "snd/snd.h"
int  __fastcall snd_BroadcastPitchWheel14Locked_58F4A0(unsigned int vidHandle, uint16_t pitch14);

/* --- input / game (the rest is in game/game.h) --- */
bool   input_PollAll_586180(void);
int  __cdecl game_GetEnabledCraftMask_43CEC8(int level);
int  __cdecl game_GetLevelCraftMask_43D04A(int level);

/* --- text --- */
char *__cdecl text_GetString_48CD2A(int stringId);

/* --- hal --- */
char hal_BeginFrame_56A210(void);
char __fastcall hal_BuildViewportCommands_56D110(hal_scene_view *view);
char hal_EndCommandList_56E780(void);
void hal_WaitForIdle_56E7C0(void);
char hal_PresentFrame_56E7E0(void);
char __fastcall hal_ClearCacheRef_56E960(struct hal_object *self);
char __fastcall hal_SetClearEnabled_56EA90(uint8_t enabled);
char __fastcall hal_SetClearDepthEnabled_56EAA0(char enable);
char __fastcall hal_SetClearColorEnabled_56EAB0(char enable);
int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo, char useDefaults);
void __cdecl halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo, struct hal_tex_info *relocBase);

/* --- layers --- */
layers_pool *__cdecl layers_CreatePool_43A5B0(uint16_t capacity);
void __cdecl layers_Insert_43A665(layers_pool *pool, layer *lyr, uint8_t priority);
void __cdecl layers_SetVisible_43A922(layers_pool *pool, layer *lyr, char visible);
void __cdecl layers_SetPriority_43A9D7(layers_pool *pool, layer *lyr, uint8_t priority);
layer *__cdecl layers_BuildRenderList_43AA6F(layers_pool *pool);

/* --- fonts --- */
void __cdecl fonts_LoadDefinition_432E5A(layers_pool *layersPool, uint16_t fontId, uint16_t numLayers, uint16_t poolSize);
void __cdecl fonts_LoadFxMaterials_4339A3(char alphaOnly);
void __cdecl fonts_SetLayerColor_433C82(uint16_t fontId, uint16_t layerIndex, struct hal_color_rgba *rgb);
void __cdecl fonts_SetLayerAlpha_433D0E(uint16_t fontId, uint16_t layerIndex, uint8_t alpha);
float __cdecl fonts_SetLayerScale_434073(uint16_t fontId, uint16_t layerIndex, float scale);
void __cdecl fonts_InsertLayers_43429A(uint16_t fontId, uint8_t priority);
void __cdecl fonts_SetupLayer_43432A(uint16_t fontId, char *text, uint16_t layerIndex, int16_t x, int16_t y);
layer *__cdecl fonts_GetLayer_434254(uint16_t fontId, uint16_t layerIndex);
void __cdecl fonts_SetLayoutFlags_434B08(char flags, int16_t alignWidth, int16_t wrapWidth);
font_instance *__cdecl fonts_CreateInstance_434B2B(uint16_t fontId, char *text, uint8_t fadeSpeed, uint16_t layerIndex, int16_t x, int16_t y);
void __cdecl fonts_SwapInstanceText_434C53(font_instance *fi, char *text);
layer *__cdecl fonts_GetInstanceActiveLayer_434D59(font_instance *fi);
layer *__cdecl fonts_GetInstanceInactiveLayer_434D81(font_instance *fi);
void __cdecl fonts_UpdateInstance_434DB0(font_instance *fi, float alpha, float deltaTime);
int __cdecl fonts_IsInstanceFading_434EFB(font_instance *fi);
font_glyph_layer *__cdecl fonts_CreateGlyphLayer_434F0D(uint16_t fontId, uint8_t charsPerSec, uint8_t layerIndex, int16_t x, int16_t y, uint8_t alpha, float scale);
void __cdecl fonts_SetGlyphText_43510B(font_glyph_layer *gl, char *text, uint8_t glowLen);
char __cdecl fonts_UpdateGlyph_4351EF(font_glyph_layer *gl, float deltaTime);
bool __cdecl fonts_IsGlyphIdle_435C51(font_glyph_layer *gl);
void __cdecl fonts_StartGlyphScroll_435CA0(font_glyph_layer *gl);
uint16_t __cdecl fonts_GetAlphaMatId_435FE9(uint16_t fontId, uint8_t letter);

/* --- data --- */
#include "data/data.h"
#include "game/settings.h"   /* game_Volumes_704250 */

/* --- object: object_InitDirectory_46F820 / object_LoadModel_46FA6C /
 *     object_LookupAndAllocInstance_4706D7 / object_SetFlags_471D89 /
 *     object_UncacheInstance_473139 are declared by object/object.h. --- */

/* --- gsys --- */
void __stdcall gsys_free_584960(void *ptr);

/* --- math (fastcall linear-algebra primitives) --- */
#include "math/matrix.h"   /* SetIdentity, Translate, SetScale, RotateX/Y/Z, InvertMatrix4x3 */
#include "math/vec.h"      /* math_Vec3Cross_568B20 */
#include "math/quat.h"     /* math_QuatFromAxisAngle_568C50, math_RotateMatrixByQuat_5690D0 */

/* --- l3d (level-geometry loader; both return untyped pointers): l3d/l3d.h --- */

/* --- selectCraft (sibling frontend; model-key extractor) --- */
char *__cdecl selectCraft_ExtractModelKey_441360(const char *path);

#ifdef __cplusplus
}
#endif
