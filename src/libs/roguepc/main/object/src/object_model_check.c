/**
 * @file object_model_check.c
 * @brief Checks of HMT and HOB file images before the model loader rebases them.
 *
 * Guard: the whole file.
 *
 * The record layouts and the rules are in docs/formats/hmt.md and docs/formats/hob.md. The offsets
 * below are file offsets; the in-memory structs of object_types.h hold pointers in the same places.
 */

#include <stdlib.h>
#include <string.h>

#include "internal/object_model_check.h"
#include "object/hmt.h"
#include "object/hob.h"

/* ------------------------------------------------------------------ */
/*  HMT layout                                                          */
/* ------------------------------------------------------------------ */

#define HMT_ROOT_SIZE 8
#define HMT_MATERIAL_SIZE 36
#define HMT_MATERIAL_TEX_INDEX 0x02
#define HMT_MATERIAL_NAME 0x14
#define HMT_TEX_HEADER_SIZE 4
#define HMT_TEXTURE_SIZE 52
#define HMT_TEXTURE_DATA 0x00
#define HMT_TEXTURE_PALETTE 0x20
#define HMT_TEXTURE_NAME 0x24
#define HMT_TEXTURE_WIDTH 0x28
#define HMT_TEXTURE_HEIGHT 0x2A
#define HMT_TEXTURE_LEVELS 0x2C
#define HMT_TEXTURE_ALPHA_EXP 0x2D
#define HMT_TEXTURE_FORMAT 0x2E
#define HMT_TEXTURE_NAME_MAX 16 /* longest texture name the renderer accepts */

/* ------------------------------------------------------------------ */
/*  HOB layout                                                          */
/* ------------------------------------------------------------------ */

#define HOB_ROOT_SIZE 8
#define HOB_OBJECT_SIZE 116
#define HOB_OBJECT_SCENE_ROOT 0x10
#define HOB_OBJECT_PARTS 0x14
#define HOB_OBJECT_LOD_TABLES 0x18
#define HOB_OBJECT_PART_NAMES 0x28
#define HOB_OBJECT_MESH_DIR 0x2C
#define HOB_OBJECT_ANCHORS 0x30
#define HOB_OBJECT_SHAPES 0x58
#define HOB_LOD_COUNT 4

#define HOB_NODE_SIZE 132
#define HOB_NODE_NEXT 0x00
#define HOB_NODE_PREV 0x04
#define HOB_NODE_PARENT 0x08
#define HOB_NODE_CHILD 0x0C
#define HOB_NODE_MESH 0x10
#define HOB_NODE_MATRIX 0x1C

/* A mesh record is read and written by the renderer as a 68-byte hal_object; a 4-byte end offset
 * precedes it. */
#define HOB_MESH_SIZE 68
#define HOB_MESH_END_WORD 4
#define HOB_MESH_NEXT 0x00
#define HOB_MESH_PREV 0x04
#define HOB_MESH_VERTEX_COUNT 0x14
#define HOB_MESH_NORMAL_COUNT 0x18
#define HOB_MESH_FACE_CHAIN 0x20
#define HOB_MESH_POSITIONS 0x24
#define HOB_MESH_NORMALS 0x28
#define HOB_VERTEX_SIZE 8

#define HOB_CHAIN_SIZE 16
#define HOB_CHAIN_NEXT 0x00
#define HOB_CHAIN_PREV 0x04
#define HOB_CHAIN_FACES 0x08
#define HOB_CHAIN_FACE_COUNT 0x0C

#define HOB_FACE_HEADER_SIZE 12
#define HOB_FACE_OFF_FLAGS 0x00
#define HOB_FACE_OFF_LAYOUT 0x04
#define HOB_FACE_OFF_MATERIAL 0x0A

#define HOB_PARTS_HEADER_SIZE 4
#define HOB_PART_SIZE 8
#define HOB_PART_NODE 0x04
#define HOB_DIR_ENTRY_SIZE 12
#define HOB_PART_NAME_SIZE 10
#define HOB_PART_NAME_INDEX 9
#define HOB_ANCHOR_HEADER_SIZE 8
#define HOB_ANCHOR_PART 6
#define HOB_ANCHOR_ITEMS 7
#define HOB_ANCHOR_ITEM_SIZE 36
#define HOB_SHAPE_SIZE 28
#define HOB_SHAPE_PART 1
#define HOB_SHAPE_END 0xFF

/* ------------------------------------------------------------------ */
/*  Helpers                                                             */
/* ------------------------------------------------------------------ */

static uint16_t object_Read16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t object_Read32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Nonzero when [offset, offset + length) lies inside an image of size bytes. */
static int object_Fits(size_t size, uint64_t offset, uint64_t length)
{
    return offset <= size && length <= size - offset;
}

/* Nonzero when a NUL byte follows offset inside the image, within maxLength bytes. */
static int object_HasNul(const uint8_t *data, size_t size, uint32_t offset, size_t maxLength)
{
    return offset < size && memchr(data + offset, 0, size - offset < maxLength ? size - offset : maxLength) != NULL;
}

/* ------------------------------------------------------------------ */
/*  HMT                                                                 */
/* ------------------------------------------------------------------ */

/* Bytes of one row of pixels of the given class. */
static uint64_t object_TexRowBytes(unsigned int texClass, int hasAlpha, uint64_t width)
{
    switch (texClass)
    {
        case HMT_TEX_CLASS_PAL16:
            return (width + 1) / 2;
        case HMT_TEX_CLASS_PAL256:
            return width;
        case HMT_TEX_CLASS_ARGB1555:
            return 2 * width;
        case HMT_TEX_CLASS_RGB:
            return (hasAlpha ? 4 : 3) * width;
        case HMT_TEX_CLASS_I4:
            return hasAlpha ? width : (width + 1) / 2;
        default: /* HMT_TEX_CLASS_I8 */
            return hasAlpha ? 2 * width : width;
    }
}

/* Nonzero when a block of length bytes at offset lies between dataStart and the end of the image. */
static int object_InTextureData(size_t size, uint32_t dataStart, uint32_t offset, uint64_t length)
{
    return offset != 0 && offset >= dataStart && object_Fits(size, offset, length);
}

/* Checks a texture that a material uses; dataStart is the end of the tables, which the loader rewrites. */
static const char *object_CheckTexture(const uint8_t *data, size_t size, const uint8_t *tex, uint32_t dataStart)
{
    uint32_t name;
    uint64_t width;
    uint64_t height;
    uint64_t scale;
    uint64_t rowBytes;
    unsigned int levels;
    unsigned int format;
    unsigned int texClass;
    int hasAlpha;

    width = object_Read16(tex + HMT_TEXTURE_WIDTH);
    height = object_Read16(tex + HMT_TEXTURE_HEIGHT);
    format = object_Read16(tex + HMT_TEXTURE_FORMAT);
    texClass = format & HMT_TEX_FORMAT_CLASS_MASK;
    hasAlpha = (format & HMT_TEX_FORMAT_ALPHA) != 0;
    levels = (format & HMT_TEX_FORMAT_SINGLE_LEVEL) != 0 ? 1 : tex[HMT_TEXTURE_LEVELS];

    /* The renderer copies the name into a fixed field. */
    name = object_Read32(tex + HMT_TEXTURE_NAME);
    if (!object_InTextureData(size, dataStart, name, 1) || !object_HasNul(data, size, name, HMT_TEXTURE_NAME_MAX + 1))
    {
        return "texture name outside the file or too long";
    }

    if (width == 0 || height == 0)
    {
        return "texture without pixels";
    }

    if (texClass > HMT_TEX_CLASS_I8)
    {
        return "unknown texture pixel class";
    }

    if (levels != 1)
    {
        return "texture with more than one level";
    }

    if (!object_InTextureData(size, dataStart, object_Read32(tex + HMT_TEXTURE_DATA),
                              object_TexRowBytes(texClass, hasAlpha, width) * height))
    {
        return "texture pixels outside the texture data";
    }

    if ((texClass == HMT_TEX_CLASS_PAL16 || texClass == HMT_TEX_CLASS_PAL256) &&
        !object_InTextureData(size, dataStart, object_Read32(tex + HMT_TEXTURE_PALETTE),
                              (texClass == HMT_TEX_CLASS_PAL16 ? 16u : 256u) * (hasAlpha ? 4u : 3u)))
    {
        return "texture palette outside the texture data";
    }

    if ((texClass == HMT_TEX_CLASS_ARGB1555 || texClass == HMT_TEX_CLASS_I4 || texClass == HMT_TEX_CLASS_I8) &&
        (format & (HMT_TEX_FORMAT_ALPHA_MAP4 | HMT_TEX_FORMAT_ALPHA_MAP8)) != 0)
    {
        /* One alpha value covers scale x scale pixels; 4-bit values are packed two to a byte. */
        scale = (uint64_t)1 << (tex[HMT_TEXTURE_ALPHA_EXP] & 31);
        rowBytes = (width + scale - 1) / scale;
        if ((format & HMT_TEX_FORMAT_ALPHA_MAP4) != 0)
        {
            rowBytes = (rowBytes + 1) / 2;
        }

        if (!object_InTextureData(size, dataStart, object_Read32(tex + HMT_TEXTURE_DATA + 4),
                                  rowBytes * ((height + scale - 1) / scale)))
        {
            return "texture alpha map outside the texture data";
        }
    }

    return NULL;
}

const char *object_CheckHmt(const void *image, size_t size)
{
    const uint8_t *data = image;
    const uint8_t *material;
    const char *error;
    unsigned int matCount;
    unsigned int texCount;
    unsigned int texIdx;
    unsigned int i;
    uint32_t texSection;
    uint32_t dataStart;

    if (size < HMT_ROOT_SIZE)
    {
        return "file shorter than its header";
    }

    matCount = object_Read16(data);
    texSection = object_Read32(data + 4);
    if (!object_Fits(size, HMT_ROOT_SIZE, (uint64_t)HMT_MATERIAL_SIZE * matCount))
    {
        return "material table outside the file";
    }

    /* The loader rewrites the texture section header and entries; they may not cover the header or materials. */
    dataStart = HMT_ROOT_SIZE + HMT_MATERIAL_SIZE * matCount;
    texCount = 0;
    if (texSection != 0)
    {
        if (texSection < dataStart)
        {
            return "texture table overlaps the material table";
        }

        if (!object_Fits(size, texSection, HMT_TEX_HEADER_SIZE))
        {
            return "texture table outside the file";
        }

        texCount = object_Read16(data + texSection);
        if (!object_Fits(size, texSection, HMT_TEX_HEADER_SIZE + (uint64_t)HMT_TEXTURE_SIZE * texCount))
        {
            return "texture table outside the file";
        }

        dataStart = texSection + HMT_TEX_HEADER_SIZE + HMT_TEXTURE_SIZE * texCount;
    }

    for (i = 0; i < matCount; ++i)
    {
        material = data + HMT_ROOT_SIZE + HMT_MATERIAL_SIZE * i;
        if (!object_HasNul(data, size, (uint32_t)(material - data) + HMT_MATERIAL_NAME, size))
        {
            return "material name outside the file";
        }

        if ((object_Read16(material) & HMT_MAT_FLAG_TEXTURED) == 0)
        {
            continue;
        }

        texIdx = object_Read16(material + HMT_MATERIAL_TEX_INDEX);
        if (texIdx >= texCount)
        {
            return "material texture index outside the texture table";
        }

        error = object_CheckTexture(data, size, data + texSection + HMT_TEX_HEADER_SIZE + HMT_TEXTURE_SIZE * texIdx,
                                    dataStart);
        if (error)
        {
            return error;
        }
    }

    return NULL;
}

/* ------------------------------------------------------------------ */
/*  HOB                                                                 */
/* ------------------------------------------------------------------ */

/* Bitmaps of one bit per byte offset of the image. */
struct object_hob_check
{
    const uint8_t *data;
    size_t size;
    unsigned int matCount;
    unsigned int partCount;
    uint8_t *claimed; /* bytes the loader or the renderer rewrites */
    uint8_t *read;    /* bytes the loader reads as counts, links, end markers or transforms */
    uint8_t *meshes;  /* starts of the meshes the loader loads */
    uint8_t *nodes;   /* starts of the scene nodes the loader loads */
};

static int object_TestBit(const uint8_t *bits, uint32_t offset)
{
    return (bits[offset >> 3] & (1u << (offset & 7))) != 0;
}

static void object_SetBit(uint8_t *bits, uint32_t offset)
{
    bits[offset >> 3] |= (uint8_t)(1u << (offset & 7));
}

/* Zero when any byte of the range is outside the image or rewritten by another record. */
static int object_IsUnclaimed(const struct object_hob_check *check, uint32_t offset, uint64_t length)
{
    uint64_t i;

    if (!object_Fits(check->size, offset, length))
    {
        return 0;
    }

    for (i = 0; i < length; ++i)
    {
        if (object_TestBit(check->claimed, offset + (uint32_t)i))
        {
            return 0;
        }
    }

    return 1;
}

/* Claims a record the loader rewrites; zero when it is outside the image or overlaps one claimed before, so
 * nothing is rewritten twice and no list loops. */
static int object_Claim(struct object_hob_check *check, uint32_t offset, uint64_t length)
{
    uint64_t i;

    if (!object_IsUnclaimed(check, offset, length))
    {
        return 0;
    }

    for (i = 0; i < length; ++i)
    {
        object_SetBit(check->claimed, offset + (uint32_t)i);
    }

    return 1;
}

/* Marks bytes the loader reads; zero when they are outside the image. */
static int object_MarkRead(struct object_hob_check *check, uint32_t offset, uint64_t length)
{
    uint64_t i;

    if (!object_Fits(check->size, offset, length))
    {
        return 0;
    }

    for (i = 0; i < length; ++i)
    {
        object_SetBit(check->read, offset + (uint32_t)i);
    }

    return 1;
}

/* A pointer word the loader rebases only when it is not 0: claimed when set, read when 0. */
static int object_ClaimLink(struct object_hob_check *check, uint32_t offset)
{
    if (object_Read32(check->data + offset) != 0)
    {
        return object_Claim(check, offset, 4);
    }

    return object_MarkRead(check, offset, 4);
}

static int object_IsMesh(const struct object_hob_check *check, uint32_t offset)
{
    return offset >= HOB_MESH_END_WORD && object_Fits(check->size, offset, HOB_MESH_SIZE);
}

static const char *object_CheckFace(const struct object_hob_check *check, uint32_t face, uint32_t faceSize,
                                    uint32_t vertexCount, uint32_t normalCount)
{
    const uint8_t *data = check->data;
    uint32_t flags = object_Read32(data + face + HOB_FACE_OFF_FLAGS);
    uint32_t layout = object_Read32(data + face + HOB_FACE_OFF_LAYOUT);
    uint32_t corners = (flags & HOB_FACE_FLAG_QUAD) != 0 ? 4 : 3;
    uint32_t vertices = HOB_FACE_BLOCK(layout, HOB_FACE_LAYOUT_VERTICES);
    uint32_t normals = HOB_FACE_BLOCK(layout, HOB_FACE_LAYOUT_NORMALS);
    uint32_t colors = HOB_FACE_BLOCK(layout, HOB_FACE_LAYOUT_COLORS);
    uint32_t uvs = HOB_FACE_BLOCK(layout, HOB_FACE_LAYOUT_UV);
    uint32_t readNormals;
    uint32_t colorCount;
    uint32_t i;

    if (object_Read16(data + face + HOB_FACE_OFF_MATERIAL) >= check->matCount)
    {
        return "face material index outside the material table";
    }

    /* The renderer reads one normal and one color for every face, and one per corner in these cases. */
    readNormals = (flags & HOB_FACE_FLAG_VERTEX_NORMALS) != 0 &&
                          ((flags & HOB_FACE_FLAG_VERTEX_COLORS) != 0 || (flags & HOB_FACE_FLAG_LIT) != 0)
                      ? corners
                      : 1;
    colorCount = (flags & HOB_FACE_FLAG_VERTEX_COLORS) != 0 ? corners : 1;
    if (vertices + 2 * corners > faceSize || normals + 2 * readNormals > faceSize ||
        colors + 4 * colorCount > faceSize || ((flags & HOB_FACE_FLAG_UV) != 0 && uvs + 4 * corners > faceSize))
    {
        return "face block outside the face";
    }

    for (i = 0; i < corners; ++i)
    {
        if (object_Read16(data + face + vertices + 2 * i) >= vertexCount)
        {
            return "face vertex index outside the mesh";
        }
    }

    /* Lighting reads the mesh normals that a lit face names. */
    if ((flags & HOB_FACE_FLAG_LIT) != 0)
    {
        for (i = 0; i < ((flags & HOB_FACE_FLAG_VERTEX_NORMALS) != 0 ? corners : 1); ++i)
        {
            if (object_Read16(data + face + normals + 2 * i) >= normalCount)
            {
                return "face normal index outside the mesh";
            }
        }
    }

    return NULL;
}

static const char *object_CheckFaceChain(struct object_hob_check *check, uint32_t chain, uint32_t vertexCount,
                                         uint32_t normalCount)
{
    const uint8_t *data = check->data;
    const char *error;
    uint32_t link;
    uint32_t face;
    uint32_t faceCount;
    uint32_t faceSize;
    uint32_t i;

    while (chain != 0)
    {
        if (!object_Fits(check->size, chain, HOB_CHAIN_SIZE) || !object_ClaimLink(check, chain + HOB_CHAIN_NEXT) ||
            !object_ClaimLink(check, chain + HOB_CHAIN_PREV) || !object_ClaimLink(check, chain + HOB_CHAIN_FACES) ||
            !object_MarkRead(check, chain + HOB_CHAIN_FACE_COUNT, 4))
        {
            return "face chain outside the file or overlaps another record";
        }

        link = object_Read32(data + chain + HOB_CHAIN_PREV);
        if (link != 0 && !object_Fits(check->size, link, HOB_CHAIN_SIZE))
        {
            return "face chain outside the file or overlaps another record";
        }

        face = object_Read32(data + chain + HOB_CHAIN_FACES);
        faceCount = object_Read32(data + chain + HOB_CHAIN_FACE_COUNT);
        if (faceCount != 0 && face == 0)
        {
            return "face chain without faces";
        }

        for (i = 0; face != 0 && i < faceCount; ++i)
        {
            if (!object_Fits(check->size, face, HOB_FACE_HEADER_SIZE))
            {
                return "face outside the file or overlaps another record";
            }

            faceSize = HOB_FACE_BLOCK(object_Read32(data + face + HOB_FACE_OFF_LAYOUT), HOB_FACE_LAYOUT_SIZE);
            if (faceSize < HOB_FACE_HEADER_SIZE || !object_Claim(check, face, faceSize))
            {
                return "face outside the file or overlaps another record";
            }

            error = object_CheckFace(check, face, faceSize, vertexCount, normalCount);
            if (error)
            {
                return error;
            }

            face += faceSize;
        }

        chain = object_Read32(data + chain + HOB_CHAIN_NEXT);
    }

    return NULL;
}

/* Checks one mesh, and with followNext the meshes chained after it. */
static const char *object_CheckMesh(struct object_hob_check *check, uint32_t mesh, int followNext)
{
    const uint8_t *data = check->data;
    const char *error;
    uint32_t meshEnd;
    uint32_t link;
    uint32_t vertexCount;
    uint32_t normalCount;
    uint32_t positions;
    uint32_t normals;

    while (mesh != 0)
    {
        if (!object_IsMesh(check, mesh) ||
            !object_Claim(check, mesh - HOB_MESH_END_WORD, HOB_MESH_END_WORD + HOB_MESH_SIZE))
        {
            return "mesh outside the file or overlaps another record";
        }

        object_SetBit(check->meshes, mesh);
        meshEnd = object_Read32(data + mesh - HOB_MESH_END_WORD);
        if (meshEnd < mesh || meshEnd > check->size)
        {
            return "mesh end outside the file";
        }

        link = object_Read32(data + mesh + HOB_MESH_PREV);
        if (link != 0 && !object_IsMesh(check, link))
        {
            return "mesh outside the file or overlaps another record";
        }

        vertexCount = object_Read32(data + mesh + HOB_MESH_VERTEX_COUNT);
        normalCount = object_Read32(data + mesh + HOB_MESH_NORMAL_COUNT);
        positions = object_Read32(data + mesh + HOB_MESH_POSITIONS);
        normals = object_Read32(data + mesh + HOB_MESH_NORMALS);
        if ((vertexCount != 0 && positions == 0) ||
            !object_Fits(check->size, positions, (uint64_t)HOB_VERTEX_SIZE * vertexCount) ||
            (normalCount != 0 && normals == 0) ||
            !object_Fits(check->size, normals, (uint64_t)HOB_VERTEX_SIZE * normalCount))
        {
            return "mesh vertex array outside the file";
        }

        error =
            object_CheckFaceChain(check, object_Read32(data + mesh + HOB_MESH_FACE_CHAIN), vertexCount, normalCount);
        if (error)
        {
            return error;
        }

        if (!followNext)
        {
            break;
        }

        mesh = object_Read32(data + mesh + HOB_MESH_NEXT);
    }

    return NULL;
}

static const char *object_CheckNodes(struct object_hob_check *check, uint32_t node, unsigned int depth)
{
    const uint8_t *data = check->data;
    const char *error;
    uint32_t link;
    unsigned int i;

    if (depth >= OBJECT_MODEL_MAX_NODE_DEPTH)
    {
        return "scene nodes nested too deep";
    }

    while (node != 0)
    {
        /* The links are rebased when set and the matrix is built; the rest is read. */
        if (!object_Fits(check->size, node, HOB_NODE_SIZE) || !object_Claim(check, node + HOB_NODE_MATRIX, 48) ||
            !object_MarkRead(check, node + HOB_NODE_MATRIX - 8, 8) ||
            !object_MarkRead(check, node + HOB_NODE_MATRIX + 48, HOB_NODE_SIZE - HOB_NODE_MATRIX - 48))
        {
            return "scene node outside the file or overlaps another record";
        }

        for (i = HOB_NODE_NEXT; i <= HOB_NODE_MESH; i += 4)
        {
            if (!object_ClaimLink(check, node + i))
            {
                return "scene node outside the file or overlaps another record";
            }
        }

        object_SetBit(check->nodes, node);
        for (i = HOB_NODE_PREV; i <= HOB_NODE_PARENT; i += 4)
        {
            link = object_Read32(data + node + i);
            if (link != 0 && !object_Fits(check->size, link, HOB_NODE_SIZE))
            {
                return "scene node outside the file or overlaps another record";
            }
        }

        error = object_CheckMesh(check, object_Read32(data + node + HOB_NODE_MESH), 1);
        if (error)
        {
            return error;
        }

        link = object_Read32(data + node + HOB_NODE_CHILD);
        if (link != 0)
        {
            error = object_CheckNodes(check, link, depth + 1);
            if (error)
            {
                return error;
            }
        }

        node = object_Read32(data + node + HOB_NODE_NEXT);
    }

    return NULL;
}

/* Claims a LOD table; levels 1 to 3 load their meshes one by one, level 0 is loaded through the scene tree. */
static const char *object_CheckLodTable(struct object_hob_check *check, uint32_t table, int isLod0)
{
    const char *error;
    uint32_t slot;
    uint32_t mesh;
    unsigned int groupCount;
    unsigned int group;

    if (!object_MarkRead(check, table, 4))
    {
        return "LOD table outside the file or overlaps another record";
    }

    /* The slots are rebased; the end markers are read. */
    groupCount = object_Read16(check->data + table);
    slot = table + 4;
    for (group = 0; group < groupCount; ++group)
    {
        do
        {
            if (!object_Fits(check->size, slot, 4) || !object_ClaimLink(check, slot))
            {
                return "LOD table outside the file or overlaps another record";
            }

            mesh = object_Read32(check->data + slot);
            slot += 4;
        } while (mesh != 0);
    }

    for (slot = table + 4, group = 0; !isLod0 && group < groupCount; ++group, slot += 4)
    {
        for (; (mesh = object_Read32(check->data + slot)) != 0; slot += 4)
        {
            error = object_CheckMesh(check, mesh, 0);
            if (error)
            {
                return error;
            }
        }
    }

    return NULL;
}

/* First pass over an object: the records the loader rewrites. */
static const char *object_CheckLoadedRecords(struct object_hob_check *check, const uint8_t *object)
{
    const uint8_t *data = check->data;
    const char *error;
    uint32_t parts;
    uint32_t entry;
    uint32_t table;
    unsigned int partCount;
    unsigned int i;

    parts = object_Read32(object + HOB_OBJECT_PARTS);
    if (parts != 0)
    {
        if (!object_Fits(check->size, parts, HOB_PARTS_HEADER_SIZE))
        {
            return "part table outside the file or overlaps another record";
        }

        partCount = object_Read16(data + parts);
        if (!object_MarkRead(check, parts, HOB_PARTS_HEADER_SIZE) ||
            !object_Fits(check->size, parts, HOB_PARTS_HEADER_SIZE + (uint64_t)HOB_PART_SIZE * partCount))
        {
            return "part table outside the file or overlaps another record";
        }

        /* The links of every part are read and its node rebased, also when it is 0. */
        for (i = 0; i < partCount; ++i)
        {
            if (!object_MarkRead(check, parts + HOB_PARTS_HEADER_SIZE + HOB_PART_SIZE * i, 4) ||
                !object_Claim(check, parts + HOB_PARTS_HEADER_SIZE + HOB_PART_SIZE * i + HOB_PART_NODE, 4))
            {
                return "part table outside the file or overlaps another record";
            }
        }
    }

    /* The mesh word of each entry is rebased and its name read; of the end entry only the mesh word is read. */
    entry = object_Read32(object + HOB_OBJECT_MESH_DIR);
    for (;;)
    {
        if (entry == 0 || !object_Fits(check->size, entry, 4) || !object_ClaimLink(check, entry))
        {
            return "mesh directory outside the file or overlaps another record";
        }

        if (object_Read32(data + entry) == 0)
        {
            break;
        }

        if (!object_MarkRead(check, entry + 4, HOB_DIR_ENTRY_SIZE - 4))
        {
            return "mesh directory outside the file or overlaps another record";
        }

        entry += HOB_DIR_ENTRY_SIZE;
    }

    for (i = 0; i < HOB_LOD_COUNT; ++i)
    {
        table = object_Read32(object + HOB_OBJECT_LOD_TABLES + 4 * i);
        if (table != 0)
        {
            error = object_CheckLodTable(check, table, i == 0);
            if (error)
            {
                return error;
            }
        }
    }

    return object_CheckNodes(check, object_Read32(object + HOB_OBJECT_SCENE_ROOT), 0);
}

/* Second pass over an object: the tables later code reads, which no rewritten record may cover, and the
 * references that must name records the loader loaded. */
static const char *object_CheckReadTables(struct object_hob_check *check, const uint8_t *object)
{
    const uint8_t *data = check->data;
    uint32_t parts;
    uint32_t node;
    uint32_t entry;
    uint32_t mesh;
    uint32_t length;
    unsigned int groupCount;
    unsigned int i;

    check->partCount = 0;
    parts = object_Read32(object + HOB_OBJECT_PARTS);
    if (parts != 0)
    {
        check->partCount = object_Read16(data + parts);
        for (i = 0; i < check->partCount; ++i)
        {
            node = object_Read32(data + parts + HOB_PARTS_HEADER_SIZE + HOB_PART_SIZE * i + HOB_PART_NODE);
            if (node >= check->size || !object_TestBit(check->nodes, node))
            {
                return "part node not in the scene tree";
            }
        }
    }

    for (entry = object_Read32(object + HOB_OBJECT_MESH_DIR); (mesh = object_Read32(data + entry)) != 0;
         entry += HOB_DIR_ENTRY_SIZE)
    {
        if (mesh >= check->size || !object_TestBit(check->meshes, mesh))
        {
            return "mesh directory entry not a loaded mesh";
        }
    }

    entry = object_Read32(object + HOB_OBJECT_LOD_TABLES);
    if (entry != 0)
    {
        groupCount = object_Read16(data + entry);
        for (entry += 4, i = 0; i < groupCount; ++i, entry += 4)
        {
            for (; (mesh = object_Read32(data + entry)) != 0; entry += 4)
            {
                if (mesh >= check->size || !object_TestBit(check->meshes, mesh))
                {
                    return "LOD 0 mesh not in the scene tree";
                }
            }
        }
    }

    entry = object_Read32(object + HOB_OBJECT_PART_NAMES);
    for (;;)
    {
        if (entry == 0 || !object_IsUnclaimed(check, entry, 1))
        {
            return "part name table outside the file or overlaps another record";
        }

        if (data[entry] == 0)
        {
            break;
        }

        if (!object_IsUnclaimed(check, entry, HOB_PART_NAME_SIZE))
        {
            return "part name table outside the file or overlaps another record";
        }

        if (data[entry + HOB_PART_NAME_INDEX] >= check->partCount)
        {
            return "part index outside the part table";
        }

        entry += HOB_PART_NAME_SIZE;
    }

    entry = object_Read32(object + HOB_OBJECT_ANCHORS);
    for (;;)
    {
        if (entry == 0 || !object_IsUnclaimed(check, entry, 1))
        {
            return "anchor table outside the file or overlaps another record";
        }

        if (data[entry] == 0)
        {
            break;
        }

        if (!object_IsUnclaimed(check, entry, HOB_ANCHOR_HEADER_SIZE))
        {
            return "anchor table outside the file or overlaps another record";
        }

        length = HOB_ANCHOR_HEADER_SIZE + HOB_ANCHOR_ITEM_SIZE * data[entry + HOB_ANCHOR_ITEMS];
        if (!object_IsUnclaimed(check, entry, length))
        {
            return "anchor table outside the file or overlaps another record";
        }

        if (data[entry + HOB_ANCHOR_PART] >= check->partCount)
        {
            return "part index outside the part table";
        }

        entry += length;
    }

    entry = object_Read32(object + HOB_OBJECT_SHAPES);
    for (;;)
    {
        if (entry == 0 || !object_IsUnclaimed(check, entry, 2))
        {
            return "shape table outside the file or overlaps another record";
        }

        if (data[entry + HOB_SHAPE_PART] == HOB_SHAPE_END)
        {
            break;
        }

        if (!object_IsUnclaimed(check, entry, HOB_SHAPE_SIZE))
        {
            return "shape table outside the file or overlaps another record";
        }

        if (data[entry + HOB_SHAPE_PART] >= check->partCount)
        {
            return "part index outside the part table";
        }

        entry += HOB_SHAPE_SIZE;
    }

    return NULL;
}

const char *object_CheckHob(const void *image, size_t size, unsigned int matCount)
{
    struct object_hob_check check;
    const char *error;
    size_t bitmapSize;
    unsigned int objectCount;
    size_t i;

    if (size < HOB_ROOT_SIZE)
    {
        return "file shorter than its header";
    }

    objectCount = object_Read16(image);
    if (!object_Fits(size, HOB_ROOT_SIZE, (uint64_t)HOB_OBJECT_SIZE * objectCount))
    {
        return "object table outside the file";
    }

    bitmapSize = size / 8 + 1;
    check.data = image;
    check.size = size;
    check.matCount = matCount;
    check.partCount = 0;
    check.claimed = calloc(4, bitmapSize);
    if (!check.claimed)
    {
        return "no memory to check the file";
    }

    check.read = check.claimed + bitmapSize;
    check.meshes = check.read + bitmapSize;
    check.nodes = check.meshes + bitmapSize;

    /* The loader writes the header region's object records too. */
    object_Claim(&check, 0, HOB_ROOT_SIZE + HOB_OBJECT_SIZE * objectCount);
    error = NULL;
    for (i = 0; i < objectCount && !error; ++i)
    {
        error = object_CheckLoadedRecords(&check, check.data + HOB_ROOT_SIZE + HOB_OBJECT_SIZE * i);
    }

    /* Nothing the loader reads may be rewritten by another record before or after. */
    for (i = 0; i < bitmapSize && !error; ++i)
    {
        if ((check.claimed[i] & check.read[i]) != 0)
        {
            error = "records overlap";
        }
    }

    for (i = 0; i < objectCount && !error; ++i)
    {
        error = object_CheckReadTables(&check, check.data + HOB_ROOT_SIZE + HOB_OBJECT_SIZE * i);
    }

    free(check.claimed);
    return error;
}
