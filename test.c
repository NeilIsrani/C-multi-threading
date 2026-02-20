/*
 * file:        test.c
 * description: basic unit tests for Lab 3
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <sys/time.h>
#include <math.h>
#include "qthread.h"

/*
  create/yield/join/exit, make sure you test the following cases:
    1 thread, yield several times, then exit
    2 threads, yield back and forth a few times, both exit
    3 or more threads, same
    call join before the child thread exits
    call join after the child thread exits (you may want to use qthread_usleep for this)
*/
int shared_counter = 0;
qthread_mutex_t *mutex;


void reset_shared_counter() {
    shared_counter = 0;
}

// Test qthread_create and qthread_yield
void test_create_yield() {
    printf("Running test_create_yield...\n");

    void *thread_func(void *arg) {
        printf("Thread started: %s\n", (char *)arg);
        for (int i = 0; i < 3; i++) {
            qthread_yield();
            printf("Thread yielding: %s (iteration %d)\n", (char *)arg, i);
        }
        return arg;
    }

    qthread_t t1 = qthread_create(thread_func, "Thread 1");
    qthread_join(t1);
    printf("test_create_yield passed\n");
}

// Test qthread_create and qthread_join return value
void test_create_join_return() {
    printf("Running test_create_join_return...\n");

    void *thread_func(void *arg) {
        return arg;
    }

    qthread_t t1 = qthread_create(thread_func, "Thread 1");
    void *ret_val = qthread_join(t1);

    assert(strcmp((char *)ret_val, "Thread 1") == 0);
    printf("test_create_join_return passed\n");
}

void test_basic_lock_unlock() {
    printf("Running test_basic_lock_unlock...\n");
    reset_shared_counter();
    mutex = qthread_mutex_create();

    qthread_mutex_lock(mutex);
    assert(shared_counter == 0); 
    shared_counter++;            
    assert(shared_counter == 1);  
    qthread_mutex_unlock(mutex);

    qthread_mutex_destroy(mutex);
    printf("test_basic_lock_unlock passed!\n");
}

void* run_test1(void* arg)
{
    int i;
    for (i = 0; i < 3; i++) {
        qthread_yield();
        printf("%s\n", (char*)arg);
    }
    return arg;
}

void *simple_thread_function(void *arg) {
    long id = (long)arg;
    printf("Thread %ld started\n", id);
    
    // Yield to give other threads a chance to run
    for (int i = 0; i < 3; i++) {
        printf("Thread %ld yielding (iteration %d)\n", id, i);
        qthread_yield();
    }
    
    printf("Thread %ld exiting\n", id);
    qthread_exit(NULL);
    return NULL;
}


void test_thread_management() {
    printf("Starting thread management tests...\n");

    // Create threads to run the simple function
    qthread_t t1 = qthread_create(simple_thread_function, (void *)1);
    qthread_t t2 = qthread_create(simple_thread_function, (void *)2);
    qthread_t t3 = qthread_create(simple_thread_function, (void *)3);

    // Join threads to wait for them to finish
    qthread_join(t1);
    qthread_join(t2);
    qthread_join(t3);

    printf("Thread management tests completed successfully.\n");
}

// Test  mutex functionality
void test_mutex_lock() {
    printf("Running test_mutex_lock...\n");

    mutex = qthread_mutex_create();

    qthread_mutex_lock(mutex);
    shared_counter = 1;
    assert(shared_counter == 1);
    qthread_mutex_unlock(mutex);

    qthread_mutex_destroy(mutex);
    printf("test_mutex_lock passed!\n");
}

void test1(void)
{
    qthread_t t = qthread_create(run_test1, "1");
    void *val = qthread_join(t);
    
    assert(!strcmp(val, "1"));

    qthread_t t2[2] = {qthread_create(run_test1, "1"),
                       qthread_create(run_test1, "2")};
    val = qthread_join(t2[0]);
    assert(!strcmp(val, "1"));
    val = qthread_join(t2[1]);
    assert(!strcmp(val, "2"));

    qthread_t t3[3] = {qthread_create(run_test1, "1"),
                       qthread_create(run_test1, "2"),
                       qthread_create(run_test1, "3")};
    val = qthread_join(t3[0]);
    assert(!strcmp(val, "1"));
    val = qthread_join(t3[1]);
    assert(!strcmp(val, "2"));
    val = qthread_join(t3[2]);
    assert(!strcmp(val, "3"));
    printf("Passed all test1\n");
}

// This test has some errors to address
void test_cond_wait() {
    printf("Running test_cond_wait...\n");

    qthread_cond_t *cond = qthread_cond_create();
    mutex = qthread_mutex_create();

    void *waiter(void *arg) {
        qthread_mutex_lock(mutex);
        qthread_cond_wait(cond, mutex);
        shared_counter++;
        qthread_mutex_unlock(mutex);
        return NULL;
    }

    qthread_t t1 = qthread_create(waiter, NULL);

    qthread_usleep(500000);
    qthread_mutex_lock(mutex);
    qthread_cond_signal(cond);
    qthread_mutex_unlock(mutex);

    qthread_join(t1);
    assert(shared_counter == 1);

    qthread_cond_destroy(cond);
    qthread_mutex_destroy(mutex);
    printf("test_cond_wait passed!\n");
}

void *sleep_thread(void *arg) {
    printf("Thread %s starting\n", (char*)arg);
    qthread_usleep(1000000); // Sleep for 1 second
    printf("Thread %s waking up\n", (char*)arg);
    return arg;
}

void test_usleep() {
    printf("Running test_usleep...\n");
    
    qthread_t t1 = qthread_create(sleep_thread, "1");
    qthread_t t2 = qthread_create(sleep_thread, "2");
    
    printf("Main thread sleeping\n");
    qthread_usleep(500000); // Sleep for 0.5 seconds
    printf("Main thread woke up\n");
    
    printf("Before 1st join\n");
    void *val1 = qthread_join(t1);
    void *val2 = qthread_join(t2);
    
    assert(!strcmp(val1, "1"));
    assert(!strcmp(val2, "2"));
    printf("test_usleep passed!\n");
}

// Helper function to get time in seconds
static double get_time() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1000000.0;
}

// Thread function that just sleeps
void* mult_sleep_thread(void* usecs) {
    qthread_usleep((long)usecs);
    return NULL;
}

// Test for multiple threads with different sleep times
void test_multiple_sleep_times() {
    printf("\nStarting multiple sleep times test...\n");
    
    // Create threads with different sleep times
    qthread_t th1 = qthread_create(mult_sleep_thread, (void*)500000);
    qthread_t th2 = qthread_create(mult_sleep_thread, (void*)500000);
    qthread_t th3 = qthread_create(mult_sleep_thread, (void*)250000);
    qthread_t th4 = qthread_create(mult_sleep_thread, (void*)250000);
    
    // Record start time
    double start_time = get_time();
    
    // Join shorter-sleeping threads first
    qthread_join(th3);
    qthread_join(th4);
    
    // Check time after shorter sleeps
    double mid_time = get_time();
    double short_sleep_duration = mid_time - start_time;
    printf("Short sleep duration: %f seconds\n", short_sleep_duration);
    assert(fabs(0.25 - short_sleep_duration) < 0.05); 
    
    // Join longer-sleeping threads
    qthread_join(th1);
    qthread_join(th2);
    
    // Check final time
    double end_time = get_time();
    double long_sleep_duration = end_time - start_time;
    printf("Long sleep duration: %f seconds\n", long_sleep_duration);
    assert(fabs(0.5 - long_sleep_duration) < 0.05); 
    
    printf("Multiple sleep times test passed!\n");
}

// Test one thread sleeping for .5 seconds
void test_basic_sleep() {
    printf("\nStarting basic sleep time test...\n");
    
    // Create threads with different sleep times
    qthread_t th1 = qthread_create(mult_sleep_thread, (void*)500000);
    
    // Record start time
    double start_time = get_time();
    
    // Sleep the thread
    qthread_join(th1);
    
    // Check time 
    double mid_time = get_time();
    double sleep_duration = mid_time - start_time;
    printf("Sleep duration: %f seconds\n", sleep_duration);
    assert(fabs(0.5 - sleep_duration) < 0.05); 
    
    printf("Basic sleep time test passed!\n");
}

int main(int argc, char** argv)
{
    qthread_init();
    // test1();
    // test_usleep();
  test_create_yield();
    test_create_join_return();
    test_mutex_lock();
    test1();
    test_basic_sleep();
    // test_multiple_sleep_times();
    // test_thread_management();
    // test_basic_lock_unlock();
  test_usleep();  
    //qthread_cleanup();
    return 0;
}
