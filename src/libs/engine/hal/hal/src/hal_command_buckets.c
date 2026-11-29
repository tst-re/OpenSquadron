/**
 * @file hal_command_buckets.c
 * @brief Bucket-sort storage, per-frame cursors and the reset helpers.
 *
 * Holds the solid/transparent bucket arrays, the command-group table and the
 * stat counters that the Build* and Emit* functions read and write.
 *
 * Original source file: hal.c.
 */

#include <stdint.h>
#include <string.h>

#include "hal/command.h"
#include "internal/hal_command_internal.h"

/* ------------------------------------------------------------------ */
/*  Storage -- buckets, cursors, stat counters                         */
/* ------------------------------------------------------------------ */

uint8_t                   hal_SolidMaterialCache_747188[4098];
int                       hal_SolidBucketCursor_797E64;
/* Indexed by bucket 2*texture+2 | 1, so up to 4097. In the original image the
 * table ends where hal_SolidMaterialCache_747188 begins. */
struct hal_bucket_entry  *hal_SolidBuckets_743180[4098];
struct hal_command_group  hal_CommandGroups_73DD20[1024];
int                       hal_SolidListCount_743174;

/* Indexed by clamp(depth, 0..511), optionally | 0x200, so up to 1023. */
int                       hal_TransBucketEntries_741D60[1024];
uint8_t                   hal_TransBucketTags_742D60[1024];
int                       hal_TransBucketCursor_796600;
int                       hal_TransListCount_796654;
struct hal_trans_entry    hal_TransEntryPool_797E80[512];
struct hal_trans_entry   *hal_TransBuckets_796660[1536];
/* hal_ResetBucketState_56BE90 hands out the base and the builders advance one
 * entry per face or sprite with no bound. */
struct hal_bucket_entry   hal_BucketEntryPool_790840[3000];

int                       hal_TransCount_7905D8;
int                       hal_ViewportCount_73D7BC;

int                       hal_OverlayCommandCount_73DD00;
int                       hal_OverlayCommands_7481A0[64];
struct hal_overlay_trans_entry hal_OverlayTransPool_7905E0[64];

/* Default billboard quad colour: opaque white, used when sprite flag 0x200
 * (per-sprite colour) is clear. */
int hal_DefaultSpriteColor_63B008 = (int)0xFFFFFFFFu;

/* Debug cursor position, reset to (16, 16) by FlushDebugText and InitDebugFont. */
int16_t hal_DebugCursorX_73D7A6 = 16;
int16_t hal_DebugCursorY_73D7A8 = 16;

int                       hal_CurrentFrameId_790814;
uint8_t                   hal_CurrentFrameTag_797E60;

int                       hal_ObjectCount_73D7B0;
int                       hal_TriangleCount_73D7B4;
int                       hal_HeightmapTileCount_73D7B8;
int                       hal_VertexCount_797E68;

float                     hal_ObjectDepthNorm_743164;
float                     hal_ObjectNearRatio_7482A0;

struct hal_viewport_info  hal_ViewportInfos_73DC00[16];
struct hal_transform_pair *hal_TransformCursor_73D7C4;
uint8_t                   hal_NeedsBorderClear_6D0220;
uint8_t                   hal_BorderClearFlag_79082E;

/* Read-only constant in the original (row-major {1,0,0, 0,1,0, 0,0,1, 0,0,0}). */
struct math_matrix4x3 hal_IdentityMatrix_63B010 = {
    { 1.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 1.0f,
      0.0f, 0.0f, 0.0f }
};

/* Read by EmitRenderMode when objectFlags bits 22..24 select a dither mode.
 * Defined in hal_state.c. */
extern const int hal_DitherModeTable_63AFF4[8];

/* ------------------------------------------------------------------ */
/*  Frame-reset helpers                                                */
/* ------------------------------------------------------------------ */

void __stdcall hal_ResetBucketTables_56A2F0(void) {
    memset(hal_SolidMaterialCache_747188, 0, sizeof(hal_SolidMaterialCache_747188));
    memset(hal_TransBucketTags_742D60, 0, sizeof(hal_TransBucketTags_742D60));
    hal_CurrentFrameTag_797E60 = 1;
    hal_SolidBucketCursor_797E64 = 0;
    hal_TransBucketCursor_796600 = 0;
}

void hal_ClearFrameState_56A1C0(void) {
    hal_ViewportCount_73D7BC = 0;
    hal_SolidListCount_743174 = 0;
    hal_TransListCount_796654 = 0;
    hal_OverlayCommandCount_73DD00 = 0;
    hal_TransCount_7905D8 = 0;
    memset(hal_TransBuckets_796660, 0, sizeof(hal_TransBuckets_796660));
}

void *hal_ResetBucketState_56BE90(void) {
    int solidCursor;
    int transCursor;
    int remaining;

    if (!++hal_CurrentFrameTag_797E60) {
        hal_CurrentFrameTag_797E60 = 1;
    }
    solidCursor = hal_SolidBucketCursor_797E64;
    transCursor = hal_TransBucketCursor_796600;
    remaining = 32;
    do {
        hal_SolidMaterialCache_747188[solidCursor++] = 0;
        if (solidCursor == 4098) {
            solidCursor = 0;
        }
        hal_TransBucketTags_742D60[transCursor++] = 0;
        if (transCursor == 1024) {
            transCursor = 0;
        }
        --remaining;
    } while (remaining);
    hal_TransBucketCursor_796600 = transCursor;
    hal_SolidBucketCursor_797E64 = solidCursor;
    return hal_BucketEntryPool_790840;
}

/* ------------------------------------------------------------------ */
/*  Object prologue helpers                                            */
/* ------------------------------------------------------------------ */

int __fastcall hal_StampFrameId_56BFE0(struct hal_object *object) {
    int result = hal_CurrentFrameId_790814;
    object->frameId = hal_CurrentFrameId_790814;
    return result;
}

void __fastcall hal_InitObjectBuffers_56BFA0(struct hal_object *object) {
    unsigned int flags;

    hal_StampFrameId_56BFE0(object);
    if ((object->flags & 8) != 0) {
        hal_FirstBlockCellPtr_741D40 =
            (struct hal_command_block **)&object->cachedBlocks;
        hal_LastBlockCellPtr_743160 =
            (struct hal_command_block **)&object->cachedDrawList;
        object->cachedBlocks = 0;
        flags = object->flags;
        HAL_LOBYTE(flags) = (uint8_t)(flags | 0x10);
        object->cachedDrawList = 0;
        object->flags = flags;
    }
}

void __fastcall hal_SetObjectDistance_56BFF0(struct hal_scene_view *view,
                                             float distance) {
    hal_ObjectDepthNorm_743164 = (distance - view->nearClip) /
                                 (view->farClip - view->nearClip);
    hal_ObjectNearRatio_7482A0 = view->nearClip / distance;
}

/* ------------------------------------------------------------------ */
/*  Test-only: reset every command-buffer global to power-up state    */
/* ------------------------------------------------------------------ */

void hal_test_ResetCommandBuffer(void) {
    memset(hal_VertexBuffers_743168, 0, sizeof(hal_VertexBuffers_743168));
    hal_LastBlockCell_73D7D8 = 0;
    hal_LastBlockCellPtr_743160 = &hal_LastBlockCell_73D7D8;
    hal_FirstBlockCellPtr_741D40 = &hal_VertexBuffers_743168[0];
    hal_CommandBlockEnd_7ACE80 = 0;
    memset(hal_OldBlockLists_73D7E0, 0, sizeof(hal_OldBlockLists_73D7E0));
    hal_OldBlockListCount_73D7C0 = 0;
    hal_RenderCmdPtr_73D7C8 = 0;
    hal_DrawListTail_73DBE0 = 0;
    memset(hal_ViewportInfos_73DC00, 0, sizeof(hal_ViewportInfos_73DC00));
    hal_TransformCursor_73D7C4 = 0;
    hal_NeedsBorderClear_6D0220 = 0;

    memset(hal_SolidMaterialCache_747188, 0, sizeof(hal_SolidMaterialCache_747188));
    hal_SolidBucketCursor_797E64 = 0;
    memset(hal_SolidBuckets_743180, 0, sizeof(hal_SolidBuckets_743180));
    memset(hal_CommandGroups_73DD20, 0, sizeof(hal_CommandGroups_73DD20));
    hal_SolidListCount_743174 = 0;

    memset(hal_TransBucketEntries_741D60, 0, sizeof(hal_TransBucketEntries_741D60));
    memset(hal_TransBucketTags_742D60, 0, sizeof(hal_TransBucketTags_742D60));
    hal_TransBucketCursor_796600 = 0;
    hal_TransListCount_796654 = 0;
    memset(hal_TransEntryPool_797E80, 0, sizeof(hal_TransEntryPool_797E80));
    memset(hal_TransBuckets_796660, 0, sizeof(hal_TransBuckets_796660));
    memset(hal_BucketEntryPool_790840, 0, sizeof(hal_BucketEntryPool_790840));

    hal_TransCount_7905D8 = 0;
    hal_ViewportCount_73D7BC = 0;
    hal_OverlayCommandCount_73DD00 = 0;
    memset(hal_OverlayCommands_7481A0, 0, sizeof(hal_OverlayCommands_7481A0));
    hal_CurrentFrameId_790814 = 0;
    hal_CurrentFrameTag_797E60 = 0;
    hal_ObjectCount_73D7B0 = 0;
    hal_TriangleCount_73D7B4 = 0;
    hal_HeightmapTileCount_73D7B8 = 0;
    hal_VertexCount_797E68 = 0;
    hal_ObjectDepthNorm_743164 = 0.0f;
    hal_ObjectNearRatio_7482A0 = 0.0f;
}
