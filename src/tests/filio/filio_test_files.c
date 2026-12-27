/**
 * @file filio_test_files.c
 * @brief Builds bundles and gzip files in memory (see filio_test_files.h).
 */

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <cmocka.h>

#include "filio_test_files.h"
#include "filio_test_layers.h"

void test_filio_PutBe32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)(value >> 24);
    p[1] = (unsigned char)(value >> 16);
    p[2] = (unsigned char)(value >> 8);
    p[3] = (unsigned char)value;
}

void test_filio_PutLe32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

/* Rolling name hash (hash mode not 0) as described in docs/formats/bundle.md. */
static uint32_t name_hash(const char *name)
{
    uint32_t hash = (uint32_t)strlen(name);
    uint32_t rolling = 0xABCD;

    for (; *name; ++name)
    {
        unsigned char c = (unsigned char)*name;
        if (c >= 'a' && c <= 'z')
        {
            c = (unsigned char)(c - 32);
        }
        rolling = rolling * 37 + c;
        hash ^= rolling;
    }
    return hash;
}

int test_filio_GetEntryOffset(int index)
{
    return 16 + TEST_BUNDLE_HEADER_SIZE + 2 * TEST_BUNDLE_SLOTS + TEST_BUNDLE_ENTRY_SIZE * index;
}

struct test_filio_bundle test_filio_BuildBundle(const struct test_filio_entry *entries, int count, int with_data)
{
    struct test_filio_bundle bundle;
    int order[TEST_BUNDLE_MAX_FILES];
    int slot[TEST_BUNDLE_MAX_FILES];
    int data_offset = 0;
    int total_data = 0;
    int i;
    int j;
    unsigned char *p;

    assert_true(count <= TEST_BUNDLE_MAX_FILES);
    for (i = 0; i < count; ++i)
    {
        order[i] = i;
        slot[i] = (int)(name_hash(entries[i].name) & (TEST_BUNDLE_SLOTS - 1));
        total_data += entries[i].size;
    }
    for (i = 1; i < count; ++i)
    { /* insertion sort by slot */
        for (j = i; j > 0 && slot[order[j - 1]] > slot[order[j]]; --j)
        {
            int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    }

    bundle.bnhd_length = TEST_BUNDLE_HEADER_SIZE + 2 * TEST_BUNDLE_SLOTS + TEST_BUNDLE_ENTRY_SIZE * count;
    bundle.size = 16 + bundle.bnhd_length + (with_data ? 8 + total_data : 0);
    bundle.bytes = (unsigned char *)calloc(1, (size_t)bundle.size);
    assert_non_null(bundle.bytes);
    p = bundle.bytes;

    memcpy(p, "BUND", 4);
    test_filio_PutBe32(p + 4, (uint32_t)(bundle.size - 8));
    memcpy(p + 8, "BNHD", 4);
    test_filio_PutBe32(p + 12, (uint32_t)bundle.bnhd_length);
    p[16] = 0x0C; /* hash mode: rolling hash */
    test_filio_PutLe32(p + 16 + 0x06, TEST_BUNDLE_SLOTS);
    test_filio_PutLe32(p + 16 + 0x0A, (uint32_t)count);
    p[16 + 0x0E] = TEST_BUNDLE_KEY;

    for (i = 0; i < TEST_BUNDLE_SLOTS; ++i)
    { /* empty slots hold the entry count */
        int first = count;
        for (j = count - 1; j >= 0; --j)
        {
            if (slot[order[j]] == i)
            {
                first = j;
            }
        }
        p[16 + TEST_BUNDLE_HEADER_SIZE + 2 * i] = (unsigned char)first;
        p[16 + TEST_BUNDLE_HEADER_SIZE + 2 * i + 1] = (unsigned char)(first >> 8);
    }

    for (i = 0; i < count; ++i)
    {
        const struct test_filio_entry *file = &entries[order[i]];
        unsigned char *entry = p + test_filio_GetEntryOffset(i);
        int length = file->size;
        size_t k;

        for (k = 0; k <= strlen(file->name); ++k)
        {
            entry[k] = (unsigned char)(file->name[k] ^ TEST_BUNDLE_KEY);
        }
        test_filio_PutLe32(entry + 200, (uint32_t)length);
        test_filio_PutLe32(entry + 204, (uint32_t)data_offset);
        if (with_data)
        {
            memcpy(p + 16 + bundle.bnhd_length + 8 + data_offset, file->data, (size_t)length);
        }
        data_offset += length;
    }
    if (with_data)
    {
        memcpy(p + 16 + bundle.bnhd_length, "BNDT", 4);
        test_filio_PutBe32(p + 16 + bundle.bnhd_length + 4, (uint32_t)total_data);
    }
    return bundle;
}

void test_filio_AddBundle(const char *name, struct test_filio_bundle bundle)
{
    test_filio_AddFile(name, bundle.bytes, bundle.size);
    free(bundle.bytes);
}

static uint32_t crc32_of(const unsigned char *data, int size)
{
    uint32_t crc = 0xFFFFFFFFu;
    int i;
    int bit;

    for (i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (bit = 0; bit < 8; ++bit)
        {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

int test_filio_BuildGzip(const unsigned char *data, int size, unsigned char *target)
{
    static const unsigned char header[10] = {0x1F, 0x8B, 8, 0, 0, 0, 0, 0, 0, 11};
    int pos = 0;
    int done = 0;

    memcpy(target, header, sizeof(header));
    pos = sizeof(header);
    do
    {
        int block = size - done > 3000 ? 3000 : size - done;
        int last = done + block == size;
        target[pos++] = (unsigned char)last; /* BFINAL, BTYPE 00 (stored) */
        target[pos++] = (unsigned char)block;
        target[pos++] = (unsigned char)(block >> 8);
        target[pos++] = (unsigned char)~block;
        target[pos++] = (unsigned char)(~block >> 8);
        memcpy(target + pos, data + done, (size_t)block);
        pos += block;
        done += block;
    } while (done < size);
    test_filio_PutLe32(target + pos, crc32_of(data, size));
    test_filio_PutLe32(target + pos + 4, (uint32_t)size);
    return pos + 8;
}
