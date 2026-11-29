/**
 * @file shadows_state.c
 * @brief shadows_state allocation and render-part initialisation.
 *
 * Original source: D:\Scoundrel\Code\RoguePC\src\main\shadows.c
 */
#include "internal/shadows_internal.h"

struct shadows_state *__cdecl shadows_AllocState_48785B(float dimX, float dimY, uint16_t textureClass)
{
    struct shadows_state *sv;

    sv = (struct shadows_state *)gsys_Malloc_5846F0(0x1CCu, 0);
    if ( !sv )
        gsys_ReportFatalAssert(SV_NEQ_NULL_5FB3A0, SHADOWS_C_5FB370, 232);
    shadows_EnsureMaterialLoaded_487710(textureClass & 0xF);
    shadows_InitInterior_487927(sv, 1.0f, 1.0f, shadows_MaterialByClass_704CA0[textureClass & 0xF]);
    sv->dimX = dimX;
    sv->dimY = dimY;
    sv->axialOffset = 0.0f;
    sv->lateralOffset = 0.0f;
    sv->fadeHeight = 2.0f;
    sv->alphaScale = 1.0f;
    sv->lightSlant = 0.5f;
    sv->cooldownTicks = 0;
    sv->alphaRamp = 255;
    return sv;
}

void __cdecl shadows_InitInterior_487927(
        struct shadows_state *self,
        float unusedScale1,
        float unusedScale2,
        uint16_t materialId)
{
    (void)unusedScale1;
    (void)unusedScale2;

    self->node.firstChild = NULL;
    self->node.field_08 = 0;
    self->node.prev_scene_node = NULL;
    self->node.nextSibling = NULL;
    self->node.renderList = &self->halObject;
    self->node.field_14 = 0;
    self->halObject.prev = NULL;
    self->halObject.next = NULL;
    self->halObject.indirectObject = NULL;
    self->halObject.flags = 0x02960001u;    /* bit 0: vertex buffer holds float xyz */
    self->halObject.distance = 0.0f;
    self->halObject.lightList = 0;
    self->halObject.vertexCount = 9;        /* the 3x3 grid */
    self->halObject.normalCount = 0;
    self->halObject.meshGroupList = &self->ramp;
    self->halObject.vertexBuffer = self->gridVertices;
    self->halObject.normalBuffer = NULL;
    hal_ClearCacheRef_56E960(&self->halObject);
    self->ramp.prev = NULL;
    self->ramp.next = NULL;
    self->ramp.base = self->rampRecords;
    self->ramp.count = 4;
    memcpy(self->rampRecords, shadows_StateInteriorTemplate_5FB2B8, 0xA0u);
    /* One dword store per record at hdr+0x08: reserved08 = 0, materialIdx = materialId. */
    self->rampRecords[3].hdr.reserved08 = 0;
    self->rampRecords[3].hdr.materialIdx = materialId;
    self->rampRecords[2].hdr.reserved08 = self->rampRecords[3].hdr.reserved08;
    self->rampRecords[2].hdr.materialIdx = self->rampRecords[3].hdr.materialIdx;
    self->rampRecords[1].hdr.reserved08 = self->rampRecords[2].hdr.reserved08;
    self->rampRecords[1].hdr.materialIdx = self->rampRecords[2].hdr.materialIdx;
    self->rampRecords[0].hdr.reserved08 = self->rampRecords[1].hdr.reserved08;
    self->rampRecords[0].hdr.materialIdx = self->rampRecords[1].hdr.materialIdx;
    if ( materialId == shadows_MaterialByClass_704CA0[5] || materialId == shadows_MaterialByClass_704CA0[12] )
    {
        self->rampRecords[3].uv[1][0] = 2048;
        self->rampRecords[3].uv[0][0] = 2048;
        self->rampRecords[2].uv[3][0] = 2048;
        self->rampRecords[2].uv[2][0] = 2048;
        self->rampRecords[1].uv[1][0] = 2048;
        self->rampRecords[1].uv[0][0] = 2048;
        self->rampRecords[0].uv[3][0] = 2048;
        self->rampRecords[0].uv[2][0] = 2048;
        self->rampRecords[3].uv[3][0] = 4096;
        self->rampRecords[3].uv[2][0] = 4096;
        self->rampRecords[1].uv[3][0] = 4096;
        self->rampRecords[1].uv[2][0] = 4096;
    }
}
