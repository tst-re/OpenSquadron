/**
 * @file gsys_archive.c
 * @brief Reader of the DAT/HDR archive: package dictionary, package directories, path lookup and reads.
 *
 * The format is described in docs/formats/dat-hdr.md.
 */

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "gsys/file.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "internal/gsys_archive_internal.h"
#include "internal/gsys_file_internal.h"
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

/** Entries in the largest subtree that subtree_bytes can give. */
#define GSYS_ARCHIVE_MAX_SPAN (UINT16_MAX / GSYS_RESOURCE_ENTRY_SIZE)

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

/** Size of the data file in bytes, at most INT_MAX: all offsets are signed. */
static int gsys_ArchiveDataSize;

/** The package slots. */
static struct gsys_resource gsys_resources_6DF2B8[GSYS_RESOURCE_PACKAGE_COUNT];

/* ------------------------------------------------------------------ */
/*  Start.                                                            */
/* ------------------------------------------------------------------ */

/** Frees the dictionary read by the last start. */
static void gsys_archive_free_main_dictionary(void)
{
    gsys_free_584960(gsys_MainResourceDictionary_6DF2B4);

    /* Guard: the pointer and the size do not outlive the memory. */
    gsys_MainResourceDictionary_6DF2B4 = NULL;
    gsys_ResourceDirectorySize_6DF3F8 = 0;
}

/** Reads the dictionary file. */
static bool gsys_archive_read_dictionary(char *directoryFile, struct gsys_data_header *dirFile)
{
    int directorySize = (int)gsys_GetFileSize_589980(dirFile);

    /* Guard: a file that ends inside an entry is damaged. */
    if (directorySize % (int)sizeof(struct gsys_resource_dictionary) != 0)
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): Resource directory `%s' is damaged!\n", directoryFile);
        return false;
    }

    gsys_MainResourceDictionary_6DF2B4 =
        gsys_Malloc_5846F0((unsigned int)directorySize, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT1);

    if (gsys_MainResourceDictionary_6DF2B4 == NULL)
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): No memory to load resource directory!\n");
        return false;
    }

    if ((int)gsys_ReadFile_589840(gsys_MainResourceDictionary_6DF2B4, 1, directorySize, dirFile) != directorySize)
    {
        gsys_archive_free_main_dictionary();
        gsys_log_588F60("gsys_SetupPCResourceManager(): Error loading resource directory `%s'!\n", directoryFile);
        return false;
    }

    gsys_ResourceDirectorySize_6DF3F8 = directorySize;

    return true;
}

bool gsys_ArchiveOpen(char *directoryFile, char *resourceFile)
{
    struct gsys_data_header *dirFile;
    unsigned int dataSize;
    bool isRead;

    /* Guard: a start that fails leaves no dictionary of an earlier one. */
    gsys_MainResourceDictionary_6DF2B4 = NULL;
    gsys_ResourceDirectorySize_6DF3F8 = 0;
    dirFile = gsys_OpenFile_589280(directoryFile, "rb");

    if (dirFile == NULL)
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): Could not open resource directory `%s'!\n", directoryFile);
        return false;
    }

    isRead = gsys_archive_read_dictionary(directoryFile, dirFile);
    gsys_CloseFile_589680(dirFile);

    if (!isRead)
    {
        return false;
    }

    gsys_MainDataFileHeader_6DF15C = gsys_OpenFile_589280(resourceFile, "rb");

    if (gsys_MainDataFileHeader_6DF15C == NULL)
    {
        gsys_archive_free_main_dictionary();
        gsys_log_588F60("gsys_SetupPCResourceManager(): Could not find resource file `%s'!\n", resourceFile);
        return false;
    }

    dataSize = gsys_GetFileSize_589980(gsys_MainDataFileHeader_6DF15C);
    gsys_ArchiveDataSize = dataSize > INT_MAX ? INT_MAX : (int)dataSize;

    return true;
}

void gsys_ArchiveClose(void)
{
    gsys_CloseFile_589680(gsys_MainDataFileHeader_6DF15C);
    gsys_MainDataFileHeader_6DF15C = NULL;
    gsys_ArchiveDataSize = 0;
    gsys_archive_free_main_dictionary();
    gsys_ResourceDictionary_6DF138 = NULL;
    gsys_ResourceDictionaryCount_6DF2B0 = 0;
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

/** True when @p size bytes at @p offset in the package at @p baseOffset are inside the data file. */
static bool gsys_archive_is_inside(int baseOffset, int offset, int size)
{
    return baseOffset >= 0 && offset >= 0 && size >= 0 &&
           (int64_t)baseOffset + offset + size <= (int64_t)gsys_ArchiveDataSize;
}

/** True when every directory of the tree has a span of whole entries that stays inside its parent. */
static bool gsys_archive_is_tree_valid(const struct gsys_resource_entry *directory, int entry_count)
{
    /* Ends of the directories around the current entry. A span is smaller than that of its parent, so they fit. */
    int ends[GSYS_ARCHIVE_MAX_SPAN + 1];
    int depth = 0;

    ends[0] = entry_count;

    for (int i = 0; i < entry_count; ++i)
    {
        int span = directory[i].subtree_bytes / GSYS_RESOURCE_ENTRY_SIZE;

        while (i == ends[depth])
        {
            --depth;
        }

        if (!gsys_ArchiveIsDirectory(&directory[i]))
        {
            continue;
        }

        if (span == 0 || directory[i].subtree_bytes % GSYS_RESOURCE_ENTRY_SIZE != 0 || span > ends[depth] - i)
        {
            return false;
        }

        ends[++depth] = i + span;
    }

    return true;
}

/** Reads the directory at @p position in the data file and checks it. False when that fails (logged). */
static bool gsys_archive_read_directory(struct gsys_resource_entry *directory, int position, int directoryBytes,
                                        const char *resource_name)
{
    switch (gsys_ReadFileAt(gsys_MainDataFileHeader_6DF15C, position, directory, directoryBytes))
    {
        case GSYS_FILE_STATUS_OK:
            break;
        case GSYS_FILE_STATUS_SEEK_FAILED:
            gsys_log_588F60("gsys_RegisterResource(): Error locating the resource directory!\n");
            return false;
        default:
            gsys_log_588F60("gsys_RegisterResource(): Error reading the resource directory!\n");
            return false;
    }

    /* Guard: a span of 0 or past its parent would keep a lookup from ending or lead it out of the directory. */
    if (!gsys_archive_is_tree_valid(directory, directoryBytes / GSYS_RESOURCE_ENTRY_SIZE))
    {
        gsys_log_588F60("gsys_RegisterResource(): The resource directory of \"%s\" is damaged!\n", resource_name);
        return false;
    }

    return true;
}

int gsys_ArchiveRegister(const char *resource_name)
{
    int dictIndex;
    int slotIndex;
    int baseOffset;
    int directoryBytes;
    struct gsys_resource *slot;
    struct gsys_resource_entry *directory;
    struct gsys_resource_file_header fileHeader;

    for (dictIndex = 0; dictIndex < gsys_ResourceDictionaryCount_6DF2B0; ++dictIndex)
    {
        const char *name = gsys_ResourceDictionary_6DF138[dictIndex].name;

        /* Guard: a name without NUL is damaged. The comparison would go on into the next fields. */
        if (memchr(name, '\0', sizeof(gsys_ResourceDictionary_6DF138[dictIndex].name)) != NULL &&
            strcmp(name, resource_name) == 0)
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

    switch (gsys_ReadFileAt(gsys_MainDataFileHeader_6DF15C, baseOffset, &fileHeader, sizeof(fileHeader)))
    {
        case GSYS_FILE_STATUS_OK:
            break;
        case GSYS_FILE_STATUS_SEEK_FAILED:
            gsys_log_588F60("gsys_RegisterResource(): Error locating the resource header!\n");
            return -1;
        default:
            gsys_log_588F60("gsys_RegisterResource(): Error reading the resource header!\n");
            return -1;
    }

    directoryBytes = fileHeader.directory_size & GSYS_ARCHIVE_DIRECTORY_SIZE_MASK;

    /* Guard: the directory is whole entries inside the data file. */
    if (directoryBytes == 0 || directoryBytes % GSYS_RESOURCE_ENTRY_SIZE != 0 ||
        !gsys_archive_is_inside(baseOffset, fileHeader.data_start, directoryBytes))
    {
        gsys_log_588F60("gsys_RegisterResource(): The resource directory of \"%s\" is damaged!\n", resource_name);
        return -1;
    }

    directory = gsys_Malloc_5846F0((unsigned int)directoryBytes, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT1);

    if (directory == NULL)
    {
        gsys_log_588F60("gsys_RegisterResource(): No free memory!\n");
        return -1;
    }

    /* Guard: the slot is taken only by a directory that was read and is valid. */
    if (!gsys_archive_read_directory(directory, baseOffset + fileHeader.data_start, directoryBytes, resource_name))
    {
        gsys_free_584960(directory);
        return -1;
    }

    slot->used = 1;
    slot->directory = directory;
    slot->base_offset = baseOffset;
    /* Port change: the slot keeps the name of its package for the sources. In the original the name stays empty and is
     * not read. The dictionary name has a NUL, see above. */
    memcpy(slot->name, gsys_ResourceDictionary_6DF138[dictIndex].name,
           sizeof(gsys_ResourceDictionary_6DF138[dictIndex].name));
    slot->path_prefix[0] = '\0';
    slot->entry_count = directoryBytes / GSYS_RESOURCE_ENTRY_SIZE;

    return slotIndex;
}

bool gsys_ArchiveIsRegistered(int slotIndex)
{
    return gsys_resources_6DF2B8[slotIndex].used != 0;
}

const char *gsys_ArchivePackageName(int slotIndex)
{
    return gsys_resources_6DF2B8[slotIndex].name;
}

void gsys_ArchiveUnregister(int slotIndex)
{
    gsys_free_584960(gsys_resources_6DF2B8[slotIndex].directory);
    gsys_resources_6DF2B8[slotIndex].used = 0;
}

/* ------------------------------------------------------------------ */
/*  Lookup.                                                           */
/* ------------------------------------------------------------------ */

/** Copies the path segment between @p start and @p slash. */
static void gsys_archive_copy_token(char *token, size_t capacity, const char *start, const char *slash)
{
    size_t length = (size_t)(slash - start);

    /* Guard: a segment is cut to fit. Only 16 characters are compared. */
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

    /* Guard: a path that does not fit the buffer is cut off. The whole path is "<prefix>/<path>/". */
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

    /* Guard: a path that was cut off may have no slash left. No name is that long. */
    if (slash == NULL)
    {
        if (!silent)
        {
            gsys_log_588F60("__gsys_FindResource(): Resource \"%s\" not found!\n", fullPath);
        }

        return NULL;
    }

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

enum gsys_archive_result gsys_ArchiveCheckFile(int slotIndex, const struct gsys_resource_entry *entry, int *size)
{
    bool usesUncompressedSize = (entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) != 0;
    int fileSize = usesUncompressedSize ? entry->uncompressed_size : entry->data_size;

    *size = 0;

    /* Guard: the compressed form is refused before it is read. */
    if (!usesUncompressedSize && entry->uncompressed_size != -1)
    {
        return GSYS_ARCHIVE_PACKED;
    }

    /* Guard: a file outside the data file is refused. */
    if (!gsys_archive_is_inside(gsys_resources_6DF2B8[slotIndex].base_offset, entry->data_offset, fileSize))
    {
        return GSYS_ARCHIVE_DAMAGED;
    }

    *size = fileSize;

    return GSYS_ARCHIVE_OK;
}

enum gsys_archive_result gsys_ArchiveRead(int slotIndex, const struct gsys_resource_entry *entry, int offset, int size,
                                          void *buffer)
{
    int position = gsys_resources_6DF2B8[slotIndex].base_offset + entry->data_offset + offset;

    /* Guard: position and read are one step. In the original gsys_RegisterResource_586B90 can move the position in
     * between, while the worker reads for an asynchronous request. */
    switch (gsys_ReadFileAt(gsys_MainDataFileHeader_6DF15C, position, buffer, size))
    {
        case GSYS_FILE_STATUS_OK:
            return GSYS_ARCHIVE_OK;
        case GSYS_FILE_STATUS_SEEK_FAILED:
            return GSYS_ARCHIVE_SEEK_FAILED;
        default:
            return GSYS_ARCHIVE_READ_FAILED;
    }
}
