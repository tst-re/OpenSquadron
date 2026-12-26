/**
 * @file gsys_test_session.c
 * @brief Runs the resource manager of gsys in a test (see gsys_test_session.h).
 */

#include <windows.h>

#include <stdio.h>
#include <string.h>

#include "gsys_test_session.h"

#include "gsys/file.h"
#include "gsys/memory.h"

#define TEST_HEAP_BUDGET (1024 * 1024)
#define TEST_GAME_HEAP_BUDGET 0x4000000
#define TEST_QUEUE_CAPACITY 8
#define TEST_STACK_SIZE 0x2000
#define TEST_REPLY_LIMIT_MS 5000
#define TEST_RUN_LIMIT_MS 60000

/* The folder the engine reads from. In a game session it belongs to the player, so nothing here writes to it. */
static char test_BaseFolder[MAX_PATH];

/* The temporary folder of the session, empty in a game session. Files are written and deleted only here. */
static char test_TempFolder[MAX_PATH];

static int test_CacheSize;
static bool test_SessionRuns;
static bool test_ManagerRuns;
static int test_ThreadIndex;
static HANDLE test_WatchdogThread;
static HANDLE test_WatchdogEvent;

/* data.dat while a part of it is locked, else NULL. */
static HANDLE test_LockedFile;

/* Archives */

static int test_Align(int size)
{
    return (size + 15) & ~15;
}

static struct gsys_resource_entry *test_AddEntry(struct test_gsys_package *package, const char *name)
{
    struct gsys_resource_entry *entry = &package->entries[package->entry_count++];
    size_t length = strlen(name);

    memset(entry, 0, sizeof(*entry));
    entry->uncompressed_size = -1;
    memcpy(entry->name, name, length < sizeof(entry->name) ? length : sizeof(entry->name));

    return entry;
}

void test_gsys_InitPackage(struct test_gsys_package *package)
{
    memset(package, 0, sizeof(*package));
}

struct gsys_resource_entry *test_gsys_AddFile(struct test_gsys_package *package, const char *name, const void *data,
                                              int size)
{
    struct gsys_resource_entry *entry = test_AddEntry(package, name);

    entry->data_offset = TEST_PACKAGE_HEADER_SIZE + package->payload_size;
    entry->data_size = size;
    entry->flags = GSYS_ENTRY_FLAG_UNKNOWN_02;

    if (data != NULL)
    {
        memcpy(package->payload + package->payload_size, data, (size_t)size);
        package->payload_size += test_Align(size);
    }

    return entry;
}

struct gsys_resource_entry *test_gsys_OpenDirectory(struct test_gsys_package *package, const char *name)
{
    const uint8_t directory_flag = GSYS_ENTRY_FLAG_DIRECTORY;
    struct gsys_resource_entry *entry = test_AddEntry(package, name);

    entry->flags = (char)directory_flag;

    return entry;
}

void test_gsys_CloseDirectory(struct test_gsys_package *package, struct gsys_resource_entry *directory)
{
    int first = (int)(directory - package->entries);

    directory->subtree_bytes = (uint16_t)((package->entry_count - first) * GSYS_RESOURCE_ENTRY_SIZE);
}

void test_gsys_InitArchive(struct test_gsys_archive *archive)
{
    memset(archive, 0, sizeof(*archive));

    /* The first package does not start at 0, so offsets relative to it are exercised. */
    memset(archive->data, 0x5A, 16);
    archive->data_size = 16;
}

void test_gsys_AddPackage(struct test_gsys_archive *archive, const char *name, struct test_gsys_package *package)
{
    struct gsys_resource_dictionary *entry = &archive->dictionary[archive->package_count++];
    uint8_t *data = archive->data + archive->data_size;
    int directory_offset = TEST_PACKAGE_HEADER_SIZE + package->payload_size;
    int directory_size = package->entry_count * GSYS_RESOURCE_ENTRY_SIZE;

    if (package->data_start == 0)
    {
        package->data_start = directory_offset;
    }

    if (package->directory_size == 0)
    {
        package->directory_size = directory_size;
    }

    memcpy(entry->name, name, strlen(name));
    entry->data_offset = archive->data_size;

    memcpy(data, &package->data_start, 4);
    memcpy(data + 4, &package->directory_size, 4);
    memcpy(data + TEST_PACKAGE_HEADER_SIZE, package->payload, (size_t)package->payload_size);
    memcpy(data + directory_offset, package->entries, (size_t)directory_size);
    archive->data_size += directory_offset + directory_size;
}

static bool test_WriteFile(const char *name, const void *data, int size)
{
    char path[MAX_PATH];
    FILE *file;
    bool written;

    if (test_TempFolder[0] == '\0')
    {
        return false;
    }

    snprintf(path, sizeof(path), "%s\\%s", test_TempFolder, name);

    if (fopen_s(&file, path, "wb") != 0)
    {
        return false;
    }

    written = fwrite(data, 1, (size_t)size, file) == (size_t)size;

    return fclose(file) == 0 && written;
}

bool test_gsys_WriteArchive(const struct test_gsys_archive *archive)
{
    return test_WriteFile("data.hdr", archive->dictionary,
                          archive->package_count * (int)sizeof(archive->dictionary[0])) &&
           test_WriteFile("data.dat", archive->data, archive->data_size);
}

bool test_gsys_DeleteFile(const char *name)
{
    char path[MAX_PATH];

    if (test_TempFolder[0] == '\0')
    {
        return false;
    }

    snprintf(path, sizeof(path), "%s\\%s", test_TempFolder, name);

    return DeleteFileA(path) != 0;
}

bool test_gsys_LockData(int offset, int size)
{
    char path[MAX_PATH];
    HANDLE file;

    if (test_TempFolder[0] == '\0' || test_LockedFile != NULL)
    {
        return false;
    }

    snprintf(path, sizeof(path), "%s\\data.dat", test_TempFolder);
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    if (!LockFile(file, (DWORD)offset, 0, (DWORD)size, 0))
    {
        CloseHandle(file);
        return false;
    }

    test_LockedFile = file;

    return true;
}

void test_gsys_UnlockData(void)
{
    if (test_LockedFile != NULL)
    {
        /* Closing the file ends the lock. */
        CloseHandle(test_LockedFile);
        test_LockedFile = NULL;
    }
}

/* Session */

static DWORD WINAPI test_Watch(LPVOID parameter)
{
    (void)parameter;

    if (WaitForSingleObject(test_WatchdogEvent, TEST_RUN_LIMIT_MS) == WAIT_TIMEOUT)
    {
        fprintf(stderr, "The test has not ended within %d s: the engine waits for a reply that does not come.\n",
                TEST_RUN_LIMIT_MS / 1000);
        TerminateProcess(GetCurrentProcess(), 1);
    }

    return 0;
}

/* The start routine of the calling thread, which never starts. */
static DWORD WINAPI test_DoNothing(LPVOID parameter)
{
    (void)parameter;
    return 0;
}

static HANDLE test_OpenMessageSemaphore(int thread)
{
    char name[16];

    snprintf(name, sizeof(name), "SM%08x", (unsigned int)thread);

    return OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, name);
}

static bool test_StartServices(const char *folder, int heap_budget, int cache_size)
{
    HANDLE semaphore = test_OpenMessageSemaphore(1);

    if (semaphore != NULL)
    {
        CloseHandle(semaphore);
        fprintf(stderr, "Another process uses gsys. Close the game and the other tests first.\n");
        return false;
    }

    snprintf(test_BaseFolder, sizeof(test_BaseFolder), "%s", folder);
    test_CacheSize = cache_size;

    gsys_InitializeMemoryManager_5845B0(heap_budget);
    gsys_InitializeThreadManager_588760();
    gsys_InitializeFileSystem_5891A0(test_BaseFolder);
    test_SessionRuns = true;

    test_WatchdogEvent = CreateEventA(NULL, TRUE, FALSE, NULL);

    if (test_WatchdogEvent == NULL)
    {
        return false;
    }

    test_WatchdogThread = CreateThread(NULL, 0, test_Watch, NULL, 0, NULL);
    test_ThreadIndex =
        gsys_CreateThread_5887D0(TEST_QUEUE_CAPACITY, TEST_STACK_SIZE, GSYS_THREAD_PRIORITY_NORMAL, test_DoNothing);

    return test_WatchdogThread != NULL && test_ThreadIndex != 0;
}

static void test_RemoveTempFolder(void)
{
    if (test_TempFolder[0] == '\0')
    {
        return;
    }

    test_gsys_DeleteFile("data.hdr");
    test_gsys_DeleteFile("data.dat");
    RemoveDirectoryA(test_TempFolder);
    test_TempFolder[0] = '\0';
}

bool test_gsys_StartSession(void)
{
    char temp[MAX_PATH];
    char folder[MAX_PATH];

    if (test_SessionRuns || GetTempPathA(sizeof(temp), temp) == 0)
    {
        return false;
    }

    snprintf(folder, sizeof(folder), "%stest_gsys_%lu", temp, GetCurrentProcessId());

    if (!CreateDirectoryA(folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        return false;
    }

    snprintf(test_TempFolder, sizeof(test_TempFolder), "%s", folder);

    if (!test_StartServices(folder, TEST_HEAP_BUDGET, TEST_CACHE_SIZE))
    {
        /* test_gsys_StopSession has nothing to do when the services did not start. */
        if (!test_SessionRuns)
        {
            test_RemoveTempFolder();
        }

        return false;
    }

    return true;
}

bool test_gsys_StartGameSession(const char *folder)
{
    /* The engine refuses a longer path, but only when it opens the file. */
    if (test_SessionRuns || strlen(folder) + sizeof("\\data.hdr") > MAX_PATH)
    {
        return false;
    }

    return test_StartServices(folder, TEST_GAME_HEAP_BUDGET, TEST_GAME_CACHE_SIZE);
}

void test_gsys_StopSession(void)
{
    if (!test_SessionRuns)
    {
        return;
    }

    test_gsys_UnlockData();
    test_gsys_StopManager();

    if (test_ThreadIndex != 0)
    {
        gsys_DeleteThread_588A70(test_ThreadIndex);
        test_ThreadIndex = 0;
    }

    gsys_ShutdownFileSystem_589220();
    gsys_ShutdownThreadManager_5887A0();
    gsys_ShutdownMemoryManager_5845F0();

    if (test_WatchdogThread != NULL)
    {
        SetEvent(test_WatchdogEvent);
        WaitForSingleObject(test_WatchdogThread, INFINITE);
        CloseHandle(test_WatchdogThread);
        test_WatchdogThread = NULL;
    }

    if (test_WatchdogEvent != NULL)
    {
        CloseHandle(test_WatchdogEvent);
        test_WatchdogEvent = NULL;
    }

    test_RemoveTempFolder();
    test_SessionRuns = false;
}

bool test_gsys_StartManager(void)
{
    static char directory_file[] = "data.hdr";
    static char resource_file[] = "data.dat";

    test_ManagerRuns =
        gsys_SetupPCResourceManager_586A00((unsigned int)test_CacheSize, 0, directory_file, resource_file) == 1;

    return test_ManagerRuns;
}

void test_gsys_StopManager(void)
{
    if (test_ManagerRuns)
    {
        gsys_ShutdownResourceManager_586B50();
        test_ManagerRuns = false;
    }
}

void test_gsys_RestartFileSystem(void)
{
    gsys_ShutdownFileSystem_589220();
    gsys_InitializeFileSystem_5891A0(test_BaseFolder);
}

const char *test_gsys_TempFolder(void)
{
    return test_TempFolder;
}

int test_gsys_Thread(void)
{
    return test_ThreadIndex;
}

/* Files */

bool test_gsys_ReadFile(int package, const char *path, int16_t load_flags, void *buffer, int size)
{
    int handle;
    bool read;

    /* The result of a load does not tell a missing file from the first handle. */
    if (gsys_GetResourceType_587390(package, path) != GSYS_RESOURCE_TYPE_FILE)
    {
        return false;
    }

    handle = gsys_LoadResource_586E60(test_ThreadIndex, NULL, package, path, load_flags);

    if (handle < 0)
    {
        return false;
    }

    read = gsys_GetData_587500(test_ThreadIndex, NULL, (unsigned int)handle, 0, size, buffer) == 0;
    gsys_UnloadResource_5872D0(test_ThreadIndex, handle);

    return read;
}

/* Every reply raises the semaphore after it is in the queue. Taking the counts and giving them back shows that the
 * replies are there, and the queue is not touched while the worker still writes to it. */
bool test_gsys_WaitReplies(int count)
{
    HANDLE semaphore = test_OpenMessageSemaphore(test_ThreadIndex);
    int taken = 0;

    if (semaphore == NULL)
    {
        return false;
    }

    while (taken < count && WaitForSingleObject(semaphore, TEST_REPLY_LIMIT_MS) == WAIT_OBJECT_0)
    {
        ++taken;
    }

    if (taken > 0)
    {
        ReleaseSemaphore(semaphore, taken, NULL);
    }

    CloseHandle(semaphore);

    return taken == count;
}

struct gsys_job_message *test_gsys_TakeReply(void)
{
    return test_gsys_WaitReplies(1) ? gsys_WaitMsg_588DF0(test_ThreadIndex) : NULL;
}
