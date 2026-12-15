#define _GNU_SOURCE

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>
#include <sys/syscall.h>

#define PROGRAM_NAME "rw"
#define READER_COUNT 10
#define BUF_SIZE     32
#define RECORD_COUNT 10
#define DELAY_SEC    1

/* Shared data, protected by the rwlock */
char shared_array[BUF_SIZE] = "0";
bool finished = false;
pthread_rwlock_t rwlock = PTHREAD_RWLOCK_INITIALIZER;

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
    for (int record = 1; record <= RECORD_COUNT; record++)
    {
        check(pthread_rwlock_wrlock(&rwlock), "pthread_rwlock_wrlock");
        snprintf(shared_array, BUF_SIZE, "%d", record);
        if (record == RECORD_COUNT)
        {
            finished = true;
        }
        check(pthread_rwlock_unlock(&rwlock), "pthread_rwlock_unlock");

        sleep(DELAY_SEC);
    }
    return NULL;
}

void *reader(void *arg)
{
    (void)arg;
    long tid = syscall(SYS_gettid);
    bool last = false;

    /* Main loop */
    while (!last)
    {
        char local[BUF_SIZE];

        /* Copying under the read lock, printing without it */
        check(pthread_rwlock_rdlock(&rwlock), "pthread_rwlock_rdlock");
        memcpy(local, shared_array, BUF_SIZE);
        last = finished;
        check(pthread_rwlock_unlock(&rwlock), "pthread_rwlock_unlock");

        printf("Reader tid: %ld, array: %s\n", tid, local);

        if (!last)
        {
            sleep(DELAY_SEC);
        }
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

    check(pthread_rwlock_destroy(&rwlock), "pthread_rwlock_destroy");
    return 0;
}
