/**
 * @file world_level.c
 * @brief Level-scoped world bring-up / teardown: heightmap load, map-node
 *        pool alloc/free, material-id table load, per-level material cache.
 *
 * world_LoadLevel_4D7BE6, world_LoadHeightMap_4D7DD9, world_AllocMapNodePool_4D8948,
 * world_UnloadLevel_4D8A11, world_FreeMapNodePool_4D8A6F,
 * world_CreateOrLoadMaterial_4D8BC0, world_LoadMaterialIdTable_4D8C87.
 *
 * Original source: world.c / world_pc.c (D:\Scoundrel\Code\RoguePC\src\world\).
 */

#include "internal/world_internal.h"
#include <stdlib.h>
#include <stdarg.h>


//----- (004D7BE6) --------------------------------------------------------
void __cdecl world_LoadLevel_4D7BE6(int maxTiles)
{
  float highHeight; // [esp+0h] [ebp-34h]
  float lowHeight; // [esp+4h] [ebp-30h]
  int levelChar; // [esp+8h] [ebp-2Ch]
  char refTmPath[40]; // [esp+Ch] [ebp-28h] BYREF

  /* 16-bit store: only the low word of maxTiles is kept (tile / sorted-pool
   * capacity) */
  world_MaxTiles_650740 = (uint16_t)maxTiles;
  if ( game_levelId_704264 >= 10 )              /* GAME_LV_TALORAAN, signed compare */
    levelChar = game_levelId_704264 + 87;
  else
    levelChar = game_levelId_704264 + 48;
  sprintf(world_LevelPathPrefix_703F60, "level/lv_%c", levelChar);
  world_HMapBuffer_703F40 = 0;
  /* level 10 (Taloraan): no tile cache and no sorted pool */
  if ( game_levelId_704264 != 10 )
  {
    tileCache_Init_4CF5E0(maxTiles);
    world_SortedPool_703F90 = (struct world_tile_sort_node *)gsys_Malloc_5846F0(24 * maxTiles, 0);
    if ( !world_SortedPool_703F90 )
      _assert(SORTED_POOL_NEQ_NULL_6027FC, WORLD_C_6027D0, 2282);
  }
  /* The EXE pushes world_LevelPathPrefix_703F60 twice (3 argument slots,
   * add esp,0Ch); the callee reads two. */
  world_LoadHeightMap_4D7DD9(0, world_LevelPathPrefix_703F60);
  l3d_LoadLevelData_4CAB56(world_LevelPathPrefix_703F60);
  sprintf(refTmPath, "%s/ref_TM", world_LevelPathPrefix_703F60);
  craftFx_LoadMaterialFromPath_414850(refTmPath);
  worldWater_LoadLevel_4D8E50(&world_hmap_703FA0, world_HMapBuffer_703F40->cellCount);
  world_FogStartFraction_703F44 = 0.9f;
  if ( game_levelId_704264 == 2 )               /* GAME_LV_NONNAH */
    world_FogStartFraction_703F44 = 0.3f;
  world_FogRange_703DC4 = 5.0f;
  game_GetLevelClearColor_46CA04(&world_ClearColor_703F88);
  hal_SetClearColor_56EA70(world_ClearColor_703F88.r, world_ClearColor_703F88.g, world_ClearColor_703F88.b);
  hal_SetFogEnabled_56EA60(1u);
  world_LODDist0_650744 = 16.0f;
  world_LODDist1_650748 = 24.0f;
  world_ActiveLODScalar_602710 = world_LODDist0_650744;
  if ( game_levelId_704264 == 12 )              /* GAME_LV_CHANDRILA */
    lowHeight = -2.0f;
  else
    lowHeight = 2.0f;
  world_LODLowHeight_6507F0 = lowHeight;
  if ( game_levelId_704264 == 12 )
    highHeight = -20.0f;
  else
    highHeight = -8.0f;
  world_LODHighHeight_65074C = highHeight;
  world_LODVisThreshold_6507F4 = 1.0f;
  world_ActiveLODDistances_6508DC = &world_LODDistances_6026F8;
  /* level 17 (Death Star) and cutscene playback skip the cell micro-stencils */
  if ( !game_CutsceneActive_7041CF && game_levelId_704264 != 17 )
    world_BuildCellMicroStencils_4D72E8();
  render_StateFlags_704FE8 = 0;
  viewport_StateFlags_70512C = render_StateFlags_704FE8;
}

//----- (004D7DD9) --------------------------------------------------------
int __cdecl world_LoadHeightMap_4D7DD9(int isReload, const char *levelPathPrefix)
{
  uint16_t wordValue; // cx
  int poolCount; // esi
  int baseNodeBudget; // eax
  int pass; // [esp+2Ch] [ebp-54h]
  int hmpHandle; // [esp+30h] [ebp-50h]
  int texHandle; // [esp+30h] [ebp-50h]
  int k; // [esp+34h] [ebp-4Ch]
  int coverageCount; // [esp+38h] [ebp-48h]
  char path[40]; // [esp+3Ch] [ebp-44h] BYREF
  int j; // [esp+64h] [ebp-1Ch]
  struct world_RGBColor color; // [esp+68h] [ebp-18h] BYREF
  int i; // [esp+74h] [ebp-Ch]
  int size; // [esp+78h] [ebp-8h]
  int cellCount; // [esp+7Ch] [ebp-4h]

  sprintf(path, "%s/hmp", levelPathPrefix);
  size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, path);
  world_HMapBuffer_703F40 = (struct world_HMapBufferHeader *)gsys_Malloc_5846F0(size, 0);
  if ( !world_HMapBuffer_703F40 )
    _assert(WORLD_MAP_NEQ_NULL_602850, WORLD_PC_C_602824, 1588);
  hmpHandle = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0, game_DataResourceId_7051F0, path, 0);
  gsys_GetData_587500(game_ThreadIndex_704FF0, 0, hmpHandle, 0, size, world_HMapBuffer_703F40);
  gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, hmpHandle);
  /* file-relative table offsets -> pointers */
  world_HMapBuffer_703F40->cellTable =
      (struct world_HMapCell *)((char *)world_HMapBuffer_703F40->cellTable + (uintptr_t)world_HMapBuffer_703F40);
  world_HMapBuffer_703F40->lightTable =
      (struct world_HMapLightTable *)((char *)world_HMapBuffer_703F40->lightTable + (uintptr_t)world_HMapBuffer_703F40);
  world_hmap_703FA0.words = world_HMapBuffer_703F40->wordTable;
  world_hmap_703FA0.cells = world_HMapBuffer_703F40->cellTable;
  cellCount = world_HMapBuffer_703F40->cellCount;
  for ( i = 0; i < cellCount; ++i )
  {
    /* size is reused as the roughness sum of this cell */
    size = 0;
    for ( j = 1; j < 4; ++j )
    {
      for ( k = 1; k < 4; ++k )
      {
        /* sum of |s[j][k] - neighbour| for left [j][k-1], right [j][k+1],
         * up [j-1][k], down [j+1][k] (signed bytes, movsx) */
        size += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j][k - 1]);
        size += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j][k + 1]);
        size += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j - 1][k]);
        size += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j + 1][k]);
      }
    }
    /* signed compare (jge): sum < 20 -> cell flags bit 0 (smooth) */
    if ( size < 20 )
      world_hmap_703FA0.cells[i].flags |= WORLD_HMAPCELL_SMOOTH;
  }
  world_hmap_703FA0.worldOriginX = world_HMapBuffer_703F40->worldOriginX;
  world_hmap_703FA0.worldMaxX = (float)((double)world_HMapBuffer_703F40->gridWidth * 2.0f + world_hmap_703FA0.worldOriginX);
  world_hmap_703FA0.worldOriginZ = world_HMapBuffer_703F40->worldOriginZ;
  world_hmap_703FA0.worldMaxZ = (float)((double)world_HMapBuffer_703F40->gridHeight * 2.0f + world_hmap_703FA0.worldOriginZ);
  world_hmap_703FA0.worldWidthM = (float)((double)world_HMapBuffer_703F40->gridWidth * 2.0f);
  world_hmap_703FA0.worldHeightM = (float)((double)world_HMapBuffer_703F40->gridHeight * 2.0f);
  world_hmap_703FA0.gridWidth = world_HMapBuffer_703F40->gridWidth;
  world_hmap_703FA0.gridHeight = world_HMapBuffer_703F40->gridHeight;
  world_hmap_703FA0.vScale = world_HMapBuffer_703F40->vScale * 256.0f;
  world_hmap_703FA0.originXCached = world_hmap_703FA0.worldOriginX;
  world_hmap_703FA0.vBias = world_HMapBuffer_703F40->vBias;
  world_hmap_703FA0.originZCached = world_hmap_703FA0.worldOriginZ;
  world_hmap_703FA0.omap = (uint16_t *)gsys_Malloc_5846F0(
                                         2 * world_hmap_703FA0.gridHeight * world_hmap_703FA0.gridWidth,
                                         0);
  if ( !world_hmap_703FA0.omap )
    _assert(WORLD_HMAP_OMAP_NEQ_NULL_602890, WORLD_PC_C_602864, 1760);
  for ( i = 0; i < world_hmap_703FA0.gridHeight * world_hmap_703FA0.gridWidth; ++i )
    world_hmap_703FA0.omap[i] = 0xFFFF;
  for ( i = 0; i < world_hmap_703FA0.gridHeight * world_hmap_703FA0.gridWidth; ++i )
  {
    if ( (world_hmap_703FA0.cells[world_hmap_703FA0.words[i] & WORLD_HMAPWORD_CELL_INDEX_MASK].flags & WORLD_HMAPCELL_SMOOTH) != 0 )
    {
      /* grid word bit 15 = its cell is smooth */
      wordValue = world_hmap_703FA0.words[i];
      wordValue |= WORLD_HMAPWORD_SMOOTH;
      world_hmap_703FA0.words[i] = wordValue;
    }
  }
  sprintf(path, "%s_TEX", levelPathPrefix);
  size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, path);
  world_hmap_703FA0.tcache = (struct world_HMapTCacheEntry *)gsys_Malloc_5846F0(size, 0);
  if ( !world_hmap_703FA0.tcache )
    _assert(WORLD_HMAP_TCACHE_NEQ_NULL_6028DC, WORLD_PC_C_6028B0, 1780);
  texHandle = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0, game_DataResourceId_7051F0, path, 0);
  gsys_GetData_587500(game_ThreadIndex_704FF0, 0, texHandle, 0, size, world_hmap_703FA0.tcache);
  gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, texHandle);
  for ( i = 0; i < world_HMapBuffer_703F40->textureCount; ++i )
    world_hmap_703FA0.tcache[i].materialId = 0xFFFF;
  worldWater_ResetAnimatedTextureCount_4D99BC(world_HMapBuffer_703F40->textureCount);
  sprintf(path, "%s_TEXT", levelPathPrefix);
  world_LoadMaterialIdTable_4D8C87(&world_hmap_703FA0, world_HMapBuffer_703F40->textureCount, path);
  pass = 0;
  /* j is reused from here on as the directional-light slot counter */
  j = 0;
  coverageCount = 0;
  while ( pass < 2 )
  {
    for ( i = 0; i < world_HMapBuffer_703F40->lightTable->lightCount; ++i )
    {
      if ( world_HMapBuffer_703F40->lightTable->entries[i].type )
      {
        if ( world_HMapBuffer_703F40->lightTable->entries[i].type == 1 )
        {
          if ( world_HMapBuffer_703F40->lightTable->entries[i].flipFlags && pass == 1 )
          {
            world_HMapBuffer_703F40->lightTable->entries[i].color.r = -world_HMapBuffer_703F40->lightTable->entries[i].color.r;
            world_HMapBuffer_703F40->lightTable->entries[i].color.g = -world_HMapBuffer_703F40->lightTable->entries[i].color.g;
            world_HMapBuffer_703F40->lightTable->entries[i].color.b = -world_HMapBuffer_703F40->lightTable->entries[i].color.b;
          }
          if ( pass )
            tileLight_LightCoverage2x2_4D2BA7(&world_HMapBuffer_703F40->lightTable->entries[i], 1);
          else
            coverageCount += tileLight_LightCoverage2x2_4D2BA7(&world_HMapBuffer_703F40->lightTable->entries[i], 0);
        }
      }
      /* entry byte +0x0F is tested here, but the following xor edx,edx /
       * test edx,edx makes that skip unreachable */
      else if ( j < 1 && !pass )
      {
        /* only the first type-0 light (j < 1) and only in pass 0 */
        math_Vec3Normalize_568A80(&world_HMapBuffer_703F40->lightTable->entries[i].vec);
        if ( world_HMapBuffer_703F40->lightTable->entries[i].flipFlags )
        {
          world_HMapBuffer_703F40->lightTable->entries[i].color.r = -world_HMapBuffer_703F40->lightTable->entries[i].color.r;
          world_HMapBuffer_703F40->lightTable->entries[i].color.g = -world_HMapBuffer_703F40->lightTable->entries[i].color.g;
          world_HMapBuffer_703F40->lightTable->entries[i].color.b = -world_HMapBuffer_703F40->lightTable->entries[i].color.b;
        }
        if ( !isReload )
        {
          world_LightList_703DE0[j].next = 0;
          if ( j )
          {
            world_LightList_703DE0[j].prev = &world_LightList_703DE0[j - 1];
            world_LightList_703DE0[j - 1].next = &world_LightList_703DE0[j];
          }
          else
          {
            world_LightList_703DE0[0].prev = 0;
          }
          /* light node type 1 = directional (hal_TransformLight_581FF0
           * transforms worldDir) */
          world_LightList_703DE0[j].type = 1;
          world_LightList_703DE0[j].worldDir.x = world_HMapBuffer_703F40->lightTable->entries[i].vec.x;
          world_LightList_703DE0[j].worldDir.y = world_HMapBuffer_703F40->lightTable->entries[i].vec.y;
          world_LightList_703DE0[j].worldDir.z = world_HMapBuffer_703F40->lightTable->entries[i].vec.z;
          color.r = world_HMapBuffer_703F40->lightTable->entries[i].color.r / 255.0f;
          color.g = world_HMapBuffer_703F40->lightTable->entries[i].color.g / 255.0f;
          color.b = world_HMapBuffer_703F40->lightTable->entries[i].color.b / 255.0f;
          math_Vec3Normalize_568A80(&color);
          world_LightList_703DE0[j].colorR = color.r;
          world_LightList_703DE0[j].colorG = color.g;
          world_LightList_703DE0[j].colorB = color.b;
        }
        world_hmap_703FA0.dirLights[j++] = &world_HMapBuffer_703F40->lightTable->entries[i];
      }
    }
    if ( !pass )
    {
      /* u16 global, zero-extended */
      poolCount = world_MaxTiles_650740 + coverageCount;
      baseNodeBudget = world_GetBaseMapNodeBudget_46CB62();
      world_AllocMapNodePool_4D8948(baseNodeBudget + poolCount);
      /* pass 1 runs only when pass 0 counted coverage */
      if ( !coverageCount )
        break;
    }
    ++pass;
  }
  if ( j < 4 )
    world_hmap_703FA0.dirLights[j] = 0;
  world_hmap_703FA0.ambientColor.r = (float)world_HMapBuffer_703F40->lightTable->ambientRaw[0];
  world_hmap_703FA0.ambientColor.g = (float)world_HMapBuffer_703F40->lightTable->ambientRaw[1];
  world_hmap_703FA0.ambientColor.b = (float)world_HMapBuffer_703F40->lightTable->ambientRaw[2];
  world_TintColor_704000.r = (float)((double)world_HMapBuffer_703F40->lightTable->tintNormalized[0] / 255.0f);
  world_TintColor_704000.g = (float)((double)world_HMapBuffer_703F40->lightTable->tintNormalized[1] / 255.0f);
  world_TintColor_704000.b = (float)((double)world_HMapBuffer_703F40->lightTable->tintNormalized[2] / 255.0f);
  if ( !isReload )
  {
    if ( j < 4 )
    {
      world_LightList_703DE0[j].next = 0;
      if ( j )
      {
        world_LightList_703DE0[j].prev = &world_LightList_703DE0[j - 1];
        world_LightList_703DE0[j - 1].next = &world_LightList_703DE0[j];
      }
      else
      {
        world_LightList_703DE0[0].prev = 0;
      }
      /* light node type 0, grey 0.5: not transformed by
       * hal_TransformLight_581FF0 (ambient term, inferred) */
      world_LightList_703DE0[j].type = 0;
      world_LightList_703DE0[j].colorR = 0.5f;
      world_LightList_703DE0[j].colorG = 0.5f;
      world_LightList_703DE0[j++].colorB = 0.5f;
    }
    if ( j > 0 )
      viewport_States_705000[0].viewCamera.lightList = world_LightList_703DE0;
  }
  return 1;
}

//----- (004D8948) --------------------------------------------------------
void __cdecl world_AllocMapNodePool_4D8948(int count)
{
  int i; // [esp+0h] [ebp-4h]

  world_MapNode_703F8C = (struct map_node *)gsys_Malloc_5846F0(12 * count, 0);
  if ( !world_MapNode_703F8C )
    _assert(MAP_NODES_POOL_NEQ_NULL_60292C, WORLD_PC_C_602900, 189);
  for ( i = 0; i < count; ++i )
  {
    /* prevIndex = i - 1, stored as u16 (node 0 -> 0xFFFF); fields +4/+6 are
     * left untouched */
    world_MapNode_703F8C[i].prevIndex = (uint16_t)(i - 1);
    world_MapNode_703F8C[i].nextIndex = (uint16_t)(i + 1);
    world_MapNode_703F8C[i].value = 0;
  }
  /* last node: nextIndex = 0xFFFF (null index) */
  world_MapNode_703F8C[count - 1].nextIndex = 0xFFFF;
  world_MapNode_703F8C->prevIndex = 0xFFFF;
  /* u16 right behind the head index (0x703DCC + 2), written only here */
  world_MapNodeTail_703DCE = 0xFFFF;
  world_CurrentMapNode_703DCC = 0;
}

//----- (004D8A11) --------------------------------------------------------
void __cdecl world_UnloadLevel_4D8A11(void)
{
  if ( world_HMapBuffer_703F40 )
  {
    gsys_free_584960(world_hmap_703FA0.omap);
    gsys_free_584960(world_hmap_703FA0.tcache);
    gsys_free_584960(world_HMapBuffer_703F40);
    world_HMapBuffer_703F40 = 0;
  }
  if ( game_levelId_704264 != 10 )
  {
    tileCache_PreShutdown_4CF9A1();
    tileCache_Shutdown_4CF964();
    world_FreeMapNodePool_4D8A6F();
    gsys_free_584960(world_SortedPool_703F90);
  }
}

//----- (004D8A6F) --------------------------------------------------------
void __cdecl world_FreeMapNodePool_4D8A6F(void)
{
  gsys_free_584960(world_MapNode_703F8C);
}

//----- (004D8BC0) --------------------------------------------------------
uint16_t __cdecl world_CreateOrLoadMaterial_4D8BC0(uint8_t *textureBlob, uint16_t *matIds, int textureIndex)
{
  struct hal_tex_info texInfo; // [esp+4h] [ebp-58h] BYREF
  struct hal_material material; // [esp+38h] [ebp-24h] BYREF

  if ( matIds[textureIndex] == 0xFFFF )
  {
    /* material name "pcworld<textureIndex>" */
    sprintf(material.name, "pcworld%d", textureIndex);
    texInfo.texture_format.fmtVersion = 1;
    /* pixels: blob + 2096 * index (the textureBlob argument slot holds this
     * pointer) */
    texInfo.data = &textureBlob[2096 * textureIndex];
    /* 64x64 texels */
    texInfo.height = 64;
    texInfo.width = 64;
    texInfo.texture_format.formatWord = 0;
    /* palette: pixels + 2048 (same argument slot, advanced) */
    texInfo.palette_offset = (int)(texInfo.data + 2048);
    texInfo.name = material.name;
    matIds[textureIndex] = (uint16_t)hal_CreateMaterial_5698B0(&material, &texInfo, 1);
    if ( matIds[textureIndex] == 0xFFFF )
      _assert(MAT_IDS_NUM_NEQ_0XFFFF_602980, WORLD_PC_C_602950, 53);
  }
  return matIds[textureIndex];
}

//----- (004D8C87) --------------------------------------------------------
void __cdecl world_LoadMaterialIdTable_4D8C87(world_hmap *hmap, unsigned int matCount, char *texBlobPath)
{
  uint16_t textureId; // ax
  uint16_t frameTextureId; // cx
  uint16_t materialId; // ax
  unsigned int frameCount; // [esp+0h] [ebp-7Ch]
  uint8_t *textureBlob; // [esp+8h] [ebp-74h]
  int handleIndex; // [esp+Ch] [ebp-70h]
  unsigned int frameIndex; // [esp+44h] [ebp-38h]
  unsigned int index; // [esp+48h] [ebp-34h]
  unsigned int tcacheIndex; // [esp+48h] [ebp-34h]
  int animIndex; // [esp+48h] [ebp-34h]
  uint16_t *matIds; // [esp+4Ch] [ebp-30h]
  struct world_HMapTCacheEntry *outFrameTable; // [esp+50h] [ebp-2Ch] BYREF
  unsigned int size; // [esp+54h] [ebp-28h]

  matIds = (uint16_t *)gsys_Malloc_5846F0(0x258u, 0);
  if ( !matIds )
    _assert(MAT_IDS_NEQ_NULL_6029C8, WORLD_PC_C_602998, 69);
  for ( index = 0; index < 0x12C; ++index )
    matIds[index] = 0xFFFF;
  size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, texBlobPath);
  textureBlob = (uint8_t *)gsys_Malloc_5846F0(size, 0);
  if ( !textureBlob )
    _assert(BUFFER_NEQ_NULL_602A08, WORLD_PC_C_6029D8, 77);
  handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, 0, game_DataResourceId_7051F0, texBlobPath, 0);
  gsys_GetData_587500(game_ThreadIndex_704FF0, 0, handleIndex, 0, size, textureBlob);
  gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);
  for ( tcacheIndex = 0; tcacheIndex < matCount; ++tcacheIndex )
  {
    /* texture number = textureId & 0x3FFF */
    textureId = hmap->tcache[tcacheIndex].textureId;
    textureId &= 0x3FFFu;
    hmap->tcache[tcacheIndex].materialId = world_CreateOrLoadMaterial_4D8BC0(textureBlob, matIds, textureId);
  }
  for ( animIndex = 0; ; ++animIndex )
  {
    frameCount = worldWater_GetAnimatedTextureFrames_4D9CEB(animIndex, &outFrameTable);
    if ( !frameCount )
      break;
    for ( frameIndex = 0; frameIndex < frameCount; ++frameIndex )
    {
      frameTextureId = outFrameTable[frameIndex].textureId;
      frameTextureId &= 0x3FFFu;
      materialId = world_CreateOrLoadMaterial_4D8BC0(textureBlob, matIds, frameTextureId);
      outFrameTable[frameIndex].materialId = materialId;
    }
  }
  gsys_free_584960(textureBlob);
  gsys_free_584960(matIds);
}
