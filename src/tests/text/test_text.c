/**
 * @file test_text.c
 * @brief Unit tests of the text-resource loader (text_resource.c) on synthetic TXT resources.
 *
 * The loader reads its resource through the gsys resource calls. The test supplies them: the resource is a byte
 * array built here from the layout in docs/formats/txt.md, and the memory calls use malloc. The config layer is
 * the real one with no file loaded, so a "\KEY\text" string resolves to its inline text.
 */

/* strcpy is used as in standard C; MSVC would otherwise ask for its _s variant. */
#define _CRT_SECURE_NO_WARNINGS

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "text/resource.h"
#include "game/level_state.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/resource.h"

/* ------------------------------------------------------------------ */
/*  Globals the loader expects from the game                           */
/* ------------------------------------------------------------------ */

struct game_level_state game_LevelState_704220;
int game_ThreadIndex_704FF0;
int game_DataResourceId_7051F0;
int game_ForceOption_64C724;

/* Loader state that is not in resource.h. */
extern char text_SayDecodeBuf_64C208[384];
extern struct text_resource_header text_ResourceHeader_64C388;
extern uint16_t text_EntryCount_64C200;

/* ------------------------------------------------------------------ */
/*  gsys calls of the loader                                           */
/* ------------------------------------------------------------------ */

#define RES_MAX 4096

static unsigned char g_res[RES_MAX];
static int g_res_size;
static int g_reports;
static int g_loaded;

int __stdcall gsys_LoadResource_586E60(int threadId, struct gsys_job_message *asyncStatus, int resourceIndex,
                                       const char *resourceName, int16_t loadFlags)
{
    (void)threadId;
    (void)asyncStatus;
    (void)resourceIndex;
    (void)resourceName;
    (void)loadFlags;
    ++g_loaded;
    return 1;
}

char __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex)
{
    (void)threadId;
    (void)handleIndex;
    --g_loaded;
    return 1;
}

/* Copies from the resource; a range outside it fails with a nonzero result and copies nothing. */
char __stdcall gsys_GetData_587500(int threadId, struct gsys_job_message *syncStatus, unsigned int handleIndex,
                                   int resourceIndex, int size, void *destBuffer)
{
    (void)threadId;
    (void)syncStatus;
    (void)handleIndex;
    if (resourceIndex < 0 || size < 0 || resourceIndex > g_res_size || size > g_res_size - resourceIndex)
    {
        return 1;
    }
    memcpy(destBuffer, g_res + resourceIndex, (size_t)size);
    return 0;
}

int __stdcall gsys_GetResourceLength_587480(int resourceIndex, const char *path)
{
    (void)resourceIndex;
    (void)path;
    return g_res_size;
}

void *__stdcall gsys_Malloc_5846F0(unsigned int size, int flags)
{
    (void)flags;
    return malloc(size);
}

void __stdcall gsys_free_584960(void *ptr)
{
    free(ptr);
}

void gsys_ReportAssert(const char *expr, const char *file, unsigned line)
{
    (void)expr;
    (void)file;
    (void)line;
    ++g_reports;
}

int gsys_log_588F60(const char *format, ...)
{
    (void)format;
    ++g_reports;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Resource builder (docs/formats/txt.md)                             */
/* ------------------------------------------------------------------ */

#define MAX_LANGUAGES 6
#define MAX_STRINGS 8

struct txt_language
{
    const char *strings[MAX_STRINGS];
};

static void put_u16(unsigned char *p, unsigned value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

static void put_s32(unsigned char *p, int value)
{
    unsigned u = (unsigned)value;

    p[0] = (unsigned char)u;
    p[1] = (unsigned char)(u >> 8);
    p[2] = (unsigned char)(u >> 16);
    p[3] = (unsigned char)(u >> 24);
}

/* Encrypts @p size bytes in place: encrypted = plain XOR the previous encrypted byte, 0xF5 before the first. */
static void encrypt(unsigned char *p, int size)
{
    unsigned char key = 0xF5;
    int i;

    for (i = 0; i < size; ++i)
    {
        p[i] = (unsigned char)(p[i] ^ key);
        key = p[i];
    }
}

/*
 * Builds a resource of @p languageCount blocks of @p stringCount strings each. A block holds the offset table
 * and the strings, each NUL-terminated and starting at an even offset ('*' pads an odd length). The payload of a
 * string table is encrypted as one run; each entry of a SAY table (@p say) is encrypted on its own.
 */
static void build(const struct txt_language *languages, int languageCount, int stringCount, int say)
{
    int offset = 28;
    int language;
    int i;

    memset(g_res, 0, sizeof(g_res));
    put_u16(g_res, (unsigned)languageCount);
    put_u16(g_res + 2, (unsigned)stringCount);
    for (language = 0; language < languageCount; ++language)
    {
        unsigned char *block = g_res + offset;
        int pos = 2 * stringCount;

        put_s32(g_res + 4 + 4 * language, offset);
        for (i = 0; i < stringCount; ++i)
        {
            int length = (int)strlen(languages[language].strings[i]) + 1;

            put_u16(block + 2 * i, (unsigned)pos);
            memcpy(block + pos, languages[language].strings[i], (size_t)length);
            if (length % 2)
            {
                block[pos + length] = '*';
                ++length;
            }
            if (say)
            {
                encrypt(block + pos, length);
            }
            pos += length;
        }
        if (!say)
        {
            encrypt(block + 2 * stringCount, pos - 2 * stringCount);
        }
        offset += pos;
    }
    put_s32(g_res + 4 + 4 * languageCount, offset);
    g_res_size = offset;
}

static const struct txt_language g_two_languages[2] = {
    {{"\\GREET\\HELLO", "PLAIN", "\\BYE\\GOODBYE"}},
    {{"HALLO", "EINFACH", "AUF WIEDERSEHEN"}},
};

static int setup(void **state)
{
    (void)state;
    memset(&text_ResourceHeader_64C388, 0, sizeof(text_ResourceHeader_64C388));
    memset(&game_LevelState_704220, 0, sizeof(game_LevelState_704220));
    g_reports = 0;
    g_loaded = 0;
    return 0;
}

static int teardown(void **state)
{
    (void)state;
    text_Shutdown_48CE2C();
    return 0;
}

/* ------------------------------------------------------------------ */
/*  String tables                                                      */
/* ------------------------------------------------------------------ */

static void test_text_load_language_0_decrypts_its_strings(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    assert_int_equal(text_LoadResource_48CA90("front_TXT", 0), 1);
    assert_int_equal(text_EntryCount_64C200, 3);
    assert_string_equal(text_GetString_48CD2A(0), "HELLO");
    assert_string_equal(text_GetString_48CD2A(1), "PLAIN");
    assert_string_equal(text_GetString_48CD2A(2), "GOODBYE");
    assert_int_equal(g_reports, 0);
    assert_int_equal(g_loaded, 0);
}

static void test_text_load_language_1_reads_its_block(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    text_LanguageId_704226 = TEXT_LANGUAGE_GERMAN;
    assert_int_equal(text_LoadResource_48CA90("front_TXT", 0), 1);
    assert_string_equal(text_GetString_48CD2A(0), "HALLO");
    assert_string_equal(text_GetString_48CD2A(2), "AUF WIEDERSEHEN");
}

static void test_text_load_language_past_count_resets_language_to_0(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    text_LanguageId_704226 = TEXT_LANGUAGE_SPANISH;
    assert_int_equal(text_LoadResource_48CA90("front_TXT", 0), 1);
    assert_int_equal(text_LanguageId_704226, TEXT_LANGUAGE_ENGLISH);
    assert_string_equal(text_GetString_48CD2A(1), "PLAIN");
}

static void test_text_get_string_outside_table_returns_null(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    assert_int_equal(text_LoadResource_48CA90("front_TXT", 0), 1);
    assert_null(text_GetString_48CD2A(-1));
    assert_null(text_GetString_48CD2A(3));
}

static void test_text_load_last_string_without_nul_ends_at_block_end(void **state)
{
    static const struct txt_language one = {{"AB", "CDEF"}};

    (void)state;
    build(&one, 1, 2, 0);
    /* "CDEF" + NUL + '*' end the block: make the pad and the NUL part of the text. */
    g_res[g_res_size - 2] = (unsigned char)(g_res[g_res_size - 2] ^ 'G');
    g_res[g_res_size - 1] = (unsigned char)(g_res[g_res_size - 1] ^ ('*' ^ 'H') ^ 'G');
    assert_int_equal(text_LoadResource_48CA90("front_TXT", 0), 1);
    assert_string_equal(text_GetString_48CD2A(1), "CDEFGH");
}

static void test_text_shutdown_empties_table(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    assert_int_equal(text_LoadResource_48CA90("front_TXT", 0), 1);
    text_Shutdown_48CE2C();
    assert_null(text_GetString_48CD2A(0));
}

/* ------------------------------------------------------------------ */
/*  SAY tables                                                         */
/* ------------------------------------------------------------------ */

static const struct txt_language g_say[1] = {
    {{"\\EMPTY\\ ", "\\Line01\\Hello there.", "\\Line02\\Last one"}},
};

static void test_text_say_entries_decode_one_at_a_time_upper_cased(void **state)
{
    (void)state;
    build(g_say, 1, 3, 1);
    assert_int_equal(text_LoadResource_48CA90("voice_TXT", 1), 1);
    text_DecodeSayEntry_48CD69(1);
    assert_string_equal(text_SayDecodeBuf_64C208, "\\LINE01\\HELLO THERE.");
    assert_string_equal(text_FindCurrentSayEntry_48CE1A(), "HELLO THERE.");
    text_DecodeSayEntry_48CD69(0);
    assert_string_equal(text_SayDecodeBuf_64C208, "\\EMPTY\\ ");
}

static void test_text_say_last_entry_ends_at_table_end(void **state)
{
    (void)state;
    build(g_say, 1, 3, 1);
    assert_int_equal(text_LoadResource_48CA90("voice_TXT", 1), 1);
    text_DecodeSayEntry_48CD69(2);
    assert_string_equal(text_SayDecodeBuf_64C208, "\\LINE02\\LAST ONE");
}

static void test_text_say_load_keeps_string_count(void **state)
{
    static const struct txt_language five = {{"\\A\\1", "\\B\\2", "\\C\\3", "\\D\\4", "\\E\\5"}};

    (void)state;
    build(g_two_languages, 2, 3, 0);
    assert_int_equal(text_LoadResource_48CA90("game_TXT", 0), 1);
    build(&five, 1, 5, 1);
    assert_int_equal(text_LoadResource_48CA90("voice_TXT", 1), 1);
    text_DecodeSayEntry_48CD69(4);
    assert_string_equal(text_FindCurrentSayEntry_48CE1A(), "5");
    assert_int_equal(text_EntryCount_64C200, 3);
    assert_null(text_GetString_48CD2A(3));
}

static void test_text_say_index_outside_table_gives_empty_entry(void **state)
{
    (void)state;
    build(g_say, 1, 3, 1);
    assert_int_equal(text_LoadResource_48CA90("voice_TXT", 1), 1);
    strcpy(text_SayDecodeBuf_64C208, "stale");
    text_DecodeSayEntry_48CD69(3);
    assert_string_equal(text_SayDecodeBuf_64C208, "");
    strcpy(text_SayDecodeBuf_64C208, "stale");
    text_DecodeSayEntry_48CD69(-1);
    assert_string_equal(text_SayDecodeBuf_64C208, "");
}

static void test_text_say_without_table_gives_empty_entry(void **state)
{
    (void)state;
    strcpy(text_SayDecodeBuf_64C208, "stale");
    text_DecodeSayEntry_48CD69(0);
    assert_string_equal(text_SayDecodeBuf_64C208, "");
}

static void test_text_say_long_entry_is_cut_to_buffer(void **state)
{
    static char text[1000];
    struct txt_language one;

    (void)state;
    memset(text, 'A', 999);
    text[999] = 0;
    memset(&one, 0, sizeof(one));
    one.strings[0] = text;
    build(&one, 1, 1, 1);
    assert_int_equal(text_LoadResource_48CA90("voice_TXT", 1), 1);
    text_DecodeSayEntry_48CD69(0);
    assert_int_equal(strlen(text_SayDecodeBuf_64C208), 383);
}

static void test_text_say_entry_without_nul_ends_at_its_last_byte(void **state)
{
    static const struct txt_language two = {{"AB", "CD"}};

    (void)state;
    build(&two, 1, 2, 1);
    /* Entry 0 is "AB" NUL '*': its NUL decrypts to 'X', its pad to 'Y'. */
    g_res[28 + 4 + 2] = (unsigned char)(g_res[28 + 4 + 2] ^ 'X');
    g_res[28 + 4 + 3] = (unsigned char)(g_res[28 + 4 + 3] ^ ('*' ^ 'Y') ^ 'X');
    assert_int_equal(text_LoadResource_48CA90("voice_TXT", 1), 1);
    text_DecodeSayEntry_48CD69(0);
    assert_string_equal(text_SayDecodeBuf_64C208, "ABXY");
}

/* ------------------------------------------------------------------ */
/*  Damaged resources                                                  */
/* ------------------------------------------------------------------ */

/* Loads the damaged resource in g_res and checks that the table is empty and the failure was reported. */
static void assert_load_rejected(int say)
{
    g_reports = 0;
    assert_int_equal(text_LoadResource_48CA90("bad_TXT", (char)say), 0);
    assert_true(g_reports > 0);
    assert_int_equal(g_loaded, 0);
    if (say)
    {
        strcpy(text_SayDecodeBuf_64C208, "stale");
        text_DecodeSayEntry_48CD69(0);
        assert_string_equal(text_SayDecodeBuf_64C208, "");
    }
    else
    {
        assert_null(text_GetString_48CD2A(0));
    }
}

static void test_text_load_rejects_short_resource(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    g_res_size = 20;
    assert_load_rejected(0);
}

static void test_text_load_rejects_language_count_0(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    put_u16(g_res, 0);
    assert_load_rejected(0);
}

static void test_text_load_rejects_language_count_6(void **state)
{
    static struct txt_language six[MAX_LANGUAGES];
    int i;

    (void)state;
    for (i = 0; i < MAX_LANGUAGES; ++i)
    {
        six[i] = g_two_languages[0];
    }
    build(six, 5, 3, 0);
    put_u16(g_res, 6);
    assert_load_rejected(0);
}

static void test_text_load_rejects_block_past_resource_end(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    g_res_size -= 1;
    assert_load_rejected(0);
}

static void test_text_load_rejects_block_inside_header(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    put_s32(g_res + 4, 20);
    assert_load_rejected(0);
}

static void test_text_load_rejects_blocks_out_of_order(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    put_s32(g_res + 8, 27);
    assert_load_rejected(0);
}

static void test_text_load_rejects_block_smaller_than_offset_table(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    put_u16(g_res + 2, 2000);
    assert_load_rejected(0);
}

static void test_text_load_rejects_string_offset_past_block(void **state)
{
    (void)state;
    build(g_two_languages, 2, 3, 0);
    put_u16(g_res + 28 + 2, 0x7000);
    assert_load_rejected(0);
}

static void test_text_load_rejects_string_offset_inside_offset_table(void **state)
{
    (void)state;
    build(g_say, 1, 3, 1);
    put_u16(g_res + 28 + 4, 2);
    assert_load_rejected(1);
}

int main(void)
{
    const struct CMUnitTest text_tests[] = {
        cmocka_unit_test_setup_teardown(test_text_load_language_0_decrypts_its_strings, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_language_1_reads_its_block, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_language_past_count_resets_language_to_0, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_get_string_outside_table_returns_null, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_last_string_without_nul_ends_at_block_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_shutdown_empties_table, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_entries_decode_one_at_a_time_upper_cased, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_last_entry_ends_at_table_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_load_keeps_string_count, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_index_outside_table_gives_empty_entry, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_without_table_gives_empty_entry, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_long_entry_is_cut_to_buffer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_say_entry_without_nul_ends_at_its_last_byte, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_short_resource, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_language_count_0, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_language_count_6, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_block_past_resource_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_block_inside_header, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_blocks_out_of_order, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_block_smaller_than_offset_table, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_string_offset_past_block, setup, teardown),
        cmocka_unit_test_setup_teardown(test_text_load_rejects_string_offset_inside_offset_table, setup, teardown),
    };

    return cmocka_run_group_tests(text_tests, NULL, NULL);
}
