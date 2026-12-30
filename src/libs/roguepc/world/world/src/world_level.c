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

#include "data/data.h"
#include "internal/world_internal.h"
#include "internal/world_level_check.h"
#include <stdlib.h>
#include <stdarg.h>


void __cdecl world_LoadLevel_4D7BE6(int maxTiles)
{
  float highHeight;
  float lowHeight;
  int levelChar;
  char refTmPath[40];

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

/* Loads a file of the level into new memory. */
static void *world_LoadLevelFile(const char *path, int *fileSize)
{
    void *data;
    enum gsys_load_file_result result;

    /* Port change: one call loads the file. The original asks for the length, allocates, loads, reads and unloads. */
    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, path, 0, &data, fileSize);

    /* Guard: a failure ends the program with the name of the file; the original goes on without the content. */
    if (result != GSYS_LOAD_FILE_OK)
    {
        data_EndForBadFile(path, gsys_GetLoadFileResultText(result));
    }

    return data;
}

/* Guard: a damaged file of the level ends the program with its name. */
static void world_RequireLevelFile(const char *path, const char *checkError)
{
    if (checkError)
    {
        data_EndForBadFile(path, checkError);
    }
}

/* Ends the program for a map whose lights need more map nodes than an index can name. */
static void world_EndForLights(const char *levelPathPrefix)
{
    char path[40];

    snprintf(path, sizeof(path), "%s/hmp", levelPathPrefix);
    data_EndForBadFile(path, "lights cover too many cells");
}

int __cdecl world_LoadHeightMap_4D7DD9(int isReload, const char *levelPathPrefix)
{
  uint16_t wordValue;
  int poolCount;
  int baseNodeBudget;
  int pass;
  int k;
  int coverageCount;
  char path[40];
  int j;
  struct world_RGBColor color;
  int i;
  int fileSize;
  int roughness;
  int cellCount;

  sprintf(path, "%s/hmp", levelPathPrefix);
  world_HMapBuffer_703F40 = world_LoadLevelFile(path, &fileSize);
  world_RequireLevelFile(path, world_CheckHeightMap(world_HMapBuffer_703F40, (size_t)fileSize));

  /* file-relative table offsets -> pointers */
  world_HMapBuffer_703F40->cellTable =
      (struct world_HMapCell *)((char *)world_HMapBuffer_703F40->cellTable + (uintptr_t)world_HMapBuffer_703F40);
  world_HMapBuffer_703F40->lightTable =
      (struct world_HMapLightTable *)((char *)world_HMapBuffer_703F40->lightTable + (uintptr_t)world_HMapBuffer_703F40);
  world_hmap_703FA0.words = world_HMapBuffer_703F40->wordTable;
  world_hmap_703FA0.cells = world_HMapBuffer_703F40->cellTable;
  cellCount = world_HMapBuffer_703F40->cellCount;
  for (i = 0; i < cellCount; ++i)
  {
      roughness = 0;
      for (j = 1; j < 4; ++j)
      {
          for (k = 1; k < 4; ++k)
          {
              /* sum of |s[j][k] - neighbour| for left [j][k-1], right [j][k+1],
               * up [j-1][k], down [j+1][k] (signed bytes, movsx) */
              roughness += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j][k - 1]);
              roughness += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j][k + 1]);
              roughness += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j - 1][k]);
              roughness += abs(world_hmap_703FA0.cells[i].stencil[j][k] - world_hmap_703FA0.cells[i].stencil[j + 1][k]);
          }
      }
      /* signed compare (jge): sum < 20 -> cell flags bit 0 (smooth) */
      if (roughness < 20)
      {
          world_hmap_703FA0.cells[i].flags |= WORLD_HMAPCELL_SMOOTH;
      }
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
  /* Guard: too little memory ends the program; the original reports it and writes through NULL. */
  if (!world_hmap_703FA0.omap)
  {
      gsys_ReportFatalAssert(WORLD_HMAP_OMAP_NEQ_NULL_602890, WORLD_PC_C_602864, 1760);
  }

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
  world_hmap_703FA0.tcache = world_LoadLevelFile(path, &fileSize);
  world_RequireLevelFile(
      path, world_CheckTextureTable(world_hmap_703FA0.tcache, (size_t)fileSize, world_HMapBuffer_703F40->textureCount));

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
          {
              coverageCount += tileLight_LightCoverage2x2_4D2BA7(&world_HMapBuffer_703F40->lightTable->entries[i], 0);

              /* Guard: the map nodes have 15-bit indices. Checked for each light, so that the sum cannot overflow. */
              if (coverageCount > WORLD_LEVEL_MAX_MAP_NODES)
              {
                  world_EndForLights(levelPathPrefix);
              }
          }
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

      /* Guard: the same limit for all nodes of the level. */
      if (baseNodeBudget + poolCount > WORLD_LEVEL_MAX_MAP_NODES)
      {
          world_EndForLights(levelPathPrefix);
      }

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

void __cdecl world_AllocMapNodePool_4D8948(int count)
{
  int i;

  world_MapNode_703F8C = (struct map_node *)gsys_Malloc_5846F0(12 * count, 0);
  /* Guard: too little memory ends the program; the original reports it and writes through NULL. */
  if (!world_MapNode_703F8C)
  {
      gsys_ReportFatalAssert(MAP_NODES_POOL_NEQ_NULL_60292C, WORLD_PC_C_602900, 189);
  }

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

void __cdecl world_FreeMapNodePool_4D8A6F(void)
{
  gsys_free_584960(world_MapNode_703F8C);
}

uint16_t __cdecl world_CreateOrLoadMaterial_4D8BC0(uint8_t *textureBlob, uint16_t *matIds, int textureIndex)
{
  struct hal_tex_info texInfo;
  struct hal_material material;

  if ( matIds[textureIndex] == 0xFFFF )
  {
    /* material name "pcworld<textureIndex>" */
    sprintf(material.name, "pcworld%d", textureIndex);
    texInfo.texture_format.fmtVersion = 1;
    /* pixels: blob + 2096 * index (the textureBlob argument slot holds this
     * pointer) */
    texInfo.data = &textureBlob[WORLD_LEVEL_TEXTURE_SIZE * textureIndex];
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

void __cdecl world_LoadMaterialIdTable_4D8C87(world_hmap *hmap, unsigned int matCount, char *texBlobPath)
{
  uint16_t textureId;
  uint16_t frameTextureId;
  uint16_t materialId;
  unsigned int frameCount;
  uint8_t *textureBlob;
  unsigned int frameIndex;
  unsigned int index;
  unsigned int tcacheIndex;
  int animIndex;
  uint16_t *matIds;
  struct world_HMapTCacheEntry *outFrameTable;
  int fileSize;

  matIds = (uint16_t *)gsys_Malloc_5846F0(WORLD_LEVEL_MAX_TEXTURES * sizeof(*matIds), 0);
  /* Guard: too little memory ends the program; the original reports it and writes through NULL. */
  if (!matIds)
  {
      gsys_ReportFatalAssert(MAT_IDS_NEQ_NULL_6029C8, WORLD_PC_C_602998, 69);
  }

  for (index = 0; index < WORLD_LEVEL_MAX_TEXTURES; ++index)
  {
      matIds[index] = 0xFFFF;
  }
  textureBlob = world_LoadLevelFile(texBlobPath, &fileSize);
  world_RequireLevelFile(texBlobPath, world_CheckTextures(hmap->tcache, matCount, (size_t)fileSize));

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
