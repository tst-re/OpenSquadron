/**
 * @file mods_list.c
 * @brief The list of files: made once from the folders of the active mods, sorted, and logged.
 *
 * The files of all mods are kept, not only those that win: when one cannot be opened, the next mod is asked.
 */

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <windows.h>

#include "gsys/log.h"
#include "internal/mods_internal.h"

/** Files that `osq` writes next to the unpacked files. */
#define MODS_DAT_MANIFEST "dat-hdr.json"
#define MODS_BUNDLE_MANIFEST "bundle.json"

/** The two folders above all files of the BUNDLE files. */
#define MODS_BUNDLE_ROOT "SCOUNDREL"
#define MODS_BUNDLE_DATA "DATA"

/** Room for the names of the mods in the message about a file that several mods have. */
#define MODS_SKIPPED_SIZE 1024

/** Number of entries that the list gets room for at first. */
#define MODS_FIRST_CAPACITY 256

/** How the listing of a mod ended. */
enum mods_scan_result
{
    MODS_SCAN_DONE,
    MODS_SCAN_FAILED,   /**< Not everything can be listed (logged): the mod is off. */
    MODS_SCAN_NO_MEMORY /**< No mod can be used. */
};

/** What is listed of a mod now: the folder of an archive, or the string table. */
struct mods_scan
{
    struct mods_list *list;
    int mod;
    enum mods_archive archive;
    char path[MODS_PATH_SIZE]; /**< The folder or file that is taken now, as the archive spells it. */
};

/** A name in a folder. */
struct mods_found
{
    char name[MODS_NAME_SIZE]; /**< The name; `?` stands for a character that is not printable ASCII. */
    bool isAscii;              /**< No character was replaced. */
    bool isFolder;
    bool isLink;
    unsigned long long size;
};

/** A folder next to `mods.txt`. */
struct mods_folder
{
    char *name;
    bool isAscii;
    bool isListed; /**< `mods.txt` names it. */
};

/** All folders next to `mods.txt`. */
struct mods_folders
{
    struct mods_folder *items;
    int count;
};

/* ------------------------------------------------------------------ */
/*  Names.                                                            */
/* ------------------------------------------------------------------ */

static int mods_FoldCase(char character)
{
    return character >= 'A' && character <= 'Z' ? character - 'A' + 'a' : (unsigned char)character;
}

/** Compares two texts without regard to the case of ASCII letters; the language of the system does not matter. */
static int mods_CompareFolded(const char *left, const char *right)
{
    while (*left != '\0' && mods_FoldCase(*left) == mods_FoldCase(*right))
    {
        ++left;
        ++right;
    }

    return mods_FoldCase(*left) - mods_FoldCase(*right);
}

static bool mods_HasLowerCase(const char *name)
{
    for (; *name != '\0'; ++name)
    {
        if (*name >= 'a' && *name <= 'z')
        {
            return true;
        }
    }

    return false;
}

/** Takes the data of a search that the listing needs. */
static void mods_TakeFound(const WIN32_FIND_DATAW *data, struct mods_found *found)
{
    int length = 0;

    found->isAscii = true;

    for (; data->cFileName[length] != L'\0' && length < MODS_NAME_SIZE - 1; ++length)
    {
        wchar_t character = data->cFileName[length];

        if (character >= 0x20 && character < 0x7F)
        {
            found->name[length] = (char)character;
        }
        else
        {
            found->name[length] = '?';
            found->isAscii = false;
        }
    }

    found->name[length] = '\0';
    found->isFolder = (data->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

    /* Other reparse points are no links. Folders of cloud storage use them, for example. */
    found->isLink =
        (data->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && IsReparseTagNameSurrogate(data->dwReserved0);
    found->size = ((unsigned long long)data->nFileSizeHigh << 32) | data->nFileSizeLow;
}

/* ------------------------------------------------------------------ */
/*  Search in a folder.                                               */
/* ------------------------------------------------------------------ */

/** Called for each name in a folder. Any other result than MODS_SCAN_DONE ends the listing. */
typedef enum mods_scan_result (*mods_visit_fn)(void *context, const struct mods_found *found);

/** Starts a search for everything in a folder. INVALID_HANDLE_VALUE on an error, with its number in @p error. */
static HANDLE mods_FindFirst(const wchar_t *folder, WIN32_FIND_DATAW *data, DWORD *error)
{
    wchar_t *pattern = mods_JoinDiskPath(folder, "*");
    HANDLE search = INVALID_HANDLE_VALUE;

    *error = ERROR_NOT_ENOUGH_MEMORY;

    if (pattern != NULL)
    {
        search = FindFirstFileW(pattern, data);
        *error = search == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        free(pattern);
    }

    return search;
}

/**
 * Lists one folder.
 * @param diskPath The folder; the function frees it. NULL counts as missing memory.
 * @param visit Called for each name in it, without the folder itself and the one above it.
 * @param context Given to @p visit.
 * @param [out] error Error of Windows when the folder could not be listed to its end, else 0.
 * @return The result of the last call of @p visit; MODS_SCAN_FAILED when @p error is set.
 */
static enum mods_scan_result mods_VisitFolder(wchar_t *diskPath, mods_visit_fn visit, void *context, DWORD *error)
{
    enum mods_scan_result result = MODS_SCAN_DONE;
    WIN32_FIND_DATAW data;
    HANDLE search;

    *error = ERROR_SUCCESS;

    if (diskPath == NULL)
    {
        return MODS_SCAN_NO_MEMORY;
    }

    search = mods_FindFirst(diskPath, &data, error);
    free(diskPath);

    if (search == INVALID_HANDLE_VALUE)
    {
        /* The root of an empty drive: other folders have at least an entry for themselves. */
        if (*error == ERROR_FILE_NOT_FOUND)
        {
            *error = ERROR_SUCCESS;
            return MODS_SCAN_DONE;
        }

        return *error == ERROR_NOT_ENOUGH_MEMORY ? MODS_SCAN_NO_MEMORY : MODS_SCAN_FAILED;
    }

    do
    {
        if (wcscmp(data.cFileName, L".") != 0 && wcscmp(data.cFileName, L"..") != 0)
        {
            struct mods_found found;

            mods_TakeFound(&data, &found);
            result = visit(context, &found);
        }
    } while (result == MODS_SCAN_DONE && FindNextFileW(search, &data));

    if (result == MODS_SCAN_DONE)
    {
        DWORD end = GetLastError();

        if (end != ERROR_NO_MORE_FILES)
        {
            *error = end;
            result = MODS_SCAN_FAILED;
        }
    }

    FindClose(search);

    return result;
}

/* ------------------------------------------------------------------ */
/*  Files of a mod.                                                   */
/* ------------------------------------------------------------------ */

static const char *mods_ScanName(const struct mods_scan *scan)
{
    return scan->list->mods[scan->mod];
}

/** Text between the folder that is listed and a name in it. */
static const char *mods_Separator(const struct mods_scan *scan)
{
    if (scan->archive == MODS_ARCHIVE_BUNDLE)
    {
        return "\\";
    }

    return scan->path[0] == '\0' ? "" : "/";
}

static void mods_LogSkipped(const struct mods_scan *scan, const char *name, const char *reason)
{
    gsys_log_588F60("[mods] \"%s\", %s \"%s%s%s\": %s; skipped.\n", mods_ScanName(scan),
                    mods_ArchiveName(scan->archive), scan->path, mods_Separator(scan), name, reason);
}

/**
 * Tells whether a name leads out of the folder of the BUNDLE files that the game reads from. A folder above that one is
 * listed only when it leads there.
 */
static bool mods_IsOutsideBundleData(const struct mods_scan *scan, const struct mods_found *found)
{
    if (scan->path[0] == '\0')
    {
        return !found->isFolder || strcmp(found->name, MODS_BUNDLE_ROOT) != 0;
    }

    if (strcmp(scan->path, "\\" MODS_BUNDLE_ROOT) == 0)
    {
        return !found->isFolder || strcmp(found->name, MODS_BUNDLE_DATA) != 0;
    }

    return false;
}

/** Tells whether a name in the folder is left out, and logs why. */
static bool mods_IsSkipped(const struct mods_scan *scan, const struct mods_found *found)
{
    bool isTop = scan->path[0] == '\0';
    bool isDat = scan->archive == MODS_ARCHIVE_DAT;

    if (found->isLink)
    {
        mods_LogSkipped(scan, found->name, "it is a link");
        return true;
    }

    if (!found->isAscii)
    {
        mods_LogSkipped(scan, found->name, "the name has characters outside ASCII");
        return true;
    }

    if (isTop && !found->isFolder && strcmp(found->name, isDat ? MODS_DAT_MANIFEST : MODS_BUNDLE_MANIFEST) == 0)
    {
        return true;
    }

    if (isDat && isTop && !found->isFolder)
    {
        mods_LogSkipped(scan, found->name, "it is in no package");
        return true;
    }

    if (!isDat && mods_HasLowerCase(found->name))
    {
        mods_LogSkipped(scan, found->name, "names in the BUNDLE files have no lower case letters");
        return true;
    }

    if (!isDat && mods_IsOutsideBundleData(scan, found))
    {
        mods_LogSkipped(scan, found->name,
                        "the game asks only for files below \\" MODS_BUNDLE_ROOT "\\" MODS_BUNDLE_DATA);
        return true;
    }

    return false;
}

/** Appends a file to the list. */
static bool mods_AddEntry(struct mods_scan *scan, int size)
{
    struct mods_list *list = scan->list;
    struct mods_entry *entry;
    char *path;

    if (list->entryCount == list->entryCapacity)
    {
        int capacity = list->entryCapacity == 0 ? MODS_FIRST_CAPACITY : 2 * list->entryCapacity;
        struct mods_entry *entries = (struct mods_entry *)realloc(list->entries, (size_t)capacity * sizeof(*entries));

        if (entries == NULL)
        {
            return false;
        }

        list->entries = entries;
        list->entryCapacity = capacity;
    }

    path = _strdup(scan->path);

    if (path == NULL)
    {
        return false;
    }

    entry = &list->entries[list->entryCount++];
    entry->path = path;
    entry->archive = scan->archive;
    entry->mod = scan->mod;
    entry->size = size;
    entry->reports = 0;

    return true;
}

/**
 * Adds the file whose path the scan holds. The size comes from the file: for a file with several hard links the listing
 * can still have an old one. When the file does not tell it, the size of the listing is used; the open checks it again.
 */
static enum mods_scan_result mods_ScanFile(struct mods_scan *scan, unsigned long long size)
{
    wchar_t *diskPath = mods_GetDiskPath(scan->list->root, mods_ScanName(scan), scan->archive, scan->path);
    WIN32_FILE_ATTRIBUTE_DATA data;

    if (diskPath == NULL)
    {
        return MODS_SCAN_NO_MEMORY;
    }

    if (GetFileAttributesExW(diskPath, GetFileExInfoStandard, &data))
    {
        size = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    }

    free(diskPath);

    if (size > INT_MAX)
    {
        gsys_log_588F60("[mods] \"%s\", %s \"%s\": the file is larger than %d bytes; skipped.\n", mods_ScanName(scan),
                        mods_ArchiveName(scan->archive), scan->path, INT_MAX);
        return MODS_SCAN_DONE;
    }

    return mods_AddEntry(scan, (int)size) ? MODS_SCAN_DONE : MODS_SCAN_NO_MEMORY;
}

static enum mods_scan_result mods_ScanFolder(struct mods_scan *scan);

/** Takes one name of the folder that is listed: adds a file, lists a folder. The context is the scan. */
static enum mods_scan_result mods_ScanFound(void *context, const struct mods_found *found)
{
    struct mods_scan *scan = (struct mods_scan *)context;
    size_t length = strlen(scan->path);
    const char *separator = mods_Separator(scan);
    enum mods_scan_result result;

    if (mods_IsSkipped(scan, found))
    {
        return MODS_SCAN_DONE;
    }

    if (length + strlen(separator) + strlen(found->name) >= sizeof(scan->path))
    {
        gsys_log_588F60("[mods] \"%s\" is off: a path in %s \"%s\" is longer than %d characters.\n",
                        mods_ScanName(scan), mods_ArchiveName(scan->archive), scan->path, MODS_PATH_SIZE - 1);
        return MODS_SCAN_FAILED;
    }

    strcat_s(scan->path, sizeof(scan->path), separator);
    strcat_s(scan->path, sizeof(scan->path), found->name);
    result = found->isFolder ? mods_ScanFolder(scan) : mods_ScanFile(scan, found->size);
    scan->path[length] = '\0';

    return result;
}

/** Lists the folder whose path the scan holds, with all folders in it. The length of a path limits the depth. */
static enum mods_scan_result mods_ScanFolder(struct mods_scan *scan)
{
    DWORD error;
    enum mods_scan_result result =
        mods_VisitFolder(mods_GetDiskPath(scan->list->root, mods_ScanName(scan), scan->archive, scan->path),
                         mods_ScanFound, scan, &error);

    if (error != ERROR_SUCCESS && result == MODS_SCAN_FAILED)
    {
        gsys_log_588F60("[mods] \"%s\" is off: the folder %s \"%s\" cannot be listed (error %lu).\n",
                        mods_ScanName(scan), mods_ArchiveName(scan->archive), scan->path, error);
    }

    return result;
}

/** Takes a file in the folder of a mod that has the name of the string table in any case. */
static enum mods_scan_result mods_ScanLanguageTable(struct mods_scan *scan, const struct mods_found *found)
{
    enum mods_scan_result result;

    if (strcmp(found->name, MODS_LANGUAGE_TABLE) != 0)
    {
        gsys_log_588F60("[mods] \"%s\": the file \"%s\" differs from \"%s\" only in case; skipped.\n",
                        mods_ScanName(scan), found->name, MODS_LANGUAGE_TABLE);
        return MODS_SCAN_DONE;
    }

    if (found->isLink)
    {
        gsys_log_588F60("[mods] \"%s\": the file \"%s\" is a link; skipped.\n", mods_ScanName(scan), found->name);
        return MODS_SCAN_DONE;
    }

    scan->archive = MODS_ARCHIVE_NONE;
    strcpy_s(scan->path, sizeof(scan->path), found->name);
    result = mods_ScanFile(scan, found->size);
    scan->path[0] = '\0';

    return result;
}

/**
 * Takes one name in the folder of a mod: lists the folders of the archives and adds the string table. Everything else is
 * up to the mod. The context is the scan.
 */
static enum mods_scan_result mods_ScanModFound(void *context, const struct mods_found *found)
{
    struct mods_scan *scan = (struct mods_scan *)context;

    if (!found->isFolder && mods_CompareFolded(found->name, MODS_LANGUAGE_TABLE) == 0)
    {
        return mods_ScanLanguageTable(scan, found);
    }

    for (int i = MODS_ARCHIVE_DAT; i <= MODS_ARCHIVE_BUNDLE; ++i)
    {
        const char *folder = mods_ArchiveName((enum mods_archive)i);

        if (!found->isFolder || mods_CompareFolded(found->name, folder) != 0)
        {
            continue;
        }

        if (strcmp(found->name, folder) != 0)
        {
            gsys_log_588F60("[mods] \"%s\": the folder \"%s\" differs from \"%s\" only in case; skipped.\n",
                            mods_ScanName(scan), found->name, folder);
        }
        else if (found->isLink)
        {
            gsys_log_588F60("[mods] \"%s\": the folder \"%s\" is a link; skipped.\n", mods_ScanName(scan), folder);
        }
        else
        {
            scan->archive = (enum mods_archive)i;
            scan->path[0] = '\0';

            return mods_ScanFolder(scan);
        }
    }

    return MODS_SCAN_DONE;
}

/** Lists the files of a mod. The folder of the mod itself can be a link. */
static enum mods_scan_result mods_ScanMod(struct mods_list *list, int mod)
{
    struct mods_scan scan = {.list = list, .mod = mod};
    DWORD error;
    enum mods_scan_result result =
        mods_VisitFolder(mods_JoinDiskPath(list->root, list->mods[mod]), mods_ScanModFound, &scan, &error);

    if (error != ERROR_SUCCESS && result == MODS_SCAN_FAILED)
    {
        gsys_log_588F60("[mods] \"%s\" is off: its folder cannot be listed (error %lu).\n", list->mods[mod], error);
    }

    return result;
}

/** Forgets the files from index @p count on. */
static void mods_CutEntries(struct mods_list *list, int count)
{
    for (int i = count; i < list->entryCount; ++i)
    {
        free(list->entries[i].path);
        list->entries[i].path = NULL;
    }

    list->entryCount = count;
}

/** Adds a mod behind those that are there. A mod that cannot be listed as a whole leaves nothing in the list. */
static bool mods_AddMod(struct mods_list *list, const char *name)
{
    char **mods = (char **)realloc(list->mods, ((size_t)list->modCount + 1) * sizeof(*mods));
    int entryCount = list->entryCount;
    enum mods_scan_result result;

    if (mods == NULL)
    {
        return false;
    }

    list->mods = mods;
    list->mods[list->modCount] = _strdup(name);

    if (list->mods[list->modCount] == NULL)
    {
        return false;
    }

    ++list->modCount;
    result = mods_ScanMod(list, list->modCount - 1);

    if (result == MODS_SCAN_FAILED)
    {
        mods_CutEntries(list, entryCount);
        free(list->mods[--list->modCount]);
    }

    return result != MODS_SCAN_NO_MEMORY;
}

/* ------------------------------------------------------------------ */
/*  The mods that mods.txt names.                                     */
/* ------------------------------------------------------------------ */

/** Takes one name next to mods.txt. The context is the list of folders. */
static enum mods_scan_result mods_TakeFolder(void *context, const struct mods_found *found)
{
    struct mods_folders *folders = (struct mods_folders *)context;
    struct mods_folder *items;

    if (!found->isFolder)
    {
        return MODS_SCAN_DONE;
    }

    items = (struct mods_folder *)realloc(folders->items, ((size_t)folders->count + 1) * sizeof(*items));

    if (items == NULL)
    {
        return MODS_SCAN_NO_MEMORY;
    }

    folders->items = items;
    items += folders->count;
    items->name = _strdup(found->name);
    items->isAscii = found->isAscii;
    items->isListed = false;

    if (items->name == NULL)
    {
        return MODS_SCAN_NO_MEMORY;
    }

    ++folders->count;

    return MODS_SCAN_DONE;
}

static void mods_FreeFolders(struct mods_folders *folders)
{
    for (int i = 0; i < folders->count; ++i)
    {
        free(folders->items[i].name);
        folders->items[i].name = NULL;
    }

    free(folders->items);
}

/** The folder with this name, or NULL. */
static struct mods_folder *mods_FindFolder(const struct mods_folders *folders, const char *name)
{
    for (int i = 0; i < folders->count; ++i)
    {
        if (folders->items[i].isAscii && strcmp(folders->items[i].name, name) == 0)
        {
            return &folders->items[i];
        }
    }

    return NULL;
}

/** Logs that mods.txt names something that is no folder. The name is made printable. */
static void mods_LogUnknownName(const struct mods_folders *folders, char *name)
{
    const char *similar = NULL;
    bool isAscii = true;

    for (char *character = name; *character != '\0'; ++character)
    {
        if (*character < 0x20 || *character >= 0x7F)
        {
            *character = '?';
            isAscii = false;
        }
    }

    if (!isAscii)
    {
        gsys_log_588F60("[mods] mods.txt: the name \"%.*s\" has characters outside ASCII; skipped.\n", MODS_NAME_SIZE,
                        name);
        return;
    }

    for (int i = 0; i < folders->count && similar == NULL; ++i)
    {
        if (folders->items[i].isAscii && mods_CompareFolded(folders->items[i].name, name) == 0)
        {
            similar = folders->items[i].name;
        }
    }

    if (similar != NULL)
    {
        gsys_log_588F60("[mods] mods.txt: \"%s\" differs from the folder \"%s\" only in case; skipped.\n", name,
                        similar);
    }
    else
    {
        gsys_log_588F60("[mods] mods.txt: there is no folder \"%.*s\"; skipped.\n", MODS_NAME_SIZE, name);
    }
}

/**
 * Adds the mods that the text names. A name is only compared with the folders that are there, so a path or a drive
 * finds nothing.
 */
static bool mods_AddMods(struct mods_list *list, struct mods_folders *folders, char *text)
{
    char *name;

    while ((name = mods_NextName(&text)) != NULL)
    {
        struct mods_folder *folder = mods_FindFolder(folders, name);

        if (folder == NULL)
        {
            mods_LogUnknownName(folders, name);
        }
        else if (folder->isListed)
        {
            gsys_log_588F60("[mods] mods.txt: \"%s\" is there twice; the first line counts.\n", name);
        }
        else
        {
            folder->isListed = true;

            if (!mods_AddMod(list, name))
            {
                return false;
            }
        }
    }

    for (int i = 0; i < folders->count; ++i)
    {
        if (!folders->items[i].isListed)
        {
            gsys_log_588F60("[mods] \"%s\" is off: %s.\n", folders->items[i].name,
                            folders->items[i].isAscii ? "mods.txt does not name it"
                                                      : "the name has characters outside ASCII");
        }
    }

    return true;
}

/* ------------------------------------------------------------------ */
/*  Order and messages.                                               */
/* ------------------------------------------------------------------ */

/** Order of a file and a path of an archive, without regard to case. */
static int mods_ComparePath(const struct mods_entry *entry, enum mods_archive archive, const char *path)
{
    if (entry->archive != archive)
    {
        return entry->archive < archive ? -1 : 1;
    }

    return mods_CompareFolded(entry->path, path);
}

/** Order of the list: archive, path without regard to case, exact path, mod. For qsort. */
static int mods_CompareEntries(const void *left, const void *right)
{
    const struct mods_entry *first = (const struct mods_entry *)left;
    const struct mods_entry *second = (const struct mods_entry *)right;
    int order = mods_ComparePath(first, second->archive, second->path);

    if (order == 0)
    {
        order = strcmp(first->path, second->path);
    }

    return order != 0 ? order : first->mod - second->mod;
}

static void mods_LogMods(const struct mods_list *list)
{
    for (int mod = 0; mod < list->modCount; ++mod)
    {
        int counts[3] = {0, 0, 0};

        for (int i = 0; i < list->entryCount; ++i)
        {
            if (list->entries[i].mod == mod)
            {
                ++counts[list->entries[i].archive];
            }
        }

        gsys_log_588F60("[mods] Mod %d of %d: \"%s\", %d files (%d in dat, %d in bundle%s).\n", mod + 1, list->modCount,
                        list->mods[mod],
                        counts[MODS_ARCHIVE_DAT] + counts[MODS_ARCHIVE_BUNDLE] + counts[MODS_ARCHIVE_NONE],
                        counts[MODS_ARCHIVE_DAT], counts[MODS_ARCHIVE_BUNDLE],
                        counts[MODS_ARCHIVE_NONE] != 0 ? ", " MODS_LANGUAGE_TABLE : "");
    }
}

/** Logs a path that @p count mods have. The files are next to each other in the list, the one that wins first. */
static void mods_LogShared(const struct mods_list *list, const struct mods_entry *entries, int count)
{
    char skipped[MODS_SKIPPED_SIZE];
    size_t length = 0;
    int i;

    skipped[0] = '\0';

    for (i = 1; i < count; ++i)
    {
        const char *name = list->mods[entries[i].mod];

        /* Room for the quotation marks, the comma and the end. */
        if (length + strlen(name) + 5 > sizeof(skipped))
        {
            break;
        }

        length += (size_t)sprintf_s(skipped + length, sizeof(skipped) - length, "%s\"%s\"", i == 1 ? "" : ", ", name);
    }

    if (i < count)
    {
        gsys_log_588F60("[mods] %s \"%s\": taken from \"%s\", skipped in %s and %d more.\n",
                        mods_ArchiveName(entries->archive), entries->path, list->mods[entries->mod], skipped,
                        count - i);
    }
    else
    {
        gsys_log_588F60("[mods] %s \"%s\": taken from \"%s\", skipped in %s.\n", mods_ArchiveName(entries->archive),
                        entries->path, list->mods[entries->mod], skipped);
    }
}

/** Logs every path that several mods have. */
static void mods_LogAllShared(const struct mods_list *list)
{
    int count;

    for (int first = 0; first < list->entryCount; first += count)
    {
        const struct mods_entry *entry = &list->entries[first];

        count = 1;

        while (first + count < list->entryCount && entry[count].archive == entry->archive &&
               strcmp(entry[count].path, entry->path) == 0)
        {
            ++count;
        }

        if (count > 1)
        {
            mods_LogShared(list, entry, count);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  List.                                                             */
/* ------------------------------------------------------------------ */

bool mods_BuildList(struct mods_list *list, const char *folder)
{
    struct mods_folders folders = {NULL, 0};
    enum mods_scan_result result = MODS_SCAN_NO_MEMORY;
    DWORD error = ERROR_SUCCESS;
    char *text;

    list->root = mods_GetFullPath(folder);

    if (list->root == NULL)
    {
        gsys_log_588F60("[mods] No mods: no full path for the folder \"%s\".\n", folder);
        return false;
    }

    text = mods_LoadText(list->root, folder);

    if (text == NULL)
    {
        return false;
    }

    result = mods_VisitFolder(_wcsdup(list->root), mods_TakeFolder, &folders, &error);

    if (result == MODS_SCAN_DONE && !mods_AddMods(list, &folders, text))
    {
        result = MODS_SCAN_NO_MEMORY;
    }

    mods_FreeFolders(&folders);
    free(text);

    if (result == MODS_SCAN_NO_MEMORY)
    {
        gsys_log_588F60("[mods] No mods: out of memory.\n");
        return false;
    }

    if (result == MODS_SCAN_FAILED)
    {
        gsys_log_588F60("[mods] No mods: the folder \"%s\" cannot be listed (error %lu).\n", folder, error);
        return false;
    }

    if (list->modCount == 0)
    {
        gsys_log_588F60("[mods] No mods: none is active.\n");
        return false;
    }

    mods_LogMods(list);

    if (list->entryCount == 0)
    {
        return false;
    }

    qsort(list->entries, (size_t)list->entryCount, sizeof(*list->entries), mods_CompareEntries);
    mods_LogAllShared(list);

    return true;
}

void mods_FreeList(struct mods_list *list)
{
    mods_CutEntries(list, 0);
    free(list->entries);

    for (int i = 0; i < list->modCount; ++i)
    {
        free(list->mods[i]);
    }

    free(list->mods);
    free(list->root);
    memset(list, 0, sizeof(*list));
}

int mods_FindEntry(const struct mods_list *list, enum mods_archive archive, const char *path)
{
    int first = 0;
    int end = list->entryCount;

    while (first < end)
    {
        int middle = first + (end - first) / 2;

        if (mods_ComparePath(&list->entries[middle], archive, path) < 0)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }

    return first;
}

bool mods_IsSamePath(const struct mods_entry *entry, enum mods_archive archive, const char *path)
{
    return mods_ComparePath(entry, archive, path) == 0;
}
