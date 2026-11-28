# Multithreaded Task Manager (Sujet 9)

A C implementation of a thread pool with a synchronized task queue using POSIX threads (pthreads). Demonstrates the producer-consumer pattern with proper synchronization, graceful shutdown, and memory safety.

## Features

- **Thread pool** with configurable worker count
- **Thread-safe task queue** using circular buffer + mutex + condition variables
- **Flexible task model** — supports custom execute functions or payload-only tasks
- **Graceful shutdown** — broadcasts to wake all waiters, joins all workers
- **Comprehensive build system** — debug/release targets, valgrind, static analysis, formatting
- **Zero memory leaks** — verified with valgrind

## Project Structure

```
.
├── main.c              # Demo program (entry point)
├── thread_pool.h       # Thread pool API
├── thread_pool.c       # Thread pool implementation
├── task_queue.h        # Task queue API
├── task_queue.c        # Task queue implementation
├── Makefile            # Build system
├── project_explanation.md  # Theoretical deep-dive
├── project_guide.md    # Implementation walkthrough
└── README.md           # This file
```

## Quick Start

```bash
# Build and run with defaults (4 workers, queue capacity 10, 20 tasks)
make run

# Custom configuration: make run-args ARGS="<workers> <queue_cap> <num_tasks>"
make run-args ARGS="8 20 50"

# Debug build with valgrind memory checking
make valgrind

# Release build (optimized)
make release
```

## Build Targets

| Target | Description |
|--------|-------------|
| `all` | Default build (`-Wall -Wextra -Werror -std=c11 -pthread -g`) |
| `debug` | Debug symbols, no optimization (`-O0 -DDEBUG`) |
| `release` | Optimized (`-O2 -DNDEBUG`) |
| `run` | Build and run with default args |
| `run-args ARGS="..."` | Build and run with custom args |
| `valgrind` | Run under valgrind (leak checking) |
| `analyze` | Static analysis with cppcheck |
| `format` | Format code with clang-format |
| `clean` | Remove object files and executable |
| `distclean` | Remove all build artifacts |
| `install` | Install to `/usr/local/bin` (requires sudo) |

## Usage

```bash
./task_manager [workers] [queue_capacity] [num_tasks]
```

Defaults: 4 workers, queue capacity 10, 20 tasks.

Example output:
```
=== Multithreaded Task Manager Demo ===
Workers: 4, Queue Capacity: 10, Tasks: 20

Submitting 20 tasks...

[Worker 140123456789248] Custom task #1 executing...
[Worker 140123456789248] Custom task #1 completed
[Worker 140123456789248] Print task #2: Hello from main thread!
[Worker 140123456789248] Payload task #3 data
...

All tasks submitted. Waiting for completion...

Pending tasks: 5
Pending tasks: 0

All tasks completed. Shutting down thread pool...

=== Demo completed successfully ===
```

## Architecture

```
Main Thread                     Worker Threads
─────────────────────────────────────────────────────────
thread_pool_submit()
    │
    ├─ task_queue_enqueue()
    │      │
    │      ├─ lock mutex
    │      ├─ wait on not_full (if full)
    │      ├─ copy task to buffer
    │      ├─ signal not_empty
    │      └─ unlock mutex
    │
    ▼
Task Queue (circular buffer + mutex + 2 condvars)
    ▲
    │
    ├─ task_queue_dequeue()  ←─── Worker 1
    │      │                   ←─── Worker 2
    │      ├─ lock mutex            ...
    │      ├─ wait on not_empty (if empty)
    │      ├─ copy task from buffer
    │      ├─ signal not_full
    │      └─ unlock mutex
    │
    ▼
execute(task.arg) or default handler
```

## API Overview

### Task Queue (`task_queue.h`)

```c
int task_queue_init(task_queue_t *q, int capacity);
int task_queue_enqueue(task_queue_t *q, const task_t *task);
int task_queue_dequeue(task_queue_t *q, task_t *task);
int task_queue_pending(const task_queue_t *q);
void task_queue_shutdown(task_queue_t *q);
void task_queue_destroy(task_queue_t *q);
```

### Thread Pool (`thread_pool.h`)

```c
int thread_pool_init(thread_pool_t *pool, int num_workers, int queue_capacity);
int thread_pool_submit(thread_pool_t *pool, const task_t *task);
int thread_pool_pending_tasks(const thread_pool_t *pool);
void thread_pool_shutdown(thread_pool_t *pool);
void thread_pool_join(thread_pool_t *pool);
void thread_pool_destroy(thread_pool_t *pool);  // shutdown + join
```

### Task Structure

```c
typedef struct {
    int task_id;
    char *payload;                    // For default handler
    void (*execute)(void *arg);       // Custom function (optional)
    void *arg;                        // Custom function argument
} task_t;
```

## Synchronization Details

| Primitive | Purpose |
|-----------|---------|
| `pthread_mutex_t` | Protects all shared queue/pool state |
| `pthread_cond_t not_empty` | Signaled when task enqueued |
| `pthread_cond_t not_full` | Signaled when task dequeued |
| `pthread_create()` | Spawns worker threads |
| `pthread_join()` | Waits for worker termination |

- **While loops** (not `if`) around `pthread_cond_wait` handle spurious wakeups
- **Single mutex per queue** — no lock ordering issues
- **Condition wait releases mutex** — other threads can proceed
- **No nested locks** — workers don't hold queue lock during task execution

## Requirements

- GCC or Clang with C11 support
- POSIX threads library (`-pthread`)
- `make` for build system
- Optional: `valgrind`, `cppcheck`, `clang-format` for quality targets

## Testing

```bash
# Basic functionality
make run

# Stress test: many tasks, few workers
./task_manager 2 5 100

# Many workers, small queue
./task_manager 16 8 50

# Memory checking
make valgrind

# Thread sanitizer (GCC/Clang)
gcc -fsanitize=thread -g -o task_manager_tsan *.c -pthread
./task_manager_tsan
```

## Documentation

- [project_explanation.md](project_explanation.md) — Theoretical foundation, OS-level behavior, synchronization correctness
- [project_guide.md](project_guide.md) — Step-by-step implementation walkthrough

## License

Educational project (Sujet 9).