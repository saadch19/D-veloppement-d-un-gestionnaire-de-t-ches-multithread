#ifndef TASK_QUEUE_H
#define TASK_QUEUE_H

#include <pthread.h>
#include <stdbool.h>

/**
 * Structure representing a task to be executed by worker threads.
 * In a real application, this would contain function pointers and arguments.
 * For this demonstration, we use a simple integer task ID and a payload string.
 */
typedef struct {
    int task_id;
    char *payload;
    void (*execute)(void *arg);
    void *arg;
} task_t;

/**
 * Thread-safe task queue using a circular buffer.
 * Protected by a mutex and condition variables for producer-consumer synchronization.
 */
typedef struct {
    task_t *buffer;          // Circular buffer storage
    int capacity;            // Maximum number of tasks in queue
    int size;                // Current number of tasks in queue
    int head;                // Index of next task to dequeue
    int tail;                // Index of next slot to enqueue
    pthread_mutex_t mutex;   // Mutex protecting all queue fields
    pthread_cond_t not_empty; // Signaled when queue goes from empty to non-empty
    pthread_cond_t not_full;  // Signaled when queue goes from full to non-full
    bool shutdown;           // Flag indicating queue is shutting down
} task_queue_t;

/**
 * Initialize the task queue with given capacity.
 * @param queue Pointer to queue structure to initialize
 * @param capacity Maximum number of tasks the queue can hold
 * @return 0 on success, -1 on failure
 */
int task_queue_init(task_queue_t *queue, int capacity);

/**
 * Destroy the task queue and free all resources.
 * @param queue Pointer to queue structure to destroy
 */
void task_queue_destroy(task_queue_t *queue);

/**
 * Add a task to the queue (producer).
 * Blocks if queue is full until space becomes available or shutdown is requested.
 * @param queue Pointer to queue structure
 * @param task Task to enqueue (copied into queue)
 * @return 0 on success, -1 if shutdown was requested
 */
int task_queue_enqueue(task_queue_t *queue, const task_t *task);

/**
 * Remove a task from the queue (consumer).
 * Blocks if queue is empty until a task becomes available or shutdown is requested.
 * @param queue Pointer to queue structure
 * @param task Output parameter to receive the dequeued task
 * @return 0 on success, -1 if shutdown was requested and queue is empty
 */
int task_queue_dequeue(task_queue_t *queue, task_t *task);

/**
 * Signal all waiting threads that the queue is shutting down.
 * Should be called before joining worker threads.
 * @param queue Pointer to queue structure
 */
void task_queue_shutdown(task_queue_t *queue);

/**
 * Check if the queue is empty (thread-safe).
 * @param queue Pointer to queue structure
 * @return true if empty, false otherwise
 */
bool task_queue_is_empty(task_queue_t *queue);

/**
 * Check if the queue is full (thread-safe).
 * @param queue Pointer to queue structure
 * @return true if full, false otherwise
 */
bool task_queue_is_full(task_queue_t *queue);

/**
 * Get current queue size (thread-safe).
 * @param queue Pointer to queue structure
 * @return Number of tasks currently in queue
 */
int task_queue_size(task_queue_t *queue);

#endif // TASK_QUEUE_H