#pragma once

/**
 * @file radar_internal.h
 * @brief Module-private CRT shims, cross-module struct mirrors, and
 *        external-callee / cross-module-global declarations used by the
 *        radar.lib translation units.
 *
 * None of this is part of the public radar API; keep it out of
 * include/radar/. Cross-module globals (viewport / world / mission /
 * loadsave / score state) and not-yet-ported callees (world / cockpit)
 * are declared @c extern and resolved at final link -- the ones no
 * linked sibling provides are defined as fail-safe stubs in
 * radar_pending_externs.c while their owning module stays unported.
 *
 * Symbols owned by an already-landed sibling lib are declared @c extern
 * here and NOT redefined:
 *   - message.lib : message_GroupIds_7071A0 + the 4 message iterators.
 *   - camera.lib  : viewport_States_705000, l3d_VisibilityFlags_704D24,
 *                   weapons2_IsBombSightActive_4243C7,
 *                   weapons2_GetSecondaryWeaponAmmo_4243FA,
 *                   l3d_FindBoxByName_4CBA48.
 *   - cockpit.lib : cockpit_GetDamageShakeTimer_40E438.
 *
 * Original source file: radar.c (D:\Scoundrel\Code\RoguePC\src\main\radar.c)
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <assert.h>

#include "radar/radar.h"

#include "math/types.h"
#include "math/matrix.h"
#include "math/vec.h"
#include "math/trig.h"

#include "hal/types.h"
#include "hal/command.h"
#include "hal/material.h"

#include "gsys/log.h"

#include "message/message.h"
#include "craft/craft.h"
#include "cockpit/cockpit.h"
#include "world/world.h"
#include "l3d/l3d.h"
#include "object/object_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* _ftol: the MSVC __ftol helper -- C truncation toward zero. */

/* strcpy: the MSVC strcpy runtime helper. */

/* qmemcpy is the decompiler's spelling of an inlined memcpy. */
#ifndef qmemcpy
#define qmemcpy(dst, src, n)    memcpy((dst), (src), (n))
#endif

/*
 * Original _assert(msg, file, line). It can return (Ignore), so the use
 * sits inside an if of the original condition and the code after it runs.
 */
#undef _assert
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ================================================================== */
/*  Radar-owned string literals (radar.c statics)                      */
/* ================================================================== */

/** @brief "radar_disp" material name literal. */
extern char RADAR_DISP_5F9AB0[];

/** @brief "ov/ov_rdir" overlay-material resource path literal. */
extern char OV_OV_RDIR_PATH_5F9ABC[];

/** @brief "ckp_ra" cockpit anchor-mesh name literal. */
extern char CKP_RA_5F9AC8[];

/** @brief Assertion-message literal for the 9-vertex anchor check. */
extern char SNODE_FN_VERTEX_NUM_EQ_9_5F9AFC[];

/** @brief Radar source-file literal for _assert. */
extern char RADAR_C_5F9AD0[];

/* ================================================================== */
/*  Cross-module struct mirrors (layout-faithful; not owned here)     */
/* ================================================================== */

/**
 * @brief Terrain heightmap cell (world module). 30 bytes.
 *
 * world/world.h declares this type opaque (the full definition lives in
 * world's private header), so the layout is completed here. Only the
 * stencil corner bytes [0][0], [0][2], [2][0], [2][2] are read by the
 * tile refresh helpers.
 *
 * Original: world_HMapCell (typelib index 1046).
 */
struct world_HMapCell
{
    uint16_t textureSlot;
    uint8_t  flags;
    char     maxHeight;
    char     minHeight;
    char     stencil[5][5];
};
_Static_assert(sizeof(struct world_HMapCell) == 30, "world_HMapCell must be 30 bytes");

/**
 * @brief Camera state -- only the leading fields through @c subtype are
 *        mirrored; radar reads @c activeCamera->subtype only.
 *
 * Layout-faithful for the fields radar touches (subtype at +0x04).
 * Owning module/lib: camera (camera_state, typelib index; camera.lib).
 */
struct radar_camera_state_mirror
{
    uint16_t flagWord;   /* +0x00 */
    uint16_t type;       /* +0x02 */
    uint16_t subtype;    /* +0x04 */
    uint16_t pad06;      /* +0x06 */
};

/**
 * @brief Per-viewport render/view state. radar reads only
 *        @c [0].activeCamera->subtype.
 *
 * Layout-faithful for the leading fields (activeCamera at +0x04).
 * Owning module/lib: viewport (viewport_state; storage in camera.lib).
 */
struct radar_viewport_state_mirror
{
    uint8_t                           activeFlag;   /* +0x00 */
    uint8_t                           pad01[3];     /* +0x01 */
    struct radar_camera_state_mirror *activeCamera; /* +0x04 */
};

/**
 * @brief Per-viewport controller state. radar reads only
 *        @c [0].cv.stateFlags (craft_state.stateFlags at +0x180, so
 *        +0x184 within this record).
 *
 * Owning module/lib: viewport (viewport_controller_state; storage in
 * controller.lib).
 */
struct radar_viewport_controller_mirror
{
    uint8_t  deviceActive;         /* +0x000 */
    uint8_t  pad_001;              /* +0x001 */
    uint16_t playerCraftMsgId;   /* +0x002 */
    struct craft_state cv;         /* +0x004 */
};

/* ================================================================== */
/*  Cross-module globals owned by already-landed sibling libs (EXTERN) */
/* ================================================================== */

/* message.lib. */
extern uint16_t message_GroupIds_7071A0[32];

/* camera.lib. */
extern struct radar_viewport_state_mirror viewport_States_705000[1];
extern unsigned int                       l3d_VisibilityFlags_704D24;

/* ================================================================== */
/*  Cross-module globals owned by unported modules (radar-provided)    */
/*  Defined as fail-safe storage in radar_pending_externs.c.           */
/* ================================================================== */

extern struct radar_viewport_controller_mirror world_CraftSlots_704D40[1];
/* world_hmap_703FA0 (world.lib) is declared by world/world.h. */
#include "game/level_state.h" /* 0x704220 block: game_LevelState_704220 + field aliases */
extern float                                    score_FadeAlpha_704CC0;
extern uint8_t                                  mission_GameSystemFlags_70547F[129];
extern int                                      mission_Counters_70525C[129];

/* ================================================================== */
/*  External callees                                                   */
/* ================================================================== */

/* --- message.lib (already landed) ------------------------------------ */
struct message_object *__cdecl message_GetById_46E422(uint16_t id);
struct math_pose *__cdecl message_GetPositionById_46E438(uint16_t id);
uint16_t __cdecl message_FirstByCategory_46E464(uint16_t category, uint16_t *iterState);
uint16_t __cdecl message_NextByCategory_46E537(uint16_t *iterState);

/* --- camera.lib (already landed; stubs there until owner ports) ------- */
/* radar.c calls these accessors with no arguments (their result gates
 * the cockpit-visibility alpha branch); declared here to match the call
 * sites. camera.lib's storage stubs are __cdecl so the ABI matches. */
_Bool __cdecl weapons2_IsBombSightActive_4243C7(void); /* returns bool (AL only) */
unsigned char __cdecl weapons2_GetSecondaryWeaponAmmo_4243FA(void);
/* l3d_FindBoxByName_4CBA48: l3d/l3d.h. */

/* --- gsys.lib --------------------------------------------------------- */
void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags);

/* --- hal.lib ---------------------------------------------------------- */
int16_t __cdecl halHelper_LoadAsMaterial_46C343(const char *resourceName,
                                                char *materialName, int16_t texFlagsOR);

/* world_GetCraftXform_4D9D43 / world_GetCraftPositionVec_4D9D30: world/world.h. */

#ifdef __cplusplus
}
#endif
