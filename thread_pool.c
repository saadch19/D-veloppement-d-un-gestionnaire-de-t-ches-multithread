#include "thread_pool.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

/**
 * Worker thread routine.
 * Continuously dequeues tasks from the shared queue and executes them.
 * Exits when shutdown is requested and queue is empty.
 */
void *worker_routine(void *arg) {
    thread_pool_t *pool = (thread_pool_t *)arg;
    task_t task;

    while (1) {
        // Dequeue a task (blocks until task available or shutdown)
        int ret = task_queue_dequeue(&pool->task_queue, &task);
        
        if (ret != 0) {
            // Shutdown requested and queue empty - exit thread
            break;
        }

        // Execute the task if it has an execute function
        if (task.execute) {
            task.execute(task.arg);
        } else if (task.payload) {
            // Default demonstration: print the payload
            printf("[Worker %lu] Executing task %d: %s\n", 
                   pthread_self(), task.task_id, task.payload);
            // Simulate work
            struct timespec ts = {0, 100000000L}; // 100ms
            nanosleep(&ts, NULL);
        }

        // Free task payload if it was allocated
        free(task.payload);
        task.payload = NULL;
    }

    printf("[Worker %lu] Exiting\n", pthread_self());
    return NULL;
}

int thread_pool_init(thread_pool_t *pool, int num_workers, int queue_capacity) {
    if (!pool || num_workers <= 0 || queue_capacity <= 0) {
        fprintf(stderr, "thread_pool_init: invalid arguments\n");
        return -1;
    }

    // Initialize task queue
    if (task_queue_init(&pool->task_queue, queue_capacity) != 0) {
        fprintf(stderr, "thread_pool_init: task_queue_init failed\n");
        return -1;
    }

    // Allocate worker thread array
    pool->workers = calloc(num_workers, sizeof(pthread_t));
    if (!pool->workers) {
        perror("thread_pool_init: calloc failed");
        task_queue_destroy(&pool->task_queue);
        return -1;
    }

    pool->num_workers = num_workers;
    pool->shutdown_requested = false;
    pool->joined = false;

    if (pthread_mutex_init(&pool->lifecycle_mutex, NULL) != 0) {
        perror("thread_pool_init: pthread_mutex_init failed");
        free(pool->workers);
        task_queue_destroy(&pool->task_queue);
        return -1;
    }

    // Create worker threads
    for (int i = 0; i < num_workers; i++) {
        if (pthread_create(&pool->workers[i], NULL, worker_routine, pool) != 0) {
            perror("thread_pool_init: pthread_create failed");
            // Clean up already created threads
            pool->shutdown_requested = true;
            task_queue_shutdown(&pool->task_queue);
            for (int j = 0; j < i; j++) {
                pthread_join(pool->workers[j], NULL);
            }
            pthread_mutex_destroy(&pool->lifecycle_mutex);
            free(pool->workers);
            task_queue_destroy(&pool->task_queue);
            return -1;
        }
    }

    printf("Thread pool initialized with %d workers, queue capacity %d\n",
           num_workers, queue_capacity);
    return 0;
}

int thread_pool_submit(thread_pool_t *pool, const task_t *task) {
    if (!pool || !task) return -1;

    pthread_mutex_lock(&pool->lifecycle_mutex);
    if (pool->shutdown_requested) {
        pthread_mutex_unlock(&pool->lifecycle_mutex);
        return -1;
    }
    pthread_mutex_unlock(&pool->lifecycle_mutex);

    return task_queue_enqueue(&pool->task_queue, task);
}

void thread_pool_shutdown(thread_pool_t *pool) {
    if (!pool) return;

    pthread_mutex_lock(&pool->lifecycle_mutex);
    if (pool->shutdown_requested) {
        pthread_mutex_unlock(&pool->lifecycle_mutex);
        return;
    }
    pool->shutdown_requested = true;
    pthread_mutex_unlock(&pool->lifecycle_mutex);

    // Signal all workers to wake up and check shutdown flag
    task_queue_shutdown(&pool->task_queue);
    printf("Thread pool shutdown requested\n");
}

void thread_pool_join(thread_pool_t *pool) {
    if (!pool) return;

    pthread_mutex_lock(&pool->lifecycle_mutex);
    if (pool->joined) {
        pthread_mutex_unlock(&pool->lifecycle_mutex);
        return;
    }
    pool->joined = true;
    pthread_mutex_unlock(&pool->lifecycle_mutex);

    // Wait for all worker threads to finish
    for (int i = 0; i < pool->num_workers; i++) {
        pthread_join(pool->workers[i], NULL);
    }

    // Clean up resources
    pthread_mutex_destroy(&pool->lifecycle_mutex);
    free(pool->workers);
    pool->workers = NULL;
    task_queue_destroy(&pool->task_queue);
    printf("Thread pool joined and cleaned up\n");
}

void thread_pool_destroy(thread_pool_t *pool) {
    if (!pool) return;
    thread_pool_shutdown(pool);
    thread_pool_join(pool);
}

int thread_pool_num_workers(const thread_pool_t *pool) {
    return pool ? pool->num_workers : 0;
}

int thread_pool_pending_tasks(const thread_pool_t *pool) {
    return pool ? task_queue_size((task_queue_t *)&pool->task_queue) : 0;
}