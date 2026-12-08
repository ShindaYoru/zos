#define _GNU_SOURCE

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <sys/syscall.h>

#define PROGRAM_NAME "mtx"
#define READER_COUNT 10
#define BUF_SIZE     32
#define RECORD_COUNT 10

static char shared_array[BUF_SIZE] = "0";
static bool finished = false;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

static void check(int error, const char *what)
{
    if (error != 0)
    {
        fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, what, strerror(error));
        exit(EXIT_FAILURE);
    }
}

static void delay_ms(long ms)
{
    struct timespec req = {ms / 1000, (ms % 1000) * 1000000};
    nanosleep(&req, NULL);
}

void *writer(void *arg)
{
    (void)arg;

    for (int record = 1; record <= RECORD_COUNT; record++)
    {
        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        snprintf(shared_array, BUF_SIZE, "%d", record);
        if (record == RECORD_COUNT)
        {
            finished = true;
        }
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

        delay_ms(1000);
    }
    return NULL;
}

void *reader(void *arg)
{
    (void)arg;
    long tid = syscall(SYS_gettid);
    bool last = false;

    while (!last)
    {
        char local[BUF_SIZE];

        check(pthread_mutex_lock(&mutex), "pthread_mutex_lock");
        memcpy(local, shared_array, BUF_SIZE);
        last = finished;
        check(pthread_mutex_unlock(&mutex), "pthread_mutex_unlock");

        printf("Reader tid: %ld, array: %s\n", tid, local);

        if (!last)
        {
            delay_ms(1000);
        }
    }
    return NULL;
}

int main()
{
    pthread_t writer_thread;
    pthread_t reader_threads[READER_COUNT];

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
    return 0;
}
