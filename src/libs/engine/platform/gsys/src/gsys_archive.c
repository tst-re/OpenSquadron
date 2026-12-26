/**
 * @file gsys_archive.c
 * @brief Reader of the DAT/HDR archive: package dictionary, package directories, path lookup and reads.
 *
 * The format is described in docs/formats/dat-hdr.md.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "gsys/file.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "internal/gsys_archive_internal.h"
#include "internal/gsys_resource_internal.h"

/* ------------------------------------------------------------------ */
/*  Package header.                                                   */
/* ------------------------------------------------------------------ */

/** Header at the start of a package in the data file. */
struct gsys_resource_file_header
{
    int data_start;     /**< Offset of the directory, relative to the package. */
    int directory_size; /**< Size of the directory in bytes. Bit 31 is unknown and masked off. */
};

_Static_assert(sizeof(struct gsys_resource_file_header) == 8, "gsys_resource_file_header must be 8 bytes.");

/** The bits of directory_size that hold the size. */
#define GSYS_ARCHIVE_DIRECTORY_SIZE_MASK 0x7FFFFFFF

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/** Dictionary in use. */
static struct gsys_resource_dictionary *gsys_ResourceDictionary_6DF138;

/** Number of entries of the dictionary in use. */
static int gsys_ResourceDictionaryCount_6DF2B0;

/** Dictionary read by the last start. */
static struct gsys_resource_dictionary *gsys_MainResourceDictionary_6DF2B4;

/** Size in bytes of the dictionary read by the last start. */
static int gsys_ResourceDirectorySize_6DF3F8;

/** The open data file. */
static struct gsys_data_header *gsys_MainDataFileHeader_6DF15C;

/** The package slots. */
static struct gsys_resource gsys_resources_6DF2B8[GSYS_RESOURCE_PACKAGE_COUNT];

/* ------------------------------------------------------------------ */
/*  Start.                                                            */
/* ------------------------------------------------------------------ */

bool gsys_ArchiveOpen(char *directoryFile, char *resourceFile)
{
    struct gsys_data_header *dirFile;

    dirFile = gsys_OpenFile_589280(directoryFile, "rb");

    if (dirFile == NULL)
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): Could not open resource directory `%s'!\n", directoryFile);
        return false;
    }

    gsys_ResourceDirectorySize_6DF3F8 = (int)gsys_GetFileSize_589980(dirFile);
    gsys_MainResourceDictionary_6DF2B4 =
        gsys_Malloc_5846F0((unsigned int)gsys_ResourceDirectorySize_6DF3F8, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT1);

    if (gsys_MainResourceDictionary_6DF2B4 == NULL)
    {
        gsys_CloseFile_589680(dirFile);
        gsys_log_588F60("gsys_SetupPCResourceManager(): No memory to load resource directory!\n");
        return false;
    }

    if ((int)gsys_ReadFile_589840(gsys_MainResourceDictionary_6DF2B4, 1, gsys_ResourceDirectorySize_6DF3F8, dirFile) !=
        gsys_ResourceDirectorySize_6DF3F8)
    {
        gsys_free_584960(gsys_MainResourceDictionary_6DF2B4);
        gsys_CloseFile_589680(dirFile);
        gsys_log_588F60("gsys_SetupPCResourceManager(): Error loading resource directory `%s'!\n", directoryFile);
        return false;
    }

    gsys_CloseFile_589680(dirFile);
    gsys_MainDataFileHeader_6DF15C = gsys_OpenFile_589280(resourceFile, "rb");

    if (gsys_MainDataFileHeader_6DF15C == NULL)
    {
        gsys_free_584960(gsys_MainResourceDictionary_6DF2B4);
        gsys_log_588F60("gsys_SetupPCResourceManager(): Could not find resource file `%s'!\n", resourceFile);
        return false;
    }

    return true;
}

void gsys_ArchiveReset(void)
{
    for (int slotIndex = 0; slotIndex < GSYS_RESOURCE_PACKAGE_COUNT; ++slotIndex)
    {
        gsys_resources_6DF2B8[slotIndex].used = 0;
    }

    gsys_ResourceDictionary_6DF138 = gsys_MainResourceDictionary_6DF2B4;
    gsys_ResourceDictionaryCount_6DF2B0 =
        gsys_ResourceDirectorySize_6DF3F8 / (int)sizeof(struct gsys_resource_dictionary);
}

int gsys_GetResourceDictionaryCount_6DF2B0(void)
{
    return gsys_ResourceDictionaryCount_6DF2B0;
}

/* ------------------------------------------------------------------ */
/*  Packages.                                                         */
/* ------------------------------------------------------------------ */

int gsys_ArchiveRegister(const char *resource_name)
{
    int dictIndex;
    int slotIndex;
    int baseOffset;
    unsigned int directoryBytes;
    struct gsys_resource *slot;
    struct gsys_resource_entry *directory;
    struct gsys_resource_file_header fileHeader;

    for (dictIndex = 0; dictIndex < gsys_ResourceDictionaryCount_6DF2B0; ++dictIndex)
    {
        if (strcmp(gsys_ResourceDictionary_6DF138[dictIndex].name, resource_name) == 0)
        {
            break;
        }
    }

    if (dictIndex == gsys_ResourceDictionaryCount_6DF2B0)
    {
        gsys_log_588F60("gsys_RegisterResource(): \"%s\" does not exist!\n", resource_name);
        return -1;
    }

    for (slotIndex = 0; slotIndex < GSYS_RESOURCE_PACKAGE_COUNT; ++slotIndex)
    {
        if (!gsys_resources_6DF2B8[slotIndex].used)
        {
            break;
        }
    }

    if (slotIndex == GSYS_RESOURCE_PACKAGE_COUNT)
    {
        gsys_log_588F60("gsys_RegisterResource(): No more free resource handles!\n");
        return -1;
    }

    baseOffset = gsys_ResourceDictionary_6DF138[dictIndex].data_offset;
    slot = &gsys_resources_6DF2B8[slotIndex];

    if (!gsys_SeekFile_589740(gsys_MainDataFileHeader_6DF15C, baseOffset, GSYS_SEEK_BEGIN))
    {
        gsys_log_588F60("gsys_RegisterResource(): Error locating the resource header!\n");
        return -1;
    }

    if (gsys_ReadFile_589840(&fileHeader, 1, sizeof(fileHeader), gsys_MainDataFileHeader_6DF15C) != sizeof(fileHeader))
    {
        gsys_log_588F60("gsys_RegisterResource(): Error reading the resource header!\n");
        return -1;
    }

    directoryBytes = (unsigned int)fileHeader.directory_size & GSYS_ARCHIVE_DIRECTORY_SIZE_MASK;
    directory = gsys_Malloc_5846F0(directoryBytes, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT1);
    slot->directory = directory;

    if (directory == NULL)
    {
        gsys_log_588F60("gsys_RegisterResource(): No free memory!\n");
        return -1;
    }

    slot->used = 1;
    slot->base_offset = baseOffset;
    slot->name[0] = '\0';
    slot->path_prefix[0] = '\0';
    slot->entry_count = (int)(directoryBytes / sizeof(struct gsys_resource_entry));

    if (!gsys_SeekFile_589740(gsys_MainDataFileHeader_6DF15C, baseOffset + fileHeader.data_start, GSYS_SEEK_BEGIN))
    {
        gsys_log_588F60("gsys_RegisterResource(): Error locating the resource directory!\n");
        return -1;
    }

    if ((unsigned int)gsys_ReadFile_589840(directory, 1, (int)directoryBytes, gsys_MainDataFileHeader_6DF15C) !=
        directoryBytes)
    {
        gsys_log_588F60("gsys_RegisterResource(): Error reading the resource directory!\n");
        return -1;
    }

    return slotIndex;
}

bool gsys_ArchiveIsRegistered(int slotIndex)
{
    return gsys_resources_6DF2B8[slotIndex].used != 0;
}

void gsys_ArchiveUnregister(int slotIndex)
{
    gsys_free_584960(gsys_resources_6DF2B8[slotIndex].directory);
    gsys_resources_6DF2B8[slotIndex].used = 0;
}

/* ------------------------------------------------------------------ */
/*  Lookup.                                                           */
/* ------------------------------------------------------------------ */

/** Copies the path segment between @p start and @p slash. Guard: it is cut to fit; only 16 characters are compared. */
static void gsys_archive_copy_token(char *token, size_t capacity, const char *start, const char *slash)
{
    size_t length = (size_t)(slash - start);

    if (length >= capacity)
    {
        length = capacity - 1;
    }

    memcpy(token, start, length);
    token[length] = '\0';
}

struct gsys_resource_entry *__cdecl gsys_FindResource_587060(unsigned int resourceIndex, const char *path, char silent)
{
    struct gsys_resource_entry *directory;
    int entry_count;
    int skipEntries;
    char fullPath[256];
    char token[20];
    const char *slash;
    const char *rest;
    size_t prefixLength;

    if (resourceIndex >= GSYS_RESOURCE_PACKAGE_COUNT)
    {
        gsys_log_588F60("__gsys_FindResource(): Illegal resource id!\n");
        return NULL;
    }

    if (!gsys_resources_6DF2B8[resourceIndex].used)
    {
        gsys_log_588F60("__gsys_FindResource(): Resource %d not used!\n", resourceIndex);
        return NULL;
    }

    /* "<prefix>/<path>/". Guard: a path that does not fit the buffer is cut off. */
    strncpy(fullPath, gsys_resources_6DF2B8[resourceIndex].path_prefix, sizeof(fullPath) - 1);
    fullPath[sizeof(fullPath) - 1] = '\0';
    prefixLength = strlen(fullPath);

    if (prefixLength > 0 && fullPath[prefixLength - 1] != '/')
    {
        strncat(fullPath, "/", sizeof(fullPath) - prefixLength - 1);
    }

    strncat(fullPath, path, sizeof(fullPath) - strlen(fullPath) - 1);
    strncat(fullPath, "/", sizeof(fullPath) - strlen(fullPath) - 1);

    if (fullPath[0] == '/')
    {
        gsys_log_588F60("__gsys_FindResource(): Resource name may not begin with a slash!\n");
        return NULL;
    }

    directory = gsys_resources_6DF2B8[resourceIndex].directory;
    entry_count = gsys_resources_6DF2B8[resourceIndex].entry_count;
    slash = strchr(fullPath, '/');
    gsys_archive_copy_token(token, sizeof(token), fullPath, slash);
    rest = slash + 1;

    while (entry_count > 0)
    {
        bool nameMatch = strncmp(token, directory->name, sizeof(directory->name)) == 0;

        if (nameMatch && !gsys_ArchiveIsDirectory(directory))
        {
            return directory;
        }

        if (nameMatch)
        {
            /* The path may name this directory itself. The lookup then fails instead of returning it. */
            slash = strchr(rest, '/');

            if (slash == NULL)
            {
                break;
            }

            gsys_archive_copy_token(token, sizeof(token), rest, slash);
            rest = slash + 1;
            entry_count = directory->subtree_bytes / GSYS_RESOURCE_ENTRY_SIZE;
            skipEntries = 1;
        }
        else if (gsys_ArchiveIsDirectory(directory))
        {
            skipEntries = directory->subtree_bytes / GSYS_RESOURCE_ENTRY_SIZE;
        }
        else
        {
            skipEntries = 1;
        }

        directory += skipEntries;
        entry_count -= skipEntries;
    }

    if (!silent)
    {
        gsys_log_588F60("__gsys_FindResource(): Resource \"%s\" not found!\n", fullPath);
    }

    return NULL;
}

struct gsys_resource_entry *__cdecl gsys_FindResource_586FF0(int *resourceIndex, const char *path, char silent)
{
    struct gsys_resource_entry *resource;

    if (*resourceIndex != -1)
    {
        return gsys_FindResource_587060((unsigned int)*resourceIndex, path, silent);
    }

    for (int slotIndex = 0; slotIndex < GSYS_RESOURCE_PACKAGE_COUNT; ++slotIndex)
    {
        if (!gsys_resources_6DF2B8[slotIndex].used)
        {
            continue;
        }

        resource = gsys_FindResource_587060((unsigned int)slotIndex, path, silent);

        if (resource != NULL)
        {
            *resourceIndex = slotIndex;
            return resource;
        }
    }

    return NULL;
}

/* ------------------------------------------------------------------ */
/*  Files.                                                            */
/* ------------------------------------------------------------------ */

bool gsys_ArchiveIsDirectory(const struct gsys_resource_entry *entry)
{
    return (entry->flags & GSYS_ENTRY_FLAG_DIRECTORY) != 0;
}

bool gsys_ArchiveWantsCache(const struct gsys_resource_entry *entry)
{
    return (entry->flags & GSYS_ENTRY_FLAG_ALWAYS_CACHE) != 0;
}

int gsys_ArchiveGetSize(const struct gsys_resource_entry *entry)
{
    return (entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) != 0 ? entry->uncompressed_size : entry->data_size;
}

int gsys_ArchiveGetPackedSize(const struct gsys_resource_entry *entry)
{
    return (entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) != 0 ? -1 : entry->uncompressed_size;
}

enum gsys_archive_result gsys_ArchiveRead(int slotIndex, const struct gsys_resource_entry *entry, int offset, int size,
                                          void *buffer)
{
    int position = gsys_resources_6DF2B8[slotIndex].base_offset + entry->data_offset + offset;

    if (!gsys_SeekFile_589740(gsys_MainDataFileHeader_6DF15C, position, GSYS_SEEK_BEGIN))
    {
        return GSYS_ARCHIVE_SEEK_FAILED;
    }

    if ((int)gsys_ReadFile_589840(buffer, 1, size, gsys_MainDataFileHeader_6DF15C) != size)
    {
        return GSYS_ARCHIVE_READ_FAILED;
    }

    return GSYS_ARCHIVE_OK;
}
