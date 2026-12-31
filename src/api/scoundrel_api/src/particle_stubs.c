/**
 * @file particle_stubs.c
 * @brief Bridge-local definitions of the engine symbols that the particle and
 *        message modules call but that scoundrel_api does not link (the gameplay side). The gsys heap and assert
 *        functions are not stubbed: the real gsys library is linked (see scoundrel_internal.h for the lazily
 *        initialised heap).
 *
 * Replaced here:
 *  - halHelper_LoadMaterialList_46C416: counts the texture chunks of a
 *    material-list resource with the same walk as the HAL helper and numbers
 *    them like the HAL numbers materials (one running index across every
 *    list loaded: part_spr gets 0..18, explo2_IMGS the next 20), so a
 *    sprite's material index identifies the chunk; no HAL materials are
 *    created.
 *  - data_LoadRawDataOfSize: reads the file from the bridge's data
 *    directory.
 *  - view_IsVisibleInFrustum_569100: every emitter is visible.
 *  - hal_ClearCacheRef_56E960: no HAL cache exists; does nothing.
 *  - object_GetAnchorTransformEx_47213F (message.c follower anchors): no
 *    object models exist; reports no anchor.
 *  - world_CraftSlots_704D40: zeroed (read only by particle_SpawnTestEmitter).
 */

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <signal.h>
#include <string.h>

#include "scoundrel_api.h"
#include "particle_bridge_internal.h"

#include "internal/particle_internal.h"

/* ------------------------------------------------------------------ */
/*  gsys                                                               */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  Fatal engine asserts                                               */
/* ------------------------------------------------------------------ */

/**
 * The real gsys_ReportFatalAssert logs the failure (log sink + ASSERT_FAIL.LOG) and calls abort(). abort() raises
 * SIGABRT, so an export that runs engine code arms the trap (pb_ArmHook) and this handler unwinds to it, the export
 * then returns PB_ERR_FATAL instead of killing the host process. Outside an armed export the handler restores the
 * default action and aborts as usual.
 */
/** @brief Strip trailing white space and the line end of @p text. */
static void pb_Trim(char *text)
{
    size_t len = strlen(text);

    while (len > 0 && (text[len - 1] == '\n' || text[len - 1] == '\r' || text[len - 1] == ' '))
        text[--len] = '\0';
}

/** Time at which the current export armed the trap; a report older than this is not about the current fault. */
static FILETIME pb_ArmTime;

/**
 * @brief True when ASSERT_FAIL.LOG was written after the current export armed the trap.
 *
 * The real gsys_ReportFatalAssert reports only the first assert of a process (it keeps a static "already reporting" flag),
 * so for a second and later fault the file is stale or missing and must not be quoted as the cause.
 */
static int pb_ReportIsFresh(void)
{
    WIN32_FILE_ATTRIBUTE_DATA info;

    if (!GetFileAttributesExA("ASSERT_FAIL.LOG", GetFileExInfoStandard, &info))
        return 0;
    return CompareFileTime(&info.ftLastWriteTime, &pb_ArmTime) >= 0;
}

/** @brief Turn the report gsys_ReportFatalAssert wrote to ASSERT_FAIL.LOG into the bridge's last error. */
static void pb_RecordAssertFromLog(void)
{
    char header[160], expr[200], where[200];
    FILE *f = pb_ReportIsFresh() ? fopen("ASSERT_FAIL.LOG", "r") : NULL;

    if (f != NULL && fgets(header, sizeof(header), f) && fgets(expr, sizeof(expr), f) && fgets(where, sizeof(where), f))
    {
        const char *e = expr;
        const char *w = where;

        pb_Trim(expr);
        pb_Trim(where);
        while (*e == ' ')
            ++e;
        while (*w == ' ')
            ++w;
        pb_SetError("engine assert: %s (%s)", e, w);
    }
    else
    {
        pb_SetError("engine assert (no new report: gsys writes ASSERT_FAIL.LOG for the first assert of a process only)");
    }
    if (f != NULL)
        fclose(f);
}

static void pb_AbortHandler(int sig)
{
    (void)sig;
    if (pb_Trap.armed)
    {
        pb_Trap.armed = 0;
        pb_RecordAssertFromLog();
        signal(SIGABRT, pb_AbortHandler); /* re-arm: the CRT resets the handler to SIG_DFL on delivery */
        longjmp(pb_Trap.jmp, 1);
    }
    signal(SIGABRT, SIG_DFL);
    abort();
}

void pb_ArmHook(void)
{
    static int installed;

    GetSystemTimeAsFileTime(&pb_ArmTime);

    if (!installed)
    {
        installed = 1;
        /* No abort message box / Windows Error Reporting while a handler can unwind the export. */
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        signal(SIGABRT, pb_AbortHandler);
    }
}

/* ------------------------------------------------------------------ */
/*  Resource loading                                                   */
/* ------------------------------------------------------------------ */

/** @brief Try to read one candidate path into a padded gsys block. */
static void *pb_ReadFile(const char *path, size_t padding, size_t *outSize)
{
    FILE *f;
    long len;
    void *buf;

    f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0)
    {
        fclose(f);
        return NULL;
    }
    buf = gsys_Malloc_5846F0((unsigned int)((size_t)len + padding), 0);
    if (buf && len > 0 && fread(buf, 1, (size_t)len, f) != (size_t)len)
    {
        gsys_free_584960(buf);
        buf = NULL;
    }
    fclose(f);
    if (buf)
        *outSize = (size_t)len;
    return buf;
}

void *pb_ReadResource(const char *resourceName, size_t padding, size_t *outSize)
{
    char dotted[128];
    char path[PB_PATH_MAX + 160];
    char *underscore;
    void *buf;

    *outSize = 0;
    if (!resourceName || strlen(resourceName) >= sizeof(dotted))
    {
        pb_SetError("bad resource name");
        return NULL;
    }
    strcpy(dotted, resourceName);
    underscore = strrchr(dotted, '_');
    if (underscore)
        *underscore = '.';

    snprintf(path, sizeof(path), "%s\\%s", pb_DataDir, dotted);
    buf = pb_ReadFile(path, padding, outSize);
    if (!buf && underscore)
    {
        snprintf(path, sizeof(path), "%s\\%s", pb_DataDir, resourceName);
        buf = pb_ReadFile(path, padding, outSize);
    }
    if (!buf)
        pb_SetError("cannot read resource '%s' from '%s'", resourceName, pb_DataDir);
    return buf;
}

unsigned int pb_NextMaterialHandle;

/**
 * @brief The HAL helper's chunk walk over a loaded resource:
 *        walk += (chunkSize + 7) & ~3 while walk < size - 16.
 *
 * A chunk-size field that would be read past the end of the buffer stops the
 * walk (the engine would read past its allocation).
 */
static int pb_WalkMaterialChunks(const uint8_t *data, size_t size)
{
    unsigned int payloadSize = (unsigned int)size;
    unsigned int walkOffset = 0;
    int count = 0;

    /* A file shorter than one chunk header would underflow the unsigned bound. */
    while (payloadSize >= 16 && walkOffset < payloadSize - 16)
    {
        walkOffset += (*(const uint32_t *)(data + walkOffset) + 7) & 0xFFFFFFFCu;
        ++count;
    }
    return count;
}

int pb_CountMaterialChunks(const char *resourceName)
{
    char savedError[512];
    size_t size;
    uint8_t *data;
    int count;

    /* pb_ReadResource records an error for a missing file; a missing optional
     * resource is not a failure of the caller, so keep the previous text. */
    snprintf(savedError, sizeof(savedError), "%s", scoundrel_particle_LastError());
    data = (uint8_t *)pb_ReadResource(resourceName, 0, &size);
    if (!data)
    {
        pb_SetError("%s", savedError);
        return -1;
    }
    count = pb_WalkMaterialChunks(data, size);
    gsys_free_584960(data);
    return count;
}

/**
 * @brief Count the texture chunks of a material-list resource and return the
 *        material list, numbering the materials like the HAL does.
 *
 * Uses the HAL helper's chunk walk. Material i of the list gets handle
 * pb_NextMaterialHandle + i (grouped entries repeat their group leader's
 * handle), and pb_NextMaterialHandle advances by the chunk count. As in the
 * original, a caller-supplied @p outMaterials receives exactly count entries
 * and no terminator; an allocated list holds count + 1 entries ending in
 * 0xFFFF.
 *
 * @param resourceName       Resource to read ("part_spr", "explo2_IMGS").
 * @param materialNamePrefix Unused (no HAL materials are created).
 * @param outMaterials       Caller buffer, or NULL to allocate.
 * @param texFlagsOR         Unused.
 * @param groupSize          Frames per material group (0 = none); grouped
 *                           entries repeat the group's first handle.
 * @param neededCount        Unused: the caller gets the count of the file.
 * @param maxCount           Unused: the caller checks the count before.
 * @return Material list; on a read failure an engine assert fires.
 */
uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName, const char *materialNamePrefix,
                                                    uint16_t *outMaterials, int16_t texFlagsOR, int groupSize,
                                                    int neededCount, int maxCount)
{
    size_t size;
    uint8_t *data;
    uint16_t *materials;
    unsigned int base;
    int count;
    int i;

    (void)materialNamePrefix;
    (void)texFlagsOR;
    (void)neededCount;
    (void)maxCount;

    data = (uint8_t *)pb_ReadResource(resourceName, 0, &size);
    if (!data)
    {
        gsys_ReportFatalAssert("halHelper_LoadMaterialList: data != NULL", resourceName, 0); /* noreturn: aborts (the trap unwinds) */
    }
    count = pb_WalkMaterialChunks(data, size);
    gsys_free_584960(data);

    materials = outMaterials ? outMaterials
                             : (uint16_t *)gsys_Malloc_5846F0((unsigned int)(2 * count + 2), 0);
    if (!materials)
    {
        gsys_ReportFatalAssert("halHelper_LoadMaterialList: Materials != NULL", resourceName, 0); /* noreturn: aborts (the trap unwinds) */
    }
    base = pb_NextMaterialHandle;
    for (i = 0; i < count; ++i)
        materials[i] = (uint16_t)(base + (unsigned int)((groupSize && i % groupSize) ? i - i % groupSize : i));
    if (!outMaterials)
        materials[count] = 0xFFFF;
    pb_NextMaterialHandle = base + (unsigned int)count;
    return materials;
}

/**
 * @brief Read a raw resource from the bridge's data directory.
 *
 * Allocates 16 zeroed bytes past the file contents: the particle colour
 * cursor is not clamped and can land exactly one entry past the last colour
 * frame.
 *
 * @param resourceName Resource name ("part_pal").
 * @param neededSize Unused: the size is not checked here.
 * @return File contents, or NULL (error recorded).
 */
void *data_LoadRawDataOfSize(const char *resourceName, int neededSize)
{
    size_t size;

    (void)neededSize;
    return pb_ReadResource(resourceName, 16, &size);
}

/* ------------------------------------------------------------------ */
/*  View / HAL / object / world                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Frustum test: the preview has no camera frustum, everything is visible.
 * @return true.
 */
bool __fastcall view_IsVisibleInFrustum_569100(struct hal_scene_view *camera,
                                               math_matrix4x3 *viewMatrix,
                                               math_vec3 *point,
                                               float radius,
                                               float *outDepth)
{
    (void)camera;
    (void)viewMatrix;
    (void)point;
    (void)radius;
    if (outDepth)
        *outDepth = 0.0f;
    return true;
}

/**
 * @brief HAL object cache reset: the preview builds no HAL command cache.
 * @return 0.
 */
char __fastcall hal_ClearCacheRef_56E960(struct hal_object *self)
{
    (void)self;
    return 0;
}

/**
 * @brief Object anchor lookup used by message follower objects: no models
 *        are loaded in the preview.
 * @return 0 (anchor not found).
 */
int __cdecl object_GetAnchorTransformEx_47213F(struct object_instance_hdr *instance,
                                               const char *name,
                                               int itemIdx,
                                               int *anchorIdxRef,
                                               math_vec3 *dst,
                                               math_matrix4x3 *outMatrix,
                                               int useCallerMatrix)
{
    (void)instance;
    (void)name;
    (void)itemIdx;
    (void)anchorIdxRef;
    (void)dst;
    (void)outMatrix;
    (void)useCallerMatrix;
    return 0;
}

/** Player craft slots; zeroed (no craft exists in the preview). */
struct particle_craft_slot_view world_CraftSlots_704D40[1];
