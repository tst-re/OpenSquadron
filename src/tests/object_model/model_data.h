#pragma once

/**
 * @file model_data.h
 * @brief A synthetic HMT and HOB file for the tests of the model checks and of the model loader.
 *
 * The files are built in memory; a test damages one field with put16 or put32.
 */

#include <stddef.h>
#include <stdint.h>

/* Two materials (the first textured), one 4x4 16-color texture, and 64 spare bytes at the end. */
enum
{
    HMT_MAT0 = 8,
    HMT_MAT1 = 8 + 36,
    HMT_TEX_SECTION = 80,
    HMT_TEX0 = 84,
    HMT_NAME = 136,
    HMT_PALETTE = 152,
    HMT_PIXELS = 200,
    HMT_SPARE = 208,
    HMT_SIZE = 272
};

/* One object with one part, one scene node holding a quad and a triangle, and one LOD 1 mesh. */
enum
{
    HOB_OBJECT = 8,
    HOB_PARTS = 124,
    HOB_PART_NAMES = 136,
    HOB_MESH_DIR = 148,
    HOB_ANCHORS = 172,
    HOB_SHAPES = 220,
    HOB_LOD0 = 276,
    HOB_LOD1 = 288,
    HOB_NODE = 300,
    HOB_MESH = 436,
    HOB_MESH1 = 532,
    HOB_CHAIN = 624,
    HOB_QUAD = 640,
    HOB_TRI = 684,
    HOB_CHAIN1 = 720,
    HOB_TRI1 = 736,
    HOB_POSITIONS = 764,
    HOB_NORMALS = 796,
    HOB_POSITIONS1 = 804,
    HOB_NORMALS1 = 828,
    HOB_SIZE = 836
};

/* The file and space for the 70 nodes of the nesting test. */
#define HOB_BUFFER_SIZE (HOB_SIZE + 70 * 132)

/** The HMT file build_hmt() makes. */
extern uint8_t hmt[HMT_SIZE];

/** The HOB file build_hob() makes. */
extern uint8_t hob[HOB_BUFFER_SIZE];

/** Writes a little-endian 16-bit value. */
void put16(uint8_t *buf, uint32_t offset, uint32_t value);

/** Writes a little-endian 32-bit value. */
void put32(uint8_t *buf, uint32_t offset, uint32_t value);

/** Gives the layoutWord of a face: block offsets in bytes. */
uint32_t face_layout(uint32_t uvs, uint32_t normals, uint32_t colors, uint32_t vertices, uint32_t size);

/** Builds the valid HMT file in hmt and returns its size. */
size_t build_hmt(void);

/** Builds the valid HOB file, with one object named "ship", in hob and returns its size. */
size_t build_hob(void);
