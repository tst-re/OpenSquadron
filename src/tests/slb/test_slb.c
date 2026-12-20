/**
 * @file test_slb.c
 * @brief Unit tests of the SLB view reader (docs/formats/slb.md): line reading, the OBJLIST section and the
 *        view file with its underlay and overlay references, on synthetic files and damaged input.
 *
 * The reader reaches files through the FILE service, which reads lines through the FILIO service. The tests
 * set the FILIO service to one that serves named files from memory, register one test object type whose
 * Load reads one line, and replace the SCRIPT service with one that reads the script block as one line.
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

#include "swe/sobj.h"
#include "swe/view.h"
#include "insane/services.h"
#include "insane/stdfile.h"
#include "script/service.h"
#include "list/list.h"
#include "str/str.h"
#include "stxt/stxt.h"
#include "sgfx/sgfx.h"
#include "sanim/sanim.h"
#include "insane/memory.h"

/* ------------------------------------------------------------------ */
/*  Symbols of the game library the view reader calls                  */
/* ------------------------------------------------------------------ */

int __cdecl game_QueueFileOpen_4EBDCA(char *basePath, char *fileName, int flags)
{
    (void)basePath;
    (void)fileName;
    (void)flags;
    return 0;
}

int swe_SetCursorFrame_507178(int frameIndex)
{
    (void)frameIndex;
    return 0;
}

int __cdecl game_ForceFrameUpdate_4EAF35(void)
{
    return 0;
}

int __cdecl game_GetTime_4EC133(void)
{
    return 0;
}

int __cdecl swe_UpdateDatabasePath_5085A3(char *basePath, char *fileName, int *recordIndex, int *fieldIndex)
{
    (void)basePath;
    (void)fileName;
    (void)recordIndex;
    (void)fieldIndex;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  In-memory FILIO service with named files                           */
/* ------------------------------------------------------------------ */

#define MAX_FILES 4
#define FILE_MAX 8192

struct mem_file
{
    char name[64];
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
static struct mem_handle g_handles[16];
static int g_open_files;
static int g_opens;

static void add_file(const char *name, const char *text, int size)
{
    struct mem_file *file = &g_files[g_file_count++];

    strcpy(file->name, name);
    memcpy(file->data, text, (size_t)size);
    file->size = size;
}

static void add_text(const char *name, const char *text)
{
    add_file(name, text, (int)strlen(text));
}

static void *__cdecl file_open(const char *path, const char *mode)
{
    int i;
    int j;

    (void)mode;
    for (i = 0; i < g_file_count; ++i)
    {
        if (!strcmp(g_files[i].name, path))
        {
            for (j = 0; j < 16; ++j)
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
/*  SCRIPT service: a script block is one line                         */
/* ------------------------------------------------------------------ */

static int g_script_loads;
static char g_last_script[200];

static int __cdecl script_load_from_text(void *file, int parentScope)
{
    (void)parentScope;
    ++g_script_loads;
    g_last_script[0] = 0;
    insane_File_708644->ReadLine_51D467(file, g_last_script, (int)sizeof(g_last_script));
    return 0;
}

static int __cdecl script_release(int stringId)
{
    (void)stringId;
    return 0;
}

static struct insane_script_vtable g_script;

/* ------------------------------------------------------------------ */
/*  Test object type: Load reads one line                              */
/* ------------------------------------------------------------------ */

#define MAX_INSTANCES 64

static struct sobj_instance *g_instances[MAX_INSTANCES];
static int g_instance_count;
static char g_loaded[MAX_INSTANCES][80];

static int __cdecl type_create(void **outInstance)
{
    struct sobj_instance *instance;

    if (g_instance_count >= MAX_INSTANCES)
    {
        return -1;
    }
    instance = calloc(1, sizeof(*instance));
    g_instances[g_instance_count++] = instance;
    *outInstance = instance;
    return 0;
}

static int __cdecl type_load(void *fileHandle, struct sobj_instance *instance)
{
    int i;

    for (i = 0; i < g_instance_count && g_instances[i] != instance; ++i)
    {
    }
    g_loaded[i][0] = 0;
    insane_File_708644->ReadLine_51D467(fileHandle, g_loaded[i], (int)sizeof(g_loaded[i]));
    return 0;
}

static struct scrobject_vtable g_type = {NULL, type_create, NULL, type_load};
static char g_type_name[] = "test";
static char g_type_tag[] = "TEST";

/* ------------------------------------------------------------------ */
/*  MEMORY service on malloc                                           */
/* ------------------------------------------------------------------ */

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
    return realloc(userPtr, (size_t)size);
}

static struct memory_buffers_vtable g_memory = {mem_alloc, mem_free, mem_realloc};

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
    stdfile_FilioService_6B8990 = &g_filio;
    insane_File_708644 = &stdfile_FileVtable_634178;
    insane_Memory_708658 = &g_memory;
    memset(&g_script, 0, sizeof(g_script));
    g_script.LoadFromText_50E0B5 = script_load_from_text;
    g_script.ReleaseString_50FE7E = script_release;
    insane_Script_70865C = &g_script;
    g_script_loads = 0;
    list_Init_550A90(&sobj_list_7085F0);
    sobj_ObjectEntries_6596F0[0].vtable = &g_type;
    sobj_ObjectEntries_6596F0[0].name = g_type_name;
    sobj_ObjectEntries_6596F0[0].type = g_type_tag;
    sobj_ObjectCount_659988 = 1;
    sobj_InstanceCount_659984 = 0;
    swe_LayerCount_6AE6B4 = 0;
    g_instance_count = 0;
    memset(g_loaded, 0, sizeof(g_loaded));
    return 0;
}

static int teardown(void **state)
{
    int i;

    (void)state;
    for (i = 0; i < g_instance_count; ++i)
    {
        free(g_instances[i]);
    }
    g_instance_count = 0;
    list_Init_550A90(&sobj_list_7085F0);
    assert_int_equal(g_open_files, 0);
    return 0;
}

/* Opens @p name, which a test added. */
static void *open_file(const char *name)
{
    void *file = insane_File_708644->Open_51D360(name, "rb");

    assert_non_null(file);
    return file;
}

/* Instance @p index in file order (the list holds the newest first). */
static struct sobj_instance *instance_at(int index)
{
    assert_true(index < g_instance_count);
    return g_instances[index];
}

/* One object record of the test type: name, type line, the 9 common lines, the script line, the type line. */
static void append_object(char *out, const char *name, const char *typeLine, const char *slave, const char *gotoFile)
{
    static char record[8192];

    sprintf(record,
            "\t\tOBJECT %s\r\n"
            "\t\t\t%s\r\n"
            "\t\t\t1 2 3 4\r\n"
            "\t\t\t0 0 100 0 100 100 0 100\r\n"
            "\t\t\t0 8192 0 0 0\r\n"
            "\t\t\t0 0 ffffffff\r\n"
            "\t\t\tffffffff 0\r\n"
            "\t\t\t0 0 0 0\r\n"
            "%s\r\n"
            "\t\t\t\\path\\\r\n"
            "%s\r\n"
            "   CODE 0\r\n"
            "\t\t\tDATA %s\r\n",
            name, typeLine, slave, gotoFile, name);
    strcat(out, record);
}

/* ------------------------------------------------------------------ */
/*  stdfile_ReadLine_51D467                                            */
/* ------------------------------------------------------------------ */

static void test_slb_read_line_short_line_keeps_line_feed(void **state)
{
    char buffer[16];
    void *file;

    (void)state;
    add_text("a", "abc\r\ndef");
    file = open_file("a");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 16));
    assert_string_equal(buffer, "abc\r\n");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 16));
    assert_string_equal(buffer, "def");
    assert_int_equal(insane_File_708644->ReadLine_51D467(file, buffer, 16), 0);
    insane_File_708644->Close_51D378(file);
}

static void test_slb_read_line_long_line_is_cut_and_rest_dropped(void **state)
{
    char buffer[9];
    void *file;

    (void)state;
    memset(buffer, 'x', sizeof(buffer));
    add_text("a", "0123456789ABCDEF\nnext\n");
    file = open_file("a");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 8));
    assert_string_equal(buffer, "0123456");
    assert_int_equal(buffer[8], 'x');
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 8));
    assert_string_equal(buffer, "next\n");
    insane_File_708644->Close_51D378(file);
}

static void test_slb_read_line_line_feed_in_last_position_is_dropped(void **state)
{
    char buffer[4];
    void *file;

    (void)state;
    add_text("a", "abc\nd");
    file = open_file("a");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 4));
    assert_string_equal(buffer, "abc");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 4));
    assert_string_equal(buffer, "d");
    insane_File_708644->Close_51D378(file);
}

static void test_slb_read_line_long_last_line_without_line_feed(void **state)
{
    char buffer[4];
    void *file;

    (void)state;
    add_text("a", "abcdefgh");
    file = open_file("a");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 4));
    assert_string_equal(buffer, "abc");
    assert_int_equal(insane_File_708644->ReadLine_51D467(file, buffer, 4), 0);
    insane_File_708644->Close_51D378(file);
}

static void test_slb_read_line_size_one_reads_empty_lines(void **state)
{
    char buffer[1] = {'x'};
    void *file;

    (void)state;
    add_text("a", "ab\nc");
    file = open_file("a");
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 1));
    assert_int_equal(buffer[0], 0);
    assert_non_null(insane_File_708644->ReadLine_51D467(file, buffer, 1));
    assert_int_equal(insane_File_708644->ReadLine_51D467(file, buffer, 1), 0);
    insane_File_708644->Close_51D378(file);
}

static void test_slb_read_line_empty_file_returns_zero(void **state)
{
    char buffer[8] = "keep";
    void *file;

    (void)state;
    add_file("a", "", 0);
    file = open_file("a");
    assert_int_equal(insane_File_708644->ReadLine_51D467(file, buffer, 8), 0);
    assert_string_equal(buffer, "keep");
    insane_File_708644->Close_51D378(file);
}

/* ------------------------------------------------------------------ */
/*  sobj_ParseObjList_4ED304                                           */
/* ------------------------------------------------------------------ */

static struct sobj_instance *parse_objlist(const char *text, int isOverlay)
{
    struct sobj_instance *last;
    void *file;

    add_text("list", text);
    file = open_file("list");
    last = sobj_ParseObjList_4ED304(file, 7, isOverlay);
    insane_File_708644->Close_51D378(file);
    return last;
}

static void test_slb_objlist_valid_objects_are_read(void **state)
{
    static char text[4096];
    struct sobj_instance *first;
    struct sobj_instance *last;

    (void)state;
    strcpy(text, "\tOBJLIST 2\r\n");
    append_object(text, "Title", "TEST  0", "\t\t\t", "\t\t\tnext.slb");
    append_object(text, "Back", "TEST  0", "\t\t\tTitle", "\t\t\t");
    last = parse_objlist(text, 1);

    assert_int_equal(g_instance_count, 2);
    first = instance_at(0);
    assert_ptr_equal(last, instance_at(1));
    assert_string_equal(first->base.name, "Title");
    assert_int_equal(first->base.rect.x, 1);
    assert_int_equal(first->base.rect.height, 4);
    assert_int_equal(first->base.quadVerts[2].y, 100);
    assert_int_equal(first->base.stateFlags, 0x2000 | SOBJ_STATE_OVERLAY);
    assert_int_equal(first->base.borderColor, 0xFFFFFFFFu);
    assert_string_equal(first->base.slaveName, "");
    assert_string_equal(first->base.gotoBasePath, "\\path\\");
    assert_string_equal(first->base.gotoFileName, "next.slb");
    assert_int_equal(first->base.scriptScope, 7);
    assert_string_equal(last->base.slaveName, "Title");
    assert_int_equal(g_script_loads, 2);
    assert_string_equal(g_loaded[0], "\t\t\tDATA Title\r\n");
    assert_string_equal(g_loaded[1], "\t\t\tDATA Back\r\n");
}

static void test_slb_objlist_long_fields_are_cut(void **state)
{
    static char text[4096];
    char longName[90];
    struct sobj_instance *object;

    (void)state;
    memset(longName, 'N', 70);
    longName[70] = 0;
    strcpy(text, "\tOBJLIST 1\r\n");
    append_object(text, longName, "TEST 0", longName, longName);
    parse_objlist(text, 0);

    assert_int_equal(g_instance_count, 1);
    object = instance_at(0);
    assert_int_equal(strlen(object->base.name), sizeof(object->base.name) - 1);
    assert_int_equal(strlen(object->base.slaveName), sizeof(object->base.slaveName) - 1);
    assert_int_equal(strlen(object->base.gotoFileName), sizeof(object->base.gotoFileName) - 1);
    assert_ptr_equal(object->base.vtable, &g_type);
    assert_string_equal(object->base.gotoBasePath, "\\path\\");
}

static void test_slb_objlist_type_index_out_of_range_is_found_by_name(void **state)
{
    static char text[4096];

    (void)state;
    strcpy(text, "\tOBJLIST 3\r\n");
    append_object(text, "A", "TEST 99", "", "");
    append_object(text, "B", "TEST -5", "", "");
    append_object(text, "C", "TEST", "", "");
    parse_objlist(text, 0);

    assert_int_equal(g_instance_count, 3);
    assert_int_equal(instance_at(0)->base.typeIndex, 0);
    assert_int_equal(instance_at(1)->base.typeIndex, 0);
    assert_int_equal(instance_at(2)->base.typeIndex, 0);
}

static void test_slb_objlist_unknown_type_stops_the_list(void **state)
{
    static char text[4096];

    (void)state;
    strcpy(text, "\tOBJLIST 2\r\n");
    append_object(text, "A", "WHAT 7", "", "");
    append_object(text, "B", "TEST 0", "", "");
    assert_null(parse_objlist(text, 0));
    assert_int_equal(g_instance_count, 0);
}

static void test_slb_objlist_count_past_end_stops_at_end_of_file(void **state)
{
    static char text[4096];

    (void)state;
    strcpy(text, "\tOBJLIST 2000000000\r\n");
    append_object(text, "A", "TEST 0", "", "");
    parse_objlist(text, 0);
    assert_int_equal(g_instance_count, 1);
}

static void test_slb_objlist_truncated_record_ends_the_list(void **state)
{
    static char text[4096];

    (void)state;
    strcpy(text, "\tOBJLIST 2\r\n");
    append_object(text, "A", "TEST 0", "", "");
    strcat(text, "\t\tOBJECT B\r\n\t\t\tTEST 0\r\n\t\t\t5 6");
    parse_objlist(text, 0);
    assert_int_equal(g_instance_count, 2);
    assert_int_equal(instance_at(1)->base.rect.x, 5);
}

static void test_slb_objlist_negative_or_missing_count_reads_nothing(void **state)
{
    (void)state;
    assert_null(parse_objlist("\tOBJLIST -3\r\n", 0));
    assert_null(parse_objlist("\tOBJLIST\r\n", 0));
    assert_null(parse_objlist("", 0));
    assert_int_equal(g_instance_count, 0);
}

static void test_slb_objlist_very_long_lines_do_not_overrun(void **state)
{
    static char text[8192];
    char line[2000];

    (void)state;
    memset(line, 'L', sizeof(line) - 1);
    line[sizeof(line) - 1] = 0;
    strcpy(text, "\tOBJLIST 1\r\n");
    append_object(text, line, "TEST 0", line, line);
    parse_objlist(text, 0);
    assert_int_equal(g_instance_count, 1);
    assert_int_equal(strlen(instance_at(0)->base.name), sizeof(instance_at(0)->base.name) - 1);
    assert_int_equal(instance_at(0)->base.rect.y, 2);
}

/* ------------------------------------------------------------------ */
/*  swe_ParseSLBFile_506B4F                                            */
/* ------------------------------------------------------------------ */

/* A view with one object, three view scripts and the given underlay and overlay lines. */
static void add_view(const char *name, const char *underlay, const char *overlay)
{
    static char text[4096];

    sprintf(text, "SWEETVIEW\t1\t0\r\n%s\r\n\tOBJLIST 1\r\n", underlay);
    append_object(text, name, "TEST 0", "", "");
    strcat(text, "\tCODE 0\r\n\tCODE 0\r\n\tCODE 0\r\n");
    strcat(text, overlay);
    strcat(text, "\r\n");
    add_text(name, text);
}

static void test_slb_view_reference_with_one_token_is_not_followed(void **state)
{
    (void)state;
    add_view("main.slb", "under.slb", "over.slb");
    add_view("under.slb", "", "");
    add_view("over.slb", "", "");
    assert_int_equal(swe_ParseSLBFile_506B4F("", "main.slb", 1, 1), 0);
    assert_int_equal(g_opens, 1);
    assert_int_equal(g_instance_count, 1);
    assert_int_equal(g_script_loads, 4);
    assert_int_equal(swe_LayerCount_6AE6B4, 1);
}

static void test_slb_view_references_are_followed(void **state)
{
    (void)state;
    add_view("main.slb", "u under.slb", "o over.slb");
    add_view("uunder.slb", "", "");
    add_view("oover.slb", "", "");
    assert_int_equal(swe_ParseSLBFile_506B4F("", "main.slb", 1, 1), 0);
    assert_int_equal(g_instance_count, 3);
    assert_string_equal(instance_at(0)->base.name, "uunder.slb");
    assert_string_equal(instance_at(1)->base.name, "main.slb");
    assert_string_equal(instance_at(2)->base.name, "oover.slb");
    assert_int_equal(swe_LayerCount_6AE6B4, 3);
}

static void test_slb_view_that_refers_to_itself_stops(void **state)
{
    (void)state;
    add_view("vself.slb", "v self.slb", "");
    assert_int_equal(swe_ParseSLBFile_506B4F("v", "self.slb", 1, 1), 0);
    assert_int_equal(g_opens, SWE_MAX_VIEW_NESTING);
    assert_int_equal(g_instance_count, SWE_MAX_VIEW_NESTING);
}

static void test_slb_view_long_reference_tokens_are_cut(void **state)
{
    char line[400];

    (void)state;
    memset(line, 'B', 250);
    line[250] = ' ';
    memset(line + 251, 'F', 100);
    line[351] = 0;
    add_view("main.slb", line, "");
    assert_int_equal(swe_ParseSLBFile_506B4F("", "main.slb", 1, 1), 0);
    assert_int_equal(g_instance_count, 1);
}

static void test_slb_view_missing_file_fails(void **state)
{
    (void)state;
    assert_int_equal(swe_ParseSLBFile_506B4F("", "none.slb", 1, 1), -1);
}

static void test_slb_view_truncated_file_does_not_crash(void **state)
{
    (void)state;
    add_text("cut.slb", "SWEETVIEW\t1\t0\r\n\r\n\tOBJLIST 4\r\n\t\tOBJECT A\r\n");
    assert_int_equal(swe_ParseSLBFile_506B4F("", "cut.slb", 1, 1), 0);
    assert_int_equal(g_instance_count, 0);
}

/* ------------------------------------------------------------------ */
/*  str_TrimStringTo                                                   */
/* ------------------------------------------------------------------ */

static void test_slb_trim_to_matches_trim_string_when_it_fits(void **state)
{
    char expected[32];
    char actual[32];

    (void)state;
    str_TrimString_505220(expected, " \tname.slb\r\n");
    str_TrimStringTo(actual, sizeof(actual), " \tname.slb\r\n");
    assert_string_equal(actual, expected);
    assert_string_equal(actual, "name.slb");
}

static void test_slb_trim_to_cuts_to_the_buffer(void **state)
{
    char actual[8];

    (void)state;
    memset(actual, 'x', sizeof(actual));
    str_TrimStringTo(actual, sizeof(actual), "\t0123456789\n");
    assert_string_equal(actual, "0123456");
    str_TrimStringTo(actual, 1, "abc");
    assert_string_equal(actual, "");
    str_TrimStringTo(actual, sizeof(actual), "\r\n");
    assert_string_equal(actual, "");
}

/* ------------------------------------------------------------------ */
/*  Type data of TEXT, GRAPHIC and ANIM objects                        */
/* ------------------------------------------------------------------ */

static void test_slb_text_data_is_read_up_to_tend(void **state)
{
    static struct stxt_instance text;
    void *file;

    (void)state;
    memset(&text, 0, sizeof(text));
    add_text("t", "\t\t\tTEXT\r\n"
                  "1 0 0 2 3 4 5\r\n"
                  "0 0 0 0 7\r\n"
                  "\\path\\\r\n"
                  "names.db\r\n"
                  "3 4\r\n"
                  "\t\t\t   TSTART\r\n"
                  "/0004AUDIO/audio settings\r\n"
                  "\t\t\t   TEND\r\n"
                  "\t\tOBJECT Next\r\n");
    file = open_file("t");
    assert_int_equal(stxt_Load_4FC91D(file, &text), 0);
    assert_int_equal(text.fontId, 7);
    assert_int_equal(text.alphaStart, 255);
    assert_string_equal(text.textPath, "\\path\\");
    assert_string_equal(text.textFile, "names.db");
    assert_int_equal(text.dbLine, 3);
    assert_string_equal(text.textBuffer1, "/0004AUDIO/audio settings\r\n");
    free(text.textBuffer1);
    insane_File_708644->Close_51D378(file);
}

static void test_slb_text_without_tend_reads_to_the_end(void **state)
{
    static struct stxt_instance text;
    char longName[100];
    static char data[1024];
    void *file;

    (void)state;
    memset(&text, 0, sizeof(text));
    memset(longName, 'F', 90);
    longName[90] = 0;
    sprintf(data, "TEXT\r\n0\r\n0\r\n\r\n%s\r\n0 0\r\nTSTART\r\nline 1\r\nline 2", longName);
    add_text("t", data);
    file = open_file("t");
    assert_int_equal(stxt_Load_4FC91D(file, &text), 0);
    assert_int_equal(strlen(text.textFile), sizeof(text.textFile) - 1);
    assert_string_equal(text.textBuffer1, "line 1\r\nline 2");
    free(text.textBuffer1);
    insane_File_708644->Close_51D378(file);
}

static void test_slb_graphic_long_image_name_is_cut(void **state)
{
    static struct sgfx_instance graphic;
    static char data[1024];
    char longName[100];
    void *file;

    (void)state;
    memset(&graphic, 0, sizeof(graphic));
    memset(longName, 'G', 90);
    longName[90] = 0;
    sprintf(data,
            "GRAPHIC\r\n0 0 504 375\r\n0 0 255 255\r\n0 0\r\n7 1\r\n0 0 0 0\r\n\r\n\r\n"
            "\\images\\\r\n%s\r\n",
            longName);
    add_text("g", data);
    file = open_file("g");
    assert_int_equal(sgfx_Load_4FF501(file, &graphic), 0);
    assert_int_equal(graphic.cropWidth, 504);
    assert_int_equal(graphic.transparentColor, 7);
    assert_string_equal(graphic.altImagePath, "\\images\\");
    assert_int_equal(strlen(graphic.imagePath), sizeof(graphic.imagePath) - 1);
    insane_File_708644->Close_51D378(file);
}

static void test_slb_anim_long_file_name_is_cut(void **state)
{
    static struct sanim_instance anim;
    static char data[1024];
    char longName[100];
    void *file;

    (void)state;
    memset(&anim, 0, sizeof(anim));
    memset(longName, 'A', 90);
    longName[90] = 0;
    sprintf(data, "ANIM\r\n1 0 0\r\n705600 705600 0 0 1\r\n\r\n\\anims\\\r\n%s\r\n", longName);
    add_text("a", data);
    file = open_file("a");
    assert_int_equal(sanim_Load_4F2E21(file, &anim), 0);
    assert_int_equal(anim.maxFrameSize, 705600);
    assert_string_equal(anim.animBasePath, "\\anims\\");
    assert_int_equal(strlen(anim.animFileName), sizeof(anim.animFileName) - 1);
    assert_string_equal(anim.backupFileName, anim.animFileName);
    insane_File_708644->Close_51D378(file);
}

int main(void)
{
    const struct CMUnitTest slb_tests[] = {
        cmocka_unit_test_setup_teardown(test_slb_read_line_short_line_keeps_line_feed, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_read_line_long_line_is_cut_and_rest_dropped, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_read_line_line_feed_in_last_position_is_dropped, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_read_line_long_last_line_without_line_feed, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_read_line_size_one_reads_empty_lines, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_read_line_empty_file_returns_zero, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_valid_objects_are_read, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_long_fields_are_cut, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_type_index_out_of_range_is_found_by_name, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_unknown_type_stops_the_list, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_count_past_end_stops_at_end_of_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_truncated_record_ends_the_list, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_negative_or_missing_count_reads_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_objlist_very_long_lines_do_not_overrun, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_view_reference_with_one_token_is_not_followed, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_view_references_are_followed, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_view_that_refers_to_itself_stops, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_view_long_reference_tokens_are_cut, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_view_missing_file_fails, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_view_truncated_file_does_not_crash, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_trim_to_matches_trim_string_when_it_fits, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_trim_to_cuts_to_the_buffer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_text_data_is_read_up_to_tend, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_text_without_tend_reads_to_the_end, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_graphic_long_image_name_is_cut, setup, teardown),
        cmocka_unit_test_setup_teardown(test_slb_anim_long_file_name_is_cut, setup, teardown),
    };

    return cmocka_run_group_tests(slb_tests, NULL, NULL);
}
