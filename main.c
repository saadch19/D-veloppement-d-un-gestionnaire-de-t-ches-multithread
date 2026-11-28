#include "thread_pool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>

/**
 * Custom task execution function for demonstration.
 * Simulates different types of work based on task ID.
 */
void custom_task_execute(void *arg) {
    int *task_num = (int *)arg;
    printf("[Worker %lu] Custom task #%d executing...\n", pthread_self(), *task_num);
    
    // Simulate variable work duration using nanosleep
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = (rand() % 300 + 100) * 1000000L; // 100-400ms in nanoseconds
    nanosleep(&ts, NULL);
    
    printf("[Worker %lu] Custom task #%d completed\n", pthread_self(), *task_num);
    free(task_num);
}

/**
 * Simple task that just prints its payload.
 */
void print_task_execute(void *arg) {
    char *msg = (char *)arg;
    printf("[Worker %lu] %s\n", pthread_self(), msg);
    struct timespec ts = {0, 50000000L}; // 50ms
    nanosleep(&ts, NULL);
    free(msg);
}

int main(int argc, char *argv[]) {
    // Default configuration
    int num_workers = 4;
    int queue_capacity = 10;
    int num_tasks = 20;

    // Parse command line arguments
    if (argc > 1) num_workers = atoi(argv[1]);
    if (argc > 2) queue_capacity = atoi(argv[2]);
    if (argc > 3) num_tasks = atoi(argv[3]);

    // Validate arguments
    if (num_workers <= 0) num_workers = 4;
    if (queue_capacity <= 0) queue_capacity = 10;
    if (num_tasks <= 0) num_tasks = 20;

    printf("=== Multithreaded Task Manager Demo ===\n");
    printf("Workers: %d, Queue Capacity: %d, Tasks: %d\n\n", 
           num_workers, queue_capacity, num_tasks);

    // Initialize random seed for demo variation
    srand(time(NULL));

    // Create thread pool
    thread_pool_t pool;
    if (thread_pool_init(&pool, num_workers, queue_capacity) != 0) {
        fprintf(stderr, "Failed to initialize thread pool\n");
        return EXIT_FAILURE;
    }

    // Submit tasks to the pool
    printf("Submitting %d tasks...\n\n", num_tasks);
    for (int i = 0; i < num_tasks; i++) {
        task_t task = {0};
        task.task_id = i + 1;

        // Alternate between different task types for demonstration
        if (i % 3 == 0) {
            // Custom task with function pointer
            int *num = malloc(sizeof(int));
            *num = i + 1;
            task.execute = custom_task_execute;
            task.arg = num;
            task.payload = NULL;
        } else if (i % 3 == 1) {
            // Simple print task
            char *msg = malloc(64);
            snprintf(msg, 64, "Print task #%d: Hello from main thread!", i + 1);
            task.execute = print_task_execute;
            task.arg = msg;
            task.payload = NULL;
        } else {
            // Default payload-only task (handled by worker_routine)
            task.payload = malloc(64);
            snprintf(task.payload, 64, "Payload task #%d data", i + 1);
            task.execute = NULL;
            task.arg = NULL;
        }

        if (thread_pool_submit(&pool, &task) != 0) {
            fprintf(stderr, "Failed to submit task %d\n", i + 1);
            // Clean up task memory on failure
            free(task.payload);
            free(task.arg);
        }

        // Small delay to simulate task arrival over time
        if (i % 5 == 4) {
            struct timespec ts = {0, 10000000L}; // 10ms
            nanosleep(&ts, NULL);
        }
    }

    printf("\nAll tasks submitted. Waiting for completion...\n\n");

    // Wait for queue to drain
    while (thread_pool_pending_tasks(&pool) > 0) {
        printf("Pending tasks: %d\n", thread_pool_pending_tasks(&pool));
        struct timespec ts = {0, 200000000L}; // 200ms
        nanosleep(&ts, NULL);
    }

    printf("\nAll tasks completed. Shutting down thread pool...\n\n");

    // Graceful shutdown
    thread_pool_destroy(&pool);

    printf("=== Demo completed successfully ===\n");
    return EXIT_SUCCESS;
}