#pragma once

/**
 * @file object_internal.h
 * @brief Module-private state (pool / hash globals), external-callee
 *        declarations, and the decompiler pseudocode compatibility shims used
 *        by the object.lib translation units.
 *
 * None of this is part of the public API; keep it out of
 * include/object/. The globals here are owned by object.lib
 * (definitions live in @c object_directory.c). Cross-module globals
 * (game / render state) and external callees are declared @c extern
 * and resolved at final link; @c object_pending_externs.c holds the
 * assertion strings object.lib defines itself.
 *
 * Original source file: object.c (RoguePC/src/main/object.c)
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>

#include "gsys/log.h"
#include "object/object.h"
#include "object/object_types.h"
#include "object/hmt.h"
#include "object/hob.h"

#include "math/matrix.h"
#include "math/vec.h"
#include "math/quat.h"
#include "math/misc.h"
#include "view/view.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Truncating double -> long (MSVC @c _ftol semantics).
 *
 * Original: _ftol (RTC runtime helper). Round toward
 * zero, matching the x87 fnstcw/fistp truncation used by the binary.
 */

/* ------------------------------------------------------------------ */
/*  Assertion string constants (log/assert message globals)           */
/* ------------------------------------------------------------------ */

extern char SIMPLE_BLOCKS_NEQ_NULL_5F95AC[];
extern char OMAT_NEQ_NULL_5F9610[];
extern char MAT_LIST_NEQ_NULL_5F9654[];
extern char OPKG_NEQ_NULL_5F969C[];
extern char OPKG_NEQ_NULL_5F96D8[];
extern char INST_NEQ_NULL_5F9750[];
extern char IN_NEQ_NULL_5F978C[];
extern char IN_NEQ_NULL_5F97C4[];
extern char J_NEQ_ODIR_END_5F9714[];
extern char KOELSCH_5F95D4[];
extern char KOLSCH_5F95DC[];
extern char KOELSCH_5F9620[];
extern char OBJECT_C_5F9580[];
extern char OBJECT_C_5F95E4[];
extern char OBJECT_C_5F9628[];
extern char OBJECT_C_5F9670[];
extern char OBJECT_C_5F96AC[];
extern char OBJECT_C_5F96E8[];
extern char OBJECT_C_5F9724[];
extern char OBJECT_C_5F9760[];
extern char OBJECT_C_5F9798[];

/**
 * @brief Faithful stand-in for the binary's @c _assert(msg,file,line).
 *
 * The original's _assert (0x59DCF0) does not return; the call sites
 * only reach it when the checked condition already failed. The reporter
 * logs the original condition text, file and line, and survives Release
 * builds (CRT assert does not).
 */
#define object_assert(msg, file, line)  gsys_ReportFatalAssert((msg), (file), (unsigned)(line))

/** Image of a HOB file: header followed by root.objectCount hob_object records. */
struct hob_file
{
    struct hob_root root;         /* +0x00 */
    struct hob_object objects[1]; /* +0x08 */
};

/* ------------------------------------------------------------------ */
/*  Module-private globals (owned by object.lib)                      */
/* ------------------------------------------------------------------ */

extern unsigned __int16   object_HashBuckets_64B240[25];        /* 0x64B240 */
extern unsigned __int16   object_FlagBit7Count_64B274;          /* 0x64B274 */
extern void              *object_SimpleBlocks_64B278;           /* 0x64B278 */
extern unsigned __int16   object_HashFreeListHead_64B27C;       /* 0x64B27C */
extern unsigned __int16   object_FlagBit8Count_64B280;          /* 0x64B280 */
extern struct object_hash_slot object_HashSlots_64B288[96];     /* 0x64B288 */
extern unsigned __int8    object_SimplePoolFreeCount_64B708;    /* 0x64B708 */
extern char               object_SimplePoolFreeList_64B710[96]; /* 0x64B710 */
extern int                object_SimplePoolUseCount_704CCC;     /* 0x704CCC */
extern unsigned __int16   object_InstancePoolFreeListHead_7079E0; /* 0x7079E0 */
extern char               object_InstancePoolFreeList_707A00[128]; /* 0x707A00 */

/** LOD-distance default cutoff table {19.5, 32.0, 100.0, 200.0} (rdata @ 0x5F9570). */
extern const float        object_DefaultLodDepths_5F9570[4];

/* ------------------------------------------------------------------ */
/*  Cross-module globals (game / render state; defined elsewhere)     */
/* ------------------------------------------------------------------ */

extern int16_t        game_opkgType_704FF4;      /* 0x704FF4 (game.lib) */
extern int            game_DataResourceId_7051F0; /* 0x7051F0 (gsys) */  
extern int            game_ThreadIndex_704FF0;    /* 0x704FF0 (game.lib) */
extern int            render_FrameCounter_704FE4; /* 0x704FE4 (game.lib) */
extern unsigned __int8 game_CutsceneActive_7041CF;/* 0x7041CF (object-provided until game slice) */


/* ------------------------------------------------------------------ */
/*  Downward-layer callees (declared here; resolved at final link)    */
/* ------------------------------------------------------------------ */

/* gsys memory + resource manager */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);
void  __stdcall gsys_free_584960(void *ptr);
int   __stdcall gsys_GetResourceType_587390(int resourceIndex, const char *path);
int   __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path);
int   __stdcall gsys_LoadResource_586E60(int threadId, int a2, int resourceIndex, const char *path, int16_t a5);
char  __stdcall gsys_GetData_587500(int threadId, int a2, int handleIndex, int offset, unsigned int size, void *dst);
char  __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);

/* hal material + cache */
int16_t __fastcall hal_CreateMaterial_5698B0(void *material, void *texInfo, char useDefaults);
char    __fastcall hal_ClearCacheRef_56E960(void *self);
char    __fastcall hal_UncacheObject_56E970(struct hal_object *object);
char    __fastcall hal_CacheObject_56B4B0(struct hal_object *object, int a2, int a3);

/* view frustum test: declared by view/view.h (included above). */

/* HMT texture downscale -- downscale.lib (downscale.c). */
#include "downscale/downscale.h"

#ifdef __cplusplus
}
#endif
