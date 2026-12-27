#pragma once

/**
 * @file filio_test_files.h
 * @brief Builds small bundles and gzip files in memory.
 *
 * The layouts are described in docs/formats/bundle.md and docs/formats/znm.md.
 */

#include <stdint.h>

/* Layout of the bundles. */
#define TEST_BUNDLE_KEY 0xAA
#define TEST_BUNDLE_SLOTS 16
#define TEST_BUNDLE_HEADER_SIZE 0x22
#define TEST_BUNDLE_ENTRY_SIZE 252
#define TEST_BUNDLE_MAX_FILES 8

/** Bytes a gzip file of @p size bytes needs at most. */
#define TEST_GZIP_CAPACITY(size) (10 + (size) + 5 * ((size) / 3000 + 1) + 8)

/** A file to put into a bundle. */
struct test_filio_entry
{
    const char *name; /**< Full path as stored: upper case. */
    const void *data;
    int size;
};

/** A bundle in memory. The test may damage it. */
struct test_filio_bundle
{
    unsigned char *bytes; /**< Allocated with malloc. */
    int size;
    int bnhd_length;
};

/** @brief Stores a 32-bit value in big-endian order. */
void test_filio_PutBe32(unsigned char *target, uint32_t value);

/** @brief Stores a 32-bit value in little-endian order. */
void test_filio_PutLe32(unsigned char *target, uint32_t value);

/** @brief Offset of entry @p index inside the bundle file. */
int test_filio_GetEntryOffset(int index);

/**
 * @brief Builds a bundle, with its entries sorted by slot as in the original files.
 * @param entries The files.
 * @param count Their number, up to TEST_BUNDLE_MAX_FILES.
 * @param with_data 0 leaves out the BNDT chunk: the bundle is directory-only.
 * @return The bundle; the caller frees @c bytes or gives it to test_filio_AddBundle.
 */
struct test_filio_bundle test_filio_BuildBundle(const struct test_filio_entry *entries, int count, int with_data);

/**
 * @brief Adds a bundle to the layer in memory and frees it.
 * @param name Path of the bundle file.
 * @param bundle The bundle.
 */
void test_filio_AddBundle(const char *name, struct test_filio_bundle bundle);

/**
 * @brief Builds a gzip file with stored deflate blocks of at most 3000 bytes.
 * @param data The content.
 * @param size Its length in bytes.
 * @param target Receives the file; TEST_GZIP_CAPACITY(@p size) bytes.
 * @return Length of the gzip file.
 */
int test_filio_BuildGzip(const unsigned char *data, int size, unsigned char *target);
