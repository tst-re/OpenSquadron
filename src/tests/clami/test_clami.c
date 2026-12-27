/**
 * @file test_clami.c
 * @brief Runs the examples of the script language of the menus (examples.txt) in the compiler and interpreter of the
 *        script library, with the real symbol tables, and compares what they do with the results in the file.
 *
 * Every example is a test of its own and runs twice: compiled, as in the game, and from its source text. The
 * language: docs/architecture/insane/clami.md.
 */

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
#include "script/types.h"
#include "script/service.h"
#include "symtable/service.h"
#include "internal/script_internal.h"

extern struct lec_share *symtable_Share_6B4940;
extern struct memory_buffers_vtable *symtable_MemoryService_6B4934;
extern struct insane_symtable_vtable symtable_SymtableVtable_633610;

/* ------------------------------------------------------------------ */
/*  Examples                                                           */
/* ------------------------------------------------------------------ */

#define EXAMPLES_FILE "examples.txt"
#define MAX_EXAMPLES 200
#define MAX_SCRIPTS 4
#define CODE_MAX 1024
#define TEXT_MAX 256

enum run_mode
{
    MODE_COMPILED,
    MODE_SOURCE,
    MODE_COUNT
};

struct example
{
    char title[TEXT_MAX];
    char code[MAX_SCRIPTS][CODE_MAX];
    int script_count;
    char values[MODE_COUNT][TEXT_MAX];
    char message[MODE_COUNT][TEXT_MAX];
};

static struct example g_examples[MAX_EXAMPLES];
static struct CMUnitTest g_tests[MAX_EXAMPLES + 8];
static int g_example_count;

static void copy_text(char *target, const char *text, size_t capacity)
{
    if (strlen(text) >= capacity)
    {
        fprintf(stderr, "%s: too long: %s\n", EXAMPLES_FILE, text);
        exit(1);
    }

    strcpy(target, text);
}

/* Takes one line of the file into the last example; returns 0 when the line has no place there. */
static int read_line(const char *line)
{
    struct example *example = g_example_count ? &g_examples[g_example_count - 1] : NULL;
    char *code;

    if (line[0] == '%' || line[0] == 0)
    {
        return 1;
    }

    if (line[0] == '@')
    {
        if (g_example_count == MAX_EXAMPLES || line[1] != ' ' || !line[2])
        {
            return 0;
        }

        example = &g_examples[g_example_count++];
        example->script_count = 1;
        copy_text(example->title, line + 2, TEXT_MAX);
        return 1;
    }

    if (!example)
    {
        return 0;
    }

    switch (line[0])
    {
        case '>':
        case '!':
        {
            /* A single character sets both ways to run, a double one the source text only. */
            int is_double = line[1] == line[0];
            const char *text = line + (is_double ? 2 : 1);

            text += *text == ' ';

            if (!is_double)
            {
                copy_text(line[0] == '>' ? example->values[MODE_COMPILED] : example->message[MODE_COMPILED], text,
                          TEXT_MAX);
            }

            copy_text(line[0] == '>' ? example->values[MODE_SOURCE] : example->message[MODE_SOURCE], text, TEXT_MAX);
            return 1;
        }

        case '?':
            return 1;

        case '+':
            return example->script_count++ < MAX_SCRIPTS;

        default:
            code = example->code[example->script_count - 1];

            if (strlen(code) + strlen(line) + 3 > CODE_MAX)
            {
                return 0;
            }

            strcat(code, line);
            strcat(code, "\r\n");
            return 1;
    }
}

/* Reads the examples from the folder of the test program. */
static int read_examples(const char *program)
{
    char path[1024];
    char line[1024];
    const char *end = strrchr(program, '\\');
    const char *slash = strrchr(program, '/');
    FILE *file;
    int number = 0;

    end = slash > end ? slash : end;
    snprintf(path, sizeof(path), "%.*s%s", end ? (int)(end - program) + 1 : 0, program, EXAMPLES_FILE);
    file = fopen(path, "r");

    if (!file)
    {
        fprintf(stderr, "Cannot open %s\n", path);
        return 0;
    }

    while (fgets(line, sizeof(line), file))
    {
        int is_whole = strchr(line, '\n') || feof(file);

        ++number;
        line[strcspn(line, "\r\n")] = 0;

        if (!is_whole || !read_line(line))
        {
            fprintf(stderr, "%s:%d: line not expected or too much of something: %s\n", path, number, line);
            fclose(file);
            return 0;
        }
    }

    fclose(file);
    return g_example_count > 0;
}

/* ------------------------------------------------------------------ */
/*  Services and builtin names                                         */
/* ------------------------------------------------------------------ */

static char g_values[4096];
static char g_first_message[TEXT_MAX];
static char g_log[8192];

/* Bytes that are not 0, so that code that reads memory before it writes it does not pass by chance. */
static void *__cdecl mem_alloc(int size, const char *file, int line)
{
    void *memory = malloc((size_t)size);

    (void)file;
    (void)line;

    if (memory)
    {
        memset(memory, 0xCD, (size_t)size);
    }

    return memory;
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
    return realloc(userPtr, (size_t)size);
}

static struct memory_buffers_vtable g_memory = {mem_alloc, mem_free, mem_realloc};

static void note_message(const char *format, va_list args)
{
    char message[1024];
    size_t used = strlen(g_log);

    vsnprintf(message, sizeof(message), format, args);
    message[strcspn(message, "\r\n")] = 0;

    if (!g_first_message[0])
    {
        snprintf(g_first_message, sizeof(g_first_message), "%s", message);
    }

    snprintf(g_log + used, sizeof(g_log) - used, "%s\n", message);
}

static int log_printf(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    note_message(format, args);
    va_end(args);
    return 0;
}

/* The script library reports errors of expressions here; the function of the lecshare library is not linked. */
int lec_LogMessage_550950(char *format, ...)
{
    va_list args;

    va_start(args, format);
    note_message(format, args);
    va_end(args);
    return 0;
}

static struct lec_share g_share;

static int __cdecl emit(int value)
{
    size_t used = strlen(g_values);

    snprintf(g_values + used, sizeof(g_values) - used, "%s%d", used ? " " : "", value);
    return value;
}

static struct script_builtin_func g_functions[] = {
    {"emit", (void *)emit, 1, 0, 0, 0},
    {0},
};

static struct script_builtin_const g_constants[] = {
    {"TRUE", 1},
    {"FALSE", 0},
    {0},
};

static int setup(void **state)
{
    (void)state;
    g_values[0] = 0;
    g_first_message[0] = 0;
    g_log[0] = 0;
    memset(&g_share, 0, sizeof(g_share));
    g_share.Printf_50C66C = log_printf;
    script_Share_6B4830 = &g_share;
    symtable_Share_6B4940 = &g_share;
    script_MemoryService_6B4820 = &g_memory;
    symtable_MemoryService_6B4934 = &g_memory;
    script_SymtableService_6B4918 = &symtable_SymtableVtable_633610;

    if (symtable_AllocTable_5119BE(64))
    {
        return -1;
    }

    return script_AllocState_50DE1C(20, 10, g_functions, g_constants);
}

static int teardown(void **state)
{
    (void)state;
    script_Reset_50DFEF();
    free(script_CodeEntries_6B491C);
    free(script_CodeBlocks_6B4920);
    script_CodeEntries_6B491C = NULL;
    script_CodeBlocks_6B4920 = NULL;
    symtable_FreeTable_511A56();
    script_AutoCompile_632D4C = 1;
    return 0;
}

/* Runs scripts of one view one after the other. */
static void run_scripts(char code[][CODE_MAX], int count, enum run_mode mode)
{
    int ids[MAX_SCRIPTS];
    int view = symtable_SymtableVtable_633610.AllocEntry_512494(0);
    int i;
    int tick;

    script_AutoCompile_632D4C = mode == MODE_COMPILED;

    for (i = 0; i < count; ++i)
    {
        ids[i] = script_LoadCode_50F421(code[i], view, "Example", (int)strlen(code[i]), 0);
        assert_true(ids[i] > 0);
    }

    for (i = 0; i < count; ++i)
    {
        script_Execute_510881(ids[i], i + 1);

        for (tick = 0; tick < 100 && script_IsParamRunning_510FDB(i + 1); ++tick)
        {
            script_Tick_510C8E(NULL, 0);
        }

        assert_false(script_IsParamRunning_510FDB(i + 1));
    }
}

/* ------------------------------------------------------------------ */
/*  Tests                                                              */
/* ------------------------------------------------------------------ */

static void check_example(struct example *example, enum run_mode mode)
{
    const char *expected = example->message[mode];

    run_scripts(example->code, example->script_count, mode);

    if (strcmp(g_values, example->values[mode]) || strncmp(g_first_message, expected, strlen(expected)) ||
        !g_first_message[0] != !expected[0])
    {
        print_message("%s, %s:\n%s", example->title, mode == MODE_COMPILED ? "compiled" : "source text", g_log);
    }

    assert_string_equal(g_values, example->values[mode]);
    assert_memory_equal(g_first_message, expected, strlen(expected) + !expected[0]);
}

static void test_clami_example(void **state)
{
    struct example *example = *state;
    enum run_mode mode;

    for (mode = MODE_COMPILED; mode < MODE_COUNT; ++mode)
    {
        assert_int_equal(setup(NULL), 0);
        check_example(example, mode);
        teardown(NULL);
    }
}

/* Runs a script with an error in the given column of its second line, from 0, and returns the line with the mark. */
static const char *mark_line(int column, enum run_mode mode)
{
    static char code[1][CODE_MAX];
    static char mark[256];
    const char *line;
    int i;

    /* The error lies at the character behind the 2. The long third line makes the printed lines 80 wide. */
    snprintf(code[0], CODE_MAX, "int x;\r\n%*sx = 1 2;\r\n%100s\r\n", column - 7, "", ";");
    run_scripts(code, 1, mode);
    line = g_log;

    /* The log: the reason, the place, the line before, the line itself, the mark. */
    for (i = 0; i < 4; ++i)
    {
        line = strchr(line, '\n');
        assert_non_null(line);
        ++line;
    }

    snprintf(mark, sizeof(mark), "%.*s", (int)strcspn(line, "\n"), line);
    return mark;
}

static void test_clami_error_prints_its_lines(void **state)
{
    char code[1][CODE_MAX] = {"int a;\na = 1 2;\nemit(a);\n"};

    (void)state;
    run_scripts(code, 1, MODE_SOURCE);
    assert_string_equal(g_log, "Illegal operator found evaluating expression.\n"
                               "Thread 'Example' stopped on line 2, col 8\n"
                               "001   int a;    \n"
                               "002   a = 1 2;  \n"
                               "             ^  \n"
                               "003   emit(a);  \n");
}

/* An error at the end of a script of one line without a line end lies one column behind the printed line. */
static void test_clami_error_at_the_end_has_its_mark(void **state)
{
    char code[1][CODE_MAX] = {"emit(5+0"};

    (void)state;
    run_scripts(code, 1, MODE_SOURCE);
    assert_non_null(strstr(g_log, "\n               ^\n"));
}

/* The printed line has at most 80 characters. A mark behind it went outside the buffer of the line. */
static void test_clami_error_marks_its_column(void **state)
{
    enum run_mode mode;
    int column;

    (void)state;

    for (mode = MODE_COMPILED; mode < MODE_COUNT; ++mode)
    {
        for (column = 70; column < 130; ++column)
        {
            const char *mark;
            const char *caret;

            teardown(NULL);
            assert_int_equal(setup(NULL), 0);
            mark = mark_line(column, mode);
            caret = strchr(mark, '^');

            if (column <= 80)
            {
                assert_non_null(caret);
                assert_int_equal(caret - mark, 6 + column);
            }
            else
            {
                assert_null(caret);
            }

            assert_int_equal(strlen(mark), column == 80 ? 87 : 86);
        }
    }
}

/* The place of a jump is stored in 16 bits. A jump behind 32767 bytes of compiled code was written in front of the
 * buffer. */
static void test_clami_long_script_runs_from_its_text(void **state)
{
    static const char name[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const size_t size = 65536;
    char *code = malloc(size);
    int used;
    int i;
    int id;

    (void)state;
    assert_non_null(code);
    used = snprintf(code, size, "int %s=0;\n", name);

    for (i = 0; i < 500; ++i)
    {
        used += snprintf(code + used, size - used, "%s=%s+1;\n", name, name);
    }

    snprintf(code + used, size - used, "if (%s==500) emit(1); else emit(2);\nif (0) emit(3); else emit(4);\nemit(5);",
             name);

    id = script_LoadCode_50F421(code, symtable_SymtableVtable_633610.AllocEntry_512494(0), "Example", (int)strlen(code),
                                0);
    free(code);
    assert_true(id > 0);
    script_AutoCompile_632D4C = 1;
    script_Execute_510881(id, 1);
    script_Tick_510C8E(NULL, 0);

    assert_false(script_IsParamRunning_510FDB(1));
    assert_string_equal(g_first_message, "Not enough Space to compile script.");
    assert_string_equal(g_values, "1 4 5");
}

int main(int argc, char **argv)
{
    const struct CMUnitTest fixed[] = {
        cmocka_unit_test_setup_teardown(test_clami_error_prints_its_lines, setup, teardown),
        cmocka_unit_test_setup_teardown(test_clami_error_at_the_end_has_its_mark, setup, teardown),
        cmocka_unit_test_setup_teardown(test_clami_error_marks_its_column, setup, teardown),
        cmocka_unit_test_setup_teardown(test_clami_long_script_runs_from_its_text, setup, teardown),
    };
    size_t count = 0;
    int i;

    if (argc < 1 || !read_examples(argv[0]))
    {
        return 1;
    }

    for (i = 0; i < g_example_count; ++i)
    {
        g_tests[count].name = g_examples[i].title;
        g_tests[count].test_func = test_clami_example;
        g_tests[count++].initial_state = &g_examples[i];
    }

    memcpy(&g_tests[count], fixed, sizeof(fixed));
    count += sizeof(fixed) / sizeof(fixed[0]);
    return _cmocka_run_group_tests("clami", g_tests, count, NULL, NULL);
}
