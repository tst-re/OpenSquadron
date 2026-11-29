#pragma once

/**
 * @file selectCraft_internal.h
 * @brief Internal declarations for the selectCraft module: cross-module
 *        callee externs, module-local data globals, and the internal
 *        function prototypes shared across the module's TUs.
 *
 * Callee signatures are transcribed 1:1 from the decompiler-exported slice
 * the original selectCraft module. Symbols owned by an
 * already-landed sibling lib are declared extern here (never redefined);
 * genuinely-unported callees are stubbed in selectCraft_pending_externs.c.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c
 */

#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include "internal/selectCraft_types.h"
#include "internal/selectCraft_strings.h"
#include "selectCraft/selectCraft.h"
#include "craftFx/craftFx.h"
#include "view/view.h"
#include "game/cheats.h"        /* enum game_cheat_mask (CHEATF_SECRET_CRAFT) */
#include "snd/snd.h"            /* snd_StopAll_592E45, snd_PollMixer_593788, snd_SendCommand_5933DA (pulls windows.h: keep above the LOBYTE/HIBYTE overrides) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  decompiler pseudocode helper macros.                                 */
/*  windows.h defines LOBYTE/HIBYTE/LOWORD/HIWORD as value-casts; the  */
/*  decomp uses them as assignable byte/word lvalues, so override.     */
/* ------------------------------------------------------------------ */
#ifdef LOBYTE
#undef LOBYTE
#endif
#ifdef HIBYTE
#undef HIBYTE
#endif
#ifdef LOWORD
#undef LOWORD
#endif
#ifdef HIWORD
#undef HIWORD
#endif
#define LOBYTE(x)  (*((uint8_t  *)&(x)))
#define BYTE1(x)   (*((uint8_t  *)&(x) + 1))
#define HIBYTE(x)  (*((uint8_t  *)&(x) + 3))
#define LOWORD(x)  (*((uint16_t *)&(x)))
#define HIWORD(x)  (*((uint16_t *)&(x) + 1))
#define LODWORD(x) (*((uint32_t *)&(x)))

/* _BYTE / _DWORD come from object/object_types.h (via selectCraft_types.h). */
typedef uint16_t _WORD;

/* ------------------------------------------------------------------ */
/*  Assert / CRT runtime.                                              */
/* ------------------------------------------------------------------ */
void __cdecl _assert(const char *expr, const char *file, int line);


/* ------------------------------------------------------------------ */
/*  math.lib (landed) -- extern.                                       */
/* ------------------------------------------------------------------ */
void __fastcall math_MultiplyMatrix4x3_5682E0(math_matrix4x3 *a, math_matrix4x3 *b, math_matrix4x3 *out);
#include "math/vec.h"   /* math_TransformPoint_568950, math_Vec3Normalize_568A80 (long double in ST0) */
void __fastcall math_SetIdentity_568550(math_matrix4x3 *m);
void __fastcall math_SetScaleMatrix_568670(math_matrix4x3 *m, float sx, float sy, float sz);
void __fastcall math_RotateMatrixX_5686B0(math_matrix4x3 *m, float degrees);
void __fastcall math_RotateMatrixY_568790(math_matrix4x3 *m, float degrees);
void __fastcall math_RotateMatrixZ_568870(math_matrix4x3 *m, float degrees);
void __fastcall math_TranslateMatrix_568580(math_matrix4x3 *m, float tx, float ty, float tz);
void __fastcall math_InvertMatrix4x3_568400(math_matrix4x3 *dst, math_matrix4x3 *src);
double __stdcall math_Asin_568020(float x);
float __cdecl math_SmoothStep_43D9C4(float t);
void __fastcall math_SetRotationMatrixY_568820(math_matrix4x3 *m, float degrees);

/* ------------------------------------------------------------------ */
/*  view family. view_IsVisibleInFrustum (object.lib stub) is extern;  */
/*  view_SplineEvaluate is real in view.lib -- note __fastcall.        */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  hal.lib (landed) -- extern.                                        */
/* ------------------------------------------------------------------ */
void __fastcall hal_SetDitherMode_56E9C0(uint8_t mode);
void __cdecl hal_BeginFrame_56A210(void);
void __fastcall hal_BuildViewportCommands_56D110(hal_scene_view *view);
void __cdecl hal_FlushPass_56E330(void);
void __cdecl hal_EndCommandList_56E780(void);
void __cdecl hal_PresentFrame_56E7E0(void);
void __cdecl hal_WaitForIdle_56E7C0(void);
void __fastcall hal_SetClearEnabled_56EA90(unsigned char enabled);
void __fastcall hal_SetClearColorEnabled_56EAB0(char enabled);
void __fastcall hal_SetClearDepthEnabled_56EAA0(char enabled);
uint16_t __fastcall hal_CreateMaterial_5698B0(hal_material *material, void *texInfo, char count);
char __fastcall hal_ClearCacheRef_56E960(hal_object *self);
void __cdecl halHelper_FixupTexInfoPointers_46C2D0(void *dst, void *src);

/* ------------------------------------------------------------------ */
/*  gsys.lib (landed) -- extern.                                       */
/* ------------------------------------------------------------------ */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void __stdcall gsys_free_584960(void *ptr);

/* ------------------------------------------------------------------ */
/*  object.lib (landed) -- extern.                                     */
/* ------------------------------------------------------------------ */
void __cdecl object_InitDirectory_46F820(void);
void __cdecl object_LoadModel_46FA6C(const char *path, int a2, char a3, int a4);
object_simple_instance *__cdecl object_LookupAndAllocInstance_4706D7(const char *name);
void __cdecl object_SetFlags_471D89(object_instance_hdr *instance, void *mesh, unsigned int setMask, unsigned int clearMask);
void __cdecl object_UncacheInstance_473139(object_instance_hdr *instance);
object_part *__cdecl object_FindPartByName_471C50(object_instance_hdr *instance, const char *name, void *outScenePtr);

/* ------------------------------------------------------------------ */
/*  layers.lib (landed) -- extern.                                     */
/* ------------------------------------------------------------------ */
layers_pool *__cdecl layers_CreatePool_43A5B0(unsigned int capacity);
struct layer *__cdecl layers_BuildRenderList_43AA6F(layers_pool *pool);

/* ------------------------------------------------------------------ */
/*  backdrop.lib (landed) -- extern.                                   */
/* ------------------------------------------------------------------ */
void __cdecl backdrop_Init_428856(layers_pool *pool, hal_scene_view *view, float duration);
char __cdecl backdrop_FadeIn_42896B(layers_pool *pool, hal_scene_view *view, float deltaTime);
char __cdecl backdrop_IsActive_42895A(void);
void __cdecl backdrop_Shutdown_4289F1(layers_pool *pool);

/* ------------------------------------------------------------------ */
/*  fonts.lib (landed) -- extern.                                      */
/* ------------------------------------------------------------------ */
void __cdecl fonts_LoadFxMaterials_4339A3(char a1);
void __cdecl fonts_LoadDefinition_432E5A(layers_pool *pool, unsigned int a2, unsigned int a3, unsigned int a4);
void __cdecl fonts_InsertLayers_43429A(uint16_t fontId, uint8_t priority);
void __cdecl fonts_SetLayoutFlags_434B08(char a1, int16_t a2, int16_t a3);
void __cdecl fonts_SetLayerColor_433C82(uint16_t layer, uint16_t slot, hal_color_rgba *color);
void __cdecl fonts_SetupLayer_43432A(uint16_t layer, char *text, uint16_t a3, int16_t x, int16_t y);
font_instance *__cdecl fonts_CreateInstance_434B2B(unsigned int layer, char *text, unsigned int a3, unsigned int a4, int x, int y);
void __cdecl fonts_SetLayerAlpha_433D0E(uint16_t layer, uint16_t slot, unsigned __int8 alpha);
void __cdecl fonts_UpdateInstance_434DB0(font_instance *inst, float alpha, float deltaTime);
void __cdecl fonts_SwapInstanceText_434C53(font_instance *inst, char *text);

/* ------------------------------------------------------------------ */
/*  text.lib -- NOT ported -> stub.                                    */
/* ------------------------------------------------------------------ */
char *__cdecl text_GetString_48CD2A(int stringId);

/* ------------------------------------------------------------------ */
/*  input.lib / game.lib (landed) -- extern.                           */
/* ------------------------------------------------------------------ */
bool __cdecl input_PollAll_586180(void);
int __cdecl input_GetButtonsPressed_43E4BE(char mode);

/* ------------------------------------------------------------------ */
/*  snd.lib (landed) -- extern.                                        */
/* ------------------------------------------------------------------ */
/* Song-page / key-on entry points: snd/snd_songpage.h; 3D source and   */
/* listener entry points: snd/snd_3d.h (both via selectCraft_types.h);  */
/* mixer / command entry points: snd/snd.h (included above).            */

/* ------------------------------------------------------------------ */
/*  audio.lib (landed) -- extern.                                      */
/* ------------------------------------------------------------------ */
void __cdecl audio_SetInstrument_45D488(uint16_t a1);
void __cdecl audio_LoadSong_45D4B4(int threadIdx, int songId);
void *__cdecl audio_GetSongData_45D6C0(int songId);

/* ------------------------------------------------------------------ */
/*  speech.lib                                                         */
/* ------------------------------------------------------------------ */
#include "speech/speech.h"

/* queue.c (speech.lib): speech/queue.h (via selectCraft_types.h).     */

/* ------------------------------------------------------------------ */
/*  texAnim: mixed. Load/SetParams (worldObjects) extern;              */
/*  AllocTable / Update NOT ported -> stub.                            */
/* ------------------------------------------------------------------ */
void __cdecl texAnim_AllocTable_48C380(int count);
unsigned __int16 __cdecl texAnim_LoadAnimation_48C617(const char *name, const char *path);
void __cdecl texAnim_SetAnimParams_48C451(uint16_t index, float speed, uint16_t flags);
void __cdecl texAnim_Update_48C52A(float deltaTime);

/* ------------------------------------------------------------------ */
/*  game.lib -- extern.                                                */
/* ------------------------------------------------------------------ */
float __cdecl game_CalcDeltaTime_43D4FB(void);
void __cdecl game_PollFrontendInput_43E424(void);
#include "game/frontend.h"   /* game_GetEnabledCraftMask_43CEC8, game_ResolveSecondaryWeapon_43D1BD */

/* ------------------------------------------------------------------ */
/*  l3d.lib: l3d/l3d.h (via selectCraft_types.h).                      */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  data.lib (landed) -- extern.                                       */
/* ------------------------------------------------------------------ */
#include "data/data.h"
#include "game/settings.h"   /* game_Volumes_704250 */

/* ------------------------------------------------------------------ */
/*  glide (title.lib stub) -- extern.                                  */
/* ------------------------------------------------------------------ */
char __cdecl glide_sub_573D40(void);

/* ------------------------------------------------------------------ */
/*  mathUtility -- Vec3Lerp + spline samplers.                         */
/* ------------------------------------------------------------------ */
#include "mathUtility/mathUtility.h"

/* ================================================================== */
/*  Cross-module data globals (owned elsewhere) -- extern.            */
/* ================================================================== */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern unsigned int render_FrameCounter_704FE4;
extern int game_ThreadIndex_704FF0;
extern uint16_t shadows_MaterialByClass_704CA0[14];

/* Cross-module frame-scalars (game.lib per-frame state). */
extern float deltaTime;
extern float alpha;

/* Empty level-background names (selectCraft_LevelBackgroud_5F1C10[16] / [18]). */
extern char unk_6486CC;
extern char unk_6486D0;

/* CHEATF_SECRET_CRAFT, consumed by Init, comes from enum game_cheat_mask
 * (game/cheats.h, included above). The mask is 0x2 --
 * selectCraft_Init_4413D5 spells the test as `and eax, 2` at 0x4413E0 /
 * 0x441CFC / 0x442282. */

/* Music-page transition request template (defined in selectCraft_data.c). */
extern snd_PageTransitionRequest selectCraft_MusicPageRequest_5F1AD8;

/* ================================================================== */
/*  Module-local data globals (defined in selectCraft_data.c).        */
/* ================================================================== */
extern math_vec3 selectCraft_AabbCornerSigns_5F1220[8];
extern unsigned __int8 selectCraft_AabbEdgeCorners_5F1280[24];
extern float selectCraft_HangarLodDepths_5F1A40;
extern float selectCraft_IntroFadeTimer_5F1A44;
extern math_vec3 selectCraft_cameraOriginDefault_5F1A48;
extern char selectCraft_CraftIdToTextIdx_5F1A58[9];
extern unsigned __int8 selectCraft_ColumnToCraft_5F1A68[8];
extern char selectCraft_ColumnToTextIdx_5F1A70[8];
extern float selectCraft_ColumnSplineT_5F1A78[8];
extern float selectCraft_ColumnSplineParam_5F1A98[8];
extern float selectCraft_CraftShowcaseSpeed_5F1AB4[9];
extern math_vec3 selectCraft_cameraUpDefault_5F1B00;
extern math_vec3 selectCraft_cameraHeadingDefault_5F1B10;
extern const uint16_t *selectCraft_lineIds_5F1B64[9];
extern const uint16_t selectCraft_VoiceLinesCraft3_5F1B20[4];
extern const uint16_t selectCraft_VoiceLinesCraft5_5F1B28[5];
extern const uint16_t selectCraft_VoiceLinesCraft2_5F1B38[3];
extern const uint16_t selectCraft_VoiceLinesCraft4_5F1B40[4];
extern const uint16_t selectCraft_VoiceLinesCraft1_5F1B48[3];
extern const uint16_t selectCraft_VoiceLinesCraft6_5F1B50[4];
extern const uint16_t selectCraft_VoiceLinesCraft7_5F1B58[4];
extern const uint16_t selectCraft_VoiceLinesCraft8_5F1B60[1];
extern unsigned __int8 selectCraft_SlotToHangarObj_5F1B88[8];
extern char selectCraft_CraftShadowClass_5F1B90[9];
extern math_vec3 selectCraft_ShadowScale_5F1BA0[8];
extern hal_color_rgba selectCraft_FontColorGold_5F1C00;
extern hal_color_rgba selectCraft_FontColorGray_5F1C04;
extern hal_color_rgba selectCraft_PropShadowColor_5F1C08;
extern char *selectCraft_LevelBackgroud_5F1C10[19];
extern char selectCraft_ModeDecorSide_5F1C60[24];
extern float selectCraft_DecorScale_5F1C78[19];
extern char selectCraft_byte_5F1CC8[160];

/* ================================================================== */
/*  Module-local state globals (defined in selectCraft_data.c).       */
/* ================================================================== */
extern unsigned int selectCraft_KeyOnVoice_648128;
extern char selectCraft_NameScratch_648130[32];
extern float selectCraft_FalconDetourDir_648150;
extern float selectCraft_cameraLerpPosT_648154;
extern layers_pool *selectCraft_LayerPool_648158;
extern char selectCraft_CamRouteFromIdx_64815C;
extern char selectCraft_PrevCraftIdx_648160;
extern unsigned __int8 selectCraft_CursorCraftIdx_648164;
extern int selectCraft_vestigialInit_648168;
extern int selectCraft_vestigialInit_64816C;
extern char selectCraft_vestigialInit_648170;
extern int selectCraft_vestigialInit_648174;
extern int selectCraft_vestigialInit_648178;
extern int selectCraft_vestigialInit_64817C;
extern int selectCraft_vestigialInit_648180;
extern int selectCraft_vestigialInit_648184;
extern int selectCraft_vestigialInit_648188;
extern float selectCraft_vestigialPhaseTime_64818C;
extern float selectCraft_vestigialPhaseTime_648190;
extern float selectCraft_vestigialPhaseTime_648194;
extern int selectCraft_vestigialInit_648198;
extern int selectCraft_vestigialInit_64819C;
extern float selectCraft_CamPosRouteT_6481C0;
extern math_vec3 selectCraft_CraftStartRot_6481C8;
extern float selectCraft_CamPosRouteSpeed_6481D4;
extern unsigned __int8 selectCraft_CursorColumn_6481D8;
extern math_vec3 selectCraft_cameraLerpSrcPos_6481E0;
extern float selectCraft_CamTargetRouteSpeed_6481EC;
extern uint16_t selectCraft_activeCursorObjIdx_6481F0;
extern uint16_t selectCraft_XwingObjIdx_6481F4;
extern float selectCraft_VaporSpeed_6481F8;
extern math_vec3 selectCraft_CraftStartPos_648200;
extern uint16_t selectCraft_ObjectCount_648210;
extern char selectCraft_LabelBuffer_648218[4][48];
extern math_vec3 selectCraft_cameraLerpSrcTarget_6482D8;
extern char selectCraft_ConfirmArmed_6482E4;
extern uint16_t selectCraft_StarsObjIdx_6482E8[2];
extern float selectCraft_CamTargetRouteT_6482EC;
extern unsigned __int8 selectCraft_ScreenMode_6482F0;
extern int selectCraft_ExitResult_6482F4;
extern unsigned __int8 selectCraft_TieUnlocked_6482F8;
extern selectCraft_HangarObj *selectCraft_HangarObjs_6482FC;
extern char selectCraft_SavedColumn_648300;
extern char selectCraft_AudioListenerAdded_648304;
extern char selectCraft_FalconUnlocked_648308;
extern math_vec3 selectCraft_CameraSnapTarget_648310;
extern math_vec3 selectCraft_CameraEndPos_648320;
extern math_vec3 selectCraft_CamWatch_648330[9];
extern char selectCraft_LabelSelection_64839C;
extern math_vec3 selectCraft_CamStart_6483A0[8];
extern char selectCraft_VoiceSwitchPending_648400;
extern char selectCraft_DisplayedColumn_648404;
extern float selectCraft_ConfirmAnimT_64840C;
extern unsigned int selectCraft_MusicSongPage_648408;
extern float selectCraft_CraftLastShadowY_648410[8];
extern hal_scene_view selectCraft_Camera_648430;
extern font_instance *selectCraft_LabelFont_64848C;
extern unsigned int selectCraft_SoundPageHandle_648490;
extern font_instance *selectCraft_Font_648494;
extern uint16_t selectCraft_PilotAnimIdx_648498;
extern math_vec3 selectCraft_CameraRouteTarget_6484A0;
extern unsigned __int8 selectCraft_CamRouteToIdx_6484AC;
extern uint16_t selectCraft_Transport2ObjIdx_6484B0;
extern float selectCraft_cameraLerpTargetT_6484B4;
extern math_vec3 selectCraft_cameraLerpCurPos_6484B8;
extern float selectCraft_CameraPitch_6484C8;
extern float selectCraft_CameraYaw_6484CC;
extern float selectCraft_CameraRoll_6484D0;
extern uint16_t selectCraft_ScratchObjIdx_6484D4[2];
extern float selectCraft_CameraRouteT_6484D8;
extern uint16_t selectCraft_AnimObjCount_6484DC;
extern speech_voice_queue *selectCraft_Queue_6484E0;
extern math_vec3 selectCraft_CameraSnapPos_6484E8;
extern char selectCraft_CraftVoicePlayed_6484F7[9];
extern selectCraft_camRoute selectCraft_CamRoutes_648500[6];
extern float selectCraft_AnimPhase_6485D8;
extern uint16_t selectCraft_TieInterObjIdx_6485DC;
extern uint16_t selectCraft_KoelschObjIdx_6485E0;
extern uint16_t selectCraft_RoofObjIdx_6485E4;
extern float selectCraft_Layer2AlphaScale_6485E8;
extern math_vec3 selectCraft_CameraRoutePos_6485F0;
extern float selectCraft_CraftRestY_6485FC;
extern int selectCraft_Context_648600;
extern snd_Listener selectCraft_AudioListener_648608;
extern char selectCraft_SeqCraft_648690;
extern unsigned __int8 selectCraft_KoelschPresent_648694;
extern float selectCraft_SeqHoldTime_648698;
extern uint16_t selectCraft_DecorObjIdx_64869C;
extern math_vec3 selectCraft_cameraLerpCurTarget_6486A0;
extern uint16_t selectCraft_HangarPcObjIdx_6486AC[2];
extern char selectCraft_CameraSeqState_6486B0;
extern math_vec3 selectCraft_AudioListenerPos_6486B8;
extern l3d_LevelData *selectCraft_HangarLevel_6486C4;
extern unsigned __int8 selectCraft_LabelBufferSlot_6486C8;
extern char selectCraft_EmptyLabelPrefix_6486D4[4];

/* ================================================================== */
/*  Internal function prototypes (module-private, cross-TU).          */
/* ================================================================== */
char __cdecl selectCraft_IsBoundingBoxVisible_43DA43(hal_scene_view *view, math_matrix4x3 *modelXform, math_vec3 *boundsMin, math_vec3 *boundsMax, char edgesOnly, const char *debugName);
char *__cdecl selectCraft_ExtractModelKey_441360(const char *path);
void __cdecl selectCraft_AddHangarObj_443015(uint16_t *outIndex, const char *path, int16_t initFlags);
void __cdecl selectCraft_AttachToSceneIfVisible_44341D(uint16_t hangarObjIdx);
void __cdecl selectCraft_ProjectPlayerCraftShadows_443637(void);
char __cdecl selectCraft_TickSelectionStateMachine_443B88(unsigned __int8 mode);
void __cdecl selectCraft_TickHangarObjTransforms_44624C(void);
void __cdecl selectCraft_LoadShadowMaterialsTable_446B6D(void);
void __cdecl selectCraft_CopyShadowMaterialToObj_446C2D(selectCraft_shadow_material *dst, uint16_t materialHandle, const hal_color_rgba *color);
void __cdecl selectCraft_SetShadowRecordTints_446F39(selectCraft_shadow_records *section, char tintByte);
void __cdecl selectCraft_TickSelectionConfirmAudio_446F7D(void);
void __cdecl selectCraft_BeginCameraTransition_4470B1(math_vec3 *startCameraPos, math_vec3 *startCameraTarget);
bool __cdecl selectCraft_AdvanceCameraTransition_447102(math_vec3 *endCameraPos, math_vec3 *endCameraTarget, float deltaTime);
void __cdecl selectCraft_InitHangarLabel_44720A(char levelId, char craftId);
void __cdecl selectCraft_TickHangarLabel_447268(char levelId, char craftId, float deltaTime);
char *__cdecl selectCraft_FormatHangarLabel_4472C4(char levelId, char craftId);

#ifdef __cplusplus
}
#endif
