/**
 * @file hal_command_emit.c
 * @brief Record writers for the command buffer: material state, clears,
 *        render mode, geometry, billboards and overlay layers.
 *
 * Every writer checks that the record fits in the current block; if it does
 * not, it writes the 0xFF chain byte and continues in a fresh block. Bytes a
 * record does not assign stay as the heap left them, so records are never
 * cleared before they are filled.
 *
 * Original source: hal.c. hal_EmitSetTexture_57C4E0,
 * hal_EmitRenderSetup_57C590 and hal_EmitTransRenderSetup_57C650 sit past the
 * glide and d3d objects in the binary; their object file is unknown.
 */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "hal/command.h"
#include "hal/state.h"
#include "hal/texture.h"
#include "hal/types.h"
#include "internal/hal_command_internal.h"

extern struct hal_material hal_Materials_79AE80[2048];

/* Scissor edges. */
int16_t hal_ClipLeft_743170;
int16_t hal_ClipTop_74317A;
int16_t hal_ClipRight_743178;
int16_t hal_ClipBottom_74818C;

/* Border-clear rectangle and colour, set by hal_SetBorderClearGeometry_56E2C0. */
uint16_t hal_BorderClearLeft_790822;
uint16_t hal_BorderClearTop_790824;
uint16_t hal_BorderClearRight_790826;
uint16_t hal_BorderClearBottom_790828;
uint8_t  hal_BorderClearR_79082A;
uint8_t  hal_BorderClearG_79082B;
uint8_t  hal_BorderClearB_79082C;

/* World->view->projection matrix state, owned by hal and read by d3d.lib when
 * it transforms geometry. The binary's data starts both at 0xFFFFFFFF; here
 * they start zeroed. */
struct math_matrix4x4  d3d_WorldViewProjMatrix_6D18B0;
struct math_matrix4x4 *d3d_ViewProjMatrix_6D151C = NULL;

extern struct hal_clip_region_list *hal_ClipRegionList_6D01D8;
extern struct hal_display_state hal_DisplayState_7907E0;
extern struct hal_render_state  hal_RenderState_790818;

/* ================================================================== */
/*  Border-clear geometry setter                                       */
/* ================================================================== */

char __fastcall hal_SetBorderClearGeometry_56E2C0(int unused,
                                                  uint16_t left,
                                                  uint16_t top,
                                                  uint16_t right,
                                                  uint16_t bottom,
                                                  uint8_t r,
                                                  uint8_t g,
                                                  uint8_t b) {
    (void)unused;
    hal_BorderClearLeft_790822 = left;
    hal_BorderClearR_79082A = r;
    hal_BorderClearTop_790824 = top;
    hal_BorderClearG_79082B = g;
    hal_BorderClearB_79082C = b;
    hal_BorderClearFlag_79082E = 1;
    hal_BorderClearRight_790826 = right;
    hal_BorderClearBottom_790828 = bottom;
    return 1;
}

/* ================================================================== */
/*  Material state records                                             */
/* ================================================================== */

void *__fastcall hal_EmitSetTexture_57C4E0(struct hal_cmd_material *cmdPtr,
                                           uint16_t materialIndex,
                                           char emitFlags) {
    struct hal_cmd_material *matCmd;
    struct hal_cmd_flag *envCmd;
    struct hal_cmd_flag *envEnd;

    matCmd = cmdPtr;
    if ((uintptr_t)&matCmd[1] > hal_CommandBlockEnd_7ACE80) {
        matCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        matCmd = (struct hal_cmd_material *)hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)matCmd + 4095);
    }
    matCmd->header.id = (uint8_t)HAL_CMD_SET_TEXTURE;
    matCmd->materialIndex = materialIndex;
    envCmd = (struct hal_cmd_flag *)&matCmd[1];
    envEnd = envCmd + 1;
    if ((emitFlags & 2) != 0) {
        if ((uintptr_t)envEnd > hal_CommandBlockEnd_7ACE80) {
            envCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            envCmd = (struct hal_cmd_flag *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)envCmd + 4095);
        }
        envCmd->header.id = (uint8_t)HAL_CMD_TEX_ENV;
        envCmd->value = 0;
        envCmd->param2 = (uint8_t)(emitFlags & 1);
        return &envCmd[1];
    } else {
        if ((uintptr_t)envEnd > hal_CommandBlockEnd_7ACE80) {
            envCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            envCmd = (struct hal_cmd_flag *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)envCmd + 4095);
        }
        envCmd->header.id = (uint8_t)HAL_CMD_TEX_ENV;
        envCmd->value = 1;
        envCmd->param2 = (uint8_t)(emitFlags & 1);
        return &envCmd[1];
    }
}

void *__fastcall hal_EmitRenderSetup_57C590(struct hal_cmd_zbuffer *cmdPtr,
                                            int objectFlags,
                                            uint16_t materialIndex,
                                            char emitFlags) {
    struct hal_command_block *block0;
    struct hal_cmd_material *cmd;
    struct hal_command_block *block1;
    struct hal_command_block *block2;

    if ((uintptr_t)&cmdPtr[1] > hal_CommandBlockEnd_7ACE80) {
        cmdPtr->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        block0 = hal_AllocCommandBlock_569E70();
        cmdPtr = (struct hal_cmd_zbuffer *)block0->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block0->data[4095];
    }
    cmdPtr->zWrite = (uint8_t)((objectFlags & 0x20000) == 0);
    cmdPtr->header.id = (uint8_t)HAL_CMD_ZBUFFER;
    cmdPtr->zTest = (uint8_t)((objectFlags & 0x40000) == 0);
    cmd = (struct hal_cmd_material *)&cmdPtr[1];
    if ((emitFlags & 4) != 0) {
        if ((uintptr_t)&cmd[1] > hal_CommandBlockEnd_7ACE80) {
            cmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            block1 = hal_AllocCommandBlock_569E70();
            cmd = (struct hal_cmd_material *)block1->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block1->data[4095];
        }
        cmd->header.id = (uint8_t)HAL_CMD_CLEAR_TEXTURE;
        cmd->materialIndex = materialIndex;
        ++cmd;
    }
    if ((uintptr_t)&cmd[1] > hal_CommandBlockEnd_7ACE80) {
        cmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        block2 = hal_AllocCommandBlock_569E70();
        cmd = (struct hal_cmd_material *)block2->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block2->data[4095];
    }
    cmd->header.id = (uint8_t)HAL_CMD_BLEND_MODE;
    cmd->param = 0;
    return &cmd[1];
}

void *__fastcall hal_EmitTransRenderSetup_57C650(struct hal_cmd_zbuffer *cmdPtr,
                                                 int objectFlags,
                                                 uint16_t materialIndex,
                                                 char emitFlags) {
    struct hal_command_block *block0;
    struct hal_cmd_material *cmd;
    struct hal_command_block *block1;
    struct hal_command_block *block2;

    if ((uintptr_t)&cmdPtr[1] > hal_CommandBlockEnd_7ACE80) {
        cmdPtr->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        block0 = hal_AllocCommandBlock_569E70();
        cmdPtr = (struct hal_cmd_zbuffer *)block0->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block0->data[4095];
    }
    cmdPtr->header.id = (uint8_t)HAL_CMD_ZBUFFER;
    cmdPtr->zWrite = 0;
    cmdPtr->zTest = (uint8_t)((objectFlags & 0x40000) == 0);
    cmd = (struct hal_cmd_material *)&cmdPtr[1];
    if ((emitFlags & 4) != 0) {
        if ((uintptr_t)&cmd[1] > hal_CommandBlockEnd_7ACE80) {
            cmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            block1 = hal_AllocCommandBlock_569E70();
            cmd = (struct hal_cmd_material *)block1->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block1->data[4095];
        }
        cmd->header.id = (uint8_t)HAL_CMD_CLEAR_TEXTURE;
        cmd->materialIndex = materialIndex;
        ++cmd;
    }
    if ((uintptr_t)&cmd[1] > hal_CommandBlockEnd_7ACE80) {
        cmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        block2 = hal_AllocCommandBlock_569E70();
        cmd = (struct hal_cmd_material *)block2->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&block2->data[4095];
    }
    cmd->header.id = (uint8_t)HAL_CMD_BLEND_MODE;
    cmd->param = 1;
    return &cmd[1];
}

void *__fastcall hal_EmitMaterialCmd_56BEF0(void *cmdPtr,
                                            uint16_t materialIndex,
                                            int objectFlags,
                                            char emitFlags) {
    struct hal_cmd_zbuffer *cursor;

    if ((hal_Materials_79AE80[materialIndex].type & 1) == 0 ||
        (emitFlags & 4) != 0) {
        return hal_EmitRenderSetup_57C590((struct hal_cmd_zbuffer *)cmdPtr, objectFlags,
                                          materialIndex,
                                          (char)(emitFlags | 4));
    }
    cursor = (struct hal_cmd_zbuffer *)hal_EmitSetTexture_57C4E0((struct hal_cmd_material *)cmdPtr,
                                                                 materialIndex, emitFlags);
    return hal_EmitRenderSetup_57C590(cursor, objectFlags, materialIndex,
                                      emitFlags);
}

void *__fastcall hal_EmitTransMaterial_56BF40(void *cmdPtr,
                                              uint16_t materialIndex,
                                              int objectFlags,
                                              int emitFlags) {
    struct hal_cmd_zbuffer *cursor;

    if ((hal_Materials_79AE80[materialIndex].type & 1) == 0 ||
        (emitFlags & 4) != 0) {
        return hal_EmitTransRenderSetup_57C650((struct hal_cmd_zbuffer *)cmdPtr, objectFlags,
                                               materialIndex,
                                               (char)(emitFlags | 5));
    }
    cursor = (struct hal_cmd_zbuffer *)hal_EmitSetTexture_57C4E0((struct hal_cmd_material *)cmdPtr,
                                                                 materialIndex,
                                                                 (char)(emitFlags | 1));
    return hal_EmitTransRenderSetup_57C650(cursor, objectFlags, materialIndex,
                                           (char)(emitFlags | 1));
}

/* ================================================================== */
/*  Clears                                                             */
/* ================================================================== */

void *__fastcall hal_EmitClearCommands_56DDA0(void *cmdPtr,
                                              char clearColorEnabled,
                                              char clearDepthEnabled) {
    struct hal_cmd_clip *clipCmd;
    struct hal_clip_region_list *regionList;
    int16_t backHeight;
    uint16_t *regionRight;
    uint16_t right;
    int16_t bottom;
    uint16_t top;
    struct hal_cmd_clear *clearCmd;
    struct hal_clip_region_list *regionListSaved;
    uint16_t left;
    int regionIdx;
    struct hal_clip_rect fallbackRect;
    struct hal_clip_region_list fallbackList;

    clipCmd = (struct hal_cmd_clip *)cmdPtr;
    regionList = hal_ClipRegionList_6D01D8;
    backHeight = hal_DisplayState_7907E0.backHeight;
    if (hal_ClipRegionList_6D01D8) {
        regionListSaved = hal_ClipRegionList_6D01D8;
    } else {
        fallbackRect.left = hal_ClipLeft_743170;
        fallbackRect.right = hal_ClipRight_743178;
        fallbackRect.top = (uint16_t)(hal_ClipTop_74317A - hal_DisplayState_7907E0.backHeight);
        fallbackList.regions = &fallbackRect;
        regionList = &fallbackList;
        fallbackRect.bottom = (uint16_t)(hal_ClipBottom_74818C - hal_DisplayState_7907E0.backHeight);
        fallbackList.count = 1;
        regionListSaved = &fallbackList;
    }
    regionIdx = 0;
    if (regionList->count) {
        regionRight = &regionList->regions->right;
        while (1) {
            right = *regionRight;
            bottom = (int16_t)(backHeight + regionRight[1]);
            left = *(regionRight - 2);
            if ((int)left <= (int)hal_ClipLeft_743170) {
                left = (uint16_t)hal_ClipLeft_743170;
            }
            top = (uint16_t)(backHeight + *(regionRight - 1));
            if ((int)top <= (int)hal_ClipTop_74317A) {
                top = (uint16_t)hal_ClipTop_74317A;
            }
            if ((int)right >= (int)hal_ClipRight_743178) {
                right = (uint16_t)hal_ClipRight_743178;
            }
            if ((int)(uint16_t)bottom >= (int)hal_ClipBottom_74818C) {
                bottom = hal_ClipBottom_74818C;
            }
            if ((uintptr_t)&clipCmd[1] > hal_CommandBlockEnd_7ACE80) {
                clipCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                clipCmd = (struct hal_cmd_clip *)hal_AllocCommandBlock_569E70()->data;
                hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)clipCmd + 4095);
            }
            clipCmd->header.id = (uint8_t)HAL_CMD_CLIP_RECT;
            clipCmd->left = left;
            clipCmd->top = top;
            clipCmd->right = right;
            clipCmd->bottom = bottom;
            clipCmd->nearClip = 0.5f;
            clipCmd->farClip = 1.0f;
            clearCmd = (struct hal_cmd_clear *)&clipCmd[1];
            if ((uintptr_t)&clearCmd[1] > hal_CommandBlockEnd_7ACE80) {
                clearCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                clearCmd = (struct hal_cmd_clear *)hal_AllocCommandBlock_569E70()->data;
                hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)clearCmd + 4095);
            }
            clearCmd->header.id = (uint8_t)HAL_CMD_CLEAR;
            clearCmd->clearTarget = clearColorEnabled;
            clearCmd->clearZBuffer = clearDepthEnabled;
            clearCmd->r = hal_RenderState_790818.clearColor.r;
            clearCmd->g = hal_RenderState_790818.clearColor.g;
            clearCmd->b = hal_RenderState_790818.clearColor.b;
            clearCmd->a = 0xFF;
            clipCmd = (struct hal_cmd_clip *)&clearCmd[1];
            regionRight += 4;
            if ((uint32_t)++regionIdx >= (uint32_t)regionListSaved->count) {
                break;
            }
            backHeight = hal_DisplayState_7907E0.backHeight;
        }
    }
    return clipCmd;
}

/** @brief Emit the letterbox clears around the border-clear rectangle. */
void *__fastcall hal_EmitBorderClearCommands_56DF80(void *cmdPtr) {
    struct hal_cmd_clip *clipCmd;
    uint8_t colorR;
    int16_t backHeight;
    uint16_t borderTop;
    struct hal_cmd_clear *topClear;
    int16_t bottomEdge;
    struct hal_cmd_clear *bottomClear;
    struct hal_cmd_clear *leftClear;
    int16_t backHeightLeft;
    uint16_t borderBottomLeft;
    struct hal_cmd_clear *rightClear;
    int16_t backHeightRight;
    uint16_t borderBottomRight;
    uint8_t colorG;
    uint8_t colorB;

    clipCmd = (struct hal_cmd_clip *)cmdPtr;
    colorR = hal_BorderClearR_79082A;
    colorG = hal_BorderClearG_79082B;
    colorB = hal_BorderClearB_79082C;
    if (hal_BorderClearTop_790824) {
        if ((uintptr_t)cmdPtr + 20 > hal_CommandBlockEnd_7ACE80) {
            *(uint8_t *)cmdPtr = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            clipCmd = (struct hal_cmd_clip *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)clipCmd + 4095);
        }
        clipCmd->header.id = (uint8_t)HAL_CMD_CLIP_RECT;
        clipCmd->left = 0;
        clipCmd->top = (uint16_t)hal_DisplayState_7907E0.backHeight;
        clipCmd->right = (uint16_t)(hal_DisplayState_7907E0.width - 1);
        backHeight = hal_DisplayState_7907E0.backHeight;
        borderTop = hal_BorderClearTop_790824;
        clipCmd->nearClip = 0.5f;
        clipCmd->farClip = 1.0f;
        clipCmd->bottom = (int16_t)(borderTop + backHeight);
        topClear = (struct hal_cmd_clear *)&clipCmd[1];
        if ((uintptr_t)&topClear[1] > hal_CommandBlockEnd_7ACE80) {
            topClear->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            topClear = (struct hal_cmd_clear *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)topClear + 4095);
        }
        topClear->header.id = (uint8_t)HAL_CMD_CLEAR;
        topClear->clearTarget = 1;
        topClear->clearZBuffer = 0;
        topClear->r = colorR;
        topClear->g = colorG;
        topClear->b = colorB;
        topClear->a = 0xFF;
        clipCmd = (struct hal_cmd_clip *)&topClear[1];
    }
    if (hal_BorderClearBottom_790828 < hal_DisplayState_7907E0.height) {
        if ((uintptr_t)&clipCmd[1] > hal_CommandBlockEnd_7ACE80) {
            clipCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            clipCmd = (struct hal_cmd_clip *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)clipCmd + 4095);
        }
        clipCmd->header.id = (uint8_t)HAL_CMD_CLIP_RECT;
        clipCmd->left = 0;
        clipCmd->top = (uint16_t)(hal_DisplayState_7907E0.backHeight + hal_BorderClearBottom_790828);
        clipCmd->right = (uint16_t)(hal_DisplayState_7907E0.width - 1);
        bottomEdge = (int16_t)(hal_DisplayState_7907E0.backHeight + hal_DisplayState_7907E0.height);
        clipCmd->nearClip = 0.5f;
        clipCmd->farClip = 1.0f;
        bottomClear = (struct hal_cmd_clear *)&clipCmd[1];
        clipCmd->bottom = (int16_t)(bottomEdge - 1);
        if ((uintptr_t)&bottomClear[1] > hal_CommandBlockEnd_7ACE80) {
            bottomClear->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            bottomClear = (struct hal_cmd_clear *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)bottomClear + 4095);
        }
        bottomClear->header.id = (uint8_t)HAL_CMD_CLEAR;
        bottomClear->clearTarget = 1;
        bottomClear->clearZBuffer = 0;
        bottomClear->r = colorR;
        bottomClear->g = colorG;
        bottomClear->b = colorB;
        bottomClear->a = 0xFF;
        clipCmd = (struct hal_cmd_clip *)&bottomClear[1];
    }
    if (hal_BorderClearLeft_790822) {
        if ((uintptr_t)&clipCmd[1] > hal_CommandBlockEnd_7ACE80) {
            clipCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            clipCmd = (struct hal_cmd_clip *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)clipCmd + 4095);
        }
        clipCmd->header.id = (uint8_t)HAL_CMD_CLIP_RECT;
        clipCmd->left = 0;
        leftClear = (struct hal_cmd_clear *)&clipCmd[1];
        clipCmd->top = (uint16_t)(hal_DisplayState_7907E0.backHeight + hal_BorderClearTop_790824 + 1);
        clipCmd->right = hal_BorderClearLeft_790822;
        backHeightLeft = hal_DisplayState_7907E0.backHeight;
        borderBottomLeft = hal_BorderClearBottom_790828;
        clipCmd->nearClip = 0.5f;
        clipCmd->farClip = 1.0f;
        clipCmd->bottom = (int16_t)(backHeightLeft + borderBottomLeft);
        if ((uintptr_t)&leftClear[1] > hal_CommandBlockEnd_7ACE80) {
            leftClear->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            leftClear = (struct hal_cmd_clear *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)leftClear + 4095);
        }
        leftClear->header.id = (uint8_t)HAL_CMD_CLEAR;
        leftClear->clearTarget = 1;
        leftClear->clearZBuffer = 0;
        leftClear->r = colorR;
        leftClear->g = colorG;
        leftClear->b = colorB;
        leftClear->a = 0xFF;
        clipCmd = (struct hal_cmd_clip *)&leftClear[1];
    }
    if (hal_BorderClearRight_790826 < hal_DisplayState_7907E0.width) {
        if ((uintptr_t)&clipCmd[1] > hal_CommandBlockEnd_7ACE80) {
            clipCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            clipCmd = (struct hal_cmd_clip *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)clipCmd + 4095);
        }
        clipCmd->header.id = (uint8_t)HAL_CMD_CLIP_RECT;
        clipCmd->left = hal_BorderClearRight_790826;
        rightClear = (struct hal_cmd_clear *)&clipCmd[1];
        clipCmd->top = (uint16_t)(hal_DisplayState_7907E0.backHeight + hal_BorderClearTop_790824 + 1);
        clipCmd->right = (uint16_t)(hal_DisplayState_7907E0.width - 1);
        backHeightRight = hal_DisplayState_7907E0.backHeight;
        borderBottomRight = hal_BorderClearBottom_790828;
        clipCmd->nearClip = 0.5f;
        clipCmd->farClip = 1.0f;
        clipCmd->bottom = (int16_t)(backHeightRight + borderBottomRight);
        if ((uintptr_t)&rightClear[1] > hal_CommandBlockEnd_7ACE80) {
            rightClear->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            rightClear = (struct hal_cmd_clear *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)rightClear + 4095);
        }
        rightClear->header.id = (uint8_t)HAL_CMD_CLEAR;
        rightClear->clearTarget = 1;
        rightClear->clearZBuffer = 0;
        rightClear->r = colorR;
        rightClear->g = colorG;
        rightClear->b = colorB;
        rightClear->a = 0xFF;
        return &rightClear[1];
    }
    return clipCmd;
}

/* ================================================================== */
/*  Render mode                                                        */
/* ================================================================== */

void *__fastcall hal_EmitRenderMode_56A330(struct hal_cmd_rendermode *cmdPtr,
                                           unsigned int objectFlags,
                                           struct hal_scene_view *view) {
    unsigned int renderFlags;
    struct hal_cmd_rendermode *command;
    uint8_t ditherMode;
    struct hal_cmd_rendermode *recordEnd;
    struct hal_cmd_rendermode *nextCmd;

    renderFlags = (objectFlags >> 15) & 1;
    command = cmdPtr;
    if ((objectFlags & 0x80000) != 0) {
        HAL_LOWORD(renderFlags) = (uint16_t)(renderFlags | 2);
    }
    if ((objectFlags & 0x10000) == 0 && hal_RenderState_790818.fogEnabled) {
        HAL_LOWORD(renderFlags) = (uint16_t)(renderFlags | 4);
    }
    if ((objectFlags & 0x1C00000) != 0) {
        ditherMode = (uint8_t)hal_DitherModeTable_63AFF4[(objectFlags >> 22) & 7];
    } else {
        ditherMode = (uint8_t)hal_DisplayState_7907E0.ditherMode;
    }
    recordEnd = command + 1;
    if (view) {
        if ((uintptr_t)recordEnd > hal_CommandBlockEnd_7ACE80) {
            command->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            command = (struct hal_cmd_rendermode *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)command + 4095);
        }
        command->header.id  = (uint8_t)HAL_CMD_RENDER_MODE;
        command->flags      = (uint16_t)renderFlags;
        command->ditherMode = ditherMode;
        command->depthNorm  = hal_ObjectDepthNorm_743164;
        command->nearRatio  = hal_ObjectNearRatio_7482A0;
        nextCmd = command + 1;
        nextCmd[-1].nearClip = view->nearClip;
        nextCmd[-1].farClip  = view->farClip;
    } else {
        if ((uintptr_t)recordEnd > hal_CommandBlockEnd_7ACE80) {
            command->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            command = (struct hal_cmd_rendermode *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)command + 4095);
        }
        command->header.id  = (uint8_t)HAL_CMD_RENDER_MODE;
        command->flags      = (uint16_t)renderFlags;
        command->ditherMode = ditherMode;
        command->depthNorm  = hal_ObjectDepthNorm_743164;
        command->nearRatio  = hal_ObjectNearRatio_7482A0;
        command->nearClip   = 0.2f;
        command->farClip    = 1.0f;
        return &command[1];
    }
    return nextCmd;
}

/* ================================================================== */
/*  Object dispatch                                                    */
/* ================================================================== */

char __fastcall hal_EmitObjectCommands_56C020(struct math_matrix4x3 *worldMatrix,
                                              struct math_matrix4x3 *localMatrix,
                                              struct hal_object *object,
                                              struct hal_scene_view *view) {
    unsigned int flags;
    struct hal_object *cmdSource;
    unsigned int sourceFlags;
    struct hal_object *uncacheTarget;
    unsigned int cacheFlags;
    unsigned int ownCacheFlags;
    int solidListNum;
    int solidGroupIdx;
    struct hal_transform_pair *transformSlot;
    int objectDepth;
    int transListNum;
    int transBucketSlot;
    int transEntryIdx;
    struct hal_trans_entry *prevHead;
    struct hal_trans_entry *newTransEntry;
    struct hal_transform_pair *transTransformSlot;

    ++hal_ObjectCount_73D7B0;
    flags = object->flags;
    if ((flags & 4) == 0) {
        if ((flags & 8) != 0 && (flags & 0x10) != 0) {
            if ((flags & 0x260) == 0) {
                cmdSource = object;
                goto LABEL_20;
            }
            cacheFlags = object->cacheFlags;
            if ((cacheFlags & 0x20000000) != 0) {
                object->cacheFlags = cacheFlags & 0xDFFFFFFF;
                return 1;
            }
            object->cacheFlags = cacheFlags & 0xBFFFFFFF;
            hal_UncacheObject_56E970(object);
            object->cacheFlags |= 0x20000000u;
        } else {
            ownCacheFlags = object->cacheFlags;
            if ((ownCacheFlags & 0x20000000) != 0) {
                object->cacheFlags = ownCacheFlags & 0xDFFFFFFF;
                if (hal_CurrentFrameId_790814 == object->frameId) {
                    cmdSource = object->indirectObject;
                    goto LABEL_20;
                }
            }
        }
        return hal_BuildObjectCommands_56C280(worldMatrix, localMatrix, object, view);
    }
    cmdSource = object->indirectObject;
    if (hal_CurrentFrameId_790814 != cmdSource->frameId) {
        sourceFlags = cmdSource->flags;
        if ((sourceFlags & 0x10) == 0) {
            if (!hal_BuildObjectCommands_56C280(worldMatrix, localMatrix, cmdSource, view)) {
                return 0;
            }
            cmdSource->cacheFlags |= 0x20000000u;
            return 1;
        }
        if ((sourceFlags & 0x260) != 0) {
            uncacheTarget = object->indirectObject;
            cmdSource->cacheFlags &= ~0x40000000u;
            hal_UncacheObject_56E970(uncacheTarget);
            cmdSource->cacheFlags |= 0x20000000u;
            return hal_BuildObjectCommands_56C280(worldMatrix, localMatrix, cmdSource, view);
        }
    }
LABEL_20:
    if (cmdSource->solidCmdList) {
        if ((unsigned int)hal_SolidListCount_743174 >= 0x400u) {
            _assert("hal_solidlist_num<MAX_SOLID_LISTS", "hal.c", 1572);
        }
        solidListNum = hal_SolidListCount_743174;
        solidGroupIdx = hal_SolidListCount_743174;
        hal_CommandGroups_73DD20[solidGroupIdx].commandList = (int)(uintptr_t)cmdSource->solidCmdList;
        transformSlot = hal_TransformCursor_73D7C4;
        hal_CommandGroups_73DD20[solidGroupIdx].world = hal_TransformCursor_73D7C4;
        hal_CommandGroups_73DD20[solidGroupIdx].local = &transformSlot->local;
        hal_CommandGroups_73DD20[solidGroupIdx].object = object;
        hal_SolidListCount_743174 = solidListNum + 1;
    }
    if (cmdSource->transCmdList) {
        objectDepth = (int)(int64_t)((double)worldMatrix->m[11] * 256.0) / 512;
        if (objectDepth >= 0) {
            if (objectDepth >= 64) {
                objectDepth = 63;
            }
        } else {
            objectDepth = 0;
        }
        transListNum = hal_TransListCount_796654;
        if (hal_TransListCount_796654 >= 512) {
            _assert("hal_translist_num<MAX_TRANS_LISTS", "hal.c", 1586);
            transListNum = hal_TransListCount_796654;
        }
        transBucketSlot = objectDepth + 96 * hal_ViewportCount_73D7BC;
        transEntryIdx = transListNum;
        prevHead = hal_TransBuckets_796660[transBucketSlot];
        newTransEntry = &hal_TransEntryPool_797E80[transListNum];
        hal_TransBuckets_796660[transBucketSlot] = newTransEntry;
        newTransEntry->next = prevHead;
        hal_TransEntryPool_797E80[transEntryIdx].commandList = (int)(uintptr_t)cmdSource->transCmdList;
        transTransformSlot = hal_TransformCursor_73D7C4;
        hal_TransEntryPool_797E80[transEntryIdx].world = hal_TransformCursor_73D7C4;
        hal_TransEntryPool_797E80[transEntryIdx].local = &transTransformSlot->local;
        hal_TransEntryPool_797E80[transEntryIdx].object = (void *)object;
        hal_TransEntryPool_797E80[transEntryIdx].noSolidPass =
            (uint8_t)(cmdSource->solidCmdList == 0);
        hal_TransListCount_796654 = transListNum + 1;
    }
    return 1;
}

/* ================================================================== */
/*  Geometry                                                           */
/* ================================================================== */

unsigned int __fastcall hal_EmitGeometry_56A430(void **cmdPtrRef,
                                                unsigned int *submesh,
                                                struct hal_object *object,
                                                char prevFlags,
                                                struct hal_scene_view *view) {
    unsigned int packedOffsets;
    uint16_t *vtxIndices;
    int normalOffset;
    const struct hal_vertex_color *colorData;
    uint8_t *data;
    uint16_t *normalData;
    unsigned int subFlags;
    int16_t *quadUV;
    int quadColorMode;
    uint8_t *quadUVSharedEnd;
    uint8_t *quadUVEndAll;
    uint8_t *quadUVEndNormals;
    uint8_t *quadUVEndColors;
    unsigned int quadColorModeNoUV;
    int16_t *triUV;
    int triColorMode;
    double lastUV;
    uint8_t *triUVEnd;
    uint8_t *triUVSharedEnd;
    unsigned int triColorModeNoUV;
    uint16_t lastNormal;
    struct hal_vertex_color lastColor;
    struct hal_cmd_flag *cullCmd;
    struct hal_cmd_tri_ext *triExtCmd;
    struct hal_cmd_tri_simple *triSimpleCmd;
    struct hal_cmd_tri_uv *triUvCmd;
    struct hal_cmd_tri_uv_nocolor *triUvSimpleCmd;
    struct hal_cmd_quad_ext *quadExtCmd;
    struct hal_cmd_quad_simple *quadSimpleCmd;
    struct hal_cmd_quad_uv *quadUvCmd;
    struct hal_cmd_quad_uv_nocolor *quadUvSimpleCmd;

    (void)object;
    (void)view;

    packedOffsets = submesh[1];
    vtxIndices = (uint16_t *)&submesh[(packedOffsets >> 18) & 0x3F];
    normalOffset = (int)((packedOffsets >> 6) & 0x3F);
    colorData = (const struct hal_vertex_color *)&submesh[(packedOffsets >> 12) & 0x3F];
    data = (uint8_t *)*cmdPtrRef;
    normalData = (uint16_t *)&submesh[normalOffset];
    if (((prevFlags ^ *(uint8_t *)submesh) & 0x80u) != 0) {
        if ((uintptr_t)(data + 4) > hal_CommandBlockEnd_7ACE80) {
            *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
        }
        cullCmd = (struct hal_cmd_flag *)data;
        cullCmd->header.id = (uint8_t)HAL_CMD_BACKFACE;
        cullCmd->value = (uint8_t)((*submesh & 0x80) == 0);
        data += 4;
    }
    subFlags = *submesh;
    if ((*submesh & 8) == 0) {
        if ((subFlags & 4) != 0) {
            triUV = (int16_t *)&submesh[submesh[1] & 0x3F];
            triColorMode = (int)(subFlags & 0x30);
            switch (triColorMode) {
                case 16:
                    if ((uintptr_t)(data + 56) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
                    /* One normal repeated, per-vertex colours. */
                    triUvCmd = (struct hal_cmd_tri_uv *)data;
                    triUvCmd->base.header.id = (uint8_t)HAL_CMD_TRIANGLE_UV;
                    triUvCmd->base.flags = (int)*submesh;
                    triUvCmd->base.vtx0 = vtxIndices[0];
                    triUvCmd->base.vtx1 = vtxIndices[1];
                    triUvCmd->base.vtx2 = vtxIndices[2];
                    triUvCmd->base.normals[0] = *normalData;
                    triUvCmd->base.normals[1] = *normalData;
                    triUvCmd->base.normals[2] = *normalData;
                    triUvCmd->vertexColors[0] = colorData[0];
                    triUvCmd->vertexColors[1] = colorData[1];
                    triUvCmd->vertexColors[2] = colorData[2];
                    triUvCmd->u0 = (float)((double)triUV[0] * 0.000244140625f);
                    triUvCmd->v0 = (float)((double)triUV[1] * 0.000244140625f);
                    triUvCmd->u1 = (float)((double)triUV[2] * 0.000244140625f);
                    triUvCmd->v1 = (float)((double)triUV[3] * 0.000244140625f);
                    triUvCmd->u2 = (float)((double)triUV[4] * 0.000244140625f);
                    lastUV = (double)triUV[5];
                    break;
                case 32:
                    if ((subFlags & 0x40) == 0) {
                        if ((uintptr_t)(data + 44) > hal_CommandBlockEnd_7ACE80) {
                            *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                            data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                        }
                        goto LABEL_62;
                    }
                    if ((uintptr_t)(data + 56) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
                    /* Per-vertex normals, one colour repeated. */
                    triUvCmd = (struct hal_cmd_tri_uv *)data;
                    triUvCmd->base.header.id = (uint8_t)HAL_CMD_TRIANGLE_UV;
                    triUvCmd->base.flags = (int)*submesh;
                    triUvCmd->base.vtx0 = vtxIndices[0];
                    triUvCmd->base.vtx1 = vtxIndices[1];
                    triUvCmd->base.vtx2 = vtxIndices[2];
                    triUvCmd->base.normals[0] = normalData[0];
                    triUvCmd->base.normals[1] = normalData[1];
                    triUvCmd->base.normals[2] = normalData[2];
                    triUvCmd->vertexColors[0] = colorData[0];
                    triUvCmd->vertexColors[1] = colorData[0];
                    triUvCmd->vertexColors[2] = colorData[0];
                    triUvCmd->u0 = (float)((double)triUV[0] * 0.000244140625f);
                    triUvCmd->v0 = (float)((double)triUV[1] * 0.000244140625f);
                    triUvCmd->u1 = (float)((double)triUV[2] * 0.000244140625f);
                    triUvCmd->v1 = (float)((double)triUV[3] * 0.000244140625f);
                    triUvCmd->u2 = (float)((double)triUV[4] * 0.000244140625f);
                    lastUV = (double)triUV[5];
                    break;
                case 48:
                    if ((uintptr_t)(data + 56) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
                    triUvCmd = (struct hal_cmd_tri_uv *)data;
                    triUvCmd->base.header.id = (uint8_t)HAL_CMD_TRIANGLE_UV;
                    triUvCmd->base.flags = (int)*submesh;
                    triUvCmd->base.vtx0 = vtxIndices[0];
                    triUvCmd->base.vtx1 = vtxIndices[1];
                    triUvCmd->base.vtx2 = vtxIndices[2];
                    triUvCmd->base.normals[0] = normalData[0];
                    triUvCmd->base.normals[1] = normalData[1];
                    triUvCmd->base.normals[2] = normalData[2];
                    triUvCmd->vertexColors[0] = colorData[0];
                    triUvCmd->vertexColors[1] = colorData[1];
                    triUvCmd->vertexColors[2] = colorData[2];
                    triUvCmd->u0 = (float)((double)triUV[0] * 0.000244140625f);
                    triUvCmd->v0 = (float)((double)triUV[1] * 0.000244140625f);
                    triUvCmd->u1 = (float)((double)triUV[2] * 0.000244140625f);
                    triUvCmd->v1 = (float)((double)triUV[3] * 0.000244140625f);
                    triUvCmd->u2 = (float)((double)triUV[4] * 0.000244140625f);
                    lastUV = (double)triUV[5];
                    break;
                default:
                    if ((uintptr_t)(data + 44) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
LABEL_62:
                    triUvSimpleCmd = (struct hal_cmd_tri_uv_nocolor *)data;
                    triUvSimpleCmd->header.id = (uint8_t)HAL_CMD_TRI_UV_1COLOR;
                    triUvSimpleCmd->flags = (int)*submesh;
                    triUvSimpleCmd->vtx0 = vtxIndices[0];
                    triUvSimpleCmd->vtx1 = vtxIndices[1];
                    triUvSimpleCmd->vtx2 = vtxIndices[2];
                    triUvSimpleCmd->normal = *normalData;
                    triUvSimpleCmd->color = *(const struct hal_color_rgba *)colorData;
                    triUvSimpleCmd->u0 = (float)((double)triUV[0] * 0.000244140625f);
                    triUvSimpleCmd->v0 = (float)((double)triUV[1] * 0.000244140625f);
                    triUvSimpleCmd->u1 = (float)((double)triUV[2] * 0.000244140625f);
                    triUvSimpleCmd->v1 = (float)((double)triUV[3] * 0.000244140625f);
                    triUvSimpleCmd->u2 = (float)((double)triUV[4] * 0.000244140625f);
                    triUVSharedEnd = data + 44;
                    triUvSimpleCmd->v2 = (float)((double)triUV[5] * 0.000244140625f);
                    *cmdPtrRef = triUVSharedEnd;
                    return *submesh;
            }
            triUVEnd = data + 56;
            triUvCmd->v2 = (float)(lastUV * 0.000244140625f);
            *cmdPtrRef = triUVEnd;
            return *submesh;
        }
        triColorModeNoUV = *submesh & 0x30;
        switch (triColorModeNoUV) {
            case 0x10u:
                if ((uintptr_t)(data + 32) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                /* One normal repeated, per-vertex colours. */
                triExtCmd = (struct hal_cmd_tri_ext *)data;
                triExtCmd->base.header.id = (uint8_t)HAL_CMD_TRIANGLE_NOUV;
                triExtCmd->base.flags = (int)*submesh;
                triExtCmd->base.vtx0 = vtxIndices[0];
                triExtCmd->base.vtx1 = vtxIndices[1];
                triExtCmd->base.vtx2 = vtxIndices[2];
                triExtCmd->base.normals[0] = *normalData;
                triExtCmd->base.normals[1] = *normalData;
                lastNormal = *normalData;
                break;
            case 0x20u:
                if ((subFlags & 0x40) == 0) {
                    goto LABEL_69;
                }
                if ((uintptr_t)(data + 32) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                /* Per-vertex normals, one colour repeated. */
                triExtCmd = (struct hal_cmd_tri_ext *)data;
                triExtCmd->base.header.id = (uint8_t)HAL_CMD_TRIANGLE_NOUV;
                triExtCmd->base.flags = (int)*submesh;
                triExtCmd->base.vtx0 = vtxIndices[0];
                triExtCmd->base.vtx1 = vtxIndices[1];
                triExtCmd->base.vtx2 = vtxIndices[2];
                triExtCmd->base.normals[0] = normalData[0];
                triExtCmd->base.normals[1] = normalData[1];
                triExtCmd->base.normals[2] = normalData[2];
                triExtCmd->vertexColors[0] = colorData[0];
                triExtCmd->vertexColors[1] = colorData[0];
                lastColor = colorData[0];
LABEL_83:
                triExtCmd->vertexColors[2] = lastColor;
                *cmdPtrRef = data + 32;
                return *submesh;
            case 0x30u:
                if ((uintptr_t)(data + 32) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                triExtCmd = (struct hal_cmd_tri_ext *)data;
                triExtCmd->base.header.id = (uint8_t)HAL_CMD_TRIANGLE_NOUV;
                triExtCmd->base.flags = (int)*submesh;
                triExtCmd->base.vtx0 = vtxIndices[0];
                triExtCmd->base.vtx1 = vtxIndices[1];
                triExtCmd->base.vtx2 = vtxIndices[2];
                triExtCmd->base.normals[0] = normalData[0];
                triExtCmd->base.normals[1] = normalData[1];
                lastNormal = normalData[2];
                break;
            default:
LABEL_69:
                if ((uintptr_t)(data + 20) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                triSimpleCmd = (struct hal_cmd_tri_simple *)data;
                triSimpleCmd->header.id = (uint8_t)HAL_CMD_TRI_NOUV_1COLOR;
                triSimpleCmd->flags = (int)*submesh;
                triSimpleCmd->vtx0 = vtxIndices[0];
                triSimpleCmd->vtx1 = vtxIndices[1];
                triSimpleCmd->vtx2 = vtxIndices[2];
                triSimpleCmd->normal = *normalData;
                triSimpleCmd->color = *(const struct hal_color_rgba *)colorData;
                *cmdPtrRef = data + 20;
                return *submesh;
        }
        triExtCmd->base.normals[2] = lastNormal;
        triExtCmd->vertexColors[0] = colorData[0];
        triExtCmd->vertexColors[1] = colorData[1];
        lastColor = colorData[2];
        goto LABEL_83;
    }
    if ((subFlags & 4) != 0) {
        quadUV = (int16_t *)&submesh[submesh[1] & 0x3F];
        quadColorMode = (int)(subFlags & 0x30);
        switch (quadColorMode) {
            case 16:
                if ((uintptr_t)(data + 72) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                /* One normal repeated, per-vertex colours. */
                quadUvCmd = (struct hal_cmd_quad_uv *)data;
                quadUvCmd->base.header.id = (uint8_t)HAL_CMD_QUAD_UV_4COLOR;
                quadUVEndColors = data + 72;
                quadUvCmd->base.flags = (int)*submesh;
                quadUvCmd->base.vtx0 = vtxIndices[0];
                quadUvCmd->base.vtx1 = vtxIndices[1];
                quadUvCmd->base.vtx2 = vtxIndices[2];
                quadUvCmd->base.vtx3 = vtxIndices[3];
                quadUvCmd->base.normals[0] = *normalData;
                quadUvCmd->base.normals[1] = *normalData;
                quadUvCmd->base.normals[2] = *normalData;
                quadUvCmd->base.normals[3] = *normalData;
                quadUvCmd->vertexColors[0] = colorData[0];
                quadUvCmd->vertexColors[1] = colorData[1];
                quadUvCmd->vertexColors[2] = colorData[2];
                quadUvCmd->vertexColors[3] = colorData[3];
                quadUvCmd->u0 = (float)((double)quadUV[0] * 0.000244140625f);
                quadUvCmd->v0 = (float)((double)quadUV[1] * 0.000244140625f);
                quadUvCmd->u1 = (float)((double)quadUV[2] * 0.000244140625f);
                quadUvCmd->v1 = (float)((double)quadUV[3] * 0.000244140625f);
                quadUvCmd->u2 = (float)((double)quadUV[4] * 0.000244140625f);
                quadUvCmd->v2 = (float)((double)quadUV[5] * 0.000244140625f);
                quadUvCmd->u3 = (float)((double)quadUV[6] * 0.000244140625f);
                quadUvCmd->v3 = (float)((double)quadUV[7] * 0.000244140625f);
                *cmdPtrRef = quadUVEndColors;
                return *submesh;
            case 32:
                if ((subFlags & 0x40) == 0) {
                    if ((uintptr_t)(data + 52) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
                    goto LABEL_12;
                }
                if ((uintptr_t)(data + 72) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                /* Per-vertex normals, one colour repeated. */
                quadUvCmd = (struct hal_cmd_quad_uv *)data;
                quadUvCmd->base.header.id = (uint8_t)HAL_CMD_QUAD_UV_4COLOR;
                quadUVEndNormals = data + 72;
                quadUvCmd->base.flags = (int)*submesh;
                quadUvCmd->base.vtx0 = vtxIndices[0];
                quadUvCmd->base.vtx1 = vtxIndices[1];
                quadUvCmd->base.vtx2 = vtxIndices[2];
                quadUvCmd->base.vtx3 = vtxIndices[3];
                quadUvCmd->base.normals[0] = normalData[0];
                quadUvCmd->base.normals[1] = normalData[1];
                quadUvCmd->base.normals[2] = normalData[2];
                quadUvCmd->base.normals[3] = normalData[3];
                quadUvCmd->vertexColors[0] = colorData[0];
                quadUvCmd->vertexColors[1] = colorData[0];
                quadUvCmd->vertexColors[2] = colorData[0];
                quadUvCmd->vertexColors[3] = colorData[0];
                quadUvCmd->u0 = (float)((double)quadUV[0] * 0.000244140625f);
                quadUvCmd->v0 = (float)((double)quadUV[1] * 0.000244140625f);
                quadUvCmd->u1 = (float)((double)quadUV[2] * 0.000244140625f);
                quadUvCmd->v1 = (float)((double)quadUV[3] * 0.000244140625f);
                quadUvCmd->u2 = (float)((double)quadUV[4] * 0.000244140625f);
                quadUvCmd->v2 = (float)((double)quadUV[5] * 0.000244140625f);
                quadUvCmd->u3 = (float)((double)quadUV[6] * 0.000244140625f);
                quadUvCmd->v3 = (float)((double)quadUV[7] * 0.000244140625f);
                *cmdPtrRef = quadUVEndNormals;
                return *submesh;
            case 48:
                if ((uintptr_t)(data + 72) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
                quadUvCmd = (struct hal_cmd_quad_uv *)data;
                quadUvCmd->base.header.id = (uint8_t)HAL_CMD_QUAD_UV_4COLOR;
                quadUVEndAll = data + 72;
                quadUvCmd->base.flags = (int)*submesh;
                quadUvCmd->base.vtx0 = vtxIndices[0];
                quadUvCmd->base.vtx1 = vtxIndices[1];
                quadUvCmd->base.vtx2 = vtxIndices[2];
                quadUvCmd->base.vtx3 = vtxIndices[3];
                quadUvCmd->base.normals[0] = normalData[0];
                quadUvCmd->base.normals[1] = normalData[1];
                quadUvCmd->base.normals[2] = normalData[2];
                quadUvCmd->base.normals[3] = normalData[3];
                quadUvCmd->vertexColors[0] = colorData[0];
                quadUvCmd->vertexColors[1] = colorData[1];
                quadUvCmd->vertexColors[2] = colorData[2];
                quadUvCmd->vertexColors[3] = colorData[3];
                quadUvCmd->u0 = (float)((double)quadUV[0] * 0.000244140625f);
                quadUvCmd->v0 = (float)((double)quadUV[1] * 0.000244140625f);
                quadUvCmd->u1 = (float)((double)quadUV[2] * 0.000244140625f);
                quadUvCmd->v1 = (float)((double)quadUV[3] * 0.000244140625f);
                quadUvCmd->u2 = (float)((double)quadUV[4] * 0.000244140625f);
                quadUvCmd->v2 = (float)((double)quadUV[5] * 0.000244140625f);
                quadUvCmd->u3 = (float)((double)quadUV[6] * 0.000244140625f);
                quadUvCmd->v3 = (float)((double)quadUV[7] * 0.000244140625f);
                *cmdPtrRef = quadUVEndAll;
                return *submesh;
            default:
                if ((uintptr_t)(data + 52) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
LABEL_12:
                quadUvSimpleCmd = (struct hal_cmd_quad_uv_nocolor *)data;
                quadUvSimpleCmd->header.id = (uint8_t)HAL_CMD_QUAD_UV_1COLOR;
                quadUVSharedEnd = data + 52;
                quadUvSimpleCmd->flags = (int)*submesh;
                quadUvSimpleCmd->vtx0 = vtxIndices[0];
                quadUvSimpleCmd->vtx1 = vtxIndices[1];
                quadUvSimpleCmd->vtx2 = vtxIndices[2];
                quadUvSimpleCmd->vtx3 = vtxIndices[3];
                quadUvSimpleCmd->normal = *normalData;
                quadUvSimpleCmd->color = *(const struct hal_color_rgba *)colorData;
                quadUvSimpleCmd->u0 = (float)((double)quadUV[0] * 0.000244140625f);
                quadUvSimpleCmd->v0 = (float)((double)quadUV[1] * 0.000244140625f);
                quadUvSimpleCmd->u1 = (float)((double)quadUV[2] * 0.000244140625f);
                quadUvSimpleCmd->v1 = (float)((double)quadUV[3] * 0.000244140625f);
                quadUvSimpleCmd->u2 = (float)((double)quadUV[4] * 0.000244140625f);
                quadUvSimpleCmd->v2 = (float)((double)quadUV[5] * 0.000244140625f);
                quadUvSimpleCmd->u3 = (float)((double)quadUV[6] * 0.000244140625f);
                quadUvSimpleCmd->v3 = (float)((double)quadUV[7] * 0.000244140625f);
                *cmdPtrRef = quadUVSharedEnd;
                return *submesh;
        }
    } else {
        quadColorModeNoUV = *submesh & 0x30;
        if (quadColorModeNoUV != 16) {
            if (quadColorModeNoUV == 32) {
                if ((subFlags & 0x40) != 0) {
                    if ((uintptr_t)(data + 40) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
                    /* Per-vertex normals, one colour repeated. */
                    quadExtCmd = (struct hal_cmd_quad_ext *)data;
                    quadExtCmd->base.header.id = (uint8_t)HAL_CMD_QUAD_NOUV_4COLOR;
                    quadExtCmd->base.flags = (int)*submesh;
                    quadExtCmd->base.vtx0 = vtxIndices[0];
                    quadExtCmd->base.vtx1 = vtxIndices[1];
                    quadExtCmd->base.vtx2 = vtxIndices[2];
                    quadExtCmd->base.vtx3 = vtxIndices[3];
                    quadExtCmd->base.normals[0] = normalData[0];
                    quadExtCmd->base.normals[1] = normalData[1];
                    quadExtCmd->base.normals[2] = normalData[2];
                    quadExtCmd->base.normals[3] = normalData[3];
                    quadExtCmd->vertexColors[0] = colorData[0];
                    quadExtCmd->vertexColors[1] = colorData[0];
                    quadExtCmd->vertexColors[2] = colorData[0];
                    quadExtCmd->vertexColors[3] = colorData[0];
                    *cmdPtrRef = data + 40;
                    return *submesh;
                }
                if ((uintptr_t)(data + 20) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
            } else {
                if (quadColorModeNoUV == 48) {
                    if ((uintptr_t)(data + 40) > hal_CommandBlockEnd_7ACE80) {
                        *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                        data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                    }
                    quadExtCmd = (struct hal_cmd_quad_ext *)data;
                    quadExtCmd->base.header.id = (uint8_t)HAL_CMD_QUAD_NOUV_4COLOR;
                    quadExtCmd->base.flags = (int)*submesh;
                    quadExtCmd->base.vtx0 = vtxIndices[0];
                    quadExtCmd->base.vtx1 = vtxIndices[1];
                    quadExtCmd->base.vtx2 = vtxIndices[2];
                    quadExtCmd->base.vtx3 = vtxIndices[3];
                    quadExtCmd->base.normals[0] = normalData[0];
                    quadExtCmd->base.normals[1] = normalData[1];
                    quadExtCmd->base.normals[2] = normalData[2];
                    quadExtCmd->base.normals[3] = normalData[3];
                    quadExtCmd->vertexColors[0] = colorData[0];
                    quadExtCmd->vertexColors[1] = colorData[1];
                    quadExtCmd->vertexColors[2] = colorData[2];
                    quadExtCmd->vertexColors[3] = colorData[3];
                    *cmdPtrRef = data + 40;
                    return *submesh;
                }
                if ((uintptr_t)(data + 20) > hal_CommandBlockEnd_7ACE80) {
                    *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                    data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
                }
            }
            quadSimpleCmd = (struct hal_cmd_quad_simple *)data;
            quadSimpleCmd->header.id = (uint8_t)HAL_CMD_QUAD_NOUV_1COLOR;
            quadSimpleCmd->flags = (int)*submesh;
            quadSimpleCmd->vtx0 = vtxIndices[0];
            quadSimpleCmd->vtx1 = vtxIndices[1];
            quadSimpleCmd->vtx2 = vtxIndices[2];
            quadSimpleCmd->vtx3 = vtxIndices[3];
            quadSimpleCmd->normal = *normalData;
            quadSimpleCmd->color = *(const struct hal_color_rgba *)colorData;
            *cmdPtrRef = data + 20;
            return *submesh;
        }
        if ((uintptr_t)(data + 40) > hal_CommandBlockEnd_7ACE80) {
            *data = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            data = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)(data + 4095);
        }
        /* One normal repeated, per-vertex colours. */
        quadExtCmd = (struct hal_cmd_quad_ext *)data;
        quadExtCmd->base.header.id = (uint8_t)HAL_CMD_QUAD_NOUV_4COLOR;
        quadExtCmd->base.flags = (int)*submesh;
        quadExtCmd->base.vtx0 = vtxIndices[0];
        quadExtCmd->base.vtx1 = vtxIndices[1];
        quadExtCmd->base.vtx2 = vtxIndices[2];
        quadExtCmd->base.vtx3 = vtxIndices[3];
        quadExtCmd->base.normals[0] = *normalData;
        quadExtCmd->base.normals[1] = *normalData;
        quadExtCmd->base.normals[2] = *normalData;
        quadExtCmd->base.normals[3] = *normalData;
        quadExtCmd->vertexColors[0] = colorData[0];
        quadExtCmd->vertexColors[1] = colorData[1];
        quadExtCmd->vertexColors[2] = colorData[2];
        quadExtCmd->vertexColors[3] = colorData[3];
        *cmdPtrRef = data + 40;
        return *submesh;
    }
}

/* ================================================================== */
/*  Billboards                                                         */
/* ================================================================== */

void **__fastcall hal_EmitBillboardQuad_56C7E0(struct hal_cmd_vertex_set *cmdPtr,
                                               struct hal_sprite_node *spriteDesc,
                                               struct math_matrix4x3 *worldMatrix) {
    int posYi;
    int posZi;
    int vertBase;
    char *bufferPtr;
    bool hal_vtx_num;
    float *verts;
    uint16_t spriteFlags;
    int axisYi;
    int axisZi;
    double dotProduct;
    long double angleRad;
    double pivotX;
    double remainX;
    double cosRemX;
    double sinRemX;
    double remainY;
    double cosRemY;
    uint16_t uvFlags;
    struct hal_command_block *newBlock1;
    uint16_t flags2;
    struct hal_cmd_quad_uv_nocolor *triCmd;
    struct hal_command_block *newBlock2;
    float lastUV;
    struct hal_command_block *newBlock3;
    struct hal_command_block *newBlock4;
    struct hal_command_block *newBlock5;
    float spriteW;
    float cosRemainX;
    float uMax;
    float anchorY;
    float pivotY;
    float uMin;
    float cosAngle;
    float vMax;
    float spriteH;
    float sinPivotY;
    float cosPivotY;
    float cosPivotX;
    int posXi;
    float anchorX;
    float sinPivotX;
    struct math_vec3 worldPos;
    struct math_vec3 localPos;
    struct math_vec3 rotAxis2D;
    struct math_vec3 rotAxisLocal;
    float sinAngle = 0.0f;  /* set by both branches before use */
    float sinRemY;
    float vMin;

    posYi = spriteDesc->posY;
    posXi = spriteDesc->posX;
    posZi = spriteDesc->posZ;
    localPos.x = (float)((double)posXi * 0.00390625);
    localPos.y = (float)((double)posYi * 0.00390625);
    localPos.z = (float)((double)posZi * 0.00390625);
    math_TransformPoint_568950(worldMatrix, &localPos, &worldPos);
    vertBase = 3 * hal_VertexCount_797E68;
    bufferPtr = (char *)hal_VertexBufferPair_7905D0[hal_RenderState_790818.bufferIndex];
    hal_vtx_num = ((unsigned int)(hal_VertexCount_797E68 + 4) < 0x1000);
    hal_VertexCount_797E68 += 4;
    verts = (float *)&bufferPtr[4 * vertBase];
    if (!hal_vtx_num) {
        _assert("hal_vtx_num<HAL_VTXBUF_SIZE", "hal.c", 1087);
    }
    verts[11] = worldPos.z;
    verts[8]  = worldPos.z;
    verts[5]  = worldPos.z;
    verts[2]  = worldPos.z;
    spriteW = spriteDesc->width;
    spriteFlags = spriteDesc->flags;
    spriteH = spriteDesc->height;
    if ((spriteFlags & 3) != 0) {
        anchorX = (float)((double)spriteDesc->anchorX * 0.00390625);
        anchorY = (float)((double)spriteDesc->anchorY * 0.00390625);
        if ((spriteFlags & 2) != 0) {
            axisYi = spriteDesc->axisY;
            axisZi = spriteDesc->axisZ;
            rotAxisLocal.x = (float)((double)spriteDesc->axisX * 0.00390625);
            rotAxisLocal.y = (float)((double)axisYi * 0.00390625);
            rotAxisLocal.z = (float)((double)axisZi * 0.00390625);
            math_TransformVector_5689D0(worldMatrix, &rotAxisLocal, &rotAxis2D);
            rotAxis2D.z = 0.0f;
            /* The compare is fcomp + test ah,40h: NaN counts as equal. */
            if (!(rotAxis2D.x < 0.0f || rotAxis2D.x > 0.0f) &&
                !(rotAxis2D.y < 0.0f || rotAxis2D.y > 0.0f)) {
                return (void **)cmdPtr;
            }
            math_Vec3Normalize_568A80(&rotAxis2D);
            localPos.x =  0.0f;
            localPos.y = -1.0f;
            localPos.z =  0.0f;
            dotProduct = math_Vec3Dot_568B00(&localPos, &rotAxis2D);
            cosAngle = (float)dotProduct;
            sinAngle = (float)sqrt(1.0 - dotProduct * cosAngle);
            if (math_Vec2Cross_568BA0(&localPos, &rotAxis2D) > 0.0) {
                sinAngle = -sinAngle;
            }
        } else {
            if ((spriteFlags & 1) != 0) {
                angleRad = (long double)(spriteDesc->angle * 0.017453292f);
            } else {
                angleRad = 0.0;
            }
            if ((spriteFlags & 0x400) != 0) {
                angleRad = angleRad + 1.5707964f;
            }
            sinAngle = (float)sin((double)angleRad);
            cosAngle = (float)cos((double)angleRad);
        }
        pivotX = (double)spriteW * 0.5 + (double)anchorX;
        pivotY = (float)((double)spriteH * 0.5 + (double)anchorY);
        cosPivotX = (float)((double)cosAngle * pivotX);
        sinPivotY = (float)((double)sinAngle * (double)pivotY);
        *verts = (float)((double)worldPos.x - (double)cosPivotX - (double)sinPivotY);
        sinPivotX = (float)((double)sinAngle * pivotX);
        cosPivotY = (float)((double)cosAngle * (double)pivotY);
        verts[1] = (float)((double)sinPivotX + (double)worldPos.y - (double)cosPivotY);
        remainX = (double)spriteW - pivotX;
        cosRemX = remainX * (double)cosAngle;
        cosRemainX = (float)cosRemX;
        verts[3] = (float)(cosRemX + (double)worldPos.x - (double)sinPivotY);
        sinRemX = remainX * (double)sinAngle;
        verts[4] = (float)((double)worldPos.y - sinRemX - (double)cosPivotY);
        remainY = (double)spriteH - (double)pivotY;
        sinRemY = (float)(remainY * (double)sinAngle);
        verts[6] = (float)((double)worldPos.x - (double)cosPivotX + (double)sinRemY);
        cosRemY = remainY * (double)cosAngle;
        verts[7] = (float)(cosRemY + (double)sinPivotX + (double)worldPos.y);
        verts[9] = (float)((double)sinRemY + (double)cosRemainX + (double)worldPos.x);
        verts[10] = (float)((double)worldPos.y - sinRemX + cosRemY);
    } else {
        worldPos.x = (float)((double)worldPos.x - (double)spriteW * 0.5);
        worldPos.y = (float)((double)worldPos.y - (double)spriteH * 0.5);
        *verts   = worldPos.x;
        verts[1] = worldPos.y;
        verts[3] = worldPos.x + spriteW;
        verts[4] = worldPos.y;
        verts[6] = worldPos.x;
        verts[7] = worldPos.y + spriteH;
        verts[9] = worldPos.x + spriteW;
        verts[10] = worldPos.y + spriteH;
    }
    uvFlags = spriteDesc->flags;
    if ((uvFlags & 0x800) != 0) {
        uMin = 1.0f;
        uMax = 0.0f;
    } else {
        uMin = 0.0f;
        uMax = 1.0f;
    }
    if ((uvFlags & 0x1000) != 0) {
        vMin = 1.0f;
        vMax = 0.0f;
    } else {
        vMin = 0.0f;
        vMax = 1.0f;
    }
    if ((uintptr_t)&cmdPtr[1] > hal_CommandBlockEnd_7ACE80) {
        cmdPtr->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock1 = hal_AllocCommandBlock_569E70();
        cmdPtr = (struct hal_cmd_vertex_set *)newBlock1->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock1->data[4095];
    }
    cmdPtr->vertexBuffer = verts;
    cmdPtr->header.id = (uint8_t)HAL_CMD_VERTEX_BUFFERS;
    cmdPtr->isFloat = 1;
    cmdPtr->hasNormals = 1;
    cmdPtr->normalBuffer = NULL;
    cmdPtr->vertexCount = 4;
    cmdPtr->normalCount = 0;
    flags2 = spriteDesc->flags;
    triCmd = (struct hal_cmd_quad_uv_nocolor *)&cmdPtr[1];
    if ((flags2 & 0x400) != 0) {
        if ((flags2 & 0x200) != 0) {
            if ((uintptr_t)&triCmd[1] > hal_CommandBlockEnd_7ACE80) {
                triCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                newBlock2 = hal_AllocCommandBlock_569E70();
                triCmd = (struct hal_cmd_quad_uv_nocolor *)newBlock2->data;
                hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock2->data[4095];
            }
            triCmd->header.id = (uint8_t)HAL_CMD_QUAD_UV_1COLOR;
            triCmd->flags = 140;
            triCmd->vtx0 = 0;
            triCmd->vtx1 = 1;
            triCmd->vtx2 = 3;
            triCmd->vtx3 = 2;
            triCmd->normal = 0;
            triCmd->color = spriteDesc->color;
            triCmd->u0 = uMin;
            triCmd->v0 = vMax;
            triCmd->u1 = uMin;
            triCmd->v1 = vMin;
            triCmd->u2 = uMax;
            triCmd->v2 = vMin;
            lastUV = uMax;
LABEL_40:
            triCmd->u3 = lastUV;
            triCmd->v3 = vMax;
            return (void **)&triCmd[1];
        }
        if ((uintptr_t)&triCmd[1] > hal_CommandBlockEnd_7ACE80) {
            triCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            newBlock3 = hal_AllocCommandBlock_569E70();
            triCmd = (struct hal_cmd_quad_uv_nocolor *)newBlock3->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock3->data[4095];
        }
        triCmd->header.id = (uint8_t)HAL_CMD_QUAD_UV_1COLOR;
        triCmd->flags = 140;
        triCmd->vtx0 = 0;
        triCmd->vtx1 = 1;
        triCmd->vtx2 = 3;
        triCmd->vtx3 = 2;
        triCmd->normal = 0;
        *(int *)&triCmd->color = hal_DefaultSpriteColor_63B008;
        triCmd->u0 = uMin;
        triCmd->v0 = vMax;
        triCmd->u1 = uMin;
        triCmd->v1 = vMin;
        triCmd->u2 = uMax;
        triCmd->v2 = vMin;
        triCmd->u3 = uMax;
        triCmd->v3 = vMax;
        return (void **)&triCmd[1];
    } else {
        if ((flags2 & 0x200) == 0) {
            if ((uintptr_t)&triCmd[1] > hal_CommandBlockEnd_7ACE80) {
                triCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                newBlock5 = hal_AllocCommandBlock_569E70();
                triCmd = (struct hal_cmd_quad_uv_nocolor *)newBlock5->data;
                hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock5->data[4095];
            }
            triCmd->header.id = (uint8_t)HAL_CMD_QUAD_UV_1COLOR;
            triCmd->flags = 140;
            triCmd->vtx0 = 0;
            triCmd->vtx1 = 1;
            triCmd->vtx2 = 3;
            triCmd->vtx3 = 2;
            triCmd->normal = 0;
            *(int *)&triCmd->color = hal_DefaultSpriteColor_63B008;
            triCmd->u0 = uMin;
            triCmd->v0 = vMin;
            triCmd->u1 = uMax;
            triCmd->v1 = vMin;
            lastUV = uMin;
            triCmd->u2 = uMax;
            triCmd->v2 = vMax;
            goto LABEL_40;
        }
        if ((uintptr_t)&triCmd[1] > hal_CommandBlockEnd_7ACE80) {
            triCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
            newBlock4 = hal_AllocCommandBlock_569E70();
            triCmd = (struct hal_cmd_quad_uv_nocolor *)newBlock4->data;
            hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock4->data[4095];
        }
        triCmd->header.id = (uint8_t)HAL_CMD_QUAD_UV_1COLOR;
        triCmd->flags = 140;
        triCmd->vtx0 = 0;
        triCmd->vtx1 = 1;
        triCmd->vtx2 = 3;
        triCmd->vtx3 = 2;
        triCmd->normal = 0;
        triCmd->color = spriteDesc->color;
        triCmd->u0 = uMin;
        triCmd->v0 = vMin;
        triCmd->u1 = uMax;
        triCmd->v1 = vMin;
        triCmd->u2 = uMax;
        triCmd->v2 = vMax;
        triCmd->u3 = uMin;
        triCmd->v3 = vMax;
        return (void **)&triCmd[1];
    }
}

/* ================================================================== */
/*  Overlay layers                                                     */
/* ================================================================== */

void __fastcall hal_EmitOverlayObject_56D580(struct layer *overlayLayer,
                                             struct hal_scene_view *view) {
    struct hal_cmd_rendermode *cmdBlock;
    int baseFlags;
    int props;
    int objectFlags;
    struct hal_cmd_flag *backfaceCmd;
    struct hal_command_block *newBlock1;
    struct hal_cmd_flag *batchCmd;
    struct hal_command_block *newBlock2;
    uint8_t *cmdPtr;
    int originX;
    double centerYd;
    int screenY;
    char propByte;
    uint16_t *mapPtr;
    int firstValid;
    uint16_t *scanPtr;
    double texWidth;
    int scaledTexW;
    double scaledTexH;
    int props2;
    int overlayIdx;
    uint32_t tileWordO;
    int16_t curY;
    bool noTiles;
    int curX;
    double tileWd;
    int scaledTileW;
    double scaledTileHd;
    int scaledTileHo;
    int16_t scaledOffXo;
    unsigned int nextCmdO;
    struct hal_cmd_overlay_quad *quadCmd;
    struct hal_command_block *newBlock3;
    float quadV1; uint16_t quadH1; float quadU1; double quadBottom1;
    struct hal_command_block *newBlock4;
    float quadV2; uint16_t quadH2; float quadU2; double quadBottom2;
    bool inRange;
    unsigned int depthBucket;
    unsigned int bucketIndex;
    struct hal_trans_entry *oldHead;
    struct hal_trans_entry **bucketSlot;
    struct hal_overlay_trans_entry *transEntry;
    int transCount;
    uint32_t tileWordT;
    int16_t curYT;
    int curXT;
    int scaledTileWt;
    uint16_t scaledW;
    int scaledH;
    int16_t scaledOffX;
    unsigned int nextCmdT;
    struct hal_command_block *newBlock5;
    float quadV3; uint16_t quadH3; float quadU3; double quadBottom3;
    struct hal_command_block *newBlock6;
    float quadV4; uint16_t quadH4; float quadU4; double quadBottom4;
    uint8_t *lastBlock;
    uint16_t tileW[2];
    uint16_t tileH[2];
    int temp;
    int tileIndex;
    /* Set by the uniform branch, or per tile in the 0x10 branch before use. */
    float uScale = 0.0f;
    float vScale = 0.0f;
    int lastMaterialId;
    int col;
    int row;
    int renderFlags;
    int screenX;
    struct layer_tile_offset *chainHeadOrOffset;
    struct layer_tile_offset *offsetsOrHeight;
    int baseScreenY;

    cmdBlock = (struct hal_cmd_rendermode *)hal_AllocCommandBlock_569E70()->data;
    baseFlags = 589824;
    chainHeadOrOffset = (struct layer_tile_offset *)cmdBlock;
    hal_CommandBlockEnd_7ACE80 = (uintptr_t)((uint8_t *)cmdBlock + 4095);
    props = overlayLayer->properties;
    if ((props & 4) == 0) {
        renderFlags = 720896;
        baseFlags = 720896;
    }
    if ((props & 8) == 0) {
        baseFlags |= 0x40000u;
    }
    if ((props & 0x20) != 0) {
        HAL_BYTE1(baseFlags) |= 0x80u;
    }
    objectFlags = (props & 0xFC00000) | baseFlags;
    renderFlags = objectFlags;
    if ((props & 0xC) != 0) {
        hal_ObjectDepthNorm_743164 = overlayLayer->zOffset;
    } else {
        hal_ObjectDepthNorm_743164 = -1.0f;
    }
    backfaceCmd = (struct hal_cmd_flag *)hal_EmitRenderMode_56A330(cmdBlock, (unsigned int)objectFlags, view);
    if ((uintptr_t)&backfaceCmd[1] > hal_CommandBlockEnd_7ACE80) {
        backfaceCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock1 = hal_AllocCommandBlock_569E70();
        backfaceCmd = (struct hal_cmd_flag *)newBlock1->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock1->data[4095];
    }
    backfaceCmd->header.id = (uint8_t)HAL_CMD_BACKFACE;
    backfaceCmd->value = 0;
    batchCmd = backfaceCmd + 1;
    if ((uintptr_t)&batchCmd[1] > hal_CommandBlockEnd_7ACE80) {
        batchCmd->header.id = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        newBlock2 = hal_AllocCommandBlock_569E70();
        batchCmd = (struct hal_cmd_flag *)newBlock2->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock2->data[4095];
    }
    batchCmd->header.id = (uint8_t)HAL_CMD_MATERIAL_BATCH;
    batchCmd->value = 0;
    cmdPtr = (uint8_t *)(batchCmd + 1);
    originX = (int)(int64_t)((double)view->centerX + (double)overlayLayer->left);
    centerYd = (double)view->centerY;
    screenX = originX;
    screenY = (int)(int64_t)(centerYd + (double)overlayLayer->top);
    propByte = (char)overlayLayer->properties;
    baseScreenY = screenY;
    if ((propByte & 0x10) != 0) {
        offsetsOrHeight = overlayLayer->offsets;
    } else {
        mapPtr = overlayLayer->layerMap;
        firstValid = 0;
        if (*mapPtr == 0xFFFF) {
            scanPtr = overlayLayer->layerMap;
            do {
                ++scanPtr;
                ++firstValid;
            } while (*scanPtr == 0xFFFF);
        }
        hal_GetTextureDimensions_569880(mapPtr[firstValid], tileW, tileH);
        texWidth = (double)tileW[0];
        offsetsOrHeight = (struct layer_tile_offset *)(uintptr_t)tileH[0];
        uScale = (float)(1.0 / texWidth + 1.0);
        *(float *)&temp = (float)tileH[0];
        vScale = (float)(1.0 / *(float *)&temp + 1.0);
        scaledTexW = (int)(int64_t)(texWidth * overlayLayer->xScale);
        scaledTexH = (double)*(float *)&temp * overlayLayer->yScale;
        *(uint32_t *)tileW = (uint32_t)scaledTexW;
        *(uint32_t *)tileH = (uint32_t)(int64_t)scaledTexH;
    }
    props2 = overlayLayer->properties;
    if ((props2 & 1) != 0) {
        if ((props2 & 0xC) != 0) {
            /* Unsigned compare: a negative bucket becomes 31. */
            depthBucket = (unsigned int)(int64_t)((double)overlayLayer->zOffset * 256.0 * 0.0009765625);
            if (depthBucket >= 0x20) {
                depthBucket = 31;
            }
        } else {
            depthBucket = 0;
        }
        lastMaterialId = 0xFFFF;
        bucketIndex = depthBucket + 96 * hal_ViewportCount_73D7BC;
        oldHead = hal_TransBuckets_796660[bucketIndex + 64];
        bucketSlot = &hal_TransBuckets_796660[bucketIndex + 64];
        transEntry = &hal_OverlayTransPool_7905E0[hal_TransCount_7905D8];
        transCount = hal_TransCount_7905D8 + 1;
        *bucketSlot = (struct hal_trans_entry *)transEntry;
        hal_TransCount_7905D8 = transCount;
        transEntry->next = (struct hal_overlay_trans_entry *)oldHead;
        hal_OverlayTransPool_7905E0[transCount - 1].commandList = (int)(uintptr_t)chainHeadOrOffset;
        tileWordT = 0;
        noTiles = (overlayLayer->yTileCount == 0);
        tileIndex = 0;
        curYT = (int16_t)screenY;
        row = 0;
        if (!noTiles) {
            do {
                curXT = screenX;
                noTiles = (overlayLayer->xTileCount == 0);
                col = 0;
                if (!noTiles) {
                    chainHeadOrOffset = &offsetsOrHeight[tileWordT];
                    do {
                        HAL_LOWORD(tileWordT) = overlayLayer->layerMap[tileWordT];
                        temp = (int)tileWordT;
                        if (HAL_LOWORD(tileWordT) != 0xFFFF) {
                            if ((uint16_t)lastMaterialId != HAL_LOWORD(tileWordT)) {
                                cmdPtr = hal_EmitTransMaterial_56BF40(
                                    cmdPtr, HAL_LOWORD(tileWordT), renderFlags, 0);
                                lastMaterialId = temp;
                            }
                            if ((overlayLayer->properties & 0x10) != 0) {
                                hal_GetTextureDimensions_569880(
                                    overlayLayer->layerMap[tileIndex], tileW, tileH);
                                scaledTileWt = (int)(int64_t)
                                    ((double)tileW[0] * (double)overlayLayer->xScale);
                                scaledW = (uint16_t)scaledTileWt;
                                *(uint32_t *)tileW = (uint32_t)scaledTileWt;
                                if (!(uint16_t)scaledTileWt) {
                                    scaledW = 1;
                                    *(uint32_t *)tileW = 1;
                                }
                                scaledH = (int)(int64_t)
                                    ((double)tileH[0] * (double)overlayLayer->yScale);
                                *(uint32_t *)tileH = (uint32_t)scaledH;
                                if (!(uint16_t)scaledH) {
                                    HAL_LOWORD(scaledH) = 1;
                                    *(uint32_t *)tileH = 1;
                                }
                                temp = chainHeadOrOffset->x;
                                uScale = (float)(1.0 / (double)scaledW + 1.0);
                                vScale = (float)(1.0 / (double)(uint16_t)scaledH + 1.0);
                                scaledOffX = (int16_t)(int64_t)
                                    ((double)temp * (double)overlayLayer->xScale);
                                temp = chainHeadOrOffset->y;
                                HAL_LOWORD(curXT) = (uint16_t)scaledOffX;
                                curXT += screenX;
                                curYT = (int16_t)(baseScreenY +
                                    (int64_t)((double)temp * (double)overlayLayer->yScale));
                            }
                            nextCmdT = (unsigned int)(uintptr_t)(cmdPtr + 40);
                            if ((overlayLayer->properties & 2) != 0) {
                                if (nextCmdT > hal_CommandBlockEnd_7ACE80) {
                                    *cmdPtr = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                                    newBlock5 = hal_AllocCommandBlock_569E70();
                                    cmdPtr = (uint8_t *)newBlock5->data;
                                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock5->data[4095];
                                }
                                quadCmd = (struct hal_cmd_overlay_quad *)cmdPtr;
                                temp = (int16_t)curXT;
                                quadCmd->header.id = (uint8_t)HAL_CMD_OVERLAY_QUAD;
                                quadCmd->x0 = (float)temp;
                                quadCmd->y0 = (float)curYT;
                                temp = (int16_t)curXT + tileW[0];
                                quadV3 = vScale;
                                quadCmd->x1 = (float)temp;
                                quadH3 = tileH[0];
                                quadCmd->v1 = quadV3;
                                quadU3 = uScale;
                                temp = curYT + quadH3;
                                quadBottom3 = (double)temp;
                                quadCmd->u0 = 0.0f;
                                quadCmd->v0 = 0.0f;
                                quadCmd->u1 = quadU3;
                                quadCmd->y1 = (float)quadBottom3;
                                quadCmd->color.r = overlayLayer->color.r;
                                quadCmd->color.g = overlayLayer->color.g;
                                quadCmd->color.b = overlayLayer->color.b;
                                quadCmd->color.a = overlayLayer->color.a;
                            } else {
                                if (nextCmdT > hal_CommandBlockEnd_7ACE80) {
                                    *cmdPtr = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                                    newBlock6 = hal_AllocCommandBlock_569E70();
                                    cmdPtr = (uint8_t *)newBlock6->data;
                                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock6->data[4095];
                                }
                                quadCmd = (struct hal_cmd_overlay_quad *)cmdPtr;
                                temp = (int16_t)curXT;
                                quadCmd->header.id = (uint8_t)HAL_CMD_OVERLAY_QUAD;
                                quadCmd->x0 = (float)temp;
                                quadCmd->y0 = (float)curYT;
                                temp = (int16_t)curXT + tileW[0];
                                quadV4 = vScale;
                                quadCmd->x1 = (float)temp;
                                quadH4 = tileH[0];
                                quadCmd->v1 = quadV4;
                                quadCmd->color.r = 0xFF;
                                quadU4 = uScale;
                                temp = curYT + quadH4;
                                quadBottom4 = (double)temp;
                                quadCmd->u0 = 0.0f;
                                quadCmd->v0 = 0.0f;
                                quadCmd->u1 = quadU4;
                                quadCmd->color.g = 0xFF;
                                quadCmd->y1 = (float)quadBottom4;
                                quadCmd->color.b = 0xFF;
                                quadCmd->color.a = 0xFF;
                            }
                            cmdPtr += 40;
                        }
                        curXT += *(int *)tileW;
                        ++chainHeadOrOffset;
                        tileWordT = (uint32_t)(++tileIndex);
                        inRange = ((uint16_t)(++col) < overlayLayer->xTileCount);
                    } while (inRange);
                }
                curYT += (int16_t)tileH[0];
                inRange = ((uint16_t)(++row) < overlayLayer->yTileCount);
            } while (inRange);
        }
    } else {
        overlayIdx = hal_OverlayCommandCount_73DD00;
        tileWordO = 0;
        curY = (int16_t)screenY;
        hal_OverlayCommands_7481A0[hal_OverlayCommandCount_73DD00] = (int)(uintptr_t)chainHeadOrOffset;
        hal_OverlayCommandCount_73DD00 = overlayIdx + 1;
        noTiles = (overlayLayer->yTileCount == 0);
        tileIndex = 0;
        lastMaterialId = 0xFFFF;
        row = 0;
        if (!noTiles) {
            do {
                curX = screenX;
                noTiles = (overlayLayer->xTileCount == 0);
                col = 0;
                if (!noTiles) {
                    chainHeadOrOffset = &offsetsOrHeight[tileWordO];
                    do {
                        HAL_LOWORD(tileWordO) = overlayLayer->layerMap[tileWordO];
                        temp = (int)tileWordO;
                        if (HAL_LOWORD(tileWordO) != 0xFFFF) {
                            if ((uint16_t)lastMaterialId != HAL_LOWORD(tileWordO)) {
                                cmdPtr = hal_EmitMaterialCmd_56BEF0(
                                    cmdPtr, HAL_LOWORD(tileWordO), renderFlags, 0);
                                lastMaterialId = temp;
                            }
                            if ((overlayLayer->properties & 0x10) != 0) {
                                hal_GetTextureDimensions_569880(
                                    overlayLayer->layerMap[tileIndex], tileW, tileH);
                                tileWd = (double)tileW[0];
                                uScale = (float)(1.0 / tileWd + 1.0);
                                *(float *)&temp = (float)tileH[0];
                                vScale = (float)(1.0 / *(float *)&temp + 1.0);
                                scaledTileW = (int)(int64_t)(tileWd * (double)overlayLayer->xScale);
                                scaledTileHd = (double)*(float *)&temp * (double)overlayLayer->yScale;
                                *(uint32_t *)tileW = (uint32_t)scaledTileW;
                                scaledTileHo = (int)(int64_t)scaledTileHd;
                                *(uint32_t *)tileH = (uint32_t)scaledTileHo;
                                temp = chainHeadOrOffset->x;
                                scaledOffXo = (int16_t)(int64_t)
                                    ((double)temp * (double)overlayLayer->xScale);
                                temp = chainHeadOrOffset->y;
                                HAL_LOWORD(curX) = (uint16_t)scaledOffXo;
                                curX += screenX;
                                curY = (int16_t)(baseScreenY +
                                    (int64_t)((double)temp * (double)overlayLayer->yScale));
                            }
                            nextCmdO = (unsigned int)(uintptr_t)(cmdPtr + 40);
                            if ((overlayLayer->properties & 2) != 0) {
                                if (nextCmdO > hal_CommandBlockEnd_7ACE80) {
                                    *cmdPtr = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                                    newBlock3 = hal_AllocCommandBlock_569E70();
                                    cmdPtr = (uint8_t *)newBlock3->data;
                                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock3->data[4095];
                                }
                                quadCmd = (struct hal_cmd_overlay_quad *)cmdPtr;
                                temp = (int16_t)curX;
                                quadCmd->header.id = (uint8_t)HAL_CMD_OVERLAY_QUAD;
                                quadCmd->x0 = (float)temp;
                                quadCmd->y0 = (float)curY;
                                temp = (int16_t)curX + tileW[0];
                                quadV1 = vScale;
                                quadCmd->x1 = (float)temp;
                                quadH1 = tileH[0];
                                quadCmd->v1 = quadV1;
                                quadU1 = uScale;
                                temp = curY + quadH1;
                                quadBottom1 = (double)temp;
                                quadCmd->u0 = 0.0f;
                                quadCmd->v0 = 0.0f;
                                quadCmd->u1 = quadU1;
                                quadCmd->y1 = (float)quadBottom1;
                                quadCmd->color.r = overlayLayer->color.r;
                                quadCmd->color.g = overlayLayer->color.g;
                                quadCmd->color.b = overlayLayer->color.b;
                                quadCmd->color.a = overlayLayer->color.a;
                            } else {
                                if (nextCmdO > hal_CommandBlockEnd_7ACE80) {
                                    *cmdPtr = (uint8_t)HAL_CMD_BLOCK_CHAIN;
                                    newBlock4 = hal_AllocCommandBlock_569E70();
                                    cmdPtr = (uint8_t *)newBlock4->data;
                                    hal_CommandBlockEnd_7ACE80 = (uintptr_t)&newBlock4->data[4095];
                                }
                                quadCmd = (struct hal_cmd_overlay_quad *)cmdPtr;
                                temp = (int16_t)curX;
                                quadCmd->header.id = (uint8_t)HAL_CMD_OVERLAY_QUAD;
                                quadCmd->x0 = (float)temp;
                                quadCmd->y0 = (float)curY;
                                temp = (int16_t)curX + tileW[0];
                                quadV2 = vScale;
                                quadCmd->x1 = (float)temp;
                                quadH2 = tileH[0];
                                quadCmd->v1 = quadV2;
                                quadCmd->color.r = 0xFF;
                                quadU2 = uScale;
                                temp = curY + quadH2;
                                quadBottom2 = (double)temp;
                                quadCmd->u0 = 0.0f;
                                quadCmd->v0 = 0.0f;
                                quadCmd->u1 = quadU2;
                                quadCmd->color.g = 0xFF;
                                quadCmd->y1 = (float)quadBottom2;
                                quadCmd->color.b = 0xFF;
                                quadCmd->color.a = 0xFF;
                            }
                            cmdPtr += 40;
                        }
                        curX += *(int *)tileW;
                        ++chainHeadOrOffset;
                        tileWordO = (uint32_t)(++tileIndex);
                        inRange = ((uint16_t)(++col) < overlayLayer->xTileCount);
                    } while (inRange);
                }
                curY += (int16_t)tileH[0];
                inRange = ((uint16_t)(++row) < overlayLayer->yTileCount);
            } while (inRange);
        }
    }
    if ((uintptr_t)(cmdPtr + 4) <= hal_CommandBlockEnd_7ACE80) {
        *cmdPtr = (uint8_t)HAL_CMD_END_OF_LIST;
    } else {
        *cmdPtr = (uint8_t)HAL_CMD_BLOCK_CHAIN;
        lastBlock = (uint8_t *)hal_AllocCommandBlock_569E70()->data;
        hal_CommandBlockEnd_7ACE80 = (uintptr_t)(lastBlock + 4095);
        *lastBlock = (uint8_t)HAL_CMD_END_OF_LIST;
    }
}
