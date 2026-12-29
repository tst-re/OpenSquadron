/**
 * @file filio_contract.c
 * @brief The tests of the contract of a FILIO layer (see filio_contract.h).
 */

#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cmocka.h>

#include "filio_contract.h"

static unsigned char g_content[TEST_CONTRACT_SIZE];

static void *open_file(const struct test_contract_layer *layer, const char *path, const char *mode)
{
    void *handle = layer->table->Open(path, mode);

    assert_non_null(handle);

    return handle;
}

/* Reads and compares with the content from @p position on. */
static void expect_read(const struct test_contract_layer *layer, void *handle, int position, int size)
{
    unsigned char buffer[TEST_CONTRACT_SIZE];

    assert_true(size <= (int)sizeof(buffer));
    assert_int_equal(layer->table->Read(handle, buffer, size), size);
    assert_memory_equal(buffer, g_content + position, (size_t)size);
}

static void expect_seek(const struct test_contract_layer *layer, void *handle, int offset, int origin, int position)
{
    int result = layer->table->Seek(handle, offset, origin);

    if ((layer->deviations & TEST_CONTRACT_SEEK_RESULT) == 0)
    {
        assert_int_equal(result, 0);
    }

    assert_int_equal(layer->table->Tell(handle), position);
}

/* Opens the file of @p path and checks that it holds @p text. */
static void expect_text(const struct test_contract_layer *layer, const char *path, const char *text)
{
    char buffer[64];
    void *handle = open_file(layer, path, "rb");
    int length = layer->table->Read(handle, buffer, sizeof(buffer));

    layer->table->Close(handle);
    assert_int_equal(length, (int)strlen(text));
    assert_memory_equal(buffer, text, (size_t)length);
}

static void write_text(const struct test_contract_layer *layer, const char *mode, const char *text)
{
    void *handle = open_file(layer, layer->new_path, mode);
    unsigned int length = (unsigned int)strlen(text);

    assert_int_equal(layer->table->Write(handle, (void *)(uintptr_t)text, length), (int)length);
    assert_int_equal(layer->table->Flush(handle), 0);
    layer->table->Close(handle);
}

static void test_reads_in_pieces_to_the_end(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle = open_file(layer, layer->path, "rb");
    unsigned char buffer[700 + 1];
    int position = 0;
    int length;

    assert_int_equal(layer->table->Tell(handle), 0);

    for (; position + 700 <= TEST_CONTRACT_SIZE; position += 700)
    {
        expect_read(layer, handle, position, 700);
        assert_int_equal(layer->table->Tell(handle), position + 700);
    }

    /* The last piece is short, and nothing is written behind it. */
    memset(buffer, 0xEE, sizeof(buffer));
    length = TEST_CONTRACT_SIZE - position;
    assert_int_equal(layer->table->Read(handle, buffer, 700), length);
    assert_memory_equal(buffer, g_content + position, (size_t)length);
    assert_int_equal(buffer[length], 0xEE);

    if ((layer->deviations & TEST_CONTRACT_SHORT_READ) == 0)
    {
        assert_int_equal(layer->table->Tell(handle), TEST_CONTRACT_SIZE);
    }
    else
    {
        assert_int_equal(layer->table->Tell(handle), position + 700);
    }

    assert_int_equal(layer->table->Read(handle, buffer, 1), 0);
    layer->table->Close(handle);
}

static void test_seeks_from_every_origin(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle = open_file(layer, layer->path, "rb");

    expect_seek(layer, handle, 0, SEEK_END, TEST_CONTRACT_SIZE);
    expect_seek(layer, handle, 0, SEEK_SET, 0);
    expect_seek(layer, handle, 4500, SEEK_SET, 4500);
    expect_read(layer, handle, 4500, 100);
    expect_seek(layer, handle, -4000, SEEK_CUR, 600);
    expect_read(layer, handle, 600, 100);
    expect_seek(layer, handle, 100, SEEK_CUR, 800);
    expect_read(layer, handle, 800, 100);
    expect_seek(layer, handle, -10, SEEK_END, TEST_CONTRACT_SIZE - 10);
    expect_read(layer, handle, TEST_CONTRACT_SIZE - 10, 10);

    if ((layer->deviations & TEST_CONTRACT_SEEK_RESULT) != 0)
    {
        assert_int_not_equal(layer->table->Seek(handle, 0, SEEK_END), 0);
    }

    layer->table->Close(handle);
}

static void test_opens_a_file_twice(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *first = open_file(layer, layer->path, "rb");
    void *second = open_file(layer, layer->path, "rb");

    expect_read(layer, first, 0, 300);
    expect_read(layer, second, 0, 100);
    expect_read(layer, first, 300, 300);
    expect_read(layer, second, 100, 100);
    layer->table->Close(first);
    expect_read(layer, second, 200, 100);
    layer->table->Close(second);
}

static void test_refuses_a_missing_file(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;

    assert_null(layer->table->Open(layer->new_path, "rb"));
}

static void test_a_size_of_zero_or_less_reads_nothing(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle = open_file(layer, layer->path, "rb");
    unsigned char buffer[2 * TEST_CONTRACT_SIZE];

    /* The first read fills the buffer of the C runtime, from which a wrong size could be served. */
    expect_read(layer, handle, 0, 100);
    buffer[0] = 0xEE;
    assert_int_equal(layer->table->Read(handle, buffer, 0), 0);

    if ((layer->deviations & TEST_CONTRACT_NEGATIVE_SIZE) == 0)
    {
        assert_int_equal(layer->table->Read(handle, buffer, -1), 0);
        assert_int_equal(layer->table->Read(handle, buffer, INT_MIN), 0);
    }

    assert_int_equal(buffer[0], 0xEE);
    expect_read(layer, handle, 100, 100);
    layer->table->Close(handle);
}

static void test_a_file_open_for_reading_takes_no_data(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle = open_file(layer, layer->path, "rb");

    if ((layer->deviations & TEST_CONTRACT_WRITE_RESULT) == 0)
    {
        assert_int_equal(layer->table->Write(handle, "data", 4), 0);
    }
    else
    {
        assert_int_not_equal(layer->table->Write(handle, "data", 4), 0);
    }

    if ((layer->deviations & TEST_CONTRACT_FLUSH_RESULT) == 0)
    {
        assert_int_equal(layer->table->Flush(handle), 0);
    }
    else
    {
        assert_int_not_equal(layer->table->Flush(handle), 0);
    }

    layer->table->Close(handle);

    handle = open_file(layer, layer->path, "rb");
    expect_read(layer, handle, 0, TEST_CONTRACT_SIZE);
    layer->table->Close(handle);
}

static void test_writes_appends_and_replaces(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;

    write_text(layer, "wb", "first text");
    expect_text(layer, layer->new_path, "first text");
    write_text(layer, "ab", " and more");
    expect_text(layer, layer->new_path, "first text and more");
    write_text(layer, "wb", "new");
    expect_text(layer, layer->new_path, "new");
}

static void test_changes_a_file_open_for_both(void **state)
{
    static const char *const modes[] = {"r+", "r+b", "rb+"};
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle;
    size_t i;

    for (i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        write_text(layer, "wb", "first text");
        handle = open_file(layer, layer->new_path, modes[i]);

        /* The mode rb+ works in every layer. */
        if ((layer->deviations & TEST_CONTRACT_UPDATE_MODE) != 0 && modes[i][1] == '+')
        {
            assert_int_equal(layer->table->Write(handle, "FIRST", 5), 0);
            layer->table->Close(handle);
            continue;
        }

        assert_int_equal(layer->table->Write(handle, "FIRST", 5), 5);
        layer->table->Close(handle);
        expect_text(layer, layer->new_path, "FIRST text");
    }
}

static void test_a_negative_size_writes_nothing(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle = open_file(layer, layer->new_path, "wb");
    char data[2 * TEST_CONTRACT_SIZE] = "data";

    /* After the first write the C runtime has a buffer that would take data. */
    assert_int_equal(layer->table->Write(handle, data, 2), 2);
    assert_int_equal(layer->table->Write(handle, data, (unsigned int)-1), 0);
    assert_int_equal(layer->table->Write(handle, data + 2, 2), 2);
    layer->table->Close(handle);
    expect_text(layer, layer->new_path, "data");
}

static void test_a_disk_swap_opens_nothing(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    void *handle = open_file(layer, layer->path, "rb");

    expect_read(layer, handle, 0, 100);
    assert_null(layer->table->Open("$PRE_DISK_SWAP$", "rb"));
    expect_read(layer, handle, 100, 4900); /* an open file stays usable */
    layer->table->Close(handle);
}

static int start_layer(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;
    int i;

    for (i = 0; i < TEST_CONTRACT_SIZE; ++i)
    {
        g_content[i] = (unsigned char)(i * 7 + i / 256);
    }

    layer->start(g_content);

    return 0;
}

static int stop_layer(void **state)
{
    const struct test_contract_layer *layer = (const struct test_contract_layer *)*state;

    layer->finish();

    return 0;
}

void test_contract_AddTests(const struct test_contract_layer *layer, struct CMUnitTest *tests)
{
    static const struct
    {
        const char *name;
        CMUnitTestFunction function;
    } functions[] = {
        {"reads in pieces to the end", test_reads_in_pieces_to_the_end},
        {"seeks from every origin", test_seeks_from_every_origin},
        {"opens a file twice", test_opens_a_file_twice},
        {"refuses a missing file", test_refuses_a_missing_file},
        {"a size of zero or less reads nothing", test_a_size_of_zero_or_less_reads_nothing},
        {"a file open for reading takes no data", test_a_file_open_for_reading_takes_no_data},
        {"writes, appends and replaces", test_writes_appends_and_replaces},
        {"changes a file open for both", test_changes_a_file_open_for_both},
        {"a negative size writes nothing", test_a_negative_size_writes_nothing},
        {"a disk swap opens nothing", test_a_disk_swap_opens_nothing},
    };

    char *name;
    size_t length;
    size_t i;

    _Static_assert(sizeof(functions) / sizeof(functions[0]) == TEST_CONTRACT_TESTS, "TEST_CONTRACT_TESTS");

    for (i = 0; i < TEST_CONTRACT_TESTS; ++i)
    {
        /* The names stay until the program ends. */
        length = strlen(layer->name) + strlen(functions[i].name) + 3;
        name = (char *)malloc(length);

        if (name == NULL)
        {
            abort();
        }

        snprintf(name, length, "%s: %s", layer->name, functions[i].name);
        tests[i].name = name;
        tests[i].test_func = functions[i].function;
        tests[i].setup_func = start_layer;
        tests[i].teardown_func = stop_layer;
        tests[i].initial_state = (void *)(uintptr_t)layer;
    }
}
