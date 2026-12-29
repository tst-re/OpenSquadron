#pragma once

/**
 * @file filio_contract.h
 * @brief One set of tests for the layers of the FILIO chain: the contract in insane/filio.h.
 *
 * A layer is a struct test_contract_layer. To test another one, add it to the list in test_filio_contract.c.
 */

#include <stddef.h>
#include <cmocka.h>

#include "insane/filio.h"

/** Number of tests test_contract_AddTests makes for one layer. */
#define TEST_CONTRACT_TESTS 10

/** Length of the file every layer reads. It is longer than the buffer of ZFilio. */
#define TEST_CONTRACT_SIZE 5000

/**
 * Known deviations from the contract. A test checks that the deviation is still there, so that the flag goes when the
 * layer is corrected. The exception is TEST_CONTRACT_NEGATIVE_SIZE: the read is left out, as it would write past the
 * buffer.
 */
enum test_contract_deviation
{
    TEST_CONTRACT_SEEK_RESULT = 0x01,   /**< Seek returns a value other than 0. */
    TEST_CONTRACT_FLUSH_RESULT = 0x02,  /**< Flush of a file open for reading returns a value other than 0. */
    TEST_CONTRACT_SHORT_READ = 0x04,    /**< A short read moves the position by the requested size. */
    TEST_CONTRACT_NEGATIVE_SIZE = 0x08, /**< A read with a negative size is not refused. */
    TEST_CONTRACT_WRITE_RESULT = 0x10,  /**< A write to a file open for reading does not return 0. */
    TEST_CONTRACT_UPDATE_MODE = 0x20,   /**< A write to a file open with r+ returns 0. */
};

/** A layer to test. */
struct test_contract_layer
{
    const char *name;
    struct insane_filio_vtable *table;

    /** Starts the layer. @p content is the file the layer has to serve as @c path, TEST_CONTRACT_SIZE bytes. */
    void (*start)(const unsigned char *content);

    /** Stops the layer and checks that no file is open. */
    void (*finish)(void);

    const char *path;        /**< The file to read. */
    const char *new_path;    /**< A file that does not exist and can be written. */
    unsigned int deviations; /**< Bits of enum test_contract_deviation. */
};

/**
 * @brief Makes the tests of one layer.
 * @param layer The layer; stays in use until the tests have run.
 * @param tests Receives TEST_CONTRACT_TESTS tests.
 */
void test_contract_AddTests(const struct test_contract_layer *layer, struct CMUnitTest *tests);
