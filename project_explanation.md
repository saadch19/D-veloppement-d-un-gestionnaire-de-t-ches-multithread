# Project Explanation: Multithreaded Task Manager (Sujet 9)

This document explains how the project works theoretically and on the operating system level.

---

## Theoretical Foundation

### 1. Thread Pool Pattern

A **thread pool** maintains a fixed number of worker threads that execute tasks from a shared queue. This pattern provides:

- **Reduced overhead** — Threads created once, reused for many tasks
- **Controlled concurrency** — Fixed worker count prevents resource exhaustion
- **Load balancing** — Tasks distributed automatically among available workers

### 2. Producer-Consumer Problem

The task queue implements the classic producer-consumer synchronization problem:

- **Producers** (main thread) — Add tasks via `enqueue()`
- **Consumers** (worker threads) — Remove tasks via `dequeue()`
- **Shared buffer** — Circular queue with capacity limit
- **Synchronization** — Mutex + two condition variables

### 3. Synchronization Primitives (POSIX)

| Primitive | Purpose | Used In |
|-----------|---------|---------|
| `pthread_mutex_t` | Mutual exclusion for shared state | Queue, pool lifecycle |
| `pthread_cond_t` | Wait/signal for state changes | `not_empty`, `not_full` |
| `pthread_create()` | Spawn new thread | Worker thread creation |
| `pthread_join()` | Wait for thread termination | Clean shutdown |

---

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                      MAIN THREAD                             │
│  ┌─────────────┐    submit()    ┌─────────────────────┐    │
│  │ Create Task │ ─────────────► │  Thread Pool        │    │
│  └─────────────┘                │  ┌───────────────┐  │    │
│                                 │  │ Task Queue    │  │    │
│                                 │  │ (mutex +      │  │    │
│                                 │  │  2 condvars)  │  │    │
│                                 │  └───────┬───────┘  │    │
│                                 └──────────┼──────────┘    │
└─────────────────────────────────────────────┼───────────────┘
                                               │
              ┌────────────────────────────────┼────────────────────────┐
              ▼                                ▼                        ▼
       ┌─────────────┐                 ┌─────────────┐           ┌─────────────┐
       │ Worker 1    │                 │ Worker 2    │   ...     │ Worker N    │
       │ pthread_t   │                 │ pthread_t   │           │ pthread_t   │
       │             │                 │             │           │             │
       │ dequeue()   │                 │ dequeue()   │           │ dequeue()   │
       │ execute()   │                 │ execute()   │           │ execute()   │
       └─────────────┘                 └─────────────┘           └─────────────┘
```

### Component Interactions

1. **Main → Queue**: `thread_pool_submit()` → `task_queue_enqueue()`
   - Locks mutex, waits on `not_full` if needed
   - Copies task to buffer, advances tail, increments size
   - Signals `not_empty`

2. **Worker → Queue**: `worker_routine()` → `task_queue_dequeue()`
   - Locks mutex, waits on `not_empty` if needed
   - Copies task from buffer, advances head, decrements size
   - Signals `not_full`

3. **Shutdown**: `thread_pool_shutdown()` → `task_queue_shutdown()`
   - Sets `shutdown = true`
   - Broadcasts on **both** condition variables
   - Workers wake, see shutdown + empty queue, exit loop

---

## OS-Level Behavior

### Thread Creation (`pthread_create`)

```c
pthread_create(&thread_id, NULL, worker_routine, pool);
```

**Kernel actions** (Linux NPTL):
1. Allocates `task_struct` for new thread
2. Creates kernel thread (clone() with CLONE_THREAD|CLONE_VM|CLONE_FS|CLONE_FILES|CLONE_SIGHAND)
3. Shares address space, file descriptors, signal handlers with parent
4. Assigns unique TID (thread ID), shares PID (process ID)
5. Schedules thread for execution

### Mutex Locking (`pthread_mutex_lock`)

**Fast path** (uncontended):
- Atomic compare-and-swap on futex word in userspace
- No syscall if lock acquired

**Slow path** (contended):
- `futex(FUTEX_WAIT, ...)` — kernel puts thread to sleep
- Woken by `futex(FUTEX_WAKE, ...)` from unlocking thread

### Condition Variables (`pthread_cond_wait`)

```c
pthread_cond_wait(&cond, &mutex);
```

**Atomic unlock + sleep**:
1. Releases mutex atomically with entering wait
2. Kernel adds thread to condition's wait queue
3. On signal/broadcast: thread moved to mutex wait queue
4. Re-acquires mutex before returning

**Why `while` loop not `if`**:
- Spurious wakeups (kernel may wake without signal)
- Multiple waiters, only one gets the resource
- State may change between signal and wakeup

### Thread Join (`pthread_join`)

```c
pthread_join(thread_id, NULL);
```

- Calling thread blocks until target thread exits
- Kernel cleans up thread resources (stack, TLS, thread-specific data)
- Returns thread's exit value (or NULL if detached)

---

## Memory Model

### Shared Memory (All Threads)
- Global variables
- Heap allocations (`malloc`, `calloc`, `strdup`)
- Task queue buffer and its contents
- Synchronization primitives (mutex, condvars)

### Thread-Local Storage
- Stack (each thread: ~8MB default on Linux)
- Thread-local variables (`__thread` / `thread_local`)
- Registers, program counter

### Memory Ordering

The mutex provides **sequential consistency** for protected data:
- Lock = acquire barrier (no reads/writes move before)
- Unlock = release barrier (no reads/writes move after)
- Condition wait = release + acquire

---

## Synchronization Correctness

### Race Condition Prevention

All shared state accessed under mutex:
- `queue->size`, `queue->head`, `queue->tail`
- `queue->buffer` slots
- `queue->shutdown` flag
- `pool->shutdown_requested`, `pool->joined`

### Deadlock Avoidance

1. **Single mutex per queue** — No lock ordering issues
2. **Condition wait releases mutex** — Other threads can proceed
3. **No nested locks** — Worker doesn't hold queue lock during task execution
4. **Consistent lock order** — Pool lifecycle mutex acquired before queue mutex (in submit)

### Livelock Prevention

- Condition variables use **FIFO wakeup** (Linux futex)
- Broadcast wakes all waiters, but only one proceeds (mutex contention)
- Others re-check condition in `while` loop

---

## Shutdown Sequence

```
Main Thread                    Worker Threads
─────────────────────────────────────────────────────────
thread_pool_shutdown()
    │
    ├─ pool->shutdown_requested = true
    │
    ├─ task_queue_shutdown()
    │      │
    │      ├─ queue->shutdown = true
    │      │
    │      ├─ pthread_cond_broadcast(&not_empty)
    │      │      │
    │      │      ▼ (all waiting workers wake)
    │      │
    │      └─ pthread_cond_broadcast(&not_full)
    │             │
    │             ▼ (all waiting producers wake)
    │
thread_pool_join()
    │
    ├─ for each worker: pthread_join()
    │      │
    │      ▼ worker returns from dequeue() with -1
    │      │
    │      ▼ worker executes cleanup, returns NULL
    │
    └─ All joined → destroy mutex, free memory
```

---

## Performance Characteristics

| Operation | Complexity | Contention |
|-----------|------------|------------|
| `enqueue` | O(1) | Mutex + condvar signal |
| `dequeue` | O(1) | Mutex + condvar wait/signal |
| `submit` | O(1) | Pool mutex + queue mutex |
| `shutdown` | O(1) | Broadcast (O(N) wakeups) |

### Scalability Limits

- **Mutex contention** increases with worker count
- **Cache coherence** traffic on shared queue state
- **Optimal workers** ≈ CPU cores (avoid oversubscription)
- **Queue capacity** affects latency vs. throughput tradeoff

---

## Error Handling

| Scenario | Handling |
|----------|----------|
| `pthread_create` fails | Clean up created threads, destroy queue, return error |
| `malloc` fails | Return error, no partial state |
| Mutex/condvar init fails | Destroy already-initialized primitives, free memory |
| `enqueue` during shutdown | Return -1, task not queued |
| `dequeue` on shutdown+empty | Return -1, worker exits |
| Double shutdown/join | Idempotent (flags prevent re-entry) |

---

## Testing the Implementation

```bash
# Basic functionality
make run

# Stress test: many tasks, few workers
./task_manager 2 5 100

# Many workers, small queue
./task_manager 16 8 50

# Memory checking
make valgrind

# Thread sanitizer (if GCC/Clang supports)
gcc -fsanitize=thread -g -o task_manager_tsan *.c -pthread
./task_manager_tsan
```

---

## Compliance with Requirements

| Requirement (from PDF) | Implementation |
|------------------------|----------------|
| Create worker thread pool | `thread_pool_init()` → `pthread_create()` |
| Shared task queue | `task_queue_t` with circular buffer |
| Main thread adds tasks | `thread_pool_submit()` → `enqueue()` |
| Workers retrieve tasks | `worker_routine()` → `dequeue()` |
| Synchronize queue access | `pthread_mutex_t` + `pthread_cond_t` |
| Manage shutdown/termination | `shutdown` flag + broadcast + `pthread_join()` |
| `pthread_create()` | Used in `thread_pool_init()` |
| `pthread_join()` | Used in `thread_pool_join()` |
| `pthread_mutex_t` | Queue mutex + lifecycle mutex |
| `pthread_cond_t` | `not_empty`, `not_full` |

---

## Potential Improvements

1. **Work stealing** — Per-worker queues + stealing for better load balance
2. **Priority queue** — Tasks with priority levels
3. **Task futures** — Return values / completion callbacks
4. **Dynamic scaling** — Add/remove workers based on load
5. **Affinity pinning** — Bind workers to CPU cores
6. **Lock-free queue** — For extreme performance (complex)