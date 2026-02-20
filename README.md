# qthreads — User-Space Threading Library in C

A from-scratch implementation of a cooperative user-space threading library in C, modeled after the POSIX threads (pthreads) API. Includes thread creation, cooperative scheduling via context switching, mutexes, condition variables, and microsecond-precision sleep — all running entirely in user space with no kernel thread involvement.

## Overview

`qthreads` implements the core primitives you'd expect from a threading library:

- **Thread lifecycle** — create, yield, exit, join
- **Mutexes** — lock/unlock with blocked-thread queuing
- **Condition variables** — wait, signal, broadcast
- **Sleep** — `qthread_usleep` with timeout-based scheduling

Context switching is handled by `switch.S`, a small assembly routine that saves and restores CPU registers and stack pointers between threads. The scheduler uses a simple FIFO active queue — no preemption, fully cooperative.

## Project Structure

```
qthread.h        # Public API (mirrors pthread.h structure)
qthread.c        # Full implementation of the threading library
switch.S         # Architecture-specific context switch (x86-64 / aarch64)
test.c           # Test suite
Makefile         # Build configuration
```

## Building

Requires `gcc` and the `check` testing library.

**macOS (Homebrew):**
```bash
brew install check
```

**Linux (Debian/Ubuntu):**
```bash
sudo apt install check
```

Then build:
```bash
make
```

This produces a `test` binary.

## Running

```bash
./test
```

## Platform Notes

The context switch in `switch.S` uses Linux x86-64 and aarch64 assembly. It is **not compatible with macOS or Windows** — run on a Linux machine or VM (x86-64 or ARM64).

## API Reference

### Threads
```c
void       qthread_init(void);
qthread_t  qthread_create(f_1arg_t f, void *arg);
void       qthread_yield(void);
void       qthread_exit(void *val);
void      *qthread_join(qthread_t thread);
```

### Mutexes
```c
qthread_mutex_t *qthread_mutex_create(void);
void             qthread_mutex_lock(qthread_mutex_t *m);
void             qthread_mutex_unlock(qthread_mutex_t *m);
void             qthread_mutex_destroy(qthread_mutex_t *m);
```

### Condition Variables
```c
qthread_cond_t *qthread_cond_create(void);
void            qthread_cond_wait(qthread_cond_t *c, qthread_mutex_t *m);
void            qthread_cond_signal(qthread_cond_t *c);
void            qthread_cond_broadcast(qthread_cond_t *c);
void            qthread_cond_destroy(qthread_cond_t *c);
```

### Sleep
```c
void qthread_usleep(long int usecs);
```

## How It Works

Each thread has its own stack and a saved stack pointer. When a thread yields or blocks, `switch_thread` is called to swap stack pointers — effectively pausing one thread and resuming another without any OS involvement. The scheduler maintains a FIFO ready queue and a separate timeout list for sleeping threads.

Mutexes store a queue of blocked threads; unlocking pops the head of that queue back onto the active list. Condition variables work the same way, with `wait` atomically releasing the mutex and suspending the caller until signaled.
