#define _GNU_SOURCE
#include <pthread.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <time.h>
#include "port.h"
#include "kernel_internal.h"
#include "rtos.h"

typedef struct {
    pthread_t       thread;
    pthread_cond_t  cond;
    bool            started;
    bool            exited;
} posix_context_t;

static pthread_mutex_t  s_kernel_mutex;
static pthread_t        s_tick_thread;
static volatile bool    s_tick_thread_running = false;

static void* prv_task_runner(void *arg) {
    rtos_tcb_t *tcb = (rtos_tcb_t *)arg;
    posix_context_t *ctx = (posix_context_t *)tcb->port_handle;

    pthread_mutex_lock(&s_kernel_mutex);

    /* Wait until this task is selected by the scheduler */
    while (!g_scheduler_running || g_current_task != tcb) {
        pthread_cond_wait(&ctx->cond, &s_kernel_mutex);
    }

    /* Run the user task function */
    pthread_mutex_unlock(&s_kernel_mutex);
    tcb->func(tcb->arg);

    /* If task exits, clean it up */
    rtos_task_delete(tcb);
    return NULL;
}

static void* prv_tick_runner(void *arg) {
    (void)arg;
    const unsigned long interval_us = 1000000UL / RTOS_CONFIG_TICK_RATE_HZ;

    while (s_tick_thread_running) {
        usleep(interval_us);
        kernel_tick_step();
    }
    return NULL;
}

void port_init(void) {
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&s_kernel_mutex, &attr);
    pthread_mutexattr_destroy(&attr);
}

void port_start_scheduler(void) {
    s_tick_thread_running = true;
    pthread_create(&s_tick_thread, NULL, prv_tick_runner, NULL);

    pthread_mutex_lock(&s_kernel_mutex);
    if (g_current_task != NULL && g_current_task->port_handle != NULL) {
        posix_context_t *ctx = (posix_context_t *)g_current_task->port_handle;
        pthread_cond_signal(&ctx->cond);
    }
    pthread_mutex_unlock(&s_kernel_mutex);

    /* Main thread monitors or waits indefinitely */
    pthread_join(s_tick_thread, NULL);
}

rtos_status_t port_task_context_create(struct rtos_tcb *tcb) {
    if (tcb == NULL) return RTOS_ERR_PARAM;

    posix_context_t *ctx = (posix_context_t *)malloc(sizeof(posix_context_t));
    if (ctx == NULL) return RTOS_ERR_NOMEM;

    pthread_cond_init(&ctx->cond, NULL);
    ctx->started = false;
    ctx->exited = false;
    tcb->port_handle = ctx;

    int ret = pthread_create(&ctx->thread, NULL, prv_task_runner, tcb);
    if (ret != 0) {
        pthread_cond_destroy(&ctx->cond);
        free(ctx);
        tcb->port_handle = NULL;
        return RTOS_ERR_RESOURCE;
    }

    return RTOS_OK;
}

void port_task_context_destroy(struct rtos_tcb *tcb) {
    if (tcb == NULL || tcb->port_handle == NULL) return;

    posix_context_t *ctx = (posix_context_t *)tcb->port_handle;
    pthread_t thread = ctx->thread;
    bool is_self = pthread_equal(pthread_self(), thread);

    pthread_cond_destroy(&ctx->cond);
    free(ctx);
    tcb->port_handle = NULL;

    if (!is_self) {
        pthread_cancel(thread);
        pthread_join(thread, NULL);
    }
}

void port_switch_context(struct rtos_tcb *old_tcb, struct rtos_tcb *new_tcb) {
    if (new_tcb != NULL && new_tcb->port_handle != NULL) {
        posix_context_t *new_ctx = (posix_context_t *)new_tcb->port_handle;
        pthread_cond_signal(&new_ctx->cond);
    }

    if (old_tcb != NULL && old_tcb->port_handle != NULL) {
        posix_context_t *old_ctx = (posix_context_t *)old_tcb->port_handle;
        if (pthread_equal(pthread_self(), old_ctx->thread)) {
            while (g_current_task != old_tcb && g_scheduler_running) {
                pthread_cond_wait(&old_ctx->cond, &s_kernel_mutex);
            }
        }
    }
}

void port_enter_critical(void) {
    pthread_mutex_lock(&s_kernel_mutex);
}

void port_exit_critical(void) {
    pthread_mutex_unlock(&s_kernel_mutex);
}

void port_idle_wait(void) {
    /* Release CPU slice in host simulator */
    usleep(1000);
}
