/**
 * @file test_gsys_thread.c
 * @brief Unit tests of the thread layer of the gsys library: threads, their message queues and the log they share.
 */

#include <windows.h>

#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "gsys_test_session.h"

#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/thread.h"

#define TEST_CAPACITY 4
#define TEST_WAIT_MS 5000

/* The queue under test. Its thread never runs: the test takes the messages. */
static int g_queue;
static struct gsys_job_message g_messages[2 * TEST_CAPACITY];

/* Setup */

static int group_setup(void **state)
{
    (void)state;

    if (!test_gsys_StartSession())
    {
        test_gsys_StopSession();
        return -1;
    }

    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();
    return 0;
}

static DWORD WINAPI return_at_once(LPVOID parameter)
{
    (void)parameter;
    return 0;
}

static HANDLE g_sleeps;

static DWORD WINAPI sleep_forever(LPVOID parameter)
{
    (void)parameter;
    SetEvent(g_sleeps);
    Sleep(INFINITE);
    return 0;
}

static int create_thread(uint16_t capacity, LPTHREAD_START_ROUTINE routine)
{
    return gsys_CreateThread_5887D0(capacity, 0x2000, GSYS_THREAD_PRIORITY_NORMAL, routine);
}

static int create_queue(void **state)
{
    (void)state;
    g_queue = create_thread(TEST_CAPACITY, return_at_once);
    return g_queue != 0 ? 0 : -1;
}

static int delete_queue(void **state)
{
    (void)state;
    return gsys_DeleteThread_588A70(g_queue) == 1 ? 0 : -1;
}

/* Helpers */

static HANDLE open_semaphore(const char *kind, int thread)
{
    char name[16];

    snprintf(name, sizeof(name), "%s%08x", kind, (unsigned int)thread);

    return OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, name);
}

static int send_message(int index, int flags)
{
    return gsys_SendMsg_588B90(test_gsys_Thread(), g_queue, &g_messages[index], flags);
}

/* Fills the queue with the messages 0 to TEST_CAPACITY - 1. */
static void fill_queue(void)
{
    for (int i = 0; i < TEST_CAPACITY; ++i)
    {
        assert_int_equal(send_message(i, 0), 1);
    }
}

static void assert_next_message(int index)
{
    assert_ptr_equal(gsys_GetMsg_588D30(g_queue), &g_messages[index]);
}

/* The number the semaphore of the queue stands at. */
static int count_signals(void)
{
    HANDLE semaphore = open_semaphore("SM", g_queue);
    int count = 0;

    assert_non_null(semaphore);

    while (WaitForSingleObject(semaphore, 0) == WAIT_OBJECT_0)
    {
        ++count;
    }

    if (count > 0)
    {
        ReleaseSemaphore(semaphore, count, NULL);
    }

    CloseHandle(semaphore);

    return count;
}

static DWORD count_handles(void)
{
    DWORD count = 0;

    assert_true(GetProcessHandleCount(GetCurrentProcess(), &count));

    return count;
}

/* gsys_SendMsg_588B90, gsys_GetMsg_588D30, gsys_WaitMsg_588DF0 */

static void test_gsys_messages_come_in_order(void **state)
{
    (void)state;

    /* The places of the queue are used again. */
    for (int round = 0; round < 3; ++round)
    {
        for (int i = 0; i < TEST_CAPACITY - 1; ++i)
        {
            assert_int_equal(send_message(i, 0), 1);
        }

        assert_ptr_equal(gsys_WaitMsg_588DF0(g_queue), &g_messages[0]);
        assert_next_message(1);
        assert_next_message(2);
        assert_null(gsys_GetMsg_588D30(g_queue));
    }
}

static void test_gsys_SendMsg_numbers_the_messages(void **state)
{
    (void)state;
    assert_int_equal(send_message(0, 0), 1);
    assert_int_equal(send_message(1, 0), 1);
    assert_int_equal((int16_t)(g_messages[1].sequence - g_messages[0].sequence), 1);
}

static void test_gsys_SendMsg_unknown_thread_fails(void **state)
{
    int unknown = g_queue + 1000;

    (void)state;
    assert_int_equal(gsys_SendMsg_588B90(test_gsys_Thread(), unknown, &g_messages[0], 0), 0);
    assert_int_equal(gsys_SendMsg_588B90(unknown, g_queue, &g_messages[0], 0), 0);
    assert_null(gsys_GetMsg_588D30(g_queue));
    assert_null(gsys_GetMsg_588D30(unknown));
    assert_null(gsys_WaitMsg_588DF0(unknown));
    assert_int_equal(gsys_PutbackMsg_588E50(unknown, &g_messages[0]), 0);
}

static void test_gsys_SendMsg_full_queue_keeps_its_messages(void **state)
{
    (void)state;
    fill_queue();
    assert_int_equal(send_message(TEST_CAPACITY, 0), 0);

    for (int i = 0; i < TEST_CAPACITY; ++i)
    {
        assert_next_message(i);
    }

    assert_null(gsys_GetMsg_588D30(g_queue));
}

/* Nobody else takes a message out of the queue, so waiting for room would not end. */
static void test_gsys_SendMsg_does_not_wait_for_its_own_queue(void **state)
{
    (void)state;
    fill_queue();
    assert_int_equal(
        gsys_SendMsg_588B90(g_queue, g_queue, &g_messages[TEST_CAPACITY], GSYS_SEND_MSG_FLAG_RETRY_ON_FULL), 0);
    assert_next_message(0);
}

static DWORD WINAPI send_and_wait_for_room(LPVOID parameter)
{
    (void)parameter;
    return (DWORD)send_message(TEST_CAPACITY, GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);
}

static void test_gsys_SendMsg_with_the_flag_waits_for_room(void **state)
{
    HANDLE sender;
    DWORD result = 0;

    (void)state;
    fill_queue();
    sender = CreateThread(NULL, 0, send_and_wait_for_room, NULL, 0, NULL);
    assert_non_null(sender);
    assert_int_equal(WaitForSingleObject(sender, 50), WAIT_TIMEOUT);

    /* Other calls work while it waits. */
    assert_next_message(0);
    assert_int_equal(WaitForSingleObject(sender, TEST_WAIT_MS), WAIT_OBJECT_0);
    assert_true(GetExitCodeThread(sender, &result));
    CloseHandle(sender);
    assert_int_equal(result, 1);

    for (int i = 1; i <= TEST_CAPACITY; ++i)
    {
        assert_next_message(i);
    }
}

static void test_gsys_SendMsg_without_signal_is_not_in_the_queue(void **state)
{
    HANDLE semaphore = open_semaphore("SM", g_queue);

    (void)state;
    assert_non_null(semaphore);
    assert_true(ReleaseSemaphore(semaphore, TEST_CAPACITY, NULL));
    assert_int_equal(send_message(0, 0), 0);
    CloseHandle(semaphore);
    assert_null(gsys_GetMsg_588D30(g_queue));
}

static void test_gsys_GetMsg_lowers_the_semaphore(void **state)
{
    (void)state;
    assert_int_equal(send_message(0, 0), 1);
    assert_int_equal(send_message(1, 0), 1);
    assert_int_equal(count_signals(), 2);
    assert_next_message(0);
    assert_int_equal(count_signals(), 1);
    assert_ptr_equal(gsys_WaitMsg_588DF0(g_queue), &g_messages[1]);
    assert_int_equal(count_signals(), 0);
}

static DWORD WINAPI wait_for_message(LPVOID parameter)
{
    *(struct gsys_job_message **)parameter = gsys_WaitMsg_588DF0(g_queue);
    return 0;
}

/* Something else raised the semaphore, so there is a signal without a message. */
static void test_gsys_WaitMsg_waits_for_a_message(void **state)
{
    struct gsys_job_message *message = NULL;
    HANDLE semaphore = open_semaphore("SM", g_queue);
    HANDLE receiver;

    (void)state;
    assert_non_null(semaphore);
    assert_true(ReleaseSemaphore(semaphore, 1, NULL));
    CloseHandle(semaphore);
    receiver = CreateThread(NULL, 0, wait_for_message, &message, 0, NULL);
    assert_non_null(receiver);
    assert_int_equal(WaitForSingleObject(receiver, 50), WAIT_TIMEOUT);
    assert_int_equal(send_message(3, 0), 1);
    assert_int_equal(WaitForSingleObject(receiver, TEST_WAIT_MS), WAIT_OBJECT_0);
    CloseHandle(receiver);
    assert_ptr_equal(message, &g_messages[3]);
}

/* gsys_PutbackMsg_588E50 */

static void test_gsys_PutbackMsg_appends_the_message(void **state)
{
    (void)state;
    assert_int_equal(send_message(0, 0), 1);
    assert_int_equal(send_message(1, 0), 1);
    assert_int_equal(gsys_PutbackMsg_588E50(g_queue, gsys_WaitMsg_588DF0(g_queue)), 1);
    assert_next_message(1);
    assert_next_message(0);
}

static void test_gsys_PutbackMsg_full_queue_fails(void **state)
{
    (void)state;
    fill_queue();
    assert_int_equal(gsys_PutbackMsg_588E50(g_queue, &g_messages[TEST_CAPACITY]), 0);
    assert_next_message(0);
}

/* Several senders at a time */

#define TEST_SENDERS 3
#define TEST_MESSAGES_PER_SENDER 5000
#define TEST_LONG_QUEUE 60

struct test_sender
{
    int number;
    struct gsys_job_message messages[TEST_MESSAGES_PER_SENDER];
};

static struct test_sender g_senders[TEST_SENDERS];

/* Free places of the queue, so that the senders do not fill it. */
static HANDLE g_room;

static DWORD WINAPI send_many(LPVOID parameter)
{
    struct test_sender *sender = parameter;

    for (int i = 0; i < TEST_MESSAGES_PER_SENDER; ++i)
    {
        sender->messages[i].thread_id = sender->number;
        sender->messages[i].result = i;
        WaitForSingleObject(g_room, INFINITE);

        if (gsys_SendMsg_588B90(test_gsys_Thread(), g_queue, &sender->messages[i], 0) != 1)
        {
            return 1;
        }
    }

    return 0;
}

static int create_long_queue(void **state)
{
    (void)state;
    g_queue = create_thread(TEST_LONG_QUEUE, return_at_once);
    g_room = CreateSemaphoreA(NULL, TEST_LONG_QUEUE, TEST_LONG_QUEUE, NULL);
    return g_queue != 0 && g_room != NULL ? 0 : -1;
}

/* No message is lost or comes twice, and those of a sender stay in order. */
static void test_gsys_messages_of_several_senders_all_come(void **state)
{
    HANDLE threads[TEST_SENDERS];
    int next[TEST_SENDERS] = {0};

    (void)state;

    for (int i = 0; i < TEST_SENDERS; ++i)
    {
        g_senders[i].number = i;
        threads[i] = CreateThread(NULL, 0, send_many, &g_senders[i], 0, NULL);
        assert_non_null(threads[i]);
    }

    for (int i = 0; i < TEST_SENDERS * TEST_MESSAGES_PER_SENDER; ++i)
    {
        struct gsys_job_message *message = gsys_WaitMsg_588DF0(g_queue);

        assert_non_null(message);
        assert_int_equal(message->result, next[message->thread_id]);
        ++next[message->thread_id];
        ReleaseSemaphore(g_room, 1, NULL);
    }

    assert_null(gsys_GetMsg_588D30(g_queue));

    for (int i = 0; i < TEST_SENDERS; ++i)
    {
        DWORD failed = 1;

        assert_int_equal(WaitForSingleObject(threads[i], TEST_WAIT_MS), WAIT_OBJECT_0);
        assert_true(GetExitCodeThread(threads[i], &failed));
        assert_int_equal(failed, 0);
        CloseHandle(threads[i]);
    }

    CloseHandle(g_room);
}

/* gsys_CreateThread_5887D0, gsys_DeleteThread_588A70 */

static void assert_no_semaphores(int thread)
{
    assert_null(open_semaphore("SA", thread));
    assert_null(open_semaphore("SM", thread));
}

/* There is no room for a stack of this size. */
static void test_gsys_CreateThread_that_fails_keeps_nothing(void **state)
{
    int before = create_thread(1, return_at_once);
    int free_memory;
    int after;

    (void)state;
    assert_int_equal(gsys_DeleteThread_588A70(before), 1);
    free_memory = gsys_GetCurrentFreeMemory_584B00();
    assert_int_equal(gsys_CreateThread_5887D0(1, 0x7FFF0000, GSYS_THREAD_PRIORITY_NORMAL, return_at_once), 0);

    /* Threads are numbered in order. */
    assert_no_semaphores(before + 1);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    after = create_thread(1, return_at_once);
    assert_int_equal(after, before + 2);
    assert_int_equal(gsys_DeleteThread_588A70(after), 1);
}

/* @p ready is set, or 50 ms are over, before the thread is removed. */
static void check_delete(LPTHREAD_START_ROUTINE routine, HANDLE ready)
{
    DWORD handles = count_handles();
    int free_memory = gsys_GetCurrentFreeMemory_584B00();
    int thread = create_thread(1, routine);

    assert_int_not_equal(thread, 0);
    assert_int_equal(gsys_StartThread_5889E0(thread), 1);
    assert_int_equal(gsys_StartThread_5889E0(thread), 0);

    if (ready != NULL)
    {
        assert_int_equal(WaitForSingleObject(ready, TEST_WAIT_MS), WAIT_OBJECT_0);
    }
    else
    {
        Sleep(50);
    }

    assert_int_equal(gsys_DeleteThread_588A70(thread), 1);
    assert_int_equal(gsys_DeleteThread_588A70(thread), 0);
    assert_no_semaphores(thread);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), free_memory);
    assert_int_equal(count_handles(), handles);
}

static void test_gsys_DeleteThread_that_has_ended(void **state)
{
    (void)state;
    check_delete(return_at_once, NULL);
}

/* The thread must run first: one that is terminated while it starts can keep locks of Windows, and the program hangs. */
static void test_gsys_DeleteThread_that_does_not_end(void **state)
{
    (void)state;
    g_sleeps = CreateEventA(NULL, TRUE, FALSE, NULL);
    assert_non_null(g_sleeps);
    check_delete(sleep_forever, g_sleeps);
    CloseHandle(g_sleeps);
}

/* gsys_log_588F60 */

/* The lines of these tests go to the sink, not to the output of the program. */
static int g_output = -1;

static int hide_output(void **state)
{
    FILE *file;

    (void)state;
    fflush(stdout);
    g_output = _dup(_fileno(stdout));

    return g_output >= 0 && freopen_s(&file, "NUL", "w", stdout) == 0 ? 0 : -1;
}

static int show_output(void **state)
{
    (void)state;
    gsys_SetLogSink(NULL);
    fflush(stdout);
    _dup2(g_output, _fileno(stdout));
    _close(g_output);

    return 0;
}

#define TEST_LOG_LENGTH 1000
#define TEST_LOG_LINES 3000

static volatile LONG g_mixed_lines;
static volatile LONG g_lines;

/* Every line of the test holds one character only. */
static void check_line(const char *text)
{
    size_t length = strlen(text);

    InterlockedIncrement(&g_lines);

    if (length != TEST_LOG_LENGTH || strspn(text, (char[2]){text[0], '\0'}) != length)
    {
        InterlockedIncrement(&g_mixed_lines);
    }
}

static DWORD WINAPI log_lines(LPVOID parameter)
{
    char line[TEST_LOG_LENGTH + 1];

    memset(line, *(const char *)parameter, TEST_LOG_LENGTH);
    line[TEST_LOG_LENGTH] = '\0';

    for (int i = 0; i < TEST_LOG_LINES; ++i)
    {
        gsys_log_588F60("%s", line);
    }

    return 0;
}

static void test_gsys_log_lines_of_two_threads_do_not_mix(void **state)
{
    HANDLE thread;

    (void)state;
    gsys_SetLogSink(check_line);
    thread = CreateThread(NULL, 0, log_lines, "a", 0, NULL);
    log_lines("b");
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    assert_int_equal(g_lines, 2 * TEST_LOG_LINES);
    assert_int_equal(g_mixed_lines, 0);
}

static size_t g_line_length;

static void measure_line(const char *text)
{
    g_line_length = strlen(text);
}

static void test_gsys_log_cuts_a_long_line(void **state)
{
    (void)state;
    gsys_SetLogSink(measure_line);
    gsys_log_588F60("%3000d", 1);
    assert_int_equal(g_line_length, 2047);
}

#define TEST_QUEUE(test) cmocka_unit_test_setup_teardown(test, create_queue, delete_queue)

int main(void)
{
    const struct CMUnitTest gsys_thread_tests[] = {
        TEST_QUEUE(test_gsys_messages_come_in_order),
        TEST_QUEUE(test_gsys_SendMsg_numbers_the_messages),
        TEST_QUEUE(test_gsys_SendMsg_unknown_thread_fails),
        TEST_QUEUE(test_gsys_SendMsg_full_queue_keeps_its_messages),
        TEST_QUEUE(test_gsys_SendMsg_does_not_wait_for_its_own_queue),
        TEST_QUEUE(test_gsys_SendMsg_with_the_flag_waits_for_room),
        TEST_QUEUE(test_gsys_SendMsg_without_signal_is_not_in_the_queue),
        TEST_QUEUE(test_gsys_GetMsg_lowers_the_semaphore),
        TEST_QUEUE(test_gsys_WaitMsg_waits_for_a_message),
        TEST_QUEUE(test_gsys_PutbackMsg_appends_the_message),
        TEST_QUEUE(test_gsys_PutbackMsg_full_queue_fails),
        cmocka_unit_test_setup_teardown(test_gsys_messages_of_several_senders_all_come, create_long_queue,
                                        delete_queue),
        cmocka_unit_test(test_gsys_CreateThread_that_fails_keeps_nothing),
        cmocka_unit_test(test_gsys_DeleteThread_that_has_ended),
        cmocka_unit_test(test_gsys_DeleteThread_that_does_not_end),
        cmocka_unit_test_setup_teardown(test_gsys_log_lines_of_two_threads_do_not_mix, hide_output, show_output),
        cmocka_unit_test_setup_teardown(test_gsys_log_cuts_a_long_line, hide_output, show_output),
    };

    return cmocka_run_group_tests(gsys_thread_tests, group_setup, group_teardown);
}
