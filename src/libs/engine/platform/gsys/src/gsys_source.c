/**
 * @file gsys_source.c
 * @brief List of the sources of files, in the order of their priority. None of this is in the original.
 *
 * The locks and the life of the files are up to the resource manager (gsys_resource.c).
 */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "gsys/log.h"
#include "gsys/resource.h"
#include "gsys/source.h"
#include "internal/gsys_archive_internal.h"
#include "internal/gsys_source_internal.h"

/** An installed source. */
struct gsys_source_entry
{
    const struct gsys_source *source;
    int priority;
};

/** The installed sources; the one that is asked first comes first. */
static struct gsys_source_entry gsys_Sources[GSYS_SOURCE_COUNT];
static int gsys_SourcesCount;

/* ------------------------------------------------------------------ */
/*  List.                                                             */
/* ------------------------------------------------------------------ */

/** Position of a source in the list, or the number of sources when it is not there. */
static int gsys_source_index(const struct gsys_source *source)
{
    int index = 0;

    while (index < gsys_SourcesCount && gsys_Sources[index].source != source)
    {
        ++index;
    }

    return index;
}

void gsys_SourceReset(void)
{
    gsys_SourcesCount = 0;
}

bool gsys_SourceInsert(const struct gsys_source *source, int priority)
{
    int index;

    if (source == NULL || source->name == NULL || source->find == NULL || source->read == NULL ||
        source->release == NULL)
    {
        gsys_log_588F60("gsys_AddSource(): The source has no name or lacks a function!\n");
        return false;
    }

    if (gsys_SourceIsInstalled(source))
    {
        gsys_log_588F60("gsys_AddSource(): Source \"%s\" is installed already!\n", source->name);
        return false;
    }

    if (gsys_SourcesCount == GSYS_SOURCE_COUNT)
    {
        gsys_log_588F60("gsys_AddSource(): No room for source \"%s\"!\n", source->name);
        return false;
    }

    /* Behind those with the same priority. */
    for (index = gsys_SourcesCount; index > 0 && gsys_Sources[index - 1].priority < priority; --index)
    {
        gsys_Sources[index] = gsys_Sources[index - 1];
    }

    gsys_Sources[index].source = source;
    gsys_Sources[index].priority = priority;
    ++gsys_SourcesCount;

    return true;
}

bool gsys_SourceIsInstalled(const struct gsys_source *source)
{
    return gsys_source_index(source) < gsys_SourcesCount;
}

void gsys_SourceTakeOff(const struct gsys_source *source)
{
    --gsys_SourcesCount;

    for (int i = gsys_source_index(source); i < gsys_SourcesCount; ++i)
    {
        gsys_Sources[i] = gsys_Sources[i + 1];
    }
}

/* ------------------------------------------------------------------ */
/*  Files.                                                            */
/* ------------------------------------------------------------------ */

/** Asks one source for a file of one package. */
static bool gsys_source_ask(const struct gsys_source *source, int slotIndex, const char *path,
                            struct gsys_source_ref *ref)
{
    memset(&ref->file, 0, sizeof(ref->file));

    if (!source->find(source->context, gsys_ArchivePackageName(slotIndex), path, &ref->file))
    {
        return false;
    }

    ref->source = source;

    /* The size becomes the length the caller allocates. */
    if (ref->file.size < 0)
    {
        gsys_log_588F60("Source \"%s\" gives \"%s\" a negative size!\n", source->name, path);
        gsys_SourceRelease(ref);
        return false;
    }

    return true;
}

bool gsys_SourceFind(int *resourceIndex, const char *path, struct gsys_source_ref *ref)
{
    memset(ref, 0, sizeof(*ref));

    /* The archive refuses such a path, too. Without a source nothing looks at it here. */
    if (gsys_SourcesCount == 0 || path[0] == '\0' || path[0] == '/')
    {
        return false;
    }

    for (int i = 0; i < gsys_SourcesCount; ++i)
    {
        for (int slotIndex = 0; slotIndex < GSYS_RESOURCE_PACKAGE_COUNT; ++slotIndex)
        {
            if ((*resourceIndex == -1 || *resourceIndex == slotIndex) && gsys_ArchiveIsRegistered(slotIndex) &&
                gsys_source_ask(gsys_Sources[i].source, slotIndex, path, ref))
            {
                *resourceIndex = slotIndex;
                return true;
            }
        }
    }

    return false;
}

bool gsys_SourceRead(const struct gsys_source_ref *ref, int offset, int size, void *buffer)
{
    return ref->source->read(ref->source->context, ref->file.file, offset, size, buffer);
}

void gsys_SourceRelease(struct gsys_source_ref *ref)
{
    if (ref->source != NULL)
    {
        ref->source->release(ref->source->context, ref->file.file);
        ref->source = NULL;
    }
}
