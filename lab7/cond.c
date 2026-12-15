#define _GNU_SOURCE

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>
#include <sys/syscall.h>

#define PROGRAM_NAME "cond"
#define READER_COUNT 10
#define BUF_SIZE     32
#define RECORD_COUNT 10
#define DELAY_SEC    1

/* Shared data, protected by the mutex */
char shared_array[BUF_SIZE] = "0";
bool finished = false;
unsigned record = 0;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

/* pthread functions return the error code and do not set errno */
void check(int error, const char *what)
{
    if (error != 0)
    {
        fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, what, strerror(error));
        exit(EXIT_FAILURE);
    }
}

void *writer(void *arg)
{
    (void)arg;

    /* Main loop */
    for (int number = 1; number <= RECORD_COUNT; number++)
    {
        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        snprintf(shared_array, BUF_SIZE, "%d", number);
        record = number;
        if (number == RECORD_COUNT)
        {
            finished = true;
        }
        check(pthread_cond_broadcast(&cond), "pthread_cond_broadcast");
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

        sleep(DELAY_SEC);
    }
    return NULL;
}

void *reader(void *arg)
{
    (void)arg;
    long tid = syscall(SYS_gettid);
    unsigned seen = 0;
    bool last = false;

    /* Main loop */
    while (!last)
    {
        char local[BUF_SIZE];

        /* Waiting for a new record */
        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        while (record == seen)
        {
            check(pthread_cond_wait(&cond, &mutex), "pthread_cond_wait");
        }
        seen = record;
        memcpy(local, shared_array, BUF_SIZE);
        last = finished;
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

        printf("Reader tid: %ld, array: %s\n", tid, local);
    }
    return NULL;
}

int main()
{
    pthread_t writer_thread;
    pthread_t reader_threads[READER_COUNT];

    /* Make threads and wait */
    check(pthread_create(&writer_thread, NULL, writer, NULL), "pthread_create");
    for (int i = 0; i < READER_COUNT; i++)
    {
        check(pthread_create(&reader_threads[i], NULL, reader, NULL), "pthread_create");
    }

    check(pthread_join(writer_thread, NULL), "pthread_join");
    for (int i = 0; i < READER_COUNT; i++)
    {
        check(pthread_join(reader_threads[i], NULL), "pthread_join");
    }

    check(pthread_mutex_destroy(&mutex), "pthread_mutex_destroy");
    check(pthread_cond_destroy(&cond), "pthread_cond_destroy");
    return 0;
}
