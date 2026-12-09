/**
 * @file radar.c
 * @brief HUD radar overlay -- faithful port of the RoguePC radar module.
 *
 * Original source file: radar.c (D:\Scoundrel\Code\RoguePC\src\main\radar.c)
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <float.h>

#include "radar/radar.h"
#include "internal/radar_internal.h"


/* ------------------------------------------------------------------ */
/*  radar_GetCategoryDotCount_4754D0                                   */
/* ------------------------------------------------------------------ */
int16_t __cdecl radar_GetCategoryDotCount_4754D0(int groupId)
{
    int i;                             /* [esp+0h] [ebp-4h] */

    /* full-int compare of the zero-extended table byte */
    for (i = 0; radar_MessageGroups_5F9A38[i].groupId != 255 && radar_MessageGroups_5F9A38[i].groupId != groupId; ++i)
        ;
    if (radar_MessageGroups_5F9A38[i].groupId == 255)
        return 0;
    else
        return radar_CategoryDotCounts_64B9C8[(i * 2) >> 1];
}

/* ------------------------------------------------------------------ */
/*  radar_Init_475533                                                  */
/* ------------------------------------------------------------------ */
struct radar_state *__cdecl radar_Init_475533(struct radar_geo_pool **outGeoPool,
                                              struct math_matrix4x3 **outAnchorXform)
{
    double v3;                         /* st7 */
    double v4;                         /* st7 */
    double sqrDist;                    /* st7 */
    float negY;                        /* [esp+4h] [ebp-BCh] */
    uint8_t (*palette)[3];             /* [esp+38h] [ebp-88h] */
    struct object_mesh_dir_entry *snode; /* [esp+3Ch] [ebp-84h] */
    unsigned int ringCount;            /* [esp+44h] [ebp-7Ch] */
    struct hob_face_header *face;      /* [esp+48h] [ebp-78h] */
    unsigned int centreIdx;            /* [esp+4Ch] [ebp-74h] */
    unsigned int shiftIdx;             /* [esp+50h] [ebp-70h] */
    unsigned int insertIdx;            /* [esp+54h] [ebp-6Ch] */
    float bestSqrDist;                 /* [esp+58h] [ebp-68h] */
    unsigned int i;                    /* [esp+5Ch] [ebp-64h] */
    unsigned int candIdx;              /* [esp+5Ch] [ebp-64h] */
    unsigned int vertIdx;              /* [esp+5Ch] [ebp-64h] */
    unsigned int rotIdx;               /* [esp+5Ch] [ebp-64h] */
    unsigned int faceIdx;              /* [esp+5Ch] [ebp-64h] */
    float centroidX;                   /* [esp+60h] [ebp-60h] */
    float centroidXNorm;               /* [esp+60h] [ebp-60h] */
    float centroidY;                   /* [esp+64h] [ebp-5Ch] */
    float centroidYNorm;               /* [esp+64h] [ebp-5Ch] */
    float centroidZ;                   /* [esp+68h] [ebp-58h] */
    float centroidZNorm;               /* [esp+68h] [ebp-58h] */
    float angle;                       /* [esp+6Ch] [ebp-54h] */
    struct math_vec3 dir;              /* [esp+70h] [ebp-50h] BYREF */
    float ringAngles[8];               /* [esp+7Ch] [ebp-44h] */
    struct radar_state *sv;            /* [esp+9Ch] [ebp-24h] */
    struct radar_face *entry;          /* [esp+A0h] [ebp-20h] */
    float dx;                          /* [esp+A4h] [ebp-1Ch] */
    float dy;                          /* [esp+A8h] [ebp-18h] */
    float dz;                          /* [esp+ACh] [ebp-14h] */
    struct hob_face_chain_node *faceChain; /* [esp+B0h] [ebp-10h] */
    int idx;                           /* [esp+B4h] [ebp-Ch] */
    struct hob_vertex lastRingVert;    /* [esp+B8h] [ebp-8h] */

    struct hob_meshdef0 *mesh;         /* snode->meshPtr (typed) */
    struct hob_vertex *verts;          /* mesh->positions */

    sv = gsys_Malloc_5846F0(0xDBCu, 0);
    radar_State_64B9D8 = sv;
    sv->playerGridZ = 0;
    sv->playerGridX = 0;
    for (idx = 0; idx < 32; ++idx)
        radar_RefreshTileColumn_475FB3(sv, idx);    /* prime the whole 32x32 cell window (grid position is still 0, 0) */
    sv->material.type = 1;
    sv->material.ambient = 0.2f;
    sv->material.diffuse = 1.0f;
    sv->material.specular = 0;
    sv->material.shininess = 1;
    strcpy(sv->material.name, RADAR_DISP_5F9AB0);   /* material radar_disp: 64x64 4-bit palettised texture, texels = sv->tileBitmap */
    sv->texInfo.data = (uint8_t *)sv;
    if ((l3d_VisibilityFlags_704D24 & 0x200) != 0)
        palette = radar_PaletteInverted_5F9A80;     /* flag 0x200: inverted grey ramp */
    else
        palette = radar_Palette_5F9A50;
    sv->texInfo.palette_offset = (int)(intptr_t)palette;
    sv->texInfo.texture_format.level = 1;
    sv->texInfo.height = 64;
    sv->texInfo.width = 64;
    sv->texInfo.texture_format.formatWord = 768;    /* texture format word 0x300 */
    sv->texInfo.name = sv->material.name;
    sv->materialId = hal_CreateMaterial_5698B0(&sv->material, &sv->texInfo, 0);
    sv->overlayMaterialId = halHelper_LoadAsMaterial_46C343(OV_OV_RDIR_PATH_5F9ABC, 0, 0); /* ov/ov_rdir: material of the target-arrow faces 0..7 */
    sv->geoPool.field_0C = 0;
    sv->geoPool.field_08 = 0;
    sv->geoPool.field_04 = 0;
    sv->geoPool.field_00 = 0;
    sv->geoPool.halObjectBackPtr = &sv->halObject;
    sv->geoPool.field_14 = 0;
    sv->halObject.prev = 0;
    sv->halObject.next = 0;
    sv->halObject.indirectObject = 0;
    sv->halObject.flags = 41353216;                 /* HAL object flags 0x2770000 (bit 0 clear: int16 vertices) */
    sv->halObject.distance = 0.0f;
    sv->halObject.lightList = 0;
    sv->halObject.vertexCount = 11;                 /* 11 vertices: 0..7 octagon, 8..9 target-arrow points, 10 centre */
    sv->halObject.normalCount = 0;
    sv->halObject.meshGroupList = &sv->faceChain;   /* face chain at +0x920: next, prev, faceData, faceCount */
    sv->halObject.vertexBuffer = sv->hudVerts;
    sv->halObject.normalBuffer = 0;
    hal_ClearCacheRef_56E960(&sv->halObject);
    sv->faceChain.prev = 0;
    sv->faceChain.next = 0;
    sv->faceChain.faceData = &sv->faces[0].header;
    sv->faceChain.faceCount = 8;                    /* faceData = faces, 8 faces; radar_LayoutTargetArrow_47730A moves the start down to include its arrow faces */
    entry = sv->faces;
    for (idx = 0; idx < 16; ++idx)
    {
        entry->header.flags = 4;
        entry->header.layoutWord = 0x90C8005;       /* layout word: vertex indices at dword 3, UVs at dword 5, colour at dword 8, size 9 dwords */
        entry->header.reserved08 = 0;               /* one dword store of 0 over reserved08 + materialIdx */
        entry->header.materialIdx = 0;
        entry->header.flags |= 0x82u;               /* face flags 4 | 0x82 (bit 2 = UVs); low-byte or */
        entry->vertexIdx[0] = 10;                   /* vertex index 0 = 10 (centre); +0x12 (4th index) stays uninitialised */
        entry->vertexIdx[1] = (int16_t)(idx % 8);
        entry->vertexIdx[2] = (int16_t)((idx + 1) % 8);
        entry->uv[0][0] = 2048;
        entry->uv[0][1] = 4096;
        entry->uv[1][0] = 0;
        entry->uv[1][1] = 0;
        entry->uv[2][0] = 4096;
        entry->uv[2][1] = 0;
        if (idx < 8)
        {
            /* faces 0..7: target arrow, ov_rdir, colour FF 8F 20 FF (dword store materialId << 16) */
            entry->header.reserved08 = 0;
            entry->header.materialIdx = sv->overlayMaterialId;
            entry->color.R = (uint8_t)-1;
            entry->color.G = (uint8_t)-113;
            entry->color.B = 32;
            entry->color.A = (uint8_t)-1;
        }
        else
        {
            /* faces 8..15: radar disc, radar_disp, white, alpha 0xD2 (210) */
            entry->header.reserved08 = 0;
            entry->header.materialIdx = sv->materialId;
            entry->color.R = (uint8_t)-1;
            entry->color.G = (uint8_t)-1;
            entry->color.B = (uint8_t)-1;
            entry->color.A = (uint8_t)-46;
        }
        ++entry;
    }
    for (idx = 0; idx < 8; ++idx)
    {
        /* a = i * 3.1415927f * 2.0f / 8.0f - 0.39269909f (float constants, x87 evaluation), passed as double; * 256.0 (double) */
        v3 = sin(idx * (double)3.14159274f * 2.0 / 8.0 - (double)0.392699093f);
        sv->hudVerts[idx].x = (int16_t)(int32_t)(v3 * 256.0);
        v4 = cos(idx * (double)3.14159274f * 2.0 / 8.0 - (double)0.392699093f);
        sv->hudVerts[idx].y = (int16_t)(int32_t)(-v4 * 256.0);
        sv->hudVerts[idx].z = 0;
    }
    sv->hudVerts[10].x = 0;                         /* HUD vertex 10 = (0, 0, 0) centre; its 4th word stays uninitialised */
    sv->hudVerts[10].y = 0;
    sv->hudVerts[10].z = 0;
    snode = cockpit_LookupMesh_40E33A(CKP_RA_5F9AC8);
    if (snode)
    {
        mesh = (struct hob_meshdef0 *)snode->meshPtr;
        sv->hasCockpitAnchor = 1;
        if (mesh->i5 != 9)
            _assert(SNODE_FN_VERTEX_NUM_EQ_9_5F9AFC, RADAR_C_5F9AD0, 375); /* _assert continues after the message */
        verts = mesh->positions;
        centroidZ = 0.0f;
        centroidY = 0.0f;
        centroidX = 0.0f;
        for (i = 0; i < 9; ++i)
        {
            centroidX = verts[i].x + centroidX;     /* fild of the int16 coordinate + float accumulator, stored as float */
            centroidY = verts[i].y + centroidY;
            centroidZ = verts[i].z + centroidZ;
        }
        centroidXNorm = centroidX / 9.0f;           /* the three normalised values reuse the accumulator slots */
        centroidYNorm = centroidY / 9.0f;
        centroidZNorm = centroidZ / 9.0f;
        sv->cockpitVerts[10].x = verts[0].x;        /* centre candidate = vertex 0 (cockpit vertex 10 at +0x9D8) */
        sv->cockpitVerts[10].y = verts[0].y;
        sv->cockpitVerts[10].z = verts[0].z;
        dx = verts[0].x - centroidXNorm;
        dy = verts[0].y - centroidYNorm;
        dz = verts[0].z - centroidZNorm;
        /* products and sums in x87 precision, stored rounded to float */
        bestSqrDist = (float)((double)dx * dx + (double)dy * dy + (double)dz * dz);
        centreIdx = 0;
        for (candIdx = 1; candIdx < 9; ++candIdx)
        {
            dx = verts[candIdx].x - centroidXNorm;
            dy = verts[candIdx].y - centroidYNorm;
            dz = verts[candIdx].z - centroidZNorm;
            sqrDist = (double)dx * dx + (double)dy * dy + (double)dz * dz;
            /* taken when sqrDist < bestSqrDist OR unordered (fcomp; test ah,1);
             * the unrounded sum is compared, the float-rounded value is stored */
            if (!(sqrDist >= bestSqrDist))
            {
                bestSqrDist = (float)sqrDist;
                sv->cockpitVerts[10].x = verts[candIdx].x;
                sv->cockpitVerts[10].y = verts[candIdx].y;
                sv->cockpitVerts[10].z = verts[candIdx].z;
                centreIdx = candIdx;
            }
        }
        ringCount = 0;
        for (vertIdx = 0; vertIdx < 9; ++vertIdx)
        {
            if (vertIdx != centreIdx)
            {
                /* offset of the vertex from the centre in X/Y (Z ignored), int difference -> float */
                dir.x = (float)(verts[vertIdx].x - verts[centreIdx].x);
                dir.y = (float)(verts[vertIdx].y - verts[centreIdx].y);
                dir.z = 0.0f;
                math_Vec3Normalize_568A80(&dir);
                negY = -dir.y;
                angle = (float)math_Atan2_568130(dir.x, negY);
                /* the scan stops at the first ringAngles[i] > angle (test ah,41h:
                 * <= OR unordered continues), so equal angles insert after */
                for (insertIdx = 0; insertIdx < ringCount && !(ringAngles[insertIdx] > angle); ++insertIdx)
                    ;
                for (shiftIdx = ringCount; shiftIdx != insertIdx; --shiftIdx)
                {
                    /* cockpit vertex [shiftIdx] = [shiftIdx - 1] (8-byte copy), ringAngles likewise */
                    sv->cockpitVerts[shiftIdx] = sv->cockpitVerts[shiftIdx - 1];
                    ringAngles[shiftIdx] = ringAngles[shiftIdx - 1];
                }
                /* cockpit vertex [insertIdx] = mesh vertex (all 8 bytes, including the 4th word) */
                sv->cockpitVerts[insertIdx] = verts[vertIdx];
                ringAngles[insertIdx] = angle;
                ++ringCount;
            }
        }
        /* rotate the sorted ring right by one: the last vertex (largest angle) becomes cockpit vertex 0 */
        lastRingVert = sv->cockpitVerts[ringCount - 1];
        for (rotIdx = ringCount - 1; rotIdx; --rotIdx)
            sv->cockpitVerts[rotIdx] = sv->cockpitVerts[rotIdx - 1];
        sv->cockpitVerts[0] = lastRingVert;
        faceChain = mesh->primDescriptor;
        face = faceChain->faceData;
        for (faceIdx = 0; faceIdx < faceChain->faceCount; ++faceIdx)
        {
            /* face flag 0x100: face skipped by the HAL command builder -> the ckp_ra placeholder is not drawn */
            face->flags |= 0x100u;
            face = (struct hob_face_header *)((char *)face + ((face->layoutWord & 0x3F000000u) >> 22));
        }
    }
    else
    {
        sv->hasCockpitAnchor = 0;
    }
    *outGeoPool = &sv->geoPool;
    *outAnchorXform = &sv->anchorXform;
    /* default HUD placement; score_HandleMessage_47A6B5 overrides it through *outAnchorXform */
    math_SetScaleMatrix_568670(&sv->anchorXform, 0.2f, 0.2f, 0.2f);
    math_TranslateMatrix_568580(&sv->anchorXform, 0.0f, -0.25f, 1.0f);
    sv->msgDotCount = 0;
    sv->targetIdx = -1;
    sv->acquisitionTimer = 2.0f;                    /* > 1.0f: radar_Tick_477871 idles and the arrow does not pulse until a target is acquired */
    return sv;
}

/* ------------------------------------------------------------------ */
/*  radar_RefreshTileColumn_475FB3                                     */
/* ------------------------------------------------------------------ */
void __cdecl radar_RefreshTileColumn_475FB3(struct radar_state *sv, int colIdx)
{
    uint16_t *clampedColWords;         /* [esp+4h] [ebp-28h] */
    uint16_t *colWords;                /* [esp+8h] [ebp-24h] */
    int lastRow;                       /* [esp+Ch] [ebp-20h] */
    struct world_HMapCell *cells;      /* [esp+10h] [ebp-1Ch] */
    struct world_HMapCell *cell;       /* [esp+14h] [ebp-18h] */
    int rowEnd;                        /* [esp+18h] [ebp-14h] */
    int row;                           /* [esp+1Ch] [ebp-10h] */
    uint8_t *dstCol;                   /* [esp+20h] [ebp-Ch] */
    uint16_t *gridWord;                /* [esp+24h] [ebp-8h] */

    row = sv->playerGridZ - 16;
    rowEnd = row + 32;
    lastRow = world_hmap_703FA0.gridHeight - 1;
    dstCol = &sv->tileBitmap[colIdx & 0x1F];        /* byte column x & 31; texel rows 2 * (row & 31) and 2 * (row & 31) + 1 */
    if (colIdx >= 0)
    {
        if (colIdx < world_hmap_703FA0.gridWidth)
            clampedColWords = &world_hmap_703FA0.words[colIdx];
        else
            clampedColWords = &world_hmap_703FA0.words[world_hmap_703FA0.gridWidth - 1]; /* column past the grid -> last column */
        colWords = clampedColWords;
    }
    else
    {
        colWords = world_hmap_703FA0.words;
    }
    gridWord = colWords;
    if (row > 0)
    {
        if (row > lastRow)
            gridWord = &colWords[world_hmap_703FA0.gridWidth * lastRow]; /* start row past the grid -> last row */
        else
            gridWord = &colWords[world_hmap_703FA0.gridWidth * row];
    }
    cells = world_hmap_703FA0.cells;
    while (row < rowEnd)
    {
        cell = &cells[*gridWord & WORLD_HMAPWORD_CELL_INDEX_MASK];
        /* even texel row: high nibble stencil[0][0], low nibble stencil[0][2]; (h + 128) / 22 = palette index 0..11 */
        dstCol[64 * (row & 0x1F)] = (uint8_t)(((uint8_t)(cell->stencil[0][2] + 0x80) / 22) | (16 * (cell->stencil[0][0] + 128) / 22) & 0xF0);
        /* odd texel row: stencil[2][0], stencil[2][2] */
        dstCol[64 * (row++ & 0x1F) + 32] = (uint8_t)(((uint8_t)(cell->stencil[2][2] + 0x80) / 22) | (16 * (cell->stencil[2][0] + 128) / 22) & 0xF0);
        /* no advance at row 0 (clamp) or when row reaches gridHeight - 1: the last grid row repeats row gridHeight - 2 */
        if (row > 0 && row < lastRow)
            gridWord += world_hmap_703FA0.gridWidth;
    }
}

/* ------------------------------------------------------------------ */
/*  radar_HasCockpitAnchor_47616D                                      */
/* ------------------------------------------------------------------ */
char __cdecl radar_HasCockpitAnchor_47616D(const struct radar_state *sv)
{
    return (char)sv->hasCockpitAnchor;
}

/* ------------------------------------------------------------------ */
/*  radar_Render_47617B                                                */
/* ------------------------------------------------------------------ */
void __cdecl radar_Render_47617B(struct radar_state *sv)
{
    float dirX;                        /* [esp+0h] [ebp-2Ch] */
    float dirZA;                       /* [esp+4h] [ebp-28h] */
    float dirXB;                       /* [esp+4h] [ebp-28h] */
    float dirZ;                        /* [esp+8h] [ebp-24h] */
    int playerGridX;                   /* [esp+14h] [ebp-18h] */
    float alpha;                       /* [esp+18h] [ebp-14h] */
    int playerGridZ;                   /* [esp+1Ch] [ebp-10h] */
    struct math_pose *playerXform;     /* [esp+24h] [ebp-8h] */
    float xzPlaneMag;                  /* [esp+28h] [ebp-4h] */
    double shakeTimer;                 /* st0 */

    playerXform = world_GetCraftXform_4D9D43(0);
    radar_ClearMessageDots_47696A(sv);
    playerGridX = (int32_t)(playerXform->position.x / 2.0f); /* grid cell = ftol(pos / 2.0f) (truncation toward zero) */
    playerGridZ = (int32_t)(playerXform->position.z / 2.0f);
    if (playerGridX != sv->playerGridX || playerGridZ != sv->playerGridZ)
    {
        if (playerGridZ >= sv->playerGridZ)
        {
            if (playerGridZ > sv->playerGridZ)
            {
                radar_RefreshTileRow_4764B1(sv, sv->playerGridZ + 16);
                ++sv->playerGridZ;
            }
        }
        else
        {
            radar_RefreshTileRow_4764B1(sv, sv->playerGridZ - 16); /* one Z step per frame: refresh the row leaving the window, then step */
            --sv->playerGridZ;
        }
        if (playerGridX >= sv->playerGridX)
        {
            if (playerGridX > sv->playerGridX)
            {
                radar_RefreshTileColumn_475FB3(sv, sv->playerGridX + 16);
                ++sv->playerGridX;
            }
        }
        else
        {
            radar_RefreshTileColumn_475FB3(sv, sv->playerGridX - 16); /* one X step per frame */
            --sv->playerGridX;
        }
    }
    /* sqrt argument computed in x87 precision and passed as double; result stored as float */
    xzPlaneMag = (float)sqrt((double)playerXform->axisX.x * playerXform->axisX.x
                             + (double)playerXform->axisX.z * playerXform->axisX.z);
    if (viewport_States_705000[0].activeCamera->subtype == 3
        && (loadsave_Flags_70423C[0] & 0x20) != 0
        && sv->hasCockpitAnchor)
    {
        cockpit_CopyMeshTransform_40E354(&sv->projXform); /* cockpit view with the ckp_ra anchor: cockpit part transform, cockpit vertices */
        sv->halObject.vertexBuffer = sv->cockpitVerts;
        /* hidden: shake timer fcomp 0.0f; test ah,40h -> only an ordered non-zero
         * value hides (NaN counts as zero); bomb-sight and ammo results masked to 8 bits */
        if ((loadsave_Flags_70423C[0] & 0x20) == 0
            || (world_CraftSlots_704D40[0].cv.stateFlags & 0x100) != 0
            || (shakeTimer = cockpit_GetDamageShakeTimer_40E438(), shakeTimer != 0.0 && shakeTimer == shakeTimer)
            || (weapons2_IsBombSightActive_4243C7() && weapons2_GetSecondaryWeaponAmmo_4243FA()))
        {
            alpha = 0.0f;
        }
        else
        {
            alpha = 1.0f;
        }
    }
    else
    {
        sv->halObject.vertexBuffer = sv->hudVerts;
        qmemcpy(&sv->projXform, &sv->anchorXform, sizeof(sv->projXform)); /* HUD placement: 12-dword integer copy */
        alpha = score_FadeAlpha_704CC0;
    }
    dirZA = playerXform->axisX.z / xzPlaneMag;      /* heading in the XZ plane: axisX.z / mag, axisX.x / mag (float division) */
    dirX = playerXform->axisX.x / xzPlaneMag;
    radar_LayoutOuterRing_47666C(sv, &playerXform->position.x, dirX, dirZA, alpha);
    radar_TrackClosestTarget_476F4A(sv, &playerXform->position.x, &playerXform->axisX, alpha);
    dirZ = playerXform->axisX.z / xzPlaneMag;
    dirXB = playerXform->axisX.x / xzPlaneMag;
    radar_LayoutTargetArrow_47730A(sv, playerXform, dirXB, dirZ);
    radar_PaintMessageDots_476A58(sv, &playerXform->position.x);
    hal_UpdateMaterial_569A20(sv->materialId, &sv->material, &sv->texInfo, 0); /* upload the edited tile bitmap */
}

/* ------------------------------------------------------------------ */
/*  radar_RefreshTileRow_4764B1                                        */
/* ------------------------------------------------------------------ */
void __cdecl radar_RefreshTileRow_4764B1(struct radar_state *sv, int rowIdx)
{
    uint16_t *clampedRowWords;         /* [esp+4h] [ebp-28h] */
    uint16_t *rowWords;                /* [esp+8h] [ebp-24h] */
    int colEnd;                        /* [esp+Ch] [ebp-20h] */
    struct world_HMapCell *cells;      /* [esp+10h] [ebp-1Ch] */
    struct world_HMapCell *cell;       /* [esp+14h] [ebp-18h] */
    int lastCol;                       /* [esp+18h] [ebp-14h] */
    uint8_t *dstRow;                   /* [esp+1Ch] [ebp-10h] */
    uint16_t *gridWord;                /* [esp+20h] [ebp-Ch] */
    int col;                           /* [esp+24h] [ebp-8h] */

    col = sv->playerGridX - 16;
    colEnd = col + 32;
    lastCol = world_hmap_703FA0.gridWidth - 1;
    dstRow = &sv->tileBitmap[((rowIdx & 0x1F) << 7) / 2]; /* texel rows 2 * (rowIdx & 31) and + 1 (byte offset 64 * (rowIdx & 31)) */
    if (rowIdx >= 0)
    {
        if (rowIdx < world_hmap_703FA0.gridHeight)
            clampedRowWords = &world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * rowIdx];
        else
            clampedRowWords = &world_hmap_703FA0.words[world_hmap_703FA0.gridWidth * (world_hmap_703FA0.gridHeight - 1)]; /* row past the grid -> last row */
        rowWords = clampedRowWords;
    }
    else
    {
        rowWords = world_hmap_703FA0.words;
    }
    gridWord = rowWords;
    if (col > 0)
    {
        if (col > lastCol)
            gridWord = &rowWords[lastCol];          /* start column past the grid -> last column */
        else
            gridWord = &rowWords[col];
    }
    cells = world_hmap_703FA0.cells;
    while (col < colEnd)
    {
        cell = &cells[*gridWord & WORLD_HMAPWORD_CELL_INDEX_MASK];
        /* even texel row: high nibble stencil[0][0], low nibble stencil[0][2] */
        dstRow[col & 0x1F] = (uint8_t)(((uint8_t)(cell->stencil[0][2] + 0x80) / 22) | (16 * (cell->stencil[0][0] + 128) / 22) & 0xF0);
        /* odd texel row: stencil[2][0], stencil[2][2] */
        dstRow[(col++ & 0x1F) + 32] = (uint8_t)(((uint8_t)(cell->stencil[2][2] + 0x80) / 22) | (16 * (cell->stencil[2][0] + 128) / 22) & 0xF0);
        /* no advance when col reaches gridWidth - 1: the last grid column repeats column gridWidth - 2 */
        if (col > 0 && col < lastCol)
            ++gridWord;
    }
}

/* ------------------------------------------------------------------ */
/*  radar_LayoutOuterRing_47666C                                       */
/* ------------------------------------------------------------------ */
void __cdecl radar_LayoutOuterRing_47666C(struct radar_state *sv, float *playerPos,
                                          float dirX, float dirZ, float alpha)
{
    double cellX;                      /* st7 */
    double subCellX;                   /* st7 */
    double cellZ;                      /* st7 */
    double subCellZ;                   /* st7 */
    int16_t vRim;                      /* [esp+28h] [ebp-24h] */
    int16_t uRim;                      /* [esp+2Ch] [ebp-20h] */
    uint16_t vCenter;                  /* [esp+30h] [ebp-1Ch] */
    uint16_t uCenter;                  /* [esp+34h] [ebp-18h] */
    float cosStart;                    /* [esp+38h] [ebp-14h] */
    float cosAng;                      /* [esp+38h] [ebp-14h] */
    int seg;                           /* [esp+3Ch] [ebp-10h] */
    struct radar_face *entryPtr;       /* [esp+40h] [ebp-Ch] */
    float sinStart;                    /* [esp+44h] [ebp-8h] */
    float sinAng;                      /* [esp+44h] [ebp-8h] */
    float cellXf;                      /* [esp+48h] [ebp-4h] */
    float cellZf;                      /* [esp+48h] [ebp-4h] */

    entryPtr = &sv->faces[8];
    cellX = *playerPos / 2.0;
    cellXf = (float)cellX;
    /* position inside the current 2-unit grid cell, in world units [0,2) */
    subCellX = (cellXf - (int32_t)(cellX)) * 2.0;
    /* fan centre U: (playerGridX mod 32) * 128 + subCellX * 64. 4096 UV = one texture wrap
     * = 64 world units (32 cells); & 0xFFF wraps, + 0x1000 keeps it positive */
    uCenter = (uint16_t)(((((sv->playerGridX % 32) << 12) / 32 + (int32_t)(subCellX * 4096.0 / 64.0)) & 0xFFF) + 4096);
    cellZ = playerPos[2] / 2.0;
    cellZf = (float)cellZ;
    subCellZ = (cellZf - (int32_t)(cellZ)) * 2.0;
    vCenter = (uint16_t)(((((sv->playerGridZ % 32) << 12) / 32 + (int32_t)(subCellZ * 4096.0 / 64.0)) & 0xFFF) + 4096);
    sinStart = (float)sin(-(double)0.39269909f);
    cosStart = (float)cos(-(double)0.39269909f);
    /* first rim point at angle -pi/8, radius 0.45f of the texture = 28.8 world units, rotated by the heading (dirX, dirZ) */
    uRim = (int16_t)(int32_t)((double)uCenter + (sinStart * dirZ + cosStart * dirX) * (double)0.45f * 4096.0);
    vRim = (int16_t)(int32_t)((double)vCenter - -(cosStart * dirZ - sinStart * dirX) * (double)0.45f * 4096.0);
    for (seg = 0; seg < 8; ++seg)
    {
        /* fan triangle: (U0,V0) = centre, (U1,V1) = previous rim point, (U2,V2) = next rim point */
        entryPtr->uv[0][0] = (int16_t)uCenter;
        entryPtr->uv[0][1] = (int16_t)vCenter;
        entryPtr->uv[1][0] = uRim;
        entryPtr->uv[1][1] = vRim;
        /* next rim angle (seg+1) * pi/4 - pi/8 from float constants, evaluated on the x87 stack and passed as double */
        sinAng = (float)sin((seg + 1) * (double)3.1415927f * 2.0 / 8.0 - (double)0.39269909f);
        cosAng = (float)cos((seg + 1) * (double)3.1415927f * 2.0 / 8.0 - (double)0.39269909f);
        uRim = (int16_t)(int32_t)((double)uCenter + (sinAng * dirZ + cosAng * dirX) * (double)0.45f * 4096.0);
        entryPtr->uv[2][0] = uRim;
        vRim = (int16_t)(int32_t)((double)vCenter - -(cosAng * dirZ - sinAng * dirX) * (double)0.45f * 4096.0);
        entryPtr->uv[2][1] = vRim;
        entryPtr->color.A = (uint8_t)(int32_t)(210.0 * alpha); /* alpha byte = trunc(210.0f * alpha); R/G/B stay as radar_Init_475533 set them */
        ++entryPtr;
    }
}

/* ------------------------------------------------------------------ */
/*  radar_ClearMessageDots_47696A                                      */
/* ------------------------------------------------------------------ */
void __cdecl radar_ClearMessageDots_47696A(struct radar_state *sv)
{
    uint16_t tileOffset;               /* [esp+4h] [ebp-8h] */
    int dotIdx;                        /* [esp+8h] [ebp-4h] */

    /* count read zero-extended (movzx); records restored newest first, offsets wrap at 0x7FF */
    for (dotIdx = sv->msgDotCount - 1; dotIdx >= 0; --dotIdx)
    {
        tileOffset = sv->msgDotUndoTable[dotIdx].tileOffset;
        sv->tileBitmap[tileOffset] = sv->msgDotUndoTable[dotIdx].savedBytes[0];
        sv->tileBitmap[(tileOffset + 1) & 0x7FF] = sv->msgDotUndoTable[dotIdx].savedBytes[1];
        sv->tileBitmap[(tileOffset + 32) & 0x7FF] = sv->msgDotUndoTable[dotIdx].savedBytes[2];
        sv->tileBitmap[(tileOffset + 33) & 0x7FF] = sv->msgDotUndoTable[dotIdx].savedBytes[3];
    }
    sv->msgDotCount = 0;
}

/* ------------------------------------------------------------------ */
/*  radar_PaintMessageDots_476A58                                      */
/* ------------------------------------------------------------------ */
void __cdecl radar_PaintMessageDots_476A58(struct radar_state *sv, float *playerPos)
{
    int16_t nearCount;                 /* [esp+4h] [ebp-40h] */
    int xMin;                          /* [esp+8h] [ebp-3Ch] */
    uint16_t tileOff0;                 /* [esp+Ch] [ebp-38h] */
    uint16_t tileOff1;                 /* [esp+Ch] [ebp-38h] */
    uint16_t tileOff2;                 /* [esp+Ch] [ebp-38h] */
    struct message_object *msgObj;     /* [esp+10h] [ebp-34h] */
    uint16_t id;                       /* [esp+14h] [ebp-30h] */
    int pixZ;                          /* [esp+18h] [ebp-2Ch] */
    int tableIdx;                      /* [esp+1Ch] [ebp-28h] */
    int pixX;                          /* [esp+20h] [ebp-24h] */
    float *msgPos;                     /* [esp+24h] [ebp-20h] */
    int zMax;                          /* [esp+28h] [ebp-1Ch] */
    int dotCount;                      /* [esp+2Ch] [ebp-18h] */
    int xMax;                          /* [esp+30h] [ebp-14h] */
    uint16_t iterState[4];             /* [esp+34h] [ebp-10h] BYREF */
    uint8_t markerNibble;              /* [esp+3Ch] [ebp-8h] */
    int zMin;                          /* [esp+40h] [ebp-4h] */

    /* window in world units (one texel per unit): player x/z -/+ 28.8f, exclusive bounds; x/2*2 is not a floor */
    xMin = (int32_t)(*playerPos / 2.0f * 2.0f - 28.799999f);
    xMax = (int32_t)(*playerPos / 2.0f * 2.0f + 28.799999f);
    zMin = (int32_t)(playerPos[2] / 2.0f * 2.0f - 28.799999f);
    zMax = (int32_t)(playerPos[2] / 2.0f * 2.0f + 28.799999f);
    tableIdx = 0;
    dotCount = 0;
    while (radar_MessageGroups_5F9A38[tableIdx].groupId != 255 && dotCount < 64)
    {
        markerNibble = radar_MessageGroups_5F9A38[tableIdx].markerNibble; /* palette index 12/13/14 (red/green/blue in radar_Palette_5F9A50) */
        /* table entry = (message group index 18..25, marker); 0xFF ends the table */
        id = message_FirstByCategory_46E464(message_GroupIds_7071A0[radar_MessageGroups_5F9A38[tableIdx].groupId], iterState);
        nearCount = 0;
        while (id != 0xFFFF)
        {
            msgObj = message_GetById_46E422(id);
            if (msgObj)
            {
                msgPos = &msgObj->positionPtr->x;
                if (msgPos)
                {
                    pixX = (int32_t)(*msgPos / 2.0f * 2.0f - 1.0f); /* texel coordinate trunc(x - 1.0f); & 0x3F wraps into the 64x64 texture */
                    pixZ = (int32_t)(msgPos[2] / 2.0f * 2.0f - 1.0f);
                    if (pixX > xMin && pixX < xMax && pixZ > zMin && pixZ < zMax)
                    {
                        tileOff0 = (uint16_t)(((pixZ & 0x3F) << 6) / 2 + ((pixX & 0x3F) >> 1)); /* byte offset: row pixZ * 32 bytes + pixX / 2 (4 bpp, odd pixX = low nibble) */
                        /* save the 4 bytes under the 2x2 texel block for radar_ClearMessageDots_47696A */
                        sv->msgDotUndoTable[dotCount].tileOffset = tileOff0;
                        sv->msgDotUndoTable[dotCount].savedBytes[0] = sv->tileBitmap[tileOff0];
                        sv->msgDotUndoTable[dotCount].savedBytes[1] = sv->tileBitmap[(tileOff0 + 1) & 0x7FF];
                        sv->msgDotUndoTable[dotCount].savedBytes[2] = sv->tileBitmap[(tileOff0 + 32) & 0x7FF];
                        sv->msgDotUndoTable[dotCount].savedBytes[3] = sv->tileBitmap[(tileOff0 + 33) & 0x7FF];
                        if (markerNibble == 14)
                        {
                            /* marker 14: a single texel only */
                            if ((pixX & 1) != 0)
                                sv->tileBitmap[tileOff0] = markerNibble | sv->tileBitmap[tileOff0] & 0xF0;
                            else
                                sv->tileBitmap[tileOff0] = (uint8_t)((16 * markerNibble) | sv->tileBitmap[tileOff0] & 0xF);
                        }
                        else if ((pixX & 1) != 0)
                        {
                            /* odd pixX: the block straddles two bytes per row -- low nibble of byte n,
                             * high nibble of byte n+1, same on the next row (+32) */
                            sv->tileBitmap[tileOff0] = markerNibble | sv->tileBitmap[tileOff0] & 0xF0;
                            tileOff1 = (tileOff0 + 1) & 0x7FF;
                            sv->tileBitmap[tileOff1] = (uint8_t)((16 * markerNibble) | sv->tileBitmap[tileOff1] & 0xF);
                            tileOff2 = (tileOff1 + 31) & 0x7FF;
                            sv->tileBitmap[tileOff2] = markerNibble | sv->tileBitmap[tileOff2] & 0xF0;
                            sv->tileBitmap[(tileOff2 + 1) & 0x7FF] = (uint8_t)((16 * markerNibble) | sv->tileBitmap[(tileOff2 + 1) & 0x7FF] & 0xF);
                        }
                        else
                        {
                            /* even pixX: both nibbles of one byte, this row and the next */
                            sv->tileBitmap[tileOff0] = (uint8_t)((16 * markerNibble) | markerNibble);
                            sv->tileBitmap[(tileOff0 + 32) & 0x7FF] = (uint8_t)((16 * markerNibble) | markerNibble);
                        }
                        if (++dotCount >= 64)
                            break;
                        /* counted only when painted and the 64-dot cap was not hit: r*r > dx*dx + dz*dz
                         * in x87 precision (test ah,41h: false on NaN) */
                        if (radar_TrackedMessageRadius_5F9A30 * radar_TrackedMessageRadius_5F9A30 > (*msgPos - *playerPos)
                                                                                                 * (*msgPos - *playerPos)
                                                                                                 + (msgPos[2] - playerPos[2])
                                                                                                 * (msgPos[2] - playerPos[2]))
                            ++nearCount;
                    }
                }
            }
            id = message_NextByCategory_46E537(iterState);
        }
        /* near count per table entry; also written when the cap stopped the group early */
        radar_CategoryDotCounts_64B9C8[(tableIdx * 2) >> 1] = nearCount;
        ++tableIdx;
    }
    sv->msgDotCount = (uint16_t)dotCount;
}

/* ------------------------------------------------------------------ */
/*  radar_TrackClosestTarget_476F4A                                    */
/* ------------------------------------------------------------------ */
void __cdecl radar_TrackClosestTarget_476F4A(struct radar_state *sv, float *playerPos,
                                             struct math_vec3 *playerAxisX, float alpha)
{
    double distD;                      /* st7 */
    struct math_pose *livePose;        /* [esp+8h] [ebp-2Ch] */
    struct l3d_object *target;         /* [esp+Ch] [ebp-28h] */
    float dxA;                         /* [esp+10h] [ebp-24h] */
    float dxCur;                       /* [esp+10h] [ebp-24h] */
    float dxTgt;                       /* [esp+10h] [ebp-24h] */
    float dzA;                         /* [esp+18h] [ebp-1Ch] */
    float dzCur;                       /* [esp+18h] [ebp-1Ch] */
    float dzTgt;                       /* [esp+18h] [ebp-1Ch] */
    int boxIter;                       /* [esp+1Ch] [ebp-18h] */
    int bestBoxIdx;                    /* [esp+20h] [ebp-14h] */
    float bestSqrDist = 0.0f;          /* [esp+24h] [ebp-10h] read only once bestBoxIdx >= 0 */
    struct radar_region *box;          /* [esp+28h] [ebp-Ch] */
    float sqDist;                      /* [esp+2Ch] [ebp-8h] */
    float curSqDistScaled;             /* [esp+2Ch] [ebp-8h] */
    float dist;                        /* [esp+2Ch] [ebp-8h] */
    float nearRamp;                    /* [esp+2Ch] [ebp-8h] */
    BOOL passedGating;                 /* [esp+30h] [ebp-4h] */

    (void)playerAxisX;

    boxIter = 0;
    bestBoxIdx = -1;
    while (boxIter < radar_BoxRegistryCount_64B9C0)
    {
        passedGating = 1;
        box = radar_BoxRegistry_64B9E0[boxIter];
        if (box->showGate.flagId > 0)
            passedGating = mission_GameSystemFlags_70547F[box->showGate.flagId] != 0; /* show gate (box+0x30): a positive flag id requires the mission flag set */
        if (box->showGate.counterId > 0
            && mission_Counters_70525C[box->showGate.counterId] < box->showGate.counterThreshold)
        {
            passedGating = 0;                       /* show gate (box+0x34/+0x38): the counter must reach the threshold */
        }
        if (box->hideGate.flagId > 0 && mission_GameSystemFlags_70547F[box->hideGate.flagId])
            passedGating = 0;                       /* hide gate (box+0x3C): mission flag set hides */
        if (box->hideGate.counterId > 0
            && mission_Counters_70525C[box->hideGate.counterId] >= box->hideGate.counterThreshold)
        {
            passedGating = 0;                       /* hide gate (box+0x40/+0x44): counter >= threshold hides */
        }
        if (passedGating)
        {
            if (box->target)
            {
                /* box+0x2C: target l3d_object resolved by radar_RegisterBox_47798F (0 = none);
                 * box+0x10 position is refreshed from it by 12-byte integer copies */
                target = box->target;
                if (target->objectId == 0xFFFF)
                {
                    box->position = target->spawnPosition;
                }
                else
                {
                    livePose = message_GetPositionById_46E438(target->objectId);
                    if (livePose)
                        box->position = livePose->position; /* live position of the spawned object */
                    else
                        box->position = target->spawnPosition;
                }
            }
            dxA = box->position.x - *playerPos;
            dzA = box->position.z - playerPos[2];
            sqDist = dxA * dxA + dzA * dzA;
            /* taken when sqDist < bestSqrDist OR unordered (x87 test ah,1); bestSqrDist
             * receives the float-rounded sqDist by an integer copy */
            if (bestBoxIdx < 0 || !(sqDist >= bestSqrDist))
            {
                bestBoxIdx = boxIter;
                bestSqrDist = sqDist;
            }
        }
        else if (boxIter == sv->targetIdx)
        {
            sv->targetIdx = -1;                     /* a target that fails its gate is dropped */
        }
        ++boxIter;
    }
    if (sv->targetIdx < 0 || bestBoxIdx == sv->targetIdx)
    {
        if (sv->targetIdx < 0)
        {
            sv->targetIdx = (int16_t)bestBoxIdx;    /* no target: take the best (may be -1) and restart the acquisition timer */
            sv->acquisitionTimer = 0.0f;
        }
    }
    else if (bestBoxIdx >= 0)
    {
        dxCur = radar_BoxRegistry_64B9E0[sv->targetIdx]->position.x - *playerPos;
        dzCur = radar_BoxRegistry_64B9E0[sv->targetIdx]->position.z - playerPos[2];
        /* re-pick test: current dist^2 * 1.5625f > best dist^2; best includes the current target, so any nearer or equally near box wins */
        curSqDistScaled = (dxCur * dxCur + dzCur * dzCur) * 1.5625f;
        if (curSqDistScaled > bestSqrDist)
        {
            sv->targetIdx = (int16_t)bestBoxIdx;
            sv->acquisitionTimer = 0.0f;
        }
    }
    if (sv->targetIdx >= 0)
    {
        dxTgt = radar_BoxRegistry_64B9E0[sv->targetIdx]->position.x - *playerPos;
        dzTgt = radar_BoxRegistry_64B9E0[sv->targetIdx]->position.z - playerPos[2];
        distD = sqrt(dxTgt * dxTgt + dzTgt * dzTgt);
        dist = (float)distD;
        if (!(distD > 8.0))
        {
            sv->targetIndicatorAlpha = 0.0f;        /* dist <= 8 or NaN (x87 test ah,41h on the double sqrt result) hides the arrow */
        }
        else
        {
            if (dist > 20.0f)
                dist = 20.0f;                       /* clamp at 20.0f by an integer store (0x41A00000) */
            nearRamp = 1.0f - (dist - 8.0f) / 12.0f; /* nearRamp: 1 at 8 units, 0 at 20 units and beyond */
            /* bearing in degrees, atan2(dx, dz): 0 = +Z; the x87 result is multiplied, then rounded once */
            sv->targetBearing = (float)(math_Atan2_568130(dxTgt, dzTgt) * 57.29578f);
            sv->targetArcHalfDeg = 145.0f * nearRamp + 15.0f; /* arc half-width in degrees: 160 at 8 units, 15 at 20 units */
            sv->targetIndicatorAlpha = (1.0f - nearRamp) * alpha; /* arrow alpha = (dist - 8) / 12 * alpha */
        }
    }
    else
    {
        sv->targetIndicatorAlpha = 0.0f;
    }
}

/* ------------------------------------------------------------------ */
/*  radar_LayoutTargetArrow_47730A                                     */
/* ------------------------------------------------------------------ */
void __cdecl radar_LayoutTargetArrow_47730A(struct radar_state *sv,
                                            struct math_pose *playerXform,
                                            float dirX, float dirZ)
{
    double alphaRamp;                  /* st7 */
    double arcEndD;                    /* st7 */
    double startPlusHalf;              /* st7 */
    double progressNext;               /* st7 */
    double startNext;                  /* st7 */
    double endPlusHalf;                /* st7 */
    float playerHeading;               /* [esp+48h] [ebp-34h] */
    float roundArg;                    /* [esp+50h] [ebp-2Ch] */
    float frac;                        /* [esp+50h] [ebp-2Ch] */
    float roundArgEnd;                 /* [esp+50h] [ebp-2Ch] */
    float fracEnd;                     /* [esp+50h] [ebp-2Ch] */
    int segCount;                      /* [esp+54h] [ebp-28h] */
    float arcStartRad;                 /* [esp+58h] [ebp-24h] */
    float arcStart;                    /* [esp+58h] [ebp-24h] */
    float arcSpan;                     /* [esp+5Ch] [ebp-20h] */
    float arcEndRad;                   /* [esp+60h] [ebp-1Ch] */
    float arcEnd;                      /* [esp+60h] [ebp-1Ch] */
    struct hob_vertex *ring;           /* [esp+64h] [ebp-18h] */
    float arcProgress;                 /* [esp+68h] [ebp-14h] */
    struct radar_face *entryPtr;       /* [esp+6Ch] [ebp-10h] */
    int octIdx;                        /* [esp+70h] [ebp-Ch] */
    float pulsePhase;                  /* [esp+74h] [ebp-8h] */
    float alphaRampF;                  /* [esp+74h] [ebp-8h] */
    struct radar_color color;          /* [esp+78h] [ebp-4h] */

    (void)playerXform;

    entryPtr = &sv->faces[7];
    segCount = 0;
    /* ring of 10 hob_vertex: 0..7 octagon, 8 = arc start, 9 = arc end; pointer set by
     * radar_Render_47617B (hudVerts or &cockpitVerts[0]) */
    ring = (struct hob_vertex *)sv->halObject.vertexBuffer;
    if (sv->targetIndicatorAlpha > 0.0f)
    {
        if (sv->acquisitionTimer >= 1.0f)
        {
            color.R = (uint8_t)-1;                  /* acquired colour: R=255 G=143 B=32 A=255 */
            color.G = (uint8_t)-113;
            color.B = 32;
            color.A = (uint8_t)-1;
        }
        else
        {
            /* pulse 0..1 at 3 Hz starting at 0 (sin(-pi/2)); float pi and pi/2, double 1.0 / 2.0 */
            pulsePhase = (float)((sin(sv->acquisitionTimer * 3.0 * 2.0 * (double)3.1415927f - (double)1.5707964f) + 1.0) / 2.0);
            color.R = (uint8_t)(int32_t)(0.0 * pulsePhase + 255.0); /* pulse runs from (255,143,32) to (255,220,220) */
            color.G = (uint8_t)(int32_t)(77.0 * pulsePhase + 143.0);
            color.B = (uint8_t)(int32_t)(188.0 * pulsePhase + 32.0);
            alphaRamp = sv->acquisitionTimer / (double)0.33333334f;
            if (alphaRamp >= 1.0)
            {
                color.A = (uint8_t)-1;
            }
            else
            {
                alphaRampF = (float)alphaRamp;      /* alpha fades in over the first 1/3 s; t*3 < 1 or NaN takes this branch */
                color.A = (uint8_t)(int32_t)(255.0 * alphaRampF);
            }
        }
        color.A = (uint8_t)(int32_t)((double)color.A * sv->targetIndicatorAlpha); /* final alpha scaled by targetIndicatorAlpha */
        /* heading = asin(dirX) when dirZ > 0, else pi - asin(dirX) (also for NaN: x87 test ah,41h) */
        if (dirZ > 0.0f)
            playerHeading = (float)math_Asin_568020(dirX);
        else
            playerHeading = (float)((double)3.1415927f - math_Asin_568020(dirX));
        /* arc in radians: (bearing -/+ halfWidth) * 0.017453292f + 12.566371f (4pi) - heading, fmod 2pi */
        arcStartRad = (float)fmod(((double)sv->targetBearing - sv->targetArcHalfDeg) * (double)0.017453292f + (double)12.566371f - playerHeading,
                                  (double)6.2831855f);
        arcEndD = fmod(((double)sv->targetBearing + sv->targetArcHalfDeg) * (double)0.017453292f + (double)12.566371f - playerHeading,
                       (double)6.2831855f);
        arcEndRad = (float)arcEndD;
        if (!(arcEndD >= arcStartRad))
            arcEndRad = arcEndRad + 6.2831855f;     /* end < start (unrounded) or NaN: add 6.2831855f */
        arcStart = arcStartRad / 0.78539819f;       /* arc in octants (divide by pi/4) */
        arcEnd = arcEndRad / 0.78539819f;
        arcProgress = 0.0f;
        arcSpan = arcEnd - arcStart;
        do
        {
            if (arcStart >= arcEnd)
                break;
            startPlusHalf = (double)arcStart + 0.5;
            roundArg = (float)startPlusHalf;
            frac = (float)(roundArg - (double)(int32_t)startPlusHalf); /* frac = (arcStart + 0.5f) - trunc(arcStart + 0.5f) */
            octIdx = (int32_t)startPlusHalf % 8;
            entryPtr->vertexIdx[1] = (int16_t)octIdx;
            entryPtr->vertexIdx[2] = (int16_t)((octIdx + 1) % 8);
            if (!segCount)
            {
                /* first segment starts at vertex 8 interpolated on edge octIdx -> octIdx+1 (x87 lerp, truncated) */
                ring[8].x = (int16_t)(int32_t)((double)ring[octIdx].x + (double)(ring[(octIdx + 1) % 8].x - ring[octIdx].x) * frac);
                ring[8].y = (int16_t)(int32_t)((double)ring[octIdx].y + (double)(ring[(octIdx + 1) % 8].y - ring[octIdx].y) * frac);
                ring[8].z = (int16_t)(int32_t)((double)ring[octIdx].z + (double)(ring[(octIdx + 1) % 8].z - ring[octIdx].z) * frac);
                entryPtr->vertexIdx[1] = 8;
            }
            entryPtr->uv[1][0] = (int16_t)(int32_t)(arcProgress / arcSpan * 4096.0); /* U along the arc: 0..4096 over arcSpan */
            progressNext = 1.0 - frac + arcProgress;
            arcProgress = (float)progressNext;
            if (progressNext > arcSpan)
                arcProgress = arcSpan;              /* clamp to arcSpan only when progressNext > arcSpan (ordered) */
            entryPtr->uv[2][0] = (int16_t)(int32_t)(arcProgress / arcSpan * 4096.0);
            startNext = 1.0 - frac + arcStart;
            arcStart = (float)startNext;
            if (startNext > arcEnd)
            {
                /* last segment ends at vertex 9 interpolated on the same edge octIdx with the fraction of arcEnd */
                endPlusHalf = (double)arcEnd + 0.5;
                roundArgEnd = (float)endPlusHalf;
                fracEnd = (float)(roundArgEnd - (double)(int32_t)endPlusHalf);
                ring[9].x = (int16_t)(int32_t)((double)ring[octIdx].x + (double)(ring[(octIdx + 1) % 8].x - ring[octIdx].x) * fracEnd);
                ring[9].y = (int16_t)(int32_t)((double)ring[octIdx].y + (double)(ring[(octIdx + 1) % 8].y - ring[octIdx].y) * fracEnd);
                ring[9].z = (int16_t)(int32_t)((double)ring[octIdx].z + (double)(ring[(octIdx + 1) % 8].z - ring[octIdx].z) * fracEnd);
                entryPtr->vertexIdx[2] = 9;
                arcStart = arcEnd;
            }
            entryPtr->color = color;
            --entryPtr;                             /* segments are written downward from faces[7] */
            ++segCount;
        }
        while (segCount < 8);
    }
    /* render output = the arrow segments followed by the 8 outer-ring entries faces[8..15] */
    sv->faceChain.faceData = &entryPtr[1].header;
    sv->faceChain.faceCount = (unsigned int)(segCount + 8);
}

/* ------------------------------------------------------------------ */
/*  radar_Tick_477871                                                  */
/* ------------------------------------------------------------------ */
void __cdecl radar_Tick_477871(struct radar_state *sv, float dt)
{
    /* taken when timer < 1.0f OR unordered (fcomp; test ah,1); fld 1.0f, fmul dt, fadd timer */
    if (!(sv->acquisitionTimer >= 1.0f))
        sv->acquisitionTimer = 1.0f * dt + sv->acquisitionTimer;
}

/* ------------------------------------------------------------------ */
/*  radar_OnRespawn_4778B0                                             */
/* ------------------------------------------------------------------ */
void __cdecl radar_OnRespawn_4778B0(void)
{
    struct radar_state *sv;            /* [esp+0h] [ebp-Ch] */
    struct math_vec3 *playerPos;       /* [esp+4h] [ebp-8h] */
    int i;                             /* [esp+8h] [ebp-4h] */

    sv = radar_State_64B9D8;
    playerPos = world_GetCraftPositionVec_4D9D30(0);
    sv->playerGridX = (int16_t)(int32_t)(playerPos->x / 2.0f); /* 16-bit stores of ftol(pos / 2.0f) */
    sv->playerGridZ = (int16_t)(int32_t)(playerPos->z / 2.0f);
    for (i = -16; i < 16; ++i)
        radar_RefreshTileColumn_475FB3(sv, i + sv->playerGridX); /* full rebuild: every column of the 32x32 window around the new position */
    sv->msgDotCount = 0;                            /* undo records dropped, not replayed: the rebuild already overwrote the dots */
    hal_UpdateMaterial_569A20(sv->materialId, &sv->material, &sv->texInfo, 0);
    sv->targetIdx = -1;
    sv->acquisitionTimer = 0.0f;
}

/* ------------------------------------------------------------------ */
/*  radar_ClearBoxRegistry_477981                                      */
/* ------------------------------------------------------------------ */
void __cdecl radar_ClearBoxRegistry_477981(void)
{
    radar_BoxRegistryCount_64B9C0 = 0;
}

/* ------------------------------------------------------------------ */
/*  radar_RegisterBox_47798F                                           */
/* ------------------------------------------------------------------ */
void __cdecl radar_RegisterBox_47798F(struct radar_region *box)
{
    struct l3d_object *target;         /* [esp+0h] [ebp-Ch] */
    char *name;                        /* [esp+4h] [ebp-8h] */

    if (radar_BoxRegistryCount_64B9C0 < 32)
    {
        radar_BoxRegistry_64B9E0[radar_BoxRegistryCount_64B9C0++] = box; /* registry slot = record pointer; count is a 16-bit word */
        if (box->target)
        {
            name = (char *)box + (uintptr_t)box->target; /* +0x2C: record-relative offset of the target object name */
            if (*name == '-' || (target = (struct l3d_object *)l3d_FindBoxByName_4CBA48(name)) == 0)
                box->target = 0;                    /* '-' (no target) or name not found */
            else
                box->target = target;               /* +0x2C now holds the target record (+0x06 message id, +0x10 position) */
        }
    }
}
