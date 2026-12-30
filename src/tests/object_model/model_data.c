/**
 * @file model_data.c
 * @brief Builds the HMT and HOB file of the model tests.
 */

#include <string.h>

#include "model_data.h"

/* ------------------------------------------------------------------ */
/*  Writers                                                             */
/* ------------------------------------------------------------------ */

void put16(uint8_t *buf, uint32_t offset, uint32_t value)
{
    buf[offset] = (uint8_t)value;
    buf[offset + 1] = (uint8_t)(value >> 8);
}

void put32(uint8_t *buf, uint32_t offset, uint32_t value)
{
    put16(buf, offset, value & 0xFFFF);
    put16(buf, offset + 2, value >> 16);
}

/* ------------------------------------------------------------------ */
/*  Synthetic HMT file                                                  */
/* ------------------------------------------------------------------ */

uint8_t hmt[HMT_SIZE];

size_t build_hmt(void)
{
    memset(hmt, 0, sizeof(hmt));
    put16(hmt, 0, 2);
    put32(hmt, 4, HMT_TEX_SECTION);

    put16(hmt, HMT_MAT0, 1);
    put16(hmt, HMT_MAT0 + 2, 0);
    memcpy(hmt + HMT_MAT0 + 0x14, "metal", 5);
    memcpy(hmt + HMT_MAT1 + 0x14, "plain", 5);

    put16(hmt, HMT_TEX_SECTION, 1);
    put32(hmt, HMT_TEX0 + 0x00, HMT_PIXELS);
    put32(hmt, HMT_TEX0 + 0x20, HMT_PALETTE);
    put32(hmt, HMT_TEX0 + 0x24, HMT_NAME);
    put16(hmt, HMT_TEX0 + 0x28, 4);
    put16(hmt, HMT_TEX0 + 0x2A, 4);
    hmt[HMT_TEX0 + 0x2C] = 1;
    hmt[HMT_TEX0 + 0x2D] = 1;
    put16(hmt, HMT_TEX0 + 0x2E, 0x0300);
    memcpy(hmt + HMT_NAME, "hull", 4);
    return HMT_SIZE;
}

/* ------------------------------------------------------------------ */
/*  Synthetic HOB file                                                  */
/* ------------------------------------------------------------------ */

uint8_t hob[HOB_BUFFER_SIZE];

uint32_t face_layout(uint32_t uvs, uint32_t normals, uint32_t colors, uint32_t vertices, uint32_t size)
{
    return (uvs / 4) | (normals / 4) << 6 | (colors / 4) << 12 | (vertices / 4) << 18 | (size / 4) << 24;
}

static void put_mesh(uint32_t mesh, uint32_t vertexCount, uint32_t chain, uint32_t positions, uint32_t normals)
{
    put32(hob, mesh - 4, HOB_SIZE);
    put32(hob, mesh + 0x14, vertexCount);
    put32(hob, mesh + 0x18, 1);
    put32(hob, mesh + 0x20, chain);
    put32(hob, mesh + 0x24, positions);
    put32(hob, mesh + 0x28, normals);
}

size_t build_hob(void)
{
    memset(hob, 0, sizeof(hob));
    put16(hob, 0, 1);
    put32(hob, 4, HOB_MESH - 4);

    memcpy(hob + HOB_OBJECT, "ship", 4);
    put32(hob, HOB_OBJECT + 0x10, HOB_NODE);
    put32(hob, HOB_OBJECT + 0x14, HOB_PARTS);
    put32(hob, HOB_OBJECT + 0x18, HOB_LOD0);
    put32(hob, HOB_OBJECT + 0x1C, HOB_LOD1);
    put32(hob, HOB_OBJECT + 0x28, HOB_PART_NAMES);
    put32(hob, HOB_OBJECT + 0x2C, HOB_MESH_DIR);
    put32(hob, HOB_OBJECT + 0x30, HOB_ANCHORS);
    put32(hob, HOB_OBJECT + 0x58, HOB_SHAPES);

    put16(hob, HOB_PARTS, 1);
    put16(hob, HOB_PARTS + 2, 1);
    put32(hob, HOB_PARTS + 4 + 4, HOB_NODE);

    memcpy(hob + HOB_PART_NAMES, "body", 4);
    hob[HOB_PART_NAMES + 9] = 0;

    put32(hob, HOB_MESH_DIR, HOB_MESH);
    memcpy(hob + HOB_MESH_DIR + 4, "hull", 4);

    memcpy(hob + HOB_ANCHORS, "GUN", 3);
    hob[HOB_ANCHORS + 6] = 0;
    hob[HOB_ANCHORS + 7] = 1;

    hob[HOB_SHAPES + 28 + 1] = 0xFF;

    put16(hob, HOB_LOD0, 1);
    put32(hob, HOB_LOD0 + 4, HOB_MESH);
    put16(hob, HOB_LOD1, 1);
    put32(hob, HOB_LOD1 + 4, HOB_MESH1);

    put32(hob, HOB_NODE + 0x10, HOB_MESH);

    put_mesh(HOB_MESH, 4, HOB_CHAIN, HOB_POSITIONS, HOB_NORMALS);
    put_mesh(HOB_MESH1, 3, HOB_CHAIN1, HOB_POSITIONS1, HOB_NORMALS1);

    put32(hob, HOB_CHAIN + 0x08, HOB_QUAD);
    put32(hob, HOB_CHAIN + 0x0C, 2);

    /* Textured quad with one color and one normal. */
    put32(hob, HOB_QUAD, 0x2C);
    put32(hob, HOB_QUAD + 4, face_layout(28, 20, 24, 12, 44));
    put16(hob, HOB_QUAD + 10, 0);
    put16(hob, HOB_QUAD + 12, 0);
    put16(hob, HOB_QUAD + 14, 1);
    put16(hob, HOB_QUAD + 16, 2);
    put16(hob, HOB_QUAD + 18, 3);

    /* Triangle with a color per corner and one normal. */
    put32(hob, HOB_TRI, 0x10);
    put32(hob, HOB_TRI + 4, face_layout(0, 20, 24, 12, 36));
    put16(hob, HOB_TRI + 10, 1);
    put16(hob, HOB_TRI + 12, 3);
    put16(hob, HOB_TRI + 14, 2);
    put16(hob, HOB_TRI + 16, 1);

    put32(hob, HOB_CHAIN1 + 0x08, HOB_TRI1);
    put32(hob, HOB_CHAIN1 + 0x0C, 1);
    put32(hob, HOB_TRI1, 0);
    put32(hob, HOB_TRI1 + 4, face_layout(0, 20, 24, 12, 28));
    put16(hob, HOB_TRI1 + 12, 0);
    put16(hob, HOB_TRI1 + 14, 1);
    put16(hob, HOB_TRI1 + 16, 2);
    return HOB_SIZE;
}
