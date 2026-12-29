/**
 * @file test_zfilio.c
 * @brief Unit tests of the ZFilio layer of FILIO and its gzip reader on synthetic files.
 *
 * ZFilio reads from a layer of the test that keeps the mode of the last open and passes all calls to the layer in
 * memory (filio_test_layers.h). The layer can also fail. The gzip files are packed by zlib, with headers of the
 * test, or hold their data in blocks that are only stored.
 */

#include <crtdbg.h>
#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cmocka.h>

#include "filio_test_files.h"
#include "filio_test_layers.h"
#include "insane/bundle.h"
#include "insane/services.h"
#include "insane/zfilio.h"
#include "zlib.h"

static struct insane_filio_vtable *const g_zfilio = &zfilio_FilioVtable_634580;

/* ------------------------------------------------------------------ */
/*  Layer below ZFilio                                                 */
/* ------------------------------------------------------------------ */

static int g_opens;
static int g_reads;
static char g_mode[16]; /* mode of the last open */
static bool g_is_below; /* the layer in memory works; the tests of missing memory leave it alone */

/* What the layer does wrong. */
static int g_failing_open; /* number of the open that fails; 0: none */
static int g_failing_read; /* number of the first read that fails; 0: none */
static int g_read_error;   /* result of the reads that fail */
static bool g_seek_fails;

static void *__cdecl lower_Open(const char *path, const char *mode)
{
    void *handle;

    assert_true(strlen(mode) < sizeof(g_mode));
    memcpy(g_mode, mode, strlen(mode) + 1);

    if (++g_opens == g_failing_open)
    {
        return NULL;
    }

    g_is_below = true;
    handle = test_filio_Memory.Open(path, mode);
    g_is_below = false;

    return handle;
}

static int __cdecl lower_Close(void *handle)
{
    return test_filio_Memory.Close(handle);
}

static int __cdecl lower_Read(void *handle, void *buffer, int size)
{
    ++g_reads;

    return g_failing_read && g_reads >= g_failing_read ? g_read_error : test_filio_Memory.Read(handle, buffer, size);
}

static int __cdecl lower_Write(void *handle, void *data, unsigned int size)
{
    return test_filio_Memory.Write(handle, data, size);
}

static int __cdecl lower_Tell(void *handle)
{
    return test_filio_Memory.Tell(handle);
}

static int __cdecl lower_Seek(void *handle, int offset, int origin)
{
    return g_seek_fails ? -1 : test_filio_Memory.Seek(handle, offset, origin);
}

static int __cdecl lower_Flush(void *handle)
{
    return test_filio_Memory.Flush(handle);
}

static struct insane_filio_vtable g_lower = {
    lower_Open, lower_Close, lower_Read, lower_Write, lower_Tell, lower_Seek, lower_Flush,
};

/* ------------------------------------------------------------------ */
/*  Packed files                                                       */
/* ------------------------------------------------------------------ */

#define TEXT_SIZE 20000
#define PACKED_CAPACITY (2 * TEXT_SIZE)

/* Bits of the flags byte of the header. */
#define HEADER_CRC 0x02
#define HEADER_EXTRA 0x04
#define HEADER_NAME 0x08
#define HEADER_COMMENT 0x10

static unsigned char g_text[TEXT_SIZE];  /* packs well: a packed file of less than 4096 bytes */
static unsigned char g_noise[TEXT_SIZE]; /* does not pack: a packed file of more than 4096 bytes */

static unsigned char g_packed[PACKED_CAPACITY];
static int g_packed_size;

static void append(const void *data, int size)
{
    assert_true(size <= PACKED_CAPACITY - g_packed_size);
    memcpy(g_packed + g_packed_size, data, (size_t)size);
    g_packed_size += size;
}

static void append_number(uint32_t value)
{
    unsigned char bytes[4];

    test_filio_PutLe32(bytes, value);
    append(bytes, sizeof(bytes));
}

static void append_header(int flags)
{
    unsigned char header[10] = {0x1F, 0x8B, 8, 0, 1, 2, 3, 4, 0, 11};

    header[3] = (unsigned char)flags;
    append(header, sizeof(header));

    if ((flags & HEADER_EXTRA) != 0)
    {
        append("\x05\x00", 2);
        append("extra", 5);
    }

    if ((flags & HEADER_NAME) != 0)
    {
        append("name.txt", 9);
    }

    if ((flags & HEADER_COMMENT) != 0)
    {
        append("a comment", 10);
    }

    if ((flags & HEADER_CRC) != 0)
    {
        append("\x12\x34", 2);
    }
}

/* Appends a member with @p size bytes of @p data to g_packed. */
static void append_member(const unsigned char *data, int size, int flags)
{
    z_stream stream;

    append_header(flags);
    memset(&stream, 0, sizeof(stream));
    assert_int_equal(deflateInit2(&stream, 6, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY), Z_OK);
    stream.next_in = (unsigned char *)(uintptr_t)data;
    stream.avail_in = (unsigned int)size;
    stream.next_out = g_packed + g_packed_size;
    stream.avail_out = (unsigned int)(PACKED_CAPACITY - g_packed_size);
    assert_int_equal(deflate(&stream, Z_FINISH), Z_STREAM_END);
    g_packed_size += (int)stream.total_out;
    assert_int_equal(deflateEnd(&stream), Z_OK);

    append_number(crc32(crc32(0, NULL, 0), data, (unsigned int)size));
    append_number((uint32_t)size);
}

static void pack(const unsigned char *data, int size)
{
    g_packed_size = 0;
    append_member(data, size, 0);
}

/* Packs in blocks of 3000 bytes that are only stored, so a test knows where they are. */
static void pack_stored(const unsigned char *data, int size)
{
    assert_true(TEST_GZIP_CAPACITY(size) <= PACKED_CAPACITY);
    g_packed_size = test_filio_BuildGzip(data, size, g_packed);
}

/* ------------------------------------------------------------------ */
/*  Checks                                                             */
/* ------------------------------------------------------------------ */

static unsigned char g_read[TEXT_SIZE + 100];

static struct zfilio_handle *open_file(const char *path)
{
    struct zfilio_handle *handle = (struct zfilio_handle *)g_zfilio->Open(path, "rb");

    assert_non_null(handle);

    return handle;
}

/* Opens g_packed as a file. */
static struct zfilio_handle *open_packed(void)
{
    struct zfilio_handle *handle;

    test_filio_AddFile("DATA.ZNM", g_packed, g_packed_size);
    handle = open_file("DATA.ZNM");
    assert_int_equal(handle->isCompressed, 1);

    return handle;
}

/* Reads @p size bytes and expects @p length of them, equal to @p data, and nothing behind them. */
static void expect_read(struct zfilio_handle *handle, int size, const unsigned char *data, int length)
{
    assert_true(size < (int)sizeof(g_read));
    memset(g_read, 0xEE, sizeof(g_read));
    assert_int_equal(g_zfilio->Read(handle, g_read, size), length);
    assert_memory_equal(g_read, data, (size_t)length);
    assert_int_equal(g_read[length], 0xEE);
}

static void expect_position(struct zfilio_handle *handle, int position)
{
    assert_int_equal(g_zfilio->Tell(handle), position);
}

/* Reads the whole file in pieces of @p piece bytes. */
static void expect_pieces(struct zfilio_handle *handle, const unsigned char *data, int size, int piece)
{
    int position;

    for (position = 0; position < size; position += piece)
    {
        expect_read(handle, piece, data + position, size - position < piece ? size - position : piece);
    }
}

static void start_zfilio(void)
{
    test_filio_StartZfilio(&g_lower);
}

static int setup(void **state)
{
    uint32_t random = 1;
    int i;

    (void)state;
    test_filio_Reset();
    g_opens = 0;
    g_reads = 0;
    g_failing_open = 0;
    g_failing_read = 0;
    g_read_error = 0;
    g_seek_fails = false;

    for (i = 0; i < TEXT_SIZE; ++i)
    {
        random = random * 1103515245u + 12345u;
        g_noise[i] = (unsigned char)(random >> 16);
        g_text[i] = (unsigned char)('a' + (i * 7 + i / 97) % 26);
    }

    return 0;
}

static int teardown(void **state)
{
    int open_handles;
    int allocations;
    int services;

    (void)state;
    test_filio_StopLayers();
    open_handles = test_filio_OpenHandles;
    allocations = test_filio_Allocations;
    services = test_filio_Services;
    test_filio_Reset();
    assert_int_equal(open_handles, 0);
    assert_int_equal(allocations, 0);
    assert_int_equal(services, 0);

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Which files are unpacked                                           */
/* ------------------------------------------------------------------ */

static void test_unpacks_by_the_extension(void **state)
{
    static const char *const packed[] = {"A.ZNM", "a.znm", "A.GZ", "a.gz", "A.B.TXT.znm", "\\DIR.TXT\\.ZNM"};
    static const char *const plain[] = {"A.TXT", "ZNM", "A.ZNM.TXT", "A.ZNM\\B", "A.ZNMX", "A."};
    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();
    pack(g_text, 100);

    for (i = 0; i < sizeof(packed) / sizeof(packed[0]); ++i)
    {
        test_filio_AddFile(packed[i], g_packed, g_packed_size);
        handle = open_file(packed[i]);
        expect_read(handle, 100, g_text, 100);
        g_zfilio->Close(handle);
        test_filio_Reset();
    }

    for (i = 0; i < sizeof(plain) / sizeof(plain[0]); ++i)
    {
        test_filio_AddFile(plain[i], g_packed, g_packed_size);
        handle = open_file(plain[i]);
        expect_read(handle, g_packed_size, g_packed, g_packed_size);
        g_zfilio->Close(handle);
        test_filio_Reset();
    }

    test_filio_Services = 2; /* the reset set it to 0 */
}

static void test_reads_a_file_in_a_bundle(void **state)
{
    struct test_filio_entry entry = {"\\DIR\\T.ZNM", g_packed, 0};
    struct zfilio_handle *handle;

    (void)state;
    pack(g_text, TEXT_SIZE);
    entry.size = g_packed_size;
    test_filio_AddBundle("BUNDLE.000", test_filio_BuildBundle(&entry, 1, 1));
    test_filio_StartBundle(&test_filio_Memory);
    test_filio_StartZfilio(&bundle_FilioVtable_634850);

    handle = open_file("\\DIR\\T.ZNM");
    assert_int_equal(handle->uncompressedSize, TEXT_SIZE);
    expect_read(handle, TEXT_SIZE, g_text, TEXT_SIZE);
    g_zfilio->Close(handle);
}

static void test_a_file_that_is_not_packed_is_read_as_it_is(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    test_filio_AddFile("PLAIN.ZNM", "plain text", 10);

    handle = open_file("PLAIN.ZNM");
    assert_int_equal(handle->isCompressed, 0);
    expect_read(handle, 11, (const unsigned char *)"plain text", 10);
    g_zfilio->Close(handle);

    test_filio_AddFile("PLAIN.ZNM", "\x1F!", 2);
    handle = open_file("PLAIN.ZNM");
    expect_read(handle, 11, (const unsigned char *)"\x1F!", 2);
    g_zfilio->Close(handle);
}

static void test_one_byte_is_no_header(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    test_filio_AddFile("ONE.ZNM", "\x1F", 1);

    handle = open_file("ONE.ZNM");
    expect_read(handle, 10, (const unsigned char *)"\x1F", 1);
    g_zfilio->Close(handle);
}

static void test_a_missing_file_is_not_opened(void **state)
{
    (void)state;
    start_zfilio();
    assert_null(g_zfilio->Open("NONE.ZNM", "rb"));
    assert_null(g_zfilio->Open("NONE.TXT", "rb"));
}

static void test_a_packed_file_is_always_read_in_binary_mode(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 100);
    test_filio_AddFile("DATA.ZNM", g_packed, g_packed_size);
    test_filio_AddFile("PLAIN.ZNM", "plain", 5);

    handle = (struct zfilio_handle *)g_zfilio->Open("DATA.ZNM", "rt");
    assert_non_null(handle);
    assert_int_equal(handle->isCompressed, 1);
    assert_string_equal(g_mode, "rb");
    g_zfilio->Close(handle);

    handle = (struct zfilio_handle *)g_zfilio->Open("DATA.ZNM", "R");
    assert_non_null(handle);
    assert_int_equal(handle->isCompressed, 1);
    assert_string_equal(g_mode, "rb");
    g_zfilio->Close(handle);

    /* A file that is not packed is opened as the caller asks. */
    handle = (struct zfilio_handle *)g_zfilio->Open("PLAIN.ZNM", "rt");
    assert_non_null(handle);
    assert_string_equal(g_mode, "rt");
    g_zfilio->Close(handle);
}

static void test_a_mode_for_writing_goes_to_the_next_layer(void **state)
{
    static const char *const modes[] = {"wb", "ab", "r+", "r+b", "rb+", "rbc+", "rw", "ra"};
    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();
    pack(g_text, 100);

    for (i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i)
    {
        test_filio_AddFile("DATA.ZNM", g_packed, g_packed_size);
        handle = (struct zfilio_handle *)g_zfilio->Open("DATA.ZNM", modes[i]);
        assert_non_null(handle);
        assert_int_equal(handle->isCompressed, 0);
        assert_string_equal(g_mode, modes[i]);
        g_zfilio->Close(handle);
    }
}

static void test_writes_a_file_as_it_is(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    handle = (struct zfilio_handle *)g_zfilio->Open("NEW.ZNM", "wb");
    assert_non_null(handle);
    assert_int_equal(g_zfilio->Write(handle, "raw", 3), 3);
    g_zfilio->Close(handle);
    assert_int_equal(test_filio_FindFile("NEW.ZNM")->size, 3);
    assert_memory_equal(test_filio_FindFile("NEW.ZNM")->data, "raw", 3);
}

/* ------------------------------------------------------------------ */
/*  Valid files                                                        */
/* ------------------------------------------------------------------ */

static void test_reads_a_packed_file(void **state)
{
    static const int pieces[] = {TEXT_SIZE, 4096, 4095, 700};
    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();

    for (i = 0; i < sizeof(pieces) / sizeof(pieces[0]); ++i)
    {
        pack(g_text, TEXT_SIZE);
        assert_true(g_packed_size < 4096);
        handle = open_packed();
        assert_int_equal(handle->uncompressedSize, TEXT_SIZE);
        expect_pieces(handle, g_text, TEXT_SIZE, pieces[i]);
        expect_read(handle, 1, g_text, 0);
        g_zfilio->Close(handle);

        pack(g_noise, TEXT_SIZE);
        assert_true(g_packed_size > 4 * 4096);
        handle = open_packed();
        expect_pieces(handle, g_noise, TEXT_SIZE, pieces[i]);
        expect_read(handle, 1, g_noise, 0);
        g_zfilio->Close(handle);
    }
}

static void test_reads_an_empty_packed_file(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 0);
    handle = open_packed();
    assert_int_equal(handle->uncompressedSize, 0);
    expect_read(handle, 10, g_text, 0);
    expect_read(handle, 10, g_text, 0);
    g_zfilio->Close(handle);
}

static void test_an_empty_file_has_no_data(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    g_packed_size = 0;
    handle = open_packed();
    assert_int_equal(handle->uncompressedSize, 0);
    expect_read(handle, 10, g_text, 0);
    g_zfilio->Close(handle);
}

static void test_skips_the_fields_of_the_header(void **state)
{
    static const int flags[] = {HEADER_EXTRA, HEADER_NAME, HEADER_COMMENT, HEADER_CRC,
                                HEADER_EXTRA | HEADER_NAME | HEADER_COMMENT | HEADER_CRC};
    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();

    for (i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i)
    {
        g_packed_size = 0;
        append_member(g_text, 500, flags[i]);
        handle = open_packed();
        expect_read(handle, 500, g_text, 500);
        g_zfilio->Seek(handle, 100, SEEK_SET); /* back to behind the header */
        expect_read(handle, 100, g_text + 100, 100);
        g_zfilio->Close(handle);
    }
}

static void test_reads_all_members(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    g_packed_size = 0;
    append_member(g_noise, 3000, 0);
    append_member(g_noise + 3000, 0, 0);
    append_member(g_noise + 3000, 5000, HEADER_NAME);
    append_member(g_noise + 8000, 1000, 0);
    handle = open_packed();
    expect_read(handle, 9100, g_noise, 9000);

    /* The size is that of the last member. The data behind it can be read all the same. */
    assert_int_equal(handle->uncompressedSize, 1000);
    g_zfilio->Seek(handle, 7900, SEEK_SET);
    expect_read(handle, 200, g_noise + 7900, 200);
    g_zfilio->Close(handle);
}

static void test_leaves_out_bytes_behind_the_last_member(void **state)
{
    static const struct
    {
        const char *bytes;
        int size;
    } tails[] = {{"garbage", 7}, {"\0\0\0\0", 4}, {"\x1F", 1}, {"\x1Fx", 2}};

    struct zfilio_handle *handle;
    int size;
    size_t i;

    (void)state;
    start_zfilio();

    for (i = 0; i < sizeof(tails) / sizeof(tails[0]); ++i)
    {
        pack(g_text, TEXT_SIZE);
        append(tails[i].bytes, tails[i].size);
        handle = open_packed();
        expect_read(handle, TEXT_SIZE + 50, g_text, TEXT_SIZE);
        expect_read(handle, 50, g_text, 0);
        g_zfilio->Seek(handle, 0, SEEK_SET);
        expect_read(handle, 50, g_text, 50);
        g_zfilio->Close(handle);

        /* The first of these bytes is the last one in the input buffer. */
        size = 4095 - (TEST_GZIP_CAPACITY(3500) - 3500);
        pack_stored(g_text, size);
        assert_int_equal(g_packed_size, 4095);
        append(tails[i].bytes, tails[i].size);
        handle = open_packed();
        expect_read(handle, size + 50, g_text, size);
        g_zfilio->Close(handle);
    }
}

/* ------------------------------------------------------------------ */
/*  Position                                                           */
/* ------------------------------------------------------------------ */

static void test_seeks_in_a_packed_file(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_noise, TEXT_SIZE);
    handle = open_packed();

    g_zfilio->Seek(handle, 9000, SEEK_SET);
    expect_position(handle, 9000);
    expect_read(handle, 100, g_noise + 9000, 100);
    g_zfilio->Seek(handle, 100, SEEK_SET);
    expect_read(handle, 50, g_noise + 100, 50);
    g_zfilio->Seek(handle, 10000, SEEK_SET); /* only the last of several seeks counts */
    g_zfilio->Seek(handle, -9000, SEEK_CUR);
    g_zfilio->Seek(handle, 5, SEEK_CUR);
    expect_position(handle, 1005);
    expect_read(handle, 50, g_noise + 1005, 50);
    g_zfilio->Seek(handle, -10, SEEK_END);
    expect_position(handle, TEXT_SIZE - 10);
    expect_read(handle, 10, g_noise + TEXT_SIZE - 10, 10);
    g_zfilio->Close(handle);
}

static void test_reads_to_the_end_again_after_a_seek_back(void **state)
{
    static const int positions[] = {0, 5000, 0};
    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();
    pack(g_noise, TEXT_SIZE);
    handle = open_packed();
    expect_read(handle, 7000, g_noise, 7000);

    for (i = 0; i < sizeof(positions) / sizeof(positions[0]); ++i)
    {
        g_zfilio->Seek(handle, positions[i], SEEK_SET);
        expect_read(handle, TEXT_SIZE, g_noise + positions[i], TEXT_SIZE - positions[i]);
        expect_read(handle, 1, g_noise, 0);
    }

    g_zfilio->Close(handle);
}

static void test_the_position_moves_by_the_bytes_read(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    handle = open_packed();
    g_zfilio->Seek(handle, 900, SEEK_SET);
    expect_read(handle, 500, g_text + 900, 100);
    expect_position(handle, 1000);
    expect_read(handle, 500, g_text, 0);
    expect_position(handle, 1000);
    g_zfilio->Seek(handle, -100, SEEK_CUR);
    expect_read(handle, 10, g_text + 900, 10);
    g_zfilio->Close(handle);
}

static void test_seeks_before_the_start_and_behind_the_end(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    handle = open_packed();
    expect_read(handle, 100, g_text, 100);

    assert_int_equal(g_zfilio->Seek(handle, -50, SEEK_SET), 0);
    expect_position(handle, 0);
    expect_read(handle, 10, g_text, 10);
    assert_int_equal(g_zfilio->Seek(handle, -11, SEEK_CUR), 0);
    expect_position(handle, 0);
    assert_int_equal(g_zfilio->Seek(handle, INT_MIN, SEEK_END), 0);
    expect_position(handle, 0);

    assert_int_equal(g_zfilio->Seek(handle, 10, SEEK_END), 0);
    expect_position(handle, 1010);
    expect_read(handle, 10, g_text, 0);
    expect_position(handle, 1010);
    g_zfilio->Seek(handle, -20, SEEK_CUR);
    expect_read(handle, 20, g_text + 990, 10);

    assert_int_equal(g_zfilio->Seek(handle, INT_MAX, SEEK_CUR), 0);
    expect_position(handle, INT_MAX);
    assert_int_equal(g_zfilio->Seek(handle, INT_MAX, SEEK_END), 0);
    expect_position(handle, INT_MAX);
    expect_read(handle, 10, g_text, 0);

    assert_int_equal(g_zfilio->Seek(handle, 5, 3), 0); /* no origin: the position stays */
    expect_position(handle, INT_MAX);
    g_zfilio->Close(handle);
}

static void test_a_read_of_nothing_changes_nothing(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    handle = open_packed();
    expect_read(handle, 500, g_text, 500);
    assert_int_equal(g_zfilio->Read(handle, NULL, 0), 0);
    assert_int_equal(g_zfilio->Read(handle, NULL, -1), 0);
    assert_int_equal(g_zfilio->Read(handle, NULL, INT_MIN), 0);
    expect_position(handle, 500);
    expect_read(handle, 600, g_text + 500, 500);
    g_zfilio->Seek(handle, 0, SEEK_SET); /* fails when the checksum was wrong */
    expect_read(handle, 10, g_text, 10);
    g_zfilio->Close(handle);
}

/* ------------------------------------------------------------------ */
/*  Damaged files                                                      */
/* ------------------------------------------------------------------ */

/* Reads up to the damage, where the reads end, and from the start again. */
static void expect_damage_at(struct zfilio_handle *handle, const unsigned char *data, int length)
{
    int i;

    for (i = 0; i < 2; ++i)
    {
        expect_read(handle, TEXT_SIZE, data, length);
        expect_position(handle, length);
        expect_read(handle, 10, data, 0);
        expect_position(handle, length);
        g_zfilio->Seek(handle, length + 1, SEEK_SET);
        expect_read(handle, 10, data, 0);
        g_zfilio->Seek(handle, 0, SEEK_SET);
    }
}

static void test_a_damaged_block_ends_the_data(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack_stored(g_text, 10000);
    g_packed[10 + 2 * (5 + 3000) + 3] ^= 0xFF; /* the length of the third block */
    handle = open_packed();
    expect_damage_at(handle, g_text, 6000);
    g_zfilio->Close(handle);
}

static void test_a_wrong_checksum_ends_the_data(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 10000);
    g_packed[g_packed_size - 8] ^= 0xFF;
    append_member(g_text, 100, 0);
    handle = open_packed();
    expect_damage_at(handle, g_text, 10000); /* the next member is not read */
    g_zfilio->Close(handle);
}

static void test_a_damaged_header_has_no_data(void **state)
{
    static const struct
    {
        int offset;
        unsigned char value;
    } damages[] = {{2, 7}, {3, 0x20}, {3, 0x40}, {3, 0x80}};

    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();

    for (i = 0; i < sizeof(damages) / sizeof(damages[0]); ++i)
    {
        pack(g_text, 1000);
        g_packed[damages[i].offset] = damages[i].value;
        handle = open_packed();
        expect_damage_at(handle, g_text, 0);
        g_zfilio->Close(handle);
    }
}

/* The file is cut at every byte: in each field of the header, in the data, in the checksum and in the length. */
static void test_a_cut_file_gives_the_data_before_the_cut(void **state)
{
    struct zfilio_handle *handle;
    int whole_size;
    int length;
    int last_length = 0;

    (void)state;
    start_zfilio();
    g_packed_size = 0;
    append_member(g_noise, 300, HEADER_EXTRA | HEADER_NAME | HEADER_COMMENT | HEADER_CRC);
    whole_size = g_packed_size;

    for (g_packed_size = 2; g_packed_size < whole_size; ++g_packed_size)
    {
        handle = open_packed();
        length = g_zfilio->Read(handle, g_read, TEXT_SIZE);
        assert_in_range(length, last_length, 300);
        assert_memory_equal(g_read, g_noise, (size_t)length);
        g_zfilio->Seek(handle, 0, SEEK_SET);
        expect_damage_at(handle, g_noise, length);
        g_zfilio->Close(handle);
        last_length = length;
    }

    assert_int_equal(last_length, 300);
}

static void test_a_wrong_length_only_gives_a_wrong_size(void **state)
{
    static const struct
    {
        uint32_t length;
        int size;
    } sizes[] = {{999, 999}, {1001, 1001}, {INT_MAX, INT_MAX}, {0x80000000u, 0}, {0xFFFFFFFFu, 0}};

    struct zfilio_handle *handle;
    size_t i;

    (void)state;
    start_zfilio();

    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        pack(g_text, 1000);
        test_filio_PutLe32(g_packed + g_packed_size - 4, sizes[i].length);
        handle = open_packed();
        assert_int_equal(g_zfilio->Seek(handle, 0, SEEK_END), 0);
        expect_position(handle, sizes[i].size);
        g_zfilio->Seek(handle, 0, SEEK_SET);
        expect_read(handle, 1100, g_text, 1000);
        g_zfilio->Seek(handle, 0, SEEK_SET);
        expect_read(handle, 1100, g_text, 1000);
        g_zfilio->Close(handle);
    }
}

/* ------------------------------------------------------------------ */
/*  A next layer that fails                                            */
/* ------------------------------------------------------------------ */

static void test_the_size_is_0_without_a_second_handle(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    g_failing_open = 2;
    handle = open_packed();
    assert_int_equal(handle->uncompressedSize, 0);
    expect_read(handle, 1100, g_text, 1000);
    g_zfilio->Close(handle);
}

static void test_the_size_is_0_without_the_last_bytes(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    g_seek_fails = true; /* the second handle stays at the start of the file */
    handle = open_packed();
    assert_int_equal(handle->uncompressedSize, 0);
    g_zfilio->Close(handle);

    g_seek_fails = false;
    g_failing_read = g_reads + 2;
    g_read_error = -1;
    handle = open_packed();
    assert_int_equal(handle->uncompressedSize, 0);
    g_zfilio->Close(handle);
}

static void test_a_failed_read_ends_the_data(void **state)
{
    static const int errors[] = {0, -1, INT_MIN};
    struct zfilio_handle *handle;
    int length;
    size_t i;

    (void)state;
    start_zfilio();
    pack(g_noise, TEXT_SIZE);

    for (i = 0; i < sizeof(errors) / sizeof(errors[0]); ++i)
    {
        g_failing_read = 0;
        handle = open_packed();
        g_failing_read = g_reads + 2;
        g_read_error = errors[i];
        length = g_zfilio->Read(handle, g_read, TEXT_SIZE);
        assert_in_range(length, 1, 2 * 4096);
        assert_memory_equal(g_read, g_noise, (size_t)length);
        expect_position(handle, length);
        expect_read(handle, 10, g_noise, 0);

        /* The reads work again. */
        g_failing_read = 0;
        g_zfilio->Seek(handle, 0, SEEK_SET);
        expect_read(handle, TEXT_SIZE, g_noise, TEXT_SIZE);
        g_zfilio->Close(handle);

        /* The first read of all: the file counts as empty. */
        g_failing_read = g_reads + 1;
        handle = open_packed();
        g_failing_read = 0;
        assert_int_equal(handle->uncompressedSize, 0);
        expect_read(handle, 10, g_noise, 0);
        g_zfilio->Close(handle);
    }
}

static void test_a_failed_read_behind_the_data_is_the_end(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    handle = open_packed();
    g_failing_read = g_reads + 1;
    g_read_error = -1;
    expect_read(handle, 1100, g_text, 1000);
    expect_read(handle, 10, g_text, 0);
    g_zfilio->Close(handle);
}

static void test_a_failed_seek_reads_nothing(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_noise, TEXT_SIZE);
    handle = open_packed();
    expect_read(handle, 6000, g_noise, 6000);

    g_seek_fails = true;
    g_zfilio->Seek(handle, 0, SEEK_SET);
    expect_read(handle, 10, g_noise, 0);
    expect_position(handle, 0);
    g_zfilio->Seek(handle, 10, SEEK_SET);
    expect_read(handle, 10, g_noise, 0);
    expect_position(handle, 10);

    /* The next read seeks again, without a call of Seek. */
    g_seek_fails = false;
    expect_read(handle, 10, g_noise + 10, 10);

    g_seek_fails = true;
    g_zfilio->Seek(handle, 0, SEEK_SET);
    expect_read(handle, 10, g_noise, 0);
    g_seek_fails = false;
    expect_read(handle, TEXT_SIZE, g_noise, TEXT_SIZE);
    g_zfilio->Close(handle);
}

/* ------------------------------------------------------------------ */
/*  Memory                                                             */
/* ------------------------------------------------------------------ */

#if defined(_DEBUG) && !defined(__SANITIZE_ADDRESS__)

static int g_failing_allocation; /* number of the malloc that fails; 0: none */

static int __cdecl allocation_hook(int type, void *block, size_t size, int use, long request, const unsigned char *file,
                                   int line)
{
    (void)block;
    (void)size;
    (void)use;
    (void)request;
    (void)file;
    (void)line;

    return type != _HOOK_ALLOC || g_is_below || g_failing_allocation == 0 || --g_failing_allocation != 0;
}

/* The debug library of the C runtime lets a test refuse memory. */
static void test_without_memory_nothing_stays_open(void **state)
{
    struct zfilio_handle *handle;
    _CrtMemState before;
    _CrtMemState after;
    _CrtMemState difference;
    bool is_packed = false;
    int i;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    test_filio_AddFile("DATA.ZNM", g_packed, g_packed_size);
    _CrtSetAllocHook(allocation_hook);

    /* The first block is the handle of ZFilio, whose counter in the test does not see a failure. The last round is the
     * one in which nothing fails. */
    for (i = 2; !is_packed; ++i)
    {
        assert_true(i < 20);
        _CrtMemCheckpoint(&before);
        g_failing_allocation = i;
        handle = (struct zfilio_handle *)g_zfilio->Open("DATA.ZNM", "rb");
        is_packed = g_failing_allocation != 0;
        g_failing_allocation = 0;
        assert_non_null(handle);

        /* Without memory for the gzip reader the file is opened like one that is not packed. */
        assert_int_equal(handle->isCompressed, is_packed);
        expect_read(handle, 50, is_packed ? g_text : g_packed, 50);
        g_zfilio->Close(handle);
        _CrtMemCheckpoint(&after);
        assert_false(_CrtMemDifference(&difference, &before, &after));
        assert_int_equal(test_filio_OpenHandles, 0);
    }

    _CrtSetAllocHook(NULL);
}

static void test_a_seek_without_memory_reads_nothing(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();
    pack(g_text, 1000);
    handle = open_packed();
    expect_read(handle, 10, g_text, 10);
    g_zfilio->Seek(handle, 100, SEEK_SET);
    _CrtSetAllocHook(allocation_hook);
    g_failing_allocation = 1;
    assert_int_equal(g_zfilio->Read(handle, g_read, 10), 0);
    _CrtSetAllocHook(NULL);
    expect_position(handle, 100);
    expect_read(handle, 10, g_text + 100, 10); /* memory is back */
    g_zfilio->Close(handle);
}

#else

static void test_without_memory_nothing_stays_open(void **state)
{
    (void)state;
    skip();
}

static void test_a_seek_without_memory_reads_nothing(void **state)
{
    (void)state;
    skip();
}

#endif

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

static int __cdecl debug_Printf(char *format, ...)
{
    (void)format;
    ++test_filio_Messages;

    return 0;
}

static void test_a_full_list_leaves_extensions_out(void **state)
{
    static struct virtherc_vtable debug_service;
    char *extensions[ZFILIO_MAX_EXTENSIONS];
    int count;
    int result;
    int unknown_result;
    int full_count;

    (void)state;
    debug_service.Printf_5B8A7E = debug_Printf;
    test_filio_DebugService = &debug_service;
    start_zfilio();
    count = zfilio_ExtensionCount_634498;
    memcpy(extensions, zfilio_CompressedExtensions_6344A0, sizeof(extensions));

    while (zfilio_ExtensionCount_634498 < ZFILIO_MAX_EXTENSIONS - 1)
    {
        zfilio_Configure_51E061(1, ".x", 0);
    }

    result = zfilio_Configure_51E061(1, ".y", 1, ".z", 1, ".z", 0);
    unknown_result = zfilio_Configure_51E061(2, ".z", 0);
    full_count = zfilio_ExtensionCount_634498;
    assert_string_equal(zfilio_CompressedExtensions_6344A0[ZFILIO_MAX_EXTENSIONS - 1], ".y");

    /* The list stays for the whole program. */
    memcpy(zfilio_CompressedExtensions_6344A0, extensions, sizeof(extensions));
    zfilio_ExtensionCount_634498 = count;

    assert_int_equal(result, 0);
    assert_int_equal(unknown_result, -1);
    assert_int_equal(full_count, ZFILIO_MAX_EXTENSIONS);
    assert_int_equal(test_filio_Messages, 2);
}

static void test_the_debug_service_is_not_used_after_the_stop(void **state)
{
    static struct virtherc_vtable debug_service;

    (void)state;
    test_filio_DebugService = &debug_service;
    start_zfilio();
    assert_ptr_equal(zfilio_DebugService_6B89B4, &debug_service);
    test_filio_StopLayers();
    assert_null(zfilio_DebugService_6B89B4);
}

static void test_closes_no_handle(void **state)
{
    (void)state;
    start_zfilio();
    g_zfilio->Close(NULL);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup_teardown(test_unpacks_by_the_extension, setup, teardown),
        cmocka_unit_test_setup_teardown(test_reads_a_file_in_a_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_file_that_is_not_packed_is_read_as_it_is, setup, teardown),
        cmocka_unit_test_setup_teardown(test_one_byte_is_no_header, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_missing_file_is_not_opened, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_packed_file_is_always_read_in_binary_mode, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_mode_for_writing_goes_to_the_next_layer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_writes_a_file_as_it_is, setup, teardown),
        cmocka_unit_test_setup_teardown(test_reads_a_packed_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_reads_an_empty_packed_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_an_empty_file_has_no_data, setup, teardown),
        cmocka_unit_test_setup_teardown(test_skips_the_fields_of_the_header, setup, teardown),
        cmocka_unit_test_setup_teardown(test_reads_all_members, setup, teardown),
        cmocka_unit_test_setup_teardown(test_leaves_out_bytes_behind_the_last_member, setup, teardown),
        cmocka_unit_test_setup_teardown(test_seeks_in_a_packed_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_reads_to_the_end_again_after_a_seek_back, setup, teardown),
        cmocka_unit_test_setup_teardown(test_the_position_moves_by_the_bytes_read, setup, teardown),
        cmocka_unit_test_setup_teardown(test_seeks_before_the_start_and_behind_the_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_read_of_nothing_changes_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_damaged_block_ends_the_data, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_wrong_checksum_ends_the_data, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_damaged_header_has_no_data, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_cut_file_gives_the_data_before_the_cut, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_wrong_length_only_gives_a_wrong_size, setup, teardown),
        cmocka_unit_test_setup_teardown(test_the_size_is_0_without_a_second_handle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_the_size_is_0_without_the_last_bytes, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_failed_read_ends_the_data, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_failed_read_behind_the_data_is_the_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_failed_seek_reads_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_without_memory_nothing_stays_open, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_seek_without_memory_reads_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_a_full_list_leaves_extensions_out, setup, teardown),
        cmocka_unit_test_setup_teardown(test_the_debug_service_is_not_used_after_the_stop, setup, teardown),
        cmocka_unit_test_setup_teardown(test_closes_no_handle, setup, teardown),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
