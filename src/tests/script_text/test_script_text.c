/**
 * @file test_script_text.c
 * @brief Unit tests of the script blocks of SLB files (docs/formats/slb.md): CODE, FCODE and XCODE blocks,
 *        the #include and #define preprocessor, string literals with escapes and "/KEY/fallback" texts, and
 *        damaged or unusual input.
 *
 * The script module reaches files through the FILE service, which reads through the FILIO service, and
 * memory, scopes and log messages through the MEMORY, SYMTABLE and share services. The tests serve named files
 * from memory, allocate with malloc (one allocation can be told to fail) and count the log messages.
 */

/* strcpy and sprintf are used as in standard C; MSVC would otherwise ask for their _s variants. */
#define _CRT_SECURE_NO_WARNINGS

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"
#include "internal/script_internal.h"

/* ------------------------------------------------------------------ */
/*  In-memory FILIO service with named files                           */
/* ------------------------------------------------------------------ */

#define MAX_FILES 4
#define FILE_MAX 8192

struct mem_file
{
    char name[300];
    char data[FILE_MAX];
    int size;
};

struct mem_handle
{
    struct mem_file *file;
    int position;
};

static struct mem_file g_files[MAX_FILES];
static int g_file_count;
static struct mem_handle g_handles[8];
static int g_open_files;
static int g_opens;
static char g_last_open[300];

static void add_text(const char *name, const char *text)
{
    struct mem_file *file = &g_files[g_file_count++];

    strcpy(file->name, name);
    file->size = (int)strlen(text);
    memcpy(file->data, text, (size_t)file->size);
}

static void *__cdecl file_open(const char *path, const char *mode)
{
    int i;
    int j;

    (void)mode;
    snprintf(g_last_open, sizeof(g_last_open), "%s", path);
    for (i = 0; i < g_file_count; ++i)
    {
        if (!strcmp(g_files[i].name, path))
        {
            for (j = 0; j < 8; ++j)
            {
                if (!g_handles[j].file)
                {
                    g_handles[j].file = &g_files[i];
                    g_handles[j].position = 0;
                    ++g_open_files;
                    ++g_opens;
                    return &g_handles[j];
                }
            }
        }
    }
    return NULL;
}

static int __cdecl file_close(void *handle)
{
    ((struct mem_handle *)handle)->file = NULL;
    --g_open_files;
    return 0;
}

static int __cdecl file_read(void *handle, void *buffer, int size)
{
    struct mem_handle *h = handle;
    int count = h->file->size - h->position;

    if (count > size)
    {
        count = size;
    }
    if (count < 0)
    {
        count = 0;
    }
    memcpy(buffer, h->file->data + h->position, (size_t)count);
    h->position += count;
    return count;
}

static int __cdecl file_write(void *handle, void *data, unsigned int size)
{
    (void)handle;
    (void)data;
    (void)size;
    return -1;
}

static int __cdecl file_tell(void *handle)
{
    return ((struct mem_handle *)handle)->position;
}

static int __cdecl file_seek(void *handle, int offset, int origin)
{
    struct mem_handle *h = handle;

    h->position = origin == 2 ? h->file->size + offset : origin == 1 ? h->position + offset : offset;
    return 0;
}

static int __cdecl file_get_size(void *handle)
{
    return ((struct mem_handle *)handle)->file->size;
}

static struct insane_filio_vtable g_filio = {
    file_open, file_close, file_read, file_write, file_tell, file_seek, file_get_size,
};

/* ------------------------------------------------------------------ */
/*  MEMORY, SYMTABLE and share services                                */
/* ------------------------------------------------------------------ */

static int g_fail_realloc;

static void *__cdecl mem_alloc(int size, const char *file, int line)
{
    (void)file;
    (void)line;
    return malloc((size_t)size);
}

static void __cdecl mem_free(void *userPtr, const char *file, int line)
{
    (void)file;
    (void)line;
    free(userPtr);
}

static void *__cdecl mem_realloc(void *userPtr, int size, const char *file, int line)
{
    (void)file;
    (void)line;
    if (g_fail_realloc)
    {
        return NULL;
    }
    return realloc(userPtr, (size_t)size);
}

static struct memory_buffers_vtable g_memory = {mem_alloc, mem_free, mem_realloc};

#define MAX_VARS 16

static void *g_vars[MAX_VARS];
static int g_var_count;

static int __cdecl sym_alloc_entry(int parentIndex)
{
    (void)parentIndex;
    return 1;
}

static void *__cdecl sym_var_alloc(int entryIndex, char *name, int type, int count)
{
    (void)entryIndex;
    (void)name;
    (void)type;
    assert_true(g_var_count < MAX_VARS);
    g_vars[g_var_count] = calloc(1, (size_t)count);
    return g_vars[g_var_count++];
}

static void *__cdecl sym_var_fetch(int entryIndex, char *name, int *outType, int *outCount)
{
    (void)entryIndex;
    (void)name;
    (void)outType;
    (void)outCount;
    return NULL;
}

static struct insane_symtable_vtable g_symtable;

static int g_messages;
static char g_last_message[400];

static int log_printf(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(g_last_message, sizeof(g_last_message), format, args);
    va_end(args);
    ++g_messages;
    return 0;
}

static struct lec_share g_share;

/* ------------------------------------------------------------------ */
/*  Setup                                                              */
/* ------------------------------------------------------------------ */

static int setup(void **state)
{
    (void)state;
    memset(g_files, 0, sizeof(g_files));
    memset(g_handles, 0, sizeof(g_handles));
    g_file_count = 0;
    g_open_files = 0;
    g_opens = 0;
    g_last_open[0] = 0;
    g_fail_realloc = 0;
    g_var_count = 0;
    g_messages = 0;
    g_last_message[0] = 0;
    stdfile_FilioService_6B8990 = &g_filio;
    script_FileService_6B4828 = &stdfile_FileVtable_634178;
    script_MemoryService_6B4820 = &g_memory;
    memset(&g_symtable, 0, sizeof(g_symtable));
    g_symtable.AllocEntry_512494 = sym_alloc_entry;
    g_symtable.VarAlloc_5125C1 = sym_var_alloc;
    g_symtable.VarFetch_512923 = sym_var_fetch;
    script_SymtableService_6B4918 = &g_symtable;
    script_SymtablePtr_6B4970 = &g_symtable;
    memset(&g_share, 0, sizeof(g_share));
    g_share.Printf_50C66C = log_printf;
    script_Share_6B4830 = &g_share;
    script_CodeEntries_6B491C = calloc((size_t)script_StringCapacity_632D44, sizeof(*script_CodeEntries_6B491C));
    return 0;
}

static int teardown(void **state)
{
    int i;

    (void)state;
    for (i = 0; i < script_StringCapacity_632D44; ++i)
    {
        free(script_CodeEntries_6B491C[i]);
    }
    free(script_CodeEntries_6B491C);
    script_CodeEntries_6B491C = NULL;
    for (i = 0; i < g_var_count; ++i)
    {
        free(g_vars[i]);
    }
    assert_int_equal(g_open_files, 0);
    return 0;
}

static struct script_code_entry *entry_of(int stringId)
{
    assert_true(stringId > 0);
    return script_CodeEntries_6B491C[stringId - 1];
}

/* Loads the first script block of @p text; @p rest receives the line after it (empty at the end). */
static int load_block(const char *text, char *rest, int restSize)
{
    void *file;
    int stringId;

    add_text("view.slb", text);
    file = script_FileService_6B4828->Open_51D360("view.slb", "rb");
    assert_non_null(file);
    stringId = script_LoadFromText_50E0B5(file, 7);
    if (rest)
    {
        rest[0] = 0;
        script_FileService_6B4828->ReadLine_51D467(file, rest, restSize);
    }
    script_FileService_6B4828->Close_51D378(file);
    return stringId;
}

/* The code of an entry must end with 0 inside its capacity plus the two bytes of code[2]. */
static void assert_terminated(const struct script_code_entry *entry)
{
    assert_non_null(memchr(entry->code, 0, (size_t)entry->codeCapacity + 2));
}

/* ------------------------------------------------------------------ */
/*  Script blocks                                                      */
/* ------------------------------------------------------------------ */

static void test_script_text_code_block_reads_its_lines(void **state)
{
    char rest[64];
    int id;

    (void)state;
    id = load_block("   CODE 2 Button Code\r\nx = 1;\r\ny = 2;\r\n\tGRAPHIC\r\n", rest, 64);
    assert_int_equal(id, 1);
    assert_string_equal(entry_of(id)->name, "Button Code");
    assert_string_equal(entry_of(id)->code, "x = 1;\r\ny = 2;\r\n");
    assert_int_equal(entry_of(id)->codeCapacity, 400);
    assert_int_equal(entry_of(id)->parentScope, 7);
    assert_string_equal(rest, "\tGRAPHIC\r\n");
}

static void test_script_text_code_zero_has_no_entry(void **state)
{
    char rest[64];

    (void)state;
    assert_int_equal(load_block("   CODE 0\r\n\tTEXT\r\n", rest, 64), 0);
    assert_null(script_CodeEntries_6B491C[0]);
    assert_string_equal(rest, "\tTEXT\r\n");
}

static void test_script_text_fcode_block_reads_up_to_fcend(void **state)
{
    char rest[64];
    int id;

    (void)state;
    id = load_block("\tFCODE Object Code\r\n\t   FCSTART -----\r\nif (a)\r\n{\r\n}\r\n\t   FCEND -----\r\nnext\r\n",
                    rest, 64);
    assert_int_equal(id, 1);
    assert_string_equal(entry_of(id)->name, "Object Code");
    assert_string_equal(entry_of(id)->code, "if (a)\r\n{\r\n}\r\n");
    assert_string_equal(rest, "next\r\n");
}

static void test_script_text_fcode_without_lines_has_no_entry(void **state)
{
    char rest[64];

    (void)state;
    assert_int_equal(load_block("FCODE View Enter\r\nFCSTART\r\nFCEND\r\nnext\r\n", rest, 64), 0);
    assert_string_equal(rest, "next\r\n");
}

static void test_script_text_fcode_without_fcend_fails(void **state)
{
    (void)state;
    assert_int_equal(load_block("FCODE View Loop\r\nFCSTART\r\na = 1;\r\n", NULL, 0), 0);
    assert_int_equal(g_messages, 1);
    assert_string_equal(g_last_message, "Unexpected End of File in FCODE block.");
}

static void test_script_text_fcode_without_fcstart_fails(void **state)
{
    (void)state;
    assert_int_equal(load_block("FCODE View Loop\r\na = 1;\r\n", NULL, 0), 0);
    assert_int_equal(g_messages, 1);
}

static void test_script_text_xcode_reads_the_external_file(void **state)
{
    int id;

    (void)state;
    add_text("ext.s", "a = 1;");
    id = load_block("XCODE ext.s Ext\r\n", NULL, 0);
    assert_int_equal(id, 1);
    assert_string_equal(entry_of(id)->externalPath, "ext.s");
    assert_string_equal(entry_of(id)->name, "Ext");
    assert_int_equal(entry_of(id)->codeCapacity, 6);
    assert_string_equal(entry_of(id)->code, "a = 1;");
}

static void test_script_text_xcode_missing_file_fails(void **state)
{
    (void)state;
    assert_int_equal(load_block("XCODE none.s Ext\r\n", NULL, 0), 0);
    assert_int_equal(g_messages, 1);
}

static void test_script_text_unknown_keyword_fails(void **state)
{
    char rest[64];

    (void)state;
    assert_int_equal(load_block("SCRIPT 3\r\nnext\r\n", rest, 64), 0);
    assert_string_equal(g_last_message, "Unknown code type SCRIPT");
    assert_string_equal(rest, "next\r\n");
}

static void test_script_text_end_of_file_has_no_block(void **state)
{
    (void)state;
    assert_int_equal(load_block("", NULL, 0), 0);
    assert_int_equal(g_messages, 1);
    assert_string_equal(g_last_message, "Unknown code type ");
}

static void test_script_text_bad_line_counts_load_nothing(void **state)
{
    (void)state;
    assert_int_equal(load_block("CODE -1\r\n", NULL, 0), 0);
    assert_int_equal(load_block("CODE 2000000000\r\n", NULL, 0), 0);
    assert_int_equal(load_block("CODE x\r\n", NULL, 0), 0);
    assert_null(script_CodeEntries_6B491C[0]);
}

static void test_script_text_code_past_end_of_file(void **state)
{
    int id;

    (void)state;
    id = load_block("CODE 3", NULL, 0);
    assert_int_equal(id, 1);
    assert_string_equal(entry_of(id)->name, "");
    assert_string_equal(entry_of(id)->code, "");
}

static void test_script_text_long_name_is_cut(void **state)
{
    char text[300];
    int id;

    (void)state;
    memset(text, 0, sizeof(text));
    strcpy(text, "CODE 1 ");
    memset(text + 7, 'N', 150);
    strcat(text, "\r\nx;\r\n");
    id = load_block(text, NULL, 0);
    assert_int_equal(strlen(entry_of(id)->name), sizeof(entry_of(id)->name) - 1);
    assert_string_equal(entry_of(id)->externalPath, "");
    assert_string_equal(entry_of(id)->code, "x;\r\n");
}

static void test_script_text_very_long_line_is_cut(void **state)
{
    static char text[1000];
    int id;

    (void)state;
    strcpy(text, "CODE 1 Long\r\n");
    memset(text + strlen(text), 'L', 500);
    strcat(text, "\r\nnext\r\n");
    id = load_block(text, NULL, 0);
    assert_int_equal(strlen(entry_of(id)->code), 199);
}

/* ------------------------------------------------------------------ */
/*  Preprocessor                                                       */
/* ------------------------------------------------------------------ */

static void test_script_text_include_inserts_the_file(void **state)
{
    struct script_code_entry *entry;
    int id;

    (void)state;
    add_text("rogue\\scripts\\globals.s", "int g;\r\n");
    id = load_block("CODE 2\r\n#include \"rogue\\\\scripts\\\\globals.s\"\r\ng = 1;\r\n", NULL, 0);
    entry = entry_of(id);
    assert_string_equal(g_last_open, "rogue\\scripts\\globals.s");
    assert_string_equal(
        entry->code,
        "//$$INCLUDE:#include \"rogue\\\\scripts\\\\globals.s\"\r\nint g;\r\n//$$ENDINC\r\n\r\ng = 1;\r\n");
    assert_int_equal(entry->codeCapacity, 400 + 8 + 26);
    assert_terminated(entry);
}

static void test_script_text_define_becomes_an_assignment(void **state)
{
    int id;

    (void)state;
    id = load_block("CODE 1\r\n#define TRUE 1\n", NULL, 0);
    assert_string_equal(entry_of(id)->code, "#define TRUE=1;");
}

static void test_script_text_missing_include_is_left_as_it_is(void **state)
{
    int id;

    (void)state;
    id = load_block("CODE 1\r\n#include \"none.s\"\r\n", NULL, 0);
    assert_string_equal(entry_of(id)->code, "#include \"none.s\"\r\n");
    assert_string_equal(g_last_message, "code_include(): Cannot open include file none.s.");
}

static void test_script_text_include_of_itself_stops(void **state)
{
    struct script_code_entry *entry;
    int id;

    (void)state;
    add_text("self.s", "#include \"self.s\"\r\n");
    id = load_block("CODE 1\r\n#include \"self.s\"\r\n", NULL, 0);
    entry = entry_of(id);
    assert_int_equal(g_opens, 1 + SCRIPT_MAX_INCLUDES);
    assert_terminated(entry);
    assert_true((int)strlen(entry->code) <= entry->codeCapacity);
    assert_string_equal(g_last_message, "code_include(): Cannot open include file (too long or too deep).");
}

static void test_script_text_long_include_path_is_not_opened(void **state)
{
    char text[600];
    int id;

    (void)state;
    /* An XCODE file has no line limit, so the path can be longer than includePath. */
    memset(text, 0, sizeof(text));
    strcpy(text, "#include \"");
    memset(text + strlen(text), 'P', 250);
    strcat(text, "\"\r\n");
    add_text("ext.s", text);
    id = load_block("XCODE ext.s Ext\r\n", NULL, 0);
    assert_non_null(entry_of(id));
    assert_string_equal(g_last_open, "ext.s");
    assert_string_equal(g_last_message, "code_include(): Cannot open include file (too long or too deep).");
}

static void test_script_text_mangled_include_fails(void **state)
{
    int id;

    (void)state;
    id = load_block("CODE 1\r\n#include globals.s\r\n", NULL, 0);
    assert_int_equal(id, 1);
    assert_string_equal(g_last_message, "code_include() - mangled #include found");
    assert_int_equal(script_FinalizeCode_50F5D2(id), -1);
}

static void test_script_text_unclosed_include_at_end_fails(void **state)
{
    int id;

    (void)state;
    add_text("g.s", "int g;\r\n");
    add_text("ext.s", "x;\r\n#include \"g.s");
    id = load_block("XCODE ext.s Ext\r\n", NULL, 0);
    assert_int_equal(id, 1);
    assert_string_equal(g_last_message, "code_include() - mangled #include found");
    assert_string_equal(entry_of(id)->code, "x;\r\n#include \"g.s");
    assert_int_equal(script_FinalizeCode_50F5D2(id), -2);
}

static void test_script_text_define_at_end_without_line_feed(void **state)
{
    int id;

    (void)state;
    add_text("ext.s", "#define TRUE 1");
    id = load_block("XCODE ext.s Ext\r\n", NULL, 0);
    assert_string_equal(entry_of(id)->code, "#define TRUE=1");
    assert_int_equal(script_FinalizeCode_50F5D2(id), 0);
}

static void test_script_text_failed_realloc_keeps_the_entry(void **state)
{
    struct script_code_entry *before;
    int id;

    (void)state;
    add_text("g.s", "int g;\r\n");
    id = load_block("CODE 1\r\nx;\r\n", NULL, 0);
    before = entry_of(id);
    strcpy(before->code, "#include \"g.s\"\r\n");
    g_fail_realloc = 1;
    assert_int_equal(script_FinalizeCode_50F5D2(id), 0);
    assert_ptr_equal(entry_of(id), before);
    assert_string_equal(before->code, "#include \"g.s\"\r\n");
    assert_string_equal(g_last_message, "code_include(): Not enough memory to include file g.s\"\r\n.");
}

/* ------------------------------------------------------------------ */
/*  String literals                                                    */
/* ------------------------------------------------------------------ */

static const char *intern(const char *literal)
{
    int out = 0;

    assert_int_equal(script_InternString_518207(NULL, (char *)literal, (int)strlen(literal), &out), 0);
    return (const char *)(intptr_t)out;
}

static void test_script_text_literal_key_and_fallback_is_kept(void **state)
{
    (void)state;
    assert_string_equal(intern("/TXT_NONE_SELECTED/{none selected}"), "/TXT_NONE_SELECTED/{none selected}");
}

static void test_script_text_literal_escapes_are_decoded(void **state)
{
    (void)state;
    assert_string_equal(intern("a\\\\b\\nc\\rd\\te"), "a\\b\nc\rd\te");
    assert_string_equal(intern("\\101\\060"), "A0");
    assert_string_equal(intern("\\q\\"), "\\q\\");
    assert_string_equal(intern("\\9"), "\\9");
}

int main(void)
{
    const struct CMUnitTest script_text_tests[] = {
        cmocka_unit_test_setup_teardown(test_script_text_code_block_reads_its_lines, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_code_zero_has_no_entry, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_fcode_block_reads_up_to_fcend, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_fcode_without_lines_has_no_entry, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_fcode_without_fcend_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_fcode_without_fcstart_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_xcode_reads_the_external_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_xcode_missing_file_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_unknown_keyword_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_end_of_file_has_no_block, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_bad_line_counts_load_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_code_past_end_of_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_long_name_is_cut, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_very_long_line_is_cut, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_include_inserts_the_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_define_becomes_an_assignment, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_missing_include_is_left_as_it_is, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_include_of_itself_stops, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_long_include_path_is_not_opened, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_mangled_include_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_unclosed_include_at_end_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_define_at_end_without_line_feed, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_failed_realloc_keeps_the_entry, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_literal_key_and_fallback_is_kept, setup, teardown),
        cmocka_unit_test_setup_teardown(test_script_text_literal_escapes_are_decoded, setup, teardown),
    };

    return cmocka_run_group_tests(script_text_tests, NULL, NULL);
}
