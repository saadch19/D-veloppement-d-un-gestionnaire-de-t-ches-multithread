#include "task_queue.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

/**
 * Initialize the task queue with given capacity.
 * Allocates the circular buffer and initializes synchronization primitives.
 */
int task_queue_init(task_queue_t *queue, int capacity) {
    if (capacity <= 0) {
        fprintf(stderr, "task_queue_init: invalid capacity %d\n", capacity);
        return -1;
    }

    queue->buffer = calloc(capacity, sizeof(task_t));
    if (!queue->buffer) {
        perror("task_queue_init: calloc failed");
        return -1;
    }

    queue->capacity = capacity;
    queue->size = 0;
    queue->head = 0;
    queue->tail = 0;
    queue->shutdown = false;

    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        perror("task_queue_init: pthread_mutex_init failed");
        free(queue->buffer);
        return -1;
    }

    if (pthread_cond_init(&queue->not_empty, NULL) != 0) {
        perror("task_queue_init: pthread_cond_init (not_empty) failed");
        pthread_mutex_destroy(&queue->mutex);
        free(queue->buffer);
        return -1;
    }

    if (pthread_cond_init(&queue->not_full, NULL) != 0) {
        perror("task_queue_init: pthread_cond_init (not_full) failed");
        pthread_cond_destroy(&queue->not_empty);
        pthread_mutex_destroy(&queue->mutex);
        free(queue->buffer);
        return -1;
    }

    return 0;
}

/**
 * Destroy the task queue and free all resources.
 * Destroys synchronization primitives and frees the buffer.
 */
void task_queue_destroy(task_queue_t *queue) {
    if (!queue) return;

    // Free any remaining tasks in the queue (their payloads)
    for (int i = 0; i < queue->size; i++) {
        int idx = (queue->head + i) % queue->capacity;
        free(queue->buffer[idx].payload);
    }

    pthread_cond_destroy(&queue->not_full);
    pthread_cond_destroy(&queue->not_empty);
    pthread_mutex_destroy(&queue->mutex);
    free(queue->buffer);
    queue->buffer = NULL;
    queue->capacity = 0;
    queue->size = 0;
}

/**
 * Add a task to the queue (producer).
 * Waits on not_full condition if queue is full.
 * Returns -1 if shutdown was requested while waiting.
 */
int task_queue_enqueue(task_queue_t *queue, const task_t *task) {
    if (!queue || !task) return -1;

    pthread_mutex_lock(&queue->mutex);

    // Wait while queue is full and not shutting down
    while (queue->size == queue->capacity && !queue->shutdown) {
        pthread_cond_wait(&queue->not_full, &queue->mutex);
    }

    // If shutdown was requested, don't enqueue
    if (queue->shutdown) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }

    // Copy task into buffer at tail position
    queue->buffer[queue->tail] = *task;
    // Deep copy payload string if present
    if (task->payload) {
        queue->buffer[queue->tail].payload = strdup(task->payload);
    }
    queue->tail = (queue->tail + 1) % queue->capacity;
    queue->size++;

    // Signal that queue is no longer empty
    pthread_cond_signal(&queue->not_empty);
    pthread_mutex_unlock(&queue->mutex);

    return 0;
}

/**
 * Remove a task from the queue (consumer).
 * Waits on not_empty condition if queue is empty.
 * Returns -1 if shutdown was requested and queue is empty.
 */
int task_queue_dequeue(task_queue_t *queue, task_t *task) {
    if (!queue || !task) return -1;

    pthread_mutex_lock(&queue->mutex);

    // Wait while queue is empty and not shutting down
    while (queue->size == 0 && !queue->shutdown) {
        pthread_cond_wait(&queue->not_empty, &queue->mutex);
    }

    // If shutdown was requested and queue is empty, return -1
    if (queue->shutdown && queue->size == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }

    // Copy task from buffer at head position
    *task = queue->buffer[queue->head];
    // Clear the slot (payload ownership transferred to caller)
    queue->buffer[queue->head].payload = NULL;
    queue->head = (queue->head + 1) % queue->capacity;
    queue->size--;

    // Signal that queue is no longer full
    pthread_cond_signal(&queue->not_full);
    pthread_mutex_unlock(&queue->mutex);

    return 0;
}

/**
 * Signal all waiting threads that the queue is shutting down.
 * Broadcasts on both condition variables to wake all waiting producers and consumers.
 */
void task_queue_shutdown(task_queue_t *queue) {
    if (!queue) return;

    pthread_mutex_lock(&queue->mutex);
    queue->shutdown = true;
    // Wake all waiting threads (both producers and consumers)
    pthread_cond_broadcast(&queue->not_empty);
    pthread_cond_broadcast(&queue->not_full);
    pthread_mutex_unlock(&queue->mutex);
}

bool task_queue_is_empty(task_queue_t *queue) {
    if (!queue) return true;
    bool empty;
    pthread_mutex_lock(&queue->mutex);
    empty = (queue->size == 0);
    pthread_mutex_unlock(&queue->mutex);
    return empty;
}

bool task_queue_is_full(task_queue_t *queue) {
    if (!queue) return true;
    bool full;
    pthread_mutex_lock(&queue->mutex);
    full = (queue->size == queue->capacity);
    pthread_mutex_unlock(&queue->mutex);
    return full;
}

int task_queue_size(task_queue_t *queue) {
    if (!queue) return 0;
    int size;
    pthread_mutex_lock(&queue->mutex);
    size = queue->size;
    pthread_mutex_unlock(&queue->mutex);
    return size;
}