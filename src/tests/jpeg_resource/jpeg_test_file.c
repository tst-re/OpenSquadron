/**
 * @file jpeg_test_file.c
 * @brief Writes small JPEG files for tests (see jpeg_test_file.h).
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <string.h>

#include "jpeg_test_file.h"

static void put_byte(struct test_jpeg_file *file, int value)
{
    uint8_t byte = (uint8_t)value;

    test_jpeg_Put(file, &byte, 1);
}

static void put_word(struct test_jpeg_file *file, int value)
{
    put_byte(file, value >> 8);
    put_byte(file, value & 0xFF);
}

static void put_bits(struct test_jpeg_file *file, int value, int count)
{
    file->bits = (file->bits << count) | (uint32_t)value;
    file->bit_count += count;

    while (file->bit_count >= 8)
    {
        int byte = (file->bits >> (file->bit_count - 8)) & 0xFF;

        put_byte(file, byte);

        if (byte == 0xFF)
        {
            put_byte(file, 0);
        }

        file->bit_count -= 8;
    }
}

/* Fills the last byte of a scan with ones. */
static void end_bits(struct test_jpeg_file *file)
{
    while (file->bit_count % 8 != 0)
    {
        put_bits(file, 1, 1);
    }

    file->bits = 0;
}

static int h_factor(const struct test_jpeg_picture *picture, int component)
{
    return component == 0 && picture->sampling ? picture->sampling >> 4 : 1;
}

static int v_factor(const struct test_jpeg_picture *picture, int component)
{
    return component == 0 && picture->sampling ? picture->sampling & 0xF : 1;
}

static int divide_up(int value, int divisor)
{
    return (value + divisor - 1) / divisor;
}

static void put_scan_header(struct test_jpeg_file *file, const struct test_jpeg_picture *picture, int component,
                            int first, int last)
{
    int count = component < 0 ? picture->components : 1;

    put_word(file, 0xFFDA);
    put_word(file, 6 + 2 * count);
    put_byte(file, count);

    for (int i = 0; i < count; ++i)
    {
        put_byte(file, (component < 0 ? i : component) + 1);
        put_byte(file, 0);
    }

    put_byte(file, first);
    put_byte(file, last);
    put_byte(file, 0);
}

/* A block starts with the change from the block before: 4 bits for its size in bits, then the change. */
static void put_change(struct test_jpeg_file *file, int change)
{
    int size = 0;

    while (abs(change) >> size)
    {
        ++size;
    }

    assert_int_in_range(size, 0, 7);
    put_bits(file, size, 4);
    put_bits(file, change >= 0 ? change : change + (1 << size) - 1, size);
}

/* Scan of the higher coefficients of one component: no block has any. */
static void put_ac_scan(struct test_jpeg_file *file, const struct test_jpeg_picture *picture, int component)
{
    int columns = divide_up(divide_up(picture->width * h_factor(picture, component), h_factor(picture, 0)), 8);
    int rows = divide_up(divide_up(picture->height * v_factor(picture, component), v_factor(picture, 0)), 8);

    put_scan_header(file, picture, component, 1, 63);

    for (int i = 0; i < columns * rows; ++i)
    {
        put_bits(file, 0, 1);

        if (picture->restart && i < columns * rows - 1)
        {
            end_bits(file);
            put_word(file, 0xFFD0 + (picture->restart - 1 + i) % 8);
        }
    }

    end_bits(file);
}

static void put_headers(struct test_jpeg_file *file, const struct test_jpeg_picture *picture)
{
    static const uint8_t jfif[] = {0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0};
    static const uint8_t exif[] = {0xFF, 0xE1, 0, 16, 'E', 'x', 'i', 'f', 0, 0, 'I', 'I', '*', 0, 8, 0, 0, 0};
    static const uint8_t adobe[] = {0xFF, 0xEE, 0, 14, 'A', 'd', 'o', 'b', 'e', 0, 100, 0, 0, 0, 0};
    /* Eight codes of 4 bits: the size of the change, 0 to 7 bits. */
    static const uint8_t dht_dc[] = {0xFF, 0xC4, 0, 27, 0x00, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0,
                                     0,    0,    0, 0,  0,    0, 0, 1, 2, 3, 4, 5, 6, 7};
    /* One code of 1 bit: 0 = end of the block. */
    static const uint8_t dht_ac[] = {0xFF, 0xC4, 0, 20, 0x10, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

    put_word(file, 0xFFD8);

    if (picture->adobe_transform != TEST_JPEG_NO_ADOBE)
    {
        test_jpeg_Put(file, adobe, sizeof(adobe));
        put_byte(file, picture->adobe_transform);
    }
    else if (picture->exif)
    {
        test_jpeg_Put(file, exif, sizeof(exif));
    }
    else
    {
        test_jpeg_Put(file, jfif, sizeof(jfif));
    }

    put_word(file, 0xFFDB);
    put_word(file, picture->wide_quant ? 131 : 67);
    put_byte(file, picture->wide_quant ? 0x10 : 0);

    for (int i = 0; i < 64; ++i)
    {
        if (picture->wide_quant)
        {
            put_word(file, i == 0 ? 8 : 300);
        }
        else
        {
            put_byte(file, 8);
        }
    }

    put_word(file, 0xFF00 | picture->marker);
    put_word(file, 8 + 3 * picture->components);
    put_byte(file, picture->precision ? picture->precision : 8);
    put_word(file, picture->header_height ? picture->header_height : picture->height);
    put_word(file, picture->header_width ? picture->header_width : picture->width);
    put_byte(file, picture->components);

    for (int i = 0; i < picture->components; ++i)
    {
        put_byte(file, i + 1);
        put_byte(file, h_factor(picture, i) << 4 | v_factor(picture, i));
        put_byte(file, 0);
    }

    test_jpeg_Put(file, dht_dc, sizeof(dht_dc));
    test_jpeg_Put(file, dht_ac, sizeof(dht_ac));

    if (picture->restart)
    {
        static const uint8_t dri[] = {0xFF, 0xDD, 0, 4, 0, 1};

        test_jpeg_Put(file, dri, sizeof(dri));
    }
}

int test_jpeg_Value(const struct test_jpeg_picture *picture, int component, int column, int row)
{
    if (picture->pattern)
    {
        return 96 + (component * 37 + column * 29 + row * 17) % 64;
    }

    return column == 0 && row == 0 ? picture->first[component] : TEST_JPEG_REST;
}

void test_jpeg_Put(struct test_jpeg_file *file, const void *bytes, int size)
{
    assert_true(file->size + size <= TEST_JPEG_MAX_SIZE);
    memcpy(file->data + file->size, bytes, (size_t)size);
    file->size += size;
}

void test_jpeg_Make(struct test_jpeg_file *file, const struct test_jpeg_picture *picture)
{
    /* A single component is not split into units of several blocks. */
    int h = picture->components > 1 ? h_factor(picture, 0) : 1;
    int v = picture->components > 1 ? v_factor(picture, 0) : 1;
    int columns = divide_up(picture->width, 8 * h);
    int rows = divide_up(picture->height, 8 * v);
    bool progressive = picture->marker == TEST_JPEG_PROGRESSIVE;
    int before[4] = {TEST_JPEG_REST, TEST_JPEG_REST, TEST_JPEG_REST, TEST_JPEG_REST};

    memset(file, 0, sizeof(*file));
    put_headers(file, picture);

    if (picture->ac_first)
    {
        put_ac_scan(file, picture, 0);
    }

    put_scan_header(file, picture, picture->no_colors ? 0 : -1, 0, progressive ? 0 : 63);

    for (int unit = 0; unit < columns * rows; ++unit)
    {
        for (int i = 0; i < (picture->no_colors ? 1 : picture->components); ++i)
        {
            int unit_h = i == 0 ? h : 1;
            int unit_v = i == 0 ? v : 1;

            for (int block = 0; block < unit_h * unit_v; ++block)
            {
                int value = test_jpeg_Value(picture, i, unit % columns * unit_h + block % unit_h,
                                            unit / columns * unit_v + block / unit_h);

                put_change(file, value - before[i]);
                before[i] = value;

                if (!progressive)
                {
                    put_bits(file, 0, 1);
                }
            }
        }

        if (picture->restart && unit < columns * rows - 1)
        {
            end_bits(file);
            put_word(file, 0xFFD0 + (picture->restart - 1 + unit) % 8);

            for (int i = 0; i < 4; ++i)
            {
                before[i] = TEST_JPEG_REST;
            }
        }
    }

    end_bits(file);

    for (int scan = 0; scan < picture->ac_scans * picture->components; ++scan)
    {
        put_ac_scan(file, picture, scan % picture->components);
    }

    put_word(file, 0xFFD9);
}
