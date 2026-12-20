/**
 * @file test_object_model.c
 * @brief Unit tests of the model file checks (docs/formats/hmt.md, docs/formats/hob.md): a synthetic HMT and
 *        HOB file pass, and every kind of damage the loader would follow out of the file is rejected.
 *
 * The files are built in memory by build_hmt() and build_hob(); each test damages one field and checks the
 * reason the check returns.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "internal/object_model_check.h"

/* ------------------------------------------------------------------ */
/*  Writers                                                             */
/* ------------------------------------------------------------------ */

static void put16(uint8_t *buf, uint32_t offset, uint32_t value)
{
    buf[offset] = (uint8_t)value;
    buf[offset + 1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *buf, uint32_t offset, uint32_t value)
{
    put16(buf, offset, value & 0xFFFF);
    put16(buf, offset + 2, value >> 16);
}

/* ------------------------------------------------------------------ */
/*  Synthetic HMT file                                                  */
/* ------------------------------------------------------------------ */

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

static uint8_t hmt[HMT_SIZE];

static size_t build_hmt(void)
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

static void assert_hmt_rejected(size_t size, const char *reason)
{
    const char *error = object_CheckHmt(hmt, size);

    assert_non_null(error);
    assert_string_equal(error, reason);
}

/* ------------------------------------------------------------------ */
/*  Synthetic HOB file                                                  */
/* ------------------------------------------------------------------ */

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
static uint8_t hob[HOB_SIZE + 70 * 132];

/* layoutWord of a face: block offsets in bytes. */
static uint32_t face_layout(uint32_t uvs, uint32_t normals, uint32_t colors, uint32_t vertices, uint32_t size)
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

static size_t build_hob(void)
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

static void assert_hob_rejected(size_t size, unsigned int matCount, const char *reason)
{
    const char *error = object_CheckHob(hob, size, matCount);

    assert_non_null(error);
    assert_string_equal(error, reason);
}

/* ------------------------------------------------------------------ */
/*  HMT tests                                                           */
/* ------------------------------------------------------------------ */

static void test_object_model_hmt_valid_accepted(void **state)
{
    (void)state;
    assert_null(object_CheckHmt(hmt, build_hmt()));
}

static void test_object_model_hmt_truncated_header_rejected(void **state)
{
    (void)state;
    build_hmt();
    assert_hmt_rejected(7, "file shorter than its header");
}

static void test_object_model_hmt_material_count_too_large_rejected(void **state)
{
    (void)state;
    build_hmt();
    put16(hmt, 0, 0xFFFF);
    assert_hmt_rejected(HMT_SIZE, "material table outside the file");
}

static void test_object_model_hmt_material_name_without_nul_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, 4, 0);
    put16(hmt, HMT_MAT0, 0);
    memset(hmt + HMT_MAT1 + 0x14, 'A', 16);
    assert_hmt_rejected(HMT_TEX_SECTION, "material name outside the file");
}

static void test_object_model_hmt_texture_section_past_end_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, 4, HMT_SIZE - 2);
    assert_hmt_rejected(HMT_SIZE, "texture table outside the file");
}

static void test_object_model_hmt_texture_count_too_large_rejected(void **state)
{
    (void)state;
    build_hmt();
    put16(hmt, HMT_TEX_SECTION, 100);
    assert_hmt_rejected(HMT_SIZE, "texture table outside the file");
}

static void test_object_model_hmt_texture_index_too_large_rejected(void **state)
{
    (void)state;
    build_hmt();
    put16(hmt, HMT_MAT0 + 2, 1);
    assert_hmt_rejected(HMT_SIZE, "material texture index outside the texture table");
}

static void test_object_model_hmt_textured_material_without_textures_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, 4, 0);
    assert_hmt_rejected(HMT_SIZE, "material texture index outside the texture table");
}

static void test_object_model_hmt_untextured_materials_without_textures_accepted(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, 4, 0);
    put16(hmt, HMT_MAT0, 0);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
}

static void test_object_model_hmt_texture_name_missing_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, HMT_TEX0 + 0x24, 0);
    assert_hmt_rejected(HMT_SIZE, "texture name outside the file or too long");
}

static void test_object_model_hmt_texture_name_past_end_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, HMT_TEX0 + 0x24, HMT_SIZE);
    assert_hmt_rejected(HMT_SIZE, "texture name outside the file or too long");
}

static void test_object_model_hmt_alpha_map4_checked(void **state)
{
    (void)state;
    build_hmt();

    /* 4x4 ARGB1555 with a 4-bit alpha map at scale 1: 2 bytes per row, 4 rows. */
    put16(hmt, HMT_TEX0 + 0x2E, 0x0B02);
    hmt[HMT_TEX0 + 0x2D] = 0;
    put32(hmt, HMT_TEX0 + 0x04, HMT_SIZE - 8);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
    put32(hmt, HMT_TEX0 + 0x04, HMT_SIZE - 7);
    assert_hmt_rejected(HMT_SIZE, "texture alpha map outside the texture data");
}

static void test_object_model_hmt_texture_table_over_materials_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, 4, 4);
    assert_hmt_rejected(HMT_SIZE, "texture table overlaps the material table");
}

static void test_object_model_hmt_texture_name_too_long_rejected(void **state)
{
    (void)state;
    build_hmt();

    /* 16 characters are accepted, 17 are not. */
    memcpy(hmt + HMT_NAME, "abcdefghijklmnop", 16);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
    hmt[HMT_NAME + 16] = 'q';
    assert_hmt_rejected(HMT_SIZE, "texture name outside the file or too long");
}

static void test_object_model_hmt_pixels_in_tables_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, HMT_TEX0 + 0x00, HMT_TEX0);
    assert_hmt_rejected(HMT_SIZE, "texture pixels outside the texture data");
}

static void test_object_model_hmt_texture_without_pixels_rejected(void **state)
{
    (void)state;
    build_hmt();
    put16(hmt, HMT_TEX0 + 0x28, 0);
    assert_hmt_rejected(HMT_SIZE, "texture without pixels");
}

static void test_object_model_hmt_unknown_pixel_class_rejected(void **state)
{
    (void)state;
    build_hmt();
    put16(hmt, HMT_TEX0 + 0x2E, 0x0306);
    assert_hmt_rejected(HMT_SIZE, "unknown texture pixel class");
}

static void test_object_model_hmt_several_levels_rejected(void **state)
{
    (void)state;
    build_hmt();
    hmt[HMT_TEX0 + 0x2C] = 2;
    assert_hmt_rejected(HMT_SIZE, "texture with more than one level");
}

static void test_object_model_hmt_several_levels_forced_single_accepted(void **state)
{
    (void)state;
    build_hmt();
    hmt[HMT_TEX0 + 0x2C] = 2;
    put16(hmt, HMT_TEX0 + 0x2E, 0x1300);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
}

static void test_object_model_hmt_pixels_past_end_rejected(void **state)
{
    (void)state;
    build_hmt();
    put16(hmt, HMT_TEX0 + 0x28, 64);
    assert_hmt_rejected(HMT_SIZE, "texture pixels outside the texture data");
}

static void test_object_model_hmt_pixel_size_follows_class(void **state)
{
    (void)state;
    build_hmt();

    /* 4x4 RGB needs 48 bytes from 200, RGBA 64 bytes: both fit in 72; 5x5 RGBA (100) does not. */
    put16(hmt, HMT_TEX0 + 0x2E, 0x0303);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
    put16(hmt, HMT_TEX0 + 0x2E, 0x8303);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
    put16(hmt, HMT_TEX0 + 0x28, 5);
    put16(hmt, HMT_TEX0 + 0x2A, 5);
    assert_hmt_rejected(HMT_SIZE, "texture pixels outside the texture data");
}

static void test_object_model_hmt_palette_missing_rejected(void **state)
{
    (void)state;
    build_hmt();
    put32(hmt, HMT_TEX0 + 0x20, 0);
    assert_hmt_rejected(HMT_SIZE, "texture palette outside the texture data");
}

static void test_object_model_hmt_palette_past_end_rejected(void **state)
{
    (void)state;
    build_hmt();

    /* 16 RGB entries fit at 230; 16 RGBA entries (alpha flag) do not. */
    put32(hmt, HMT_TEX0 + 0x20, HMT_SIZE - 48);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
    put16(hmt, HMT_TEX0 + 0x2E, 0x8300);
    assert_hmt_rejected(HMT_SIZE, "texture palette outside the texture data");
}

static void test_object_model_hmt_alpha_map_checked(void **state)
{
    (void)state;
    build_hmt();

    /* 4x4 ARGB1555 (32 bytes) with an 8-bit alpha map at scale 2: 2x2 bytes. */
    put16(hmt, HMT_TEX0 + 0x2E, 0x0702);
    put32(hmt, HMT_TEX0 + 0x04, HMT_SIZE - 4);
    assert_null(object_CheckHmt(hmt, HMT_SIZE));
    put32(hmt, HMT_TEX0 + 0x04, HMT_SIZE - 3);
    assert_hmt_rejected(HMT_SIZE, "texture alpha map outside the texture data");
    put32(hmt, HMT_TEX0 + 0x04, 0);
    assert_hmt_rejected(HMT_SIZE, "texture alpha map outside the texture data");
}

/* ------------------------------------------------------------------ */
/*  HOB tests                                                           */
/* ------------------------------------------------------------------ */

static void test_object_model_hob_valid_accepted(void **state)
{
    (void)state;
    assert_null(object_CheckHob(hob, build_hob(), 2));
}

static void test_object_model_hob_truncated_header_rejected(void **state)
{
    (void)state;
    build_hob();
    assert_hob_rejected(7, 2, "file shorter than its header");
}

static void test_object_model_hob_object_count_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    put16(hob, 0, 9);
    assert_hob_rejected(HOB_SIZE, 2, "object table outside the file");
}

static void test_object_model_hob_truncated_rejected(void **state)
{
    (void)state;
    build_hob();
    assert_hob_rejected(HOB_SIZE - 4, 2, "mesh end outside the file");
}

static void test_object_model_hob_part_table_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    put16(hob, HOB_PARTS, 200);
    assert_hob_rejected(HOB_SIZE, 2, "part table outside the file or overlaps another record");
}

static void test_object_model_hob_part_node_past_end_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_PARTS + 8, HOB_SIZE - 100);
    assert_hob_rejected(HOB_SIZE, 2, "part node not in the scene tree");
}

static void test_object_model_hob_mesh_directory_missing_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x2C, 0);
    assert_hob_rejected(HOB_SIZE, 2, "mesh directory outside the file or overlaps another record");
}

static void test_object_model_hob_mesh_directory_unterminated_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x2C, HOB_SIZE - 12);
    put32(hob, HOB_SIZE - 12, HOB_MESH);
    assert_hob_rejected(HOB_SIZE, 2, "mesh directory outside the file or overlaps another record");
}

static void test_object_model_hob_mesh_directory_entry_past_end_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_MESH_DIR, HOB_SIZE - 8);
    assert_hob_rejected(HOB_SIZE, 2, "mesh directory entry not a loaded mesh");
}

static void test_object_model_hob_part_name_index_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    hob[HOB_PART_NAMES + 9] = 1;
    assert_hob_rejected(HOB_SIZE, 2, "part index outside the part table");
}

static void test_object_model_hob_part_names_unterminated_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x28, HOB_SIZE - 4);
    memset(hob + HOB_SIZE - 4, 'x', 4);
    assert_hob_rejected(HOB_SIZE, 2, "part name table outside the file or overlaps another record");
}

static void test_object_model_hob_anchor_items_past_end_rejected(void **state)
{
    (void)state;
    build_hob();
    hob[HOB_ANCHORS + 7] = 200;
    assert_hob_rejected(HOB_SIZE, 2, "anchor table outside the file or overlaps another record");
}

static void test_object_model_hob_anchor_part_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    hob[HOB_ANCHORS + 6] = 1;
    assert_hob_rejected(HOB_SIZE, 2, "part index outside the part table");
}

static void test_object_model_hob_shape_part_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    hob[HOB_SHAPES + 1] = 3;
    assert_hob_rejected(HOB_SIZE, 2, "part index outside the part table");
}

static void test_object_model_hob_shapes_unterminated_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x58, HOB_SIZE - 28);
    assert_hob_rejected(HOB_SIZE, 2, "shape table outside the file or overlaps another record");
}

static void test_object_model_hob_lod_group_unterminated_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x18, HOB_SIZE - 8);
    put16(hob, HOB_SIZE - 8, 1);
    put32(hob, HOB_SIZE - 4, HOB_MESH);
    assert_hob_rejected(HOB_SIZE, 2, "LOD table outside the file or overlaps another record");
}

static void test_object_model_hob_lod_mesh_also_in_scene_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_LOD1 + 4, HOB_MESH);
    assert_hob_rejected(HOB_SIZE, 2, "mesh outside the file or overlaps another record");
}

static void test_object_model_hob_scene_node_past_end_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x10, HOB_SIZE - 100);
    assert_hob_rejected(HOB_SIZE, 2, "scene node outside the file or overlaps another record");
}

static void test_object_model_hob_scene_sibling_loop_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_NODE + 0x00, HOB_NODE);
    assert_hob_rejected(HOB_SIZE, 2, "scene node outside the file or overlaps another record");
}

static void test_object_model_hob_scene_child_loop_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_NODE + 0x0C, HOB_NODE);
    assert_hob_rejected(HOB_SIZE, 2, "scene node outside the file or overlaps another record");
}

static void test_object_model_hob_scene_parent_past_end_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_NODE + 0x08, HOB_SIZE);
    assert_hob_rejected(HOB_SIZE, 2, "scene node outside the file or overlaps another record");
}

static void test_object_model_hob_scene_nested_too_deep_rejected(void **state)
{
    uint32_t node;
    uint32_t first = HOB_SIZE;
    size_t size = sizeof(hob);
    int i;

    (void)state;
    build_hob();

    /* Hang a chain of 70 nested nodes under the scene root. */
    memset(hob + first, 0, size - first);
    put32(hob, HOB_NODE + 0x0C, first);
    for (i = 0, node = first; i < 70; ++i, node += 132)
    {
        put32(hob, node + 0x0C, i < 69 ? node + 132 : 0);
    }

    assert_hob_rejected(size, 2, "scene nodes nested too deep");

    /* The root and 63 levels below it are accepted. */
    put32(hob, first + 62 * 132 + 0x0C, 0);
    assert_null(object_CheckHob(hob, size, 2));
}

static void test_object_model_hob_mesh_before_end_word_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_NODE + 0x10, 2);
    assert_hob_rejected(HOB_SIZE, 2, "mesh outside the file or overlaps another record");
}

static void test_object_model_hob_mesh_chain_loop_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_MESH + 0x00, HOB_MESH);
    assert_hob_rejected(HOB_SIZE, 2, "mesh outside the file or overlaps another record");
}

static void test_object_model_hob_lod_mesh_next_not_followed(void **state)
{
    (void)state;
    build_hob();

    /* The loader clears the link of a LOD 1..3 mesh before it loads it. */
    put32(hob, HOB_MESH1 + 0x00, HOB_SIZE);
    assert_null(object_CheckHob(hob, HOB_SIZE, 2));
}

static void test_object_model_hob_mesh_end_before_mesh_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_MESH - 4, HOB_MESH - 8);
    assert_hob_rejected(HOB_SIZE, 2, "mesh end outside the file");
}

static void test_object_model_hob_vertex_count_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_MESH + 0x14, 0x20000000);
    assert_hob_rejected(HOB_SIZE, 2, "mesh vertex array outside the file");
}

static void test_object_model_hob_normals_missing_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_MESH + 0x28, 0);
    assert_hob_rejected(HOB_SIZE, 2, "mesh vertex array outside the file");
}

static void test_object_model_hob_face_chain_loop_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_CHAIN + 0x00, HOB_CHAIN);
    assert_hob_rejected(HOB_SIZE, 2, "face chain outside the file or overlaps another record");
}

static void test_object_model_hob_faces_shared_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_CHAIN + 0x08, HOB_TRI1);
    assert_hob_rejected(HOB_SIZE, 2, "face outside the file or overlaps another record");
}

static void test_object_model_hob_face_count_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_CHAIN + 0x0C, 1000000);
    assert_non_null(object_CheckHob(hob, HOB_SIZE, 2));
}

static void test_object_model_hob_face_size_zero_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_QUAD + 4, face_layout(28, 20, 24, 12, 0));
    assert_hob_rejected(HOB_SIZE, 2, "face outside the file or overlaps another record");
}

static void test_object_model_hob_face_past_end_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_CHAIN1 + 0x08, HOB_SIZE - 12);
    put32(hob, HOB_SIZE - 8, face_layout(0, 0, 0, 0, 252));
    assert_hob_rejected(HOB_SIZE, 2, "face outside the file or overlaps another record");
}

static void test_object_model_hob_face_material_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    assert_hob_rejected(HOB_SIZE, 1, "face material index outside the material table");
}

static void test_object_model_hob_face_vertex_too_large_rejected(void **state)
{
    (void)state;
    build_hob();
    put16(hob, HOB_QUAD + 18, 4);
    assert_hob_rejected(HOB_SIZE, 2, "face vertex index outside the mesh");
}

static void test_object_model_hob_face_lit_normal_too_large_rejected(void **state)
{
    (void)state;
    build_hob();

    /* Unlit, the normal value is not used; lit, it must name one of the mesh's normals. */
    put16(hob, HOB_QUAD + 20, 1);
    assert_null(object_CheckHob(hob, HOB_SIZE, 2));
    put32(hob, HOB_QUAD, 0x6C);
    put32(hob, HOB_QUAD + 4, face_layout(28, 12, 24, 12, 44));
    assert_hob_rejected(HOB_SIZE, 2, "face normal index outside the mesh");
}

static void test_object_model_hob_face_chain_without_faces_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_CHAIN + 0x08, 0);
    assert_hob_rejected(HOB_SIZE, 2, "face chain without faces");
}

static void test_object_model_hob_overlapping_nodes_rejected(void **state)
{
    (void)state;
    build_hob();

    /* A sibling 4 bytes on: its links are the first node's links, which the loader has already rebased. */
    put32(hob, HOB_NODE + 0x00, HOB_NODE + 4);
    put32(hob, HOB_NODE + 0x04, HOB_NODE);
    assert_non_null(object_CheckHob(hob, HOB_SIZE, 2));
}

static void test_object_model_hob_zero_end_marker_on_zero_link_accepted(void **state)
{
    (void)state;
    build_hob();

    /* The end markers of a LOD table may be the zero links of the next record: neither is rewritten. Here the
     * three groups of the LOD 1 table end on the node's next, prev and parent. */
    memmove(hob + HOB_NODE - 8, hob + HOB_LOD1, 8);
    put32(hob, HOB_OBJECT + 0x1C, HOB_NODE - 8);
    put16(hob, HOB_NODE - 8, 3);
    assert_null(object_CheckHob(hob, HOB_SIZE, 2));
}

static void test_object_model_hob_read_word_on_rewritten_word_rejected(void **state)
{
    (void)state;
    build_hob();

    /* A LOD table whose header is part of the matrix the loader builds. */
    put32(hob, HOB_OBJECT + 0x1C, HOB_NODE + 0x1C);
    assert_hob_rejected(HOB_SIZE, 2, "records overlap");
}

static void test_object_model_hob_read_table_on_rewritten_record_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_OBJECT + 0x30, HOB_NODE + 0x1C);
    assert_hob_rejected(HOB_SIZE, 2, "anchor table outside the file or overlaps another record");
}

static void test_object_model_hob_lod0_mesh_not_loaded_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_LOD0 + 4, HOB_SIZE - 72);
    assert_hob_rejected(HOB_SIZE, 2, "LOD 0 mesh not in the scene tree");
}

static void test_object_model_hob_lod0_second_group_checked(void **state)
{
    size_t size = HOB_SIZE + 100;

    (void)state;
    build_hob();

    /* A LOD 0 table with two groups; the mesh of the second is not loaded. */
    put32(hob, HOB_OBJECT + 0x18, HOB_SIZE);
    put16(hob, HOB_SIZE, 2);
    put32(hob, HOB_SIZE + 4, HOB_MESH);
    put32(hob, HOB_SIZE + 12, HOB_SIZE + 24);
    assert_hob_rejected(size, 2, "LOD 0 mesh not in the scene tree");
}

static void test_object_model_hob_face_uv_outside_face_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_QUAD + 4, face_layout(32, 20, 24, 12, 44));
    assert_hob_rejected(HOB_SIZE, 2, "face block outside the face");
}

static void test_object_model_hob_face_uv_unused_not_checked(void **state)
{
    (void)state;
    build_hob();

    /* Without the UV flag the renderer does not read the UV block, wherever it points. */
    put32(hob, HOB_TRI + 4, face_layout(252, 20, 24, 12, 36));
    assert_null(object_CheckHob(hob, HOB_SIZE, 2));
}

static void test_object_model_hob_face_corner_normals_outside_face_rejected(void **state)
{
    (void)state;
    build_hob();

    /* Color with per-corner normals: 4 normals at 40 run past the end of the 44-byte face. */
    put32(hob, HOB_QUAD, 0x6C);
    put32(hob, HOB_QUAD + 4, face_layout(28, 40, 24, 12, 44));
    assert_hob_rejected(HOB_SIZE, 2, "face block outside the face");
}

static void test_object_model_hob_face_corner_colors_outside_face_rejected(void **state)
{
    (void)state;
    build_hob();
    put32(hob, HOB_TRI + 4, face_layout(0, 20, 28, 12, 36));
    assert_hob_rejected(HOB_SIZE, 2, "face block outside the face");
}

int main(void)
{
    const struct CMUnitTest object_model_tests[] = {
        cmocka_unit_test(test_object_model_hmt_valid_accepted),
        cmocka_unit_test(test_object_model_hmt_truncated_header_rejected),
        cmocka_unit_test(test_object_model_hmt_material_count_too_large_rejected),
        cmocka_unit_test(test_object_model_hmt_material_name_without_nul_rejected),
        cmocka_unit_test(test_object_model_hmt_texture_section_past_end_rejected),
        cmocka_unit_test(test_object_model_hmt_texture_count_too_large_rejected),
        cmocka_unit_test(test_object_model_hmt_texture_index_too_large_rejected),
        cmocka_unit_test(test_object_model_hmt_textured_material_without_textures_rejected),
        cmocka_unit_test(test_object_model_hmt_untextured_materials_without_textures_accepted),
        cmocka_unit_test(test_object_model_hmt_texture_name_missing_rejected),
        cmocka_unit_test(test_object_model_hmt_texture_name_past_end_rejected),
        cmocka_unit_test(test_object_model_hmt_alpha_map4_checked),
        cmocka_unit_test(test_object_model_hmt_texture_table_over_materials_rejected),
        cmocka_unit_test(test_object_model_hmt_texture_name_too_long_rejected),
        cmocka_unit_test(test_object_model_hmt_pixels_in_tables_rejected),
        cmocka_unit_test(test_object_model_hmt_texture_without_pixels_rejected),
        cmocka_unit_test(test_object_model_hmt_unknown_pixel_class_rejected),
        cmocka_unit_test(test_object_model_hmt_several_levels_rejected),
        cmocka_unit_test(test_object_model_hmt_several_levels_forced_single_accepted),
        cmocka_unit_test(test_object_model_hmt_pixels_past_end_rejected),
        cmocka_unit_test(test_object_model_hmt_pixel_size_follows_class),
        cmocka_unit_test(test_object_model_hmt_palette_missing_rejected),
        cmocka_unit_test(test_object_model_hmt_palette_past_end_rejected),
        cmocka_unit_test(test_object_model_hmt_alpha_map_checked),
        cmocka_unit_test(test_object_model_hob_valid_accepted),
        cmocka_unit_test(test_object_model_hob_truncated_header_rejected),
        cmocka_unit_test(test_object_model_hob_object_count_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_truncated_rejected),
        cmocka_unit_test(test_object_model_hob_part_table_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_part_node_past_end_rejected),
        cmocka_unit_test(test_object_model_hob_mesh_directory_missing_rejected),
        cmocka_unit_test(test_object_model_hob_mesh_directory_unterminated_rejected),
        cmocka_unit_test(test_object_model_hob_mesh_directory_entry_past_end_rejected),
        cmocka_unit_test(test_object_model_hob_part_name_index_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_part_names_unterminated_rejected),
        cmocka_unit_test(test_object_model_hob_anchor_items_past_end_rejected),
        cmocka_unit_test(test_object_model_hob_anchor_part_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_shape_part_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_shapes_unterminated_rejected),
        cmocka_unit_test(test_object_model_hob_lod_group_unterminated_rejected),
        cmocka_unit_test(test_object_model_hob_lod_mesh_also_in_scene_rejected),
        cmocka_unit_test(test_object_model_hob_scene_node_past_end_rejected),
        cmocka_unit_test(test_object_model_hob_scene_sibling_loop_rejected),
        cmocka_unit_test(test_object_model_hob_scene_child_loop_rejected),
        cmocka_unit_test(test_object_model_hob_scene_parent_past_end_rejected),
        cmocka_unit_test(test_object_model_hob_scene_nested_too_deep_rejected),
        cmocka_unit_test(test_object_model_hob_mesh_before_end_word_rejected),
        cmocka_unit_test(test_object_model_hob_mesh_chain_loop_rejected),
        cmocka_unit_test(test_object_model_hob_lod_mesh_next_not_followed),
        cmocka_unit_test(test_object_model_hob_mesh_end_before_mesh_rejected),
        cmocka_unit_test(test_object_model_hob_vertex_count_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_normals_missing_rejected),
        cmocka_unit_test(test_object_model_hob_face_chain_loop_rejected),
        cmocka_unit_test(test_object_model_hob_faces_shared_rejected),
        cmocka_unit_test(test_object_model_hob_face_count_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_face_size_zero_rejected),
        cmocka_unit_test(test_object_model_hob_face_past_end_rejected),
        cmocka_unit_test(test_object_model_hob_face_material_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_face_vertex_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_face_lit_normal_too_large_rejected),
        cmocka_unit_test(test_object_model_hob_face_chain_without_faces_rejected),
        cmocka_unit_test(test_object_model_hob_overlapping_nodes_rejected),
        cmocka_unit_test(test_object_model_hob_zero_end_marker_on_zero_link_accepted),
        cmocka_unit_test(test_object_model_hob_read_word_on_rewritten_word_rejected),
        cmocka_unit_test(test_object_model_hob_read_table_on_rewritten_record_rejected),
        cmocka_unit_test(test_object_model_hob_lod0_mesh_not_loaded_rejected),
        cmocka_unit_test(test_object_model_hob_lod0_second_group_checked),
        cmocka_unit_test(test_object_model_hob_face_uv_outside_face_rejected),
        cmocka_unit_test(test_object_model_hob_face_uv_unused_not_checked),
        cmocka_unit_test(test_object_model_hob_face_corner_normals_outside_face_rejected),
        cmocka_unit_test(test_object_model_hob_face_corner_colors_outside_face_rejected),
    };

    return cmocka_run_group_tests(object_model_tests, NULL, NULL);
}
