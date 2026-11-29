/**
 * @file tileLight_message.c
 * @brief Message handler of a dynamic terrain light.
 *
 * Per-light state lives at self->vars (struct tileLight_LightVars, DLIGHT_VARS
 * in the original assert text). Handles MSG_EVENT_INIT, MSG_EVENT_DESTROY,
 * MSG_EVENT_TICK and MSG_EVENT_PRIVATE (0x1000: apply a tileLight_SpawnInit
 * parameter block).
 *
 * Original source file: tile_light.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include "internal/tileLight_internal.h"

//----- (004D40E1) --------------------------------------------------------
int __cdecl tileLight_HandleMessage_4D40E1(struct message_object *self,
                                           uint16_t eventType, void *data)
{
    struct tileLight_SpawnInit *params;
    const float *dtPtr;
    int prevIndex;
    int rebinPrevIndex;
    struct tileLight_LightVars *vars;
    int nodeIdx;
    int rebinNodeIdx;
    int slot;
    int frameIdx;
    int rebinSlot;
    int nextIndex;
    int rebinNextIndex;

    vars = (struct tileLight_LightVars *)self->vars;
    switch ( eventType )
    {
        case MSG_EVENT_PRIVATE:
            params = (struct tileLight_SpawnInit *)data;
            if ( params )
            {
                /* POSITION: world -> grid units ((pos - grid origin) / 2, radius / 2). */
                if ( (params->updateFlags & TILELIGHT_UPDATE_POSITION) != 0 )
                {
                    vars->light.vec.x = (params->position.x - world_hmap_703FA0.originXCached) / 2.0f;
                    vars->light.vec.y = (params->position.y - world_hmap_703FA0.vBias) / 2.0f;
                    vars->light.vec.z = (params->position.z - world_hmap_703FA0.originZCached) / 2.0f;
                    vars->light.radius = params->radius / 2.0f;
                    vars->stateFlags |= TILELIGHT_STATE_REBIN;
                }
                if ( (params->updateFlags & TILELIGHT_UPDATE_COLOR) != 0 )
                {
                    if ( (params->updateFlags & TILELIGHT_UPDATE_PALETTE) != 0 )
                    {
                        /* Palette of 4-byte RGBA entries; colour = palette[animStart].rgb
                         * (bytes zero-extended to float), cursor starts at animStart. */
                        vars->palette = params->palette;
                        vars->animStart = params->animFrameStart;
                        vars->animEnd = params->animFrameEnd;
                        vars->animTimeScale = params->animSpeed;
                        vars->animTimeAccum = (float)vars->animStart;
                        vars->light.color.r = (float)vars->palette[vars->animStart].r;
                        vars->light.color.g = (float)vars->palette[vars->animStart].g;
                        vars->light.color.b = (float)vars->palette[vars->animStart].b;
                        /* PALETTE/ONESHOT (0x100/0x200) map onto ANIMATING/ONESHOT. */
                        vars->stateFlags |= params->updateFlags & (TILELIGHT_UPDATE_PALETTE | TILELIGHT_UPDATE_ONESHOT);
                    }
                    else
                    {
                        /* COLOR without PALETTE: the first three bytes of the palette
                         * slot (+0x14..+0x16) are read as r, g, b. */
                        const uint8_t *rgbBytes = (const uint8_t *)&params->palette;
                        vars->light.color.r = (float)rgbBytes[0];
                        vars->light.color.g = (float)rgbBytes[1];
                        vars->light.color.b = (float)rgbBytes[2];
                    }
                }
            }
            break;
        case MSG_EVENT_INIT:
            /* The sizeof test is a compile-time false constant, so every object
             * created with MSG_OMEM_SMALL reports the assertion. */
            if ( (self->flagWord & MSG_OMEM_SMALL) != 0 )
                gsys_ReportFatalAssert(SIZEOF_DLIGHT_VARS_LTEQ_OBJ_UMEM_SMALL_SIZE_6026C8, TILE_LIGHT_C_602694, 1207);
            /* Group slot 27 = tile lights; the mission loop sends them MSG_EVENT_TICK with data = &dt. */
            message_AddToGroupSorted_46D459(message_GroupIds_7071A0[27], self);
            vars->stateFlags = 0;
            vars->mapNodeIdx[0] = 0xFFFF;
            vars->light.type = 1;
            vars->light.coverageFlag = 0;
            params = (struct tileLight_SpawnInit *)data;
            if ( params )
            {
                /* updateFlags |= POSITION|COLOR, written back into the caller's
                 * payload (8-bit or, 16-bit store), then applied as PRIVATE. */
                params->updateFlags = (uint16_t)(params->updateFlags | (TILELIGHT_UPDATE_POSITION | TILELIGHT_UPDATE_COLOR));
                tileLight_HandleMessage_4D40E1(self, MSG_EVENT_PRIVATE, params);
            }
            else
            {
                /* No payload: the light is never binned (mapNodeIdx[0] = 0xFFFF). */
                vars->stateFlags = TILELIGHT_STATE_UNINITIALIZED;
            }
            break;
        case MSG_EVENT_DESTROY:
            for ( slot = 0; slot < 64; ++slot )
            {
                nodeIdx = vars->mapNodeIdx[slot];
                if ( nodeIdx == 0xFFFF )
                    break;
                prevIndex = world_MapNode_703F8C[nodeIdx].prevIndex;
                nextIndex = world_MapNode_703F8C[nodeIdx].nextIndex;
                if ( nextIndex != 0xFFFF )
                    world_MapNode_703F8C[nextIndex].prevIndex = (uint16_t)prevIndex;
                if ( prevIndex == 0xFFFF )
                    world_hmap_703FA0.omap[world_MapNode_703F8C[nodeIdx].cellIndex] = (uint16_t)nextIndex;
                else
                    world_MapNode_703F8C[prevIndex].nextIndex = (uint16_t)nextIndex;
                world_MapNode_703F8C[nodeIdx].nextIndex = world_CurrentMapNode_703DCC;
                if ( world_CurrentMapNode_703DCC != 0xFFFF )
                    world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = (uint16_t)nodeIdx;
                world_CurrentMapNode_703DCC = (uint16_t)nodeIdx;
            }
            /* Free-list head prev = 0xFFFF without a check for an empty free list:
             * with world_CurrentMapNode_703DCC == 0xFFFF this writes past the end
             * of the map-node pool (original bug, kept). */
            world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = 0xFFFF;
            break;
        case MSG_EVENT_TICK:
            dtPtr = (const float *)data;
            if ( (vars->stateFlags & TILELIGHT_STATE_ANIMATING) != 0 )
            {
                /* Palette cursor advances by dt * animTimeScale. */
                vars->animTimeAccum = *dtPtr * vars->animTimeScale + vars->animTimeAccum;
                frameIdx = (int)vars->animTimeAccum;
                if ( frameIdx >= vars->animEnd )
                {
                    if ( (vars->stateFlags & TILELIGHT_STATE_ONESHOT) != 0 )
                    {
                        /* The light destroys itself at animEnd (DESTROY returns its nodes). */
                        message_DestroyObject_46E051(self->Id);
                        return 1;
                    }
                    /* Wrap: keep the fraction, restart at animStart (one x87
                     * expression, rounded once to float). A step that still
                     * lands >= animEnd is not re-checked. */
                    vars->animTimeAccum = (float)((double)vars->animTimeAccum - (double)frameIdx + (double)vars->animStart);
                    frameIdx = (int)vars->animTimeAccum;
                }
                vars->light.color.r = (float)vars->palette[frameIdx].r;
                vars->light.color.g = (float)vars->palette[frameIdx].g;
                vars->light.color.b = (float)vars->palette[frameIdx].b;
            }
            if ( (vars->stateFlags & TILELIGHT_STATE_REBIN) != 0 )
            {
                /* Return every bound node to the free list, then bin again at the new position. */
                vars->stateFlags &= ~TILELIGHT_STATE_REBIN;
                for ( rebinSlot = 0; rebinSlot < 64; ++rebinSlot )
                {
                    rebinNodeIdx = vars->mapNodeIdx[rebinSlot];
                    if ( rebinNodeIdx == 0xFFFF )
                        break;
                    rebinPrevIndex = world_MapNode_703F8C[rebinNodeIdx].prevIndex;
                    rebinNextIndex = world_MapNode_703F8C[rebinNodeIdx].nextIndex;
                    if ( rebinNextIndex != 0xFFFF )
                        world_MapNode_703F8C[rebinNextIndex].prevIndex = (uint16_t)rebinPrevIndex;
                    if ( rebinPrevIndex == 0xFFFF )
                        world_hmap_703FA0.omap[world_MapNode_703F8C[rebinNodeIdx].cellIndex] = (uint16_t)rebinNextIndex;
                    else
                        world_MapNode_703F8C[rebinPrevIndex].nextIndex = (uint16_t)rebinNextIndex;
                    world_MapNode_703F8C[rebinNodeIdx].nextIndex = world_CurrentMapNode_703DCC;
                    if ( world_CurrentMapNode_703DCC != 0xFFFF )
                        world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = (uint16_t)rebinNodeIdx;
                    world_CurrentMapNode_703DCC = (uint16_t)rebinNodeIdx;
                }
                /* Free-list head prev = 0xFFFF, unchecked for an empty free list
                 * as in DESTROY (original bug, kept). */
                world_MapNode_703F8C[world_CurrentMapNode_703DCC].prevIndex = 0xFFFF;
                tileLight_BinLightToGrid_4D4774(vars, vars->mapNodeIdx);
            }
            break;
        default:
            break;
    }
    return 1;
}
