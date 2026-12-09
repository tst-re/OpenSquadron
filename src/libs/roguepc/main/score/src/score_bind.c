/**
 * @file score_bind.c
 * @brief HUD mesh / element binding helpers (path probe, quad bind,
 *        quad material, per-slot init).
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\score.c
 */

#include <string.h>

#include "internal/score_internal.h"

int __cdecl score_ProbeVariantPath_47A310(char *path, const char *templatePath, char variantDigit)
{
    int i;          // [esp+0h] [ebp-Ch]
    char savedChar; // [esp+4h] [ebp-8h]
    char *basename; // [esp+8h] [ebp-4h]

    if ( templatePath )
        strcpy(path, templatePath);
    i = 0;
    basename = path;
    while ( path[i] )
    {
        if ( path[i] == '/' )
            basename = &path[i + 1];
        ++i;
    }
    savedChar = *basename;
    *basename = variantDigit + 48;
    if ( gsys_GetResourceType_587390(game_DataResourceId_7051F0, path) == 1 )
        return 1;
    *basename = savedChar;
    return 0;
}

void __cdecl score_BindQuadFace_47A3AB(
        struct score_craft_icon_mesh *quad,
        struct object_mesh_dir_entry *meshEntry,
        char setFaceFlag2)
{
    unsigned int idxTL;            // [esp+0h] [ebp-Ch]
    unsigned int idxTR;            // [esp+0h] [ebp-Ch]
    unsigned int idxBR;            // [esp+0h] [ebp-Ch]
    unsigned int idxBL;            // [esp+0h] [ebp-Ch]
    unsigned int i;                // [esp+4h] [ebp-8h]
    unsigned int j;                // [esp+4h] [ebp-8h]
    unsigned int k;                // [esp+4h] [ebp-8h]
    unsigned int m;                // [esp+4h] [ebp-8h]
    struct hob_vertex *positions;  // [esp+8h] [ebp-4h]
    struct hob_meshdef0 *mesh = (struct hob_meshdef0 *)meshEntry->meshPtr;

    if ( mesh->i5 != 4 )
        _assert(SNODE_FN_VERTEX_NUM_EQ_4_5FA634, SCORE_C_5FA608, 491);
    mesh->flags &= ~8u;
    mesh->flags |= 0x20000u;
    quad->face.flags = 12;
    quad->face.layoutWord = 168595461;
    /* one dword store: reserved08 = 0, materialIdx = 0 */
    quad->face.reserved08 = 0;
    quad->face.materialIdx = 0;
    positions = mesh->positions;
    /* Signed int16 compares (movsx + jg/jl): model-space HUD quads straddle
     * y = 0, so an unsigned read would mirror the sprite vertically. */
    idxTL = 0;
    for ( i = 1; i < 4; ++i )
    {
        if ( positions[i].x <= positions[idxTL].x && positions[i].y <= positions[idxTL].y )
            idxTL = i;
    }
    quad->cornerIdxTL = (int16_t)idxTL;
    idxTR = 0;
    for ( j = 1; j < 4; ++j )
    {
        if ( positions[j].x >= positions[idxTR].x && positions[j].y <= positions[idxTR].y )
            idxTR = j;
    }
    quad->cornerIdxTR = (int16_t)idxTR;
    idxBR = 0;
    for ( k = 1; k < 4; ++k )
    {
        if ( positions[k].x >= positions[idxBR].x && positions[k].y >= positions[idxBR].y )
            idxBR = k;
    }
    quad->cornerIdxBR = (int16_t)idxBR;
    idxBL = 0;
    for ( m = 1; m < 4; ++m )
    {
        if ( positions[m].x <= positions[idxBL].x && positions[m].y >= positions[idxBL].y )
            idxBL = m;
    }
    quad->cornerIdxBL = (int16_t)idxBL;
    quad->uvCorner[0][0] = 0;
    quad->uvCorner[0][1] = 0;
    quad->uvCorner[1][0] = 4096;
    quad->uvCorner[1][1] = 0;
    quad->uvCorner[2][0] = 4096;
    quad->uvCorner[2][1] = 4096;
    quad->uvCorner[3][0] = 0;
    quad->uvCorner[3][1] = 4096;
    quad->face.flags |= 0x180u;
    if ( setFaceFlag2 )
        quad->face.flags |= 2u;
    if ( mesh->primDescriptor->faceCount != 1 )
        _assert(SNODE_FN_LIST_FACE_FACE_NUM_EQ_ONE_5FA67C, SCORE_C_5FA650, 554);
    mesh->primDescriptor->faceData = &quad->face;
}

void __cdecl score_SetQuadFaceMaterial_47A664(
        struct score_craft_icon_mesh *quad,
        uint16_t materialIdx,
        struct score_hud_element_color *color)
{
    unsigned int flagsShown;  // ecx
    unsigned int flagsHidden; // ecx
    uint32_t     materialWord;

    if ( materialIdx == 0xFFFF )
    {
        flagsHidden = quad->face.flags;
        BYTE1(flagsHidden) |= 1u;
        quad->face.flags = flagsHidden;
    }
    else
    {
        materialWord = (uint32_t)materialIdx << 16;
        memcpy(&quad->face.reserved08, &materialWord, sizeof(materialWord));
        flagsShown = quad->face.flags;
        BYTE1(flagsShown) &= ~1u;
        quad->face.flags = flagsShown;
        quad->color = *color;
    }
}

void __cdecl score_InitHudElement_47BBAA(
        struct score_state *sv,
        int slot,
        uint16_t *tileMap,
        layer_tile_offset *tileOffsets,
        int16_t left,
        int16_t top,
        float scale,
        char noScaleFlags)
{
    struct score_hud_element *elem;  // [esp+10h] [ebp-10h]
    enum hal_layer_flags properties; // [esp+14h] [ebp-Ch]
    float yRatio;                    // [esp+18h] [ebp-8h]
    float xRatio;                    // [esp+1Ch] [ebp-4h]

    properties = 0;
    elem = &sv->hudElement[slot];
    xRatio = (float)((double)app_GetXResolution_46CA7A() / 640.0);
    yRatio = (float)((double)app_GetYResolution_46CA85() / 480.0);
    elem->prev = 0;
    elem->next = 0;
    elem->yTileCount = 1;
    elem->xTileCount = 1;
    elem->tileMap = tileMap;
    elem->tileOffsets = tileOffsets;
    if ( tileOffsets )
        properties = HAL_LAYER_TILE_DIRECT;
    sv->hudElement[slot].properties = properties;
    sv->hudElement[slot].left = (float)left;
    sv->hudElement[slot].top = (float)top;
    sv->hudElement[slot].zOffset = 0.0f;
    sv->hudElement[slot].yScale = scale;
    sv->hudElement[slot].xScale = scale;
    if ( (noScaleFlags & 1) == 0 )
    {
        sv->hudElement[slot].xScale = sv->hudElement[slot].xScale * xRatio;
        sv->hudElement[slot].yScale = sv->hudElement[slot].yScale * yRatio;
    }
    if ( (noScaleFlags & 2) == 0 )
    {
        sv->hudElement[slot].left = sv->hudElement[slot].left * xRatio;
        sv->hudElement[slot].top = sv->hudElement[slot].top * yRatio;
    }
    sv->hudElementColor[slot].A = 0xFF;
    sv->hudElementColor[slot].B = 0xFF;
    sv->hudElementColor[slot].G = 0xFF;
    sv->hudElementColor[slot].R = 0xFF;
}
