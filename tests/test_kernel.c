#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "rtos.h"
#include "kernel_internal.h"

static int s_tests_passed = 0;
static int s_tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { \
        printf("  [\033[32mPASS\033[0m] %s\n", msg); \
        s_tests_passed++; \
    } else { \
        printf("  [\033[31mFAIL\033[0m] %s (Line %d)\n", msg, __LINE__); \
        s_tests_failed++; \
    } \
} while (0)

static void test_task_worker(void *arg) {
    (void)arg;
    printf("\n=== Running NovaRTOS Kernel Verification Suite ===\n\n");

    /* -------------------------------------------------------------
     * Test 1: Tick conversion and delay
     * ------------------------------------------------------------- */
    printf("[1/4] Testing Timing & Delay Subsystem...\n");
    uint32_t ticks_for_100ms = rtos_ms_to_ticks(100);
    TEST_ASSERT(ticks_for_100ms == 10, "100ms converts to 10 ticks @ 100Hz");

    uint32_t t_start = rtos_get_tick_count();
    rtos_delay_ms(80);
    uint32_t t_elapsed = rtos_get_tick_count() - t_start;
    TEST_ASSERT(t_elapsed >= 7 && t_elapsed <= 12, "rtos_delay_ms accurately pauses task execution");

    /* -------------------------------------------------------------
     * Test 2: Message Queue Operations
     * ------------------------------------------------------------- */
    printf("\n[2/4] Testing FIFO Queue IPC...\n");
    rtos_queue_t q = NULL;
    rtos_status_t res = rtos_queue_create(&q, 3, sizeof(int));
    TEST_ASSERT(res == RTOS_OK && q != NULL, "rtos_queue_create allocates queue");

    int item1 = 101, item2 = 202, item3 = 303, item4 = 404;
    TEST_ASSERT(rtos_queue_send(q, &item1, RTOS_NO_WAIT) == RTOS_OK, "Queue send #1");
    TEST_ASSERT(rtos_queue_send(q, &item2, RTOS_NO_WAIT) == RTOS_OK, "Queue send #2");
    TEST_ASSERT(rtos_queue_send(q, &item3, RTOS_NO_WAIT) == RTOS_OK, "Queue send #3");
    TEST_ASSERT(rtos_queue_count(q) == 3, "Queue count matches capacity (3/3)");
    TEST_ASSERT(rtos_queue_send(q, &item4, RTOS_NO_WAIT) == RTOS_ERR_TIMEOUT, "Queue send when full returns timeout");

    int out_val = 0;
    TEST_ASSERT(rtos_queue_receive(q, &out_val, RTOS_NO_WAIT) == RTOS_OK && out_val == 101, "FIFO receive item 1");
    TEST_ASSERT(rtos_queue_receive(q, &out_val, RTOS_NO_WAIT) == RTOS_OK && out_val == 202, "FIFO receive item 2");
    TEST_ASSERT(rtos_queue_receive(q, &out_val, RTOS_NO_WAIT) == RTOS_OK && out_val == 303, "FIFO receive item 3");
    TEST_ASSERT(rtos_queue_count(q) == 0, "Queue is empty after 3 receives");
    TEST_ASSERT(rtos_queue_receive(q, &out_val, RTOS_NO_WAIT) == RTOS_ERR_TIMEOUT, "Queue receive on empty returns timeout");
    rtos_queue_delete(q);

    /* -------------------------------------------------------------
     * Test 3: Mutex & Recursive Locking
     * ------------------------------------------------------------- */
    printf("\n[3/4] Testing Recursive Mutex...\n");
    rtos_mutex_t m = NULL;
    TEST_ASSERT(rtos_mutex_create(&m) == RTOS_OK && m != NULL, "rtos_mutex_create creates mutex");
    TEST_ASSERT(rtos_mutex_lock(m, RTOS_NO_WAIT) == RTOS_OK, "Initial mutex acquisition succeeds");
    TEST_ASSERT(rtos_mutex_lock(m, RTOS_NO_WAIT) == RTOS_OK, "Recursive mutex lock succeeds");
    TEST_ASSERT(rtos_mutex_unlock(m) == RTOS_OK, "First recursive unlock succeeds");
    TEST_ASSERT(rtos_mutex_unlock(m) == RTOS_OK, "Second unlock fully releases mutex");
    TEST_ASSERT(rtos_mutex_unlock(m) == RTOS_ERR_RESOURCE, "Third unlock returns error (not locked)");
    rtos_mutex_delete(m);

    /* -------------------------------------------------------------
     * Test 4: Counting Semaphore
     * ------------------------------------------------------------- */
    printf("\n[4/4] Testing Counting Semaphore...\n");
    rtos_sem_t sem = NULL;
    TEST_ASSERT(rtos_sem_create(&sem, 2, 1) == RTOS_OK, "Semaphore create max 2, initial 1");
    TEST_ASSERT(rtos_sem_wait(sem, RTOS_NO_WAIT) == RTOS_OK, "Take initial token succeeds");
    TEST_ASSERT(rtos_sem_wait(sem, RTOS_NO_WAIT) == RTOS_ERR_TIMEOUT, "Take token when count is 0 times out");
    TEST_ASSERT(rtos_sem_signal(sem) == RTOS_OK, "Signal token #1");
    TEST_ASSERT(rtos_sem_signal(sem) == RTOS_OK, "Signal token #2");
    TEST_ASSERT(rtos_sem_signal(sem) == RTOS_ERR_RESOURCE, "Signal token past max capacity returns error");
    TEST_ASSERT(rtos_sem_wait(sem, RTOS_NO_WAIT) == RTOS_OK, "Wait token #1 succeeds");
    TEST_ASSERT(rtos_sem_wait(sem, RTOS_NO_WAIT) == RTOS_OK, "Wait token #2 succeeds");
    rtos_sem_delete(sem);

    /* -------------------------------------------------------------
     * Summary
     * ------------------------------------------------------------- */
    printf("\n=====================================================\n");
    printf(" Results: %d passed, %d failed\n", s_tests_passed, s_tests_failed);
    printf("=====================================================\n");

    exit(s_tests_failed > 0 ? 1 : 0);
}

#include "bsp.h"

int main(void) {
    bsp_init();
    rtos_init();
    rtos_task_create(NULL, "TestRunner", test_task_worker, NULL, RTOS_PRIO_HIGH, 4096);
    rtos_start();
    return 0;
}
