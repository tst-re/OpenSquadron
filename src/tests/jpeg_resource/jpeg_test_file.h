#pragma once

/**
 * @file jpeg_test_file.h
 * @brief Writes small JPEG files for tests, without a JPEG encoder.
 *
 * Every block of 8 x 8 samples has one value, so a test knows each sample. The first quantization value is 8, which makes
 * the first coefficient of a block its value less 128.
 */

#include <stdbool.h>
#include <stdint.h>

#define TEST_JPEG_MAX_SIZE 32768
#define TEST_JPEG_BLOCK 8

/* The value of a block without a color, also of all blocks but the first one unless there is a pattern. */
#define TEST_JPEG_REST 128

#define TEST_JPEG_BASELINE 0xC0
#define TEST_JPEG_PROGRESSIVE 0xC2
#define TEST_JPEG_NO_ADOBE (-1)

/** @brief What to write. */
struct test_jpeg_picture
{
    int marker; /**< TEST_JPEG_BASELINE or TEST_JPEG_PROGRESSIVE */
    int width;
    int height;
    int header_width;    /**< Width in the header when it is not the true one, else 0. */
    int header_height;   /**< Height in the header when it is not the true one, else 0. */
    int precision;       /**< Bits of a sample in the header, 0 = 8. */
    int components;      /**< 1, 3 or 4 */
    int sampling;        /**< Factors of the first component, for example 0x21; the others have 0x11. */
    int adobe_transform; /**< Color transform of the Adobe segment, or TEST_JPEG_NO_ADOBE for a JFIF segment. */
    bool exif;           /**< An EXIF segment takes the place of the JFIF segment. */
    int ac_scans;        /**< Progressive: how often each component gets its scan of the higher coefficients. */
    bool ac_first;       /**< Progressive: one such scan comes before that of the brightness, which is an error. */
    bool no_colors;      /**< Progressive, 0x11: no scan has the colors, only the brightness. */
    bool wide_quant;     /**< The quantization values have 16 bits. All but the first one are then 300. */
    int restart;         /**< Number of the first restart marker + 1 (1 is right), 0 = none; one after each unit. */
    bool pattern;        /**< Every block has a value of its own, see @ref test_jpeg_Value. */
    int first[4];        /**< Without a pattern: value of each component in the block at the top left. */
};

/** @brief File in memory. */
struct test_jpeg_file
{
    uint8_t data[TEST_JPEG_MAX_SIZE];
    int size;
    uint32_t bits;
    int bit_count;
};

/**
 * @brief Value of a block.
 * @param picture Picture.
 * @param component 0 to 3.
 * @param column Block column in the component.
 * @param row Block row in the component.
 */
int test_jpeg_Value(const struct test_jpeg_picture *picture, int component, int column, int row);

/** @brief Appends bytes to a file. */
void test_jpeg_Put(struct test_jpeg_file *file, const void *bytes, int size);

/** @brief Writes the whole file. */
void test_jpeg_Make(struct test_jpeg_file *file, const struct test_jpeg_picture *picture);
