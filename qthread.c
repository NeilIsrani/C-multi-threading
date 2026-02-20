/*
 * file:        qthread.c
 * description: assignment - simple emulation of POSIX threads
 * class:       CS 5600, Fall 2019
 */

/* a bunch of includes which will be useful */

#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <assert.h>
#include <sys/time.h>
#include <errno.h>
#include "qthread.h"

/*
 */
extern void switch_thread(void **location_for_old_sp, void *new_value);
extern void start_thread(void *stack, void *func, void *arg1, void *arg2);
extern void *setup_stack(void *_stack, size_t len, void *func, void *arg1, void *arg2);

typedef enum
{
    READY,
    BLOCKED,
    SLEEPING,
    EXITED
} thread_state_t;

// Thread structure
struct qthread
{
    void *stack_pointer;
    void *stack;
    void *return_value;
    thread_state_t state;
    struct qthread *waiting_thread;
    struct qthread *next;
    long wake_time;
};

// Thread queue structure
struct threadq
{
    struct qthread *head;
    struct qthread *tail;
};

// Mutex structure
struct qthread_mutex
{
    int locked;
    struct threadq waiting_threads;
    struct qthread *owner;
};

// Condition variable structure
struct qthread_cond
{
    struct threadq waiting_threads;
};

// Global variables
static struct qthread *current = NULL;
static struct threadq active = {NULL, NULL};
static struct threadq sleeping = {NULL, NULL};
static const size_t STACK_SIZE = 1024 * 1024;

/* Helper function for POSIX replacement API - you'll need to tell
 * time in order to implement qthread_usleep.
 * WARNING - store return value in 'long' (64 bits), not 'int' (32 bits)
 */
static long get_usecs(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000 + tv.tv_usec;
}

// Helper function to initialize a thread queue
static void queue_init(struct threadq *q)
{
    q->head = q->tail = NULL;
}

// Function to append a thread to a queue
static void queue_append(struct threadq *q, struct qthread *t)
{
    if (q->tail == NULL)
    {
        q->head = q->tail = t;
    }
    else
    {
        q->tail->next = t;
        q->tail = t;
    }
    t->next = NULL;
}

// Function to pop a thread from a queue
static struct qthread *queue_pop(struct threadq *q)
{
    if (q->head == NULL){
        return NULL;
    }
    struct qthread *t = q->head;
    q->head = t->next;
    if (q->head == NULL){
        q->tail = NULL;
    }
    t->next = NULL;
    return t;
}

// Wrapper function for thread execution
static void thread_wrapper(void *arg1, void *arg2)
{
    f_1arg_t func = (f_1arg_t)arg1;
    void *ret = func(arg2);
    qthread_exit(ret);
}

// Initialize the thread system
void qthread_init(void)
{
    current = malloc(sizeof(struct qthread));
    assert(current != NULL);
    memset(current, 0, sizeof(struct qthread));
    current->state = READY;
    queue_init(&active);
    queue_init(&sleeping);
}

// Create a new thread
qthread_t qthread_create(f_1arg_t f, void *arg1)
{
    struct qthread *t = malloc(sizeof(struct qthread));
    assert(t != NULL);
    memset(t, 0, sizeof(struct qthread));

    // Allocate stack for the new thread
    t->stack = malloc(STACK_SIZE);
    assert(t->stack != NULL);

    // Set up stack and initial state
    t->stack_pointer = setup_stack(t->stack, STACK_SIZE, thread_wrapper, f, arg1);
    t->state = READY;

    // Add to active queue
    queue_append(&active, t);

    return t;
}

void qthread_yield(void)
{
    if (active.head == NULL)
    {
        return;
    }
    // struct qthread *old = current;
    queue_append(&active, current);
    // current = queue_pop(&active);
    schedule(&current->stack_pointer);
    // switch_thread(&old->stack_pointer, current->stack_pointer);
}

void qthread_exit(void *val)
{
    current->return_value = val;
    current->state = EXITED;
    // check waiting yet
    if (current->waiting_thread != NULL)
    {
        current->waiting_thread->state = READY;
        queue_append(&active, current->waiting_thread);
        current->waiting_thread = NULL;
    }

    // Schedule next thread
    schedule(&current->stack_pointer);
}

void *qthread_join(qthread_t thread)
{
    // printf("Thread state before join: %d\n", thread->state);
    if (thread == current)
        return NULL;

    // check exited yet
    if (thread->state != EXITED)
    {
        current->state = BLOCKED;
        thread->waiting_thread = current;

        schedule(&current->stack_pointer);
    }

    // Thread exit
    void *ret = thread->return_value;

    free(thread->stack);
    free(thread);

    return ret;
}

/* Scheduler wakes sleeping threads, finding the next thread to run, and switching to the next runnable thread. */
void schedule(void *save_location)
{
    struct qthread *old = current;
    while(1) 
    {
        long curr_time = get_usecs();
        
        // Wake up all threads that have completed their sleep
        while (sleeping.head != NULL && sleeping.head->wake_time <= curr_time) {
            struct qthread *t = sleeping.head;
            sleeping.head = t->next;
            if (sleeping.head == NULL) {
                sleeping.tail = NULL;
            }
            
            if (t->state != EXITED) {
                t->state = READY;
                t->next = NULL;
                queue_append(&active, t);
            }
        }

        // If we have runnable threads, switch to one
        if (active.head != NULL) {
            struct qthread *next = queue_pop(&active);
            // Don't switch if we'd be switching to ourselves
            if (next == old) {
                current = next;
                // Just return without switching
                return;  
            }
            current = next;
            break;
        }

        // No runnable threads - sleep until next wake time
        if (sleeping.head != NULL) {
            curr_time = get_usecs();
            long sleep_time = sleeping.head->wake_time - curr_time;
            if (sleep_time > 0) {
                usleep(sleep_time);
            }
        } else {
            fprintf(stderr, "Error: No threads available to run\n");
            exit(1);
        }
    } 

    switch_thread(save_location, current->stack_pointer);
}


/* Mutex functions
 */
qthread_mutex_t *qthread_mutex_create(void)
{
    qthread_mutex_t *mutex = malloc(sizeof(qthread_mutex_t));
    assert(mutex != NULL);
    mutex->locked = 0;
    queue_init(&mutex->waiting_threads);
    mutex->owner = NULL;
    return mutex;
}

void qthread_mutex_destroy(qthread_mutex_t *mutex)
{
    // Check that there are no waiting threads
    assert(mutex->waiting_threads.head == NULL);
    free(mutex);
}

void qthread_mutex_lock(qthread_mutex_t *mutex)
{
    if (mutex->locked)
    {
        current->state = BLOCKED;
        // Add current to waiting threads
        queue_append(&mutex->waiting_threads, current);
        schedule(&current->stack_pointer);
    }

    mutex->locked = 1;
    mutex->owner = current;
}

void qthread_mutex_unlock(qthread_mutex_t *mutex)
{
    assert(mutex->owner == current);
    mutex->owner = NULL;
    mutex->locked = 0;
    if (mutex->waiting_threads.head != NULL)
    {
        struct qthread *next_thread = queue_pop(&mutex->waiting_threads);
        next_thread->state = READY;
        queue_append(&active, next_thread);
    }
}

/* Condition variable functions
 */
qthread_cond_t *qthread_cond_create(void)
{
    qthread_cond_t *cond = malloc(sizeof(qthread_cond_t));
    assert(cond != NULL);
    queue_init(&cond->waiting_threads);
    return cond;
}

void qthread_cond_destroy(qthread_cond_t *cond)
{
    // Check that there are no waiting threads
    assert(cond->waiting_threads.head == NULL);
    free(cond);
}

void qthread_cond_wait(qthread_cond_t *cond, qthread_mutex_t *mutex)
{
    current->state = BLOCKED;
    queue_append(&cond->waiting_threads, current);

    qthread_mutex_unlock(mutex);

    // schedule and switch
    schedule(&current->stack_pointer);

    qthread_mutex_lock(mutex);
}

void qthread_cond_signal(qthread_cond_t *cond)
{
    // Pop off latest waiting thread
    struct qthread *waiting = queue_pop(&cond->waiting_threads);
    if (waiting != NULL) {
        waiting->state = READY;
        queue_append(&active, waiting);
    }
}

void qthread_cond_broadcast(qthread_cond_t *cond)
{
    struct qthread *waiting = queue_pop(&cond->waiting_threads);
    // Keep popping off of waiting threads until they're all added to active
    while (waiting != NULL) {
        waiting->state = READY;
        queue_append(&active, waiting);
        waiting = queue_pop(&cond->waiting_threads);
    }
}

/* POSIX replacement API. This semester we're only implementing 'usleep'
 *
 * If there are no runnable threads, your scheduler needs to wait,
 * using one or more calls to the system usleep() function, until
 * a thread blocked in 'qthread_usleep' is ready to wake up.
 */

/* qthread_usleep - yield to next runnable thread, making arrangements
 * to be put back on the active list after 'usecs' timeout.
 */
void qthread_usleep(long int usecs)
{
    // Set wake time and state for current thread
    current->wake_time = get_usecs() + usecs;
    current->state = SLEEPING;

    // Insert into sleeping queue in order of wake time
    if (sleeping.head == NULL || sleeping.head->wake_time > current->wake_time) {
        current->next = sleeping.head;
        sleeping.head = current;
        if (sleeping.tail == NULL) {
            sleeping.tail = current;
        }
    } else {
        struct qthread *prev = sleeping.head;
        while (prev->next != NULL && prev->next->wake_time <= current->wake_time) {
            prev = prev->next;
        }
        current->next = prev->next;
        prev->next = current;
        if (current->next == NULL) {
            sleeping.tail = current;
        }
    }

    schedule(&current->stack_pointer);
}