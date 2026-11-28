# Project Guide: Multithreaded Task Manager (Sujet 9)

This document explains the steps taken to create the project, including explanations of the code and what each part does.

## Project Overview

The project implements a **multithreaded task manager** using POSIX threads (pthreads) in C. It follows the producer-consumer pattern with a thread pool and a synchronized task queue.

## Directory Structure

```
/home/saad/sujet9/
├── main.c              # Demo program and entry point
├── thread_pool.h       # Thread pool API header
├── thread_pool.c       # Thread pool implementation
├── task_queue.h        # Task queue API header
├── task_queue.c        # Task queue implementation
├── Makefile            # Build system
├── project_guide.md    # This file
└── project_explanation.md  # Theoretical explanation
```

---

## Step-by-Step Implementation

### 1. Task Queue (`task_queue.h` / `task_queue.c`)

The task queue is the core synchronization mechanism. It implements a **thread-safe circular buffer** with producer-consumer semantics.

#### Data Structures

```c
typedef struct {
    task_t *buffer;          // Circular buffer storage
    int capacity;            // Maximum tasks
    int size;                // Current count
    int head;                // Dequeue index
    int tail;                // Enqueue index
    pthread_mutex_t mutex;   // Protects all fields
    pthread_cond_t not_empty; // Signaled on enqueue
    pthread_cond_t not_full;  // Signaled on dequeue
    bool shutdown;           // Shutdown flag
} task_queue_t;
```

#### Key Functions

| Function | Purpose |
|----------|---------|
| `task_queue_init()` | Allocates buffer, initializes mutex + 2 condition variables |
| `task_queue_enqueue()` | Producer: adds task, waits on `not_full` if full |
| `task_queue_dequeue()` | Consumer: removes task, waits on `not_empty` if empty |
| `task_queue_shutdown()` | Broadcasts on both conditions to wake all waiters |
| `task_queue_destroy()` | Frees buffer, destroys sync primitives |

#### Synchronization Logic

- **Mutex** protects all queue state (size, head, tail, buffer, shutdown flag)
- **`not_empty` condition** — signaled when a task is enqueued (queue was empty)
- **`not_full` condition** — signaled when a task is dequeued (queue was full)
- **While loops** (not `if`) around condition waits handle spurious wakeups
- **Shutdown flag** allows clean termination: when set + queue empty, consumers exit

---

### 2. Thread Pool (`thread_pool.h` / `thread_pool.c`)

Manages a fixed set of worker threads that consume from the shared task queue.

#### Data Structures

```c
typedef struct {
    pthread_t *workers;       // Array of thread IDs
    int num_workers;          // Worker count
    task_queue_t task_queue;  // Shared queue
    pthread_mutex_t lifecycle_mutex; // Protects shutdown/join state
    bool shutdown_requested;  // Shutdown flag
    bool joined;              // Join completed flag
} thread_pool_t;
```

#### Key Functions

| Function | Purpose |
|----------|---------|
| `thread_pool_init()` | Creates queue, spawns N worker threads |
| `thread_pool_submit()` | Adds task to queue (thread-safe) |
| `thread_pool_shutdown()` | Sets flag, calls `task_queue_shutdown()` |
| `thread_pool_join()` | Waits for all workers via `pthread_join()` |
| `thread_pool_destroy()` | Convenience: shutdown + join |

#### Worker Routine

```c
void *worker_routine(void *arg) {
    while (1) {
        task_t task;
        int ret = task_queue_dequeue(&pool->task_queue, &task);
        if (ret != 0) break;  // Shutdown + empty queue
        if (task.execute) task.execute(task.arg);
        else if (task.payload) printf(...);  // Default handler
        free(task.payload);
    }
    return NULL;
}
```

Each worker:
1. Blocks on `task_queue_dequeue()` until a task arrives
2. Executes the task (custom function or default print)
3. Frees task memory
4. Loops until shutdown signal received

---

### 3. Task Structure (`task_queue.h`)

```c
typedef struct {
    int task_id;
    char *payload;
    void (*execute)(void *arg);  // Custom function
    void *arg;                    // Custom function argument
} task_t;
```

Flexible design supports:
- **Payload-only tasks** — handled by default worker logic
- **Custom execute functions** — for complex work with typed arguments

---

### 4. Main Program (`main.c`)

Demonstration program showing three task types:

1. **Custom tasks** — with function pointer + integer argument
2. **Print tasks** — with function pointer + string argument  
3. **Payload tasks** — string only, handled by worker default

#### Flow

```
main()
├── Parse CLI args (workers, queue cap, task count)
├── thread_pool_init()
├── Loop: create tasks → thread_pool_submit()
├── Wait loop: poll thread_pool_pending_tasks()
├── thread_pool_destroy()  (shutdown + join)
└── Exit
```

---

### 5. Build System (`Makefile`)

| Target | Description |
|--------|-------------|
| `all` | Default build with `-Wall -Wextra -Werror -std=c11 -pthread` |
| `debug` | Debug symbols, no optimization |
| `release` | Optimized (`-O2`), `NDEBUG` defined |
| `run` | Build and execute with defaults |
| `run-args ARGS="..."` | Build and run with custom args |
| `valgrind` | Memory leak detection |
| `analyze` | Static analysis with cppcheck |
| `format` | Code formatting with clang-format |
| `clean` / `distclean` | Remove artifacts |

#### Compiler Flags

- `-D_POSIX_C_SOURCE=200809L` — Enables `nanosleep`, POSIX.1-2008 features
- `-pthread` — Links pthread library, defines `_REENTRANT`
- `-std=c11` — C11 standard

---

## Code Quality Measures

1. **Error checking** — All pthread calls checked; failures clean up resources
2. **Memory management** — Every `malloc`/`strdup` matched with `free`
3. **Const correctness** — Fixed where needed for thread-safe queries
4. **No race conditions** — All shared state protected by mutex
5. **No deadlocks** — Lock ordering consistent; condition waits release mutex
6. **Graceful shutdown** — Broadcast wakes all waiters; join waits for completion

---

## How to Build and Run

```bash
cd /home/saad/sujet9

# Default build and run
make run

# Custom configuration: 8 workers, queue 20, 50 tasks
make run-args ARGS="8 20 50"

# Debug build with valgrind
make valgrind

# Release build
make release
```