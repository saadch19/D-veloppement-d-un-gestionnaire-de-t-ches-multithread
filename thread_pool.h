#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include "task_queue.h"
#include <pthread.h>

/**
 * Structure representing the thread pool manager.
 * Contains worker threads, task queue, and synchronization for lifecycle management.
 */
typedef struct {
    pthread_t *workers;       // Array of worker thread IDs
    int num_workers;          // Number of worker threads
    task_queue_t task_queue;  // Shared task queue
    pthread_mutex_t lifecycle_mutex; // Protects shutdown/join state
    bool shutdown_requested;  // Flag indicating shutdown has been requested
    bool joined;              // Flag indicating threads have been joined
} thread_pool_t;

/**
 * Function signature for worker thread routine.
 * @param arg Pointer to thread_pool_t instance
 * @return NULL
 */
void *worker_routine(void *arg);

/**
 * Initialize the thread pool with given number of workers and queue capacity.
 * Creates worker threads and initializes the task queue.
 * @param pool Pointer to thread_pool_t structure to initialize
 * @param num_workers Number of worker threads to create
 * @param queue_capacity Maximum capacity of the task queue
 * @return 0 on success, -1 on failure
 */
int thread_pool_init(thread_pool_t *pool, int num_workers, int queue_capacity);

/**
 * Submit a task to the thread pool for execution.
 * Adds task to the shared queue; a worker thread will pick it up.
 * @param pool Pointer to thread pool
 * @param task Task to submit
 * @return 0 on success, -1 on failure (e.g., pool is shutting down)
 */
int thread_pool_submit(thread_pool_t *pool, const task_t *task);

/**
 * Request graceful shutdown of the thread pool.
 * Signals all workers to finish current tasks and exit.
 * Does not wait for threads to terminate.
 * @param pool Pointer to thread pool
 */
void thread_pool_shutdown(thread_pool_t *pool);

/**
 * Wait for all worker threads to terminate and clean up resources.
 * Must be called after thread_pool_shutdown().
 * @param pool Pointer to thread pool
 */
void thread_pool_join(thread_pool_t *pool);

/**
 * Convenience function: shutdown and join in one call.
 * @param pool Pointer to thread pool
 */
void thread_pool_destroy(thread_pool_t *pool);

/**
 * Get the number of worker threads in the pool.
 * @param pool Pointer to thread pool
 * @return Number of workers
 */
int thread_pool_num_workers(const thread_pool_t *pool);

/**
 * Get the current number of pending tasks in the queue.
 * @param pool Pointer to thread pool
 * @return Number of queued tasks
 */
int thread_pool_pending_tasks(const thread_pool_t *pool);

#endif // THREAD_POOL_H