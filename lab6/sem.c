#define _GNU_SOURCE

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/syscall.h>

#define PROGRAM_NAME "sem"
#define BUF_SIZE     32
#define RECORD_COUNT 10

static char shared_array[BUF_SIZE] = "0";
static bool finished = false;
static sem_t semaphore;

static void lock(void)
{
    while (sem_wait(&semaphore) == -1)
    {
        if (errno != EINTR)
        {
            fprintf(stderr, "%s: sem_wait: %s\n", PROGRAM_NAME, strerror(errno));
            exit(EXIT_FAILURE);
        }
    }
}

static void unlock(void)
{
    if (sem_post(&semaphore) == -1)
    {
        fprintf(stderr, "%s: sem_post: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
    }
}

static void check(int error, const char *what)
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

    for (int record = 1; record <= RECORD_COUNT; record++)
    {
        lock();
        snprintf(shared_array, BUF_SIZE, "%d", record);
        if (record == RECORD_COUNT)
        {
            finished = true;
        }
        unlock();

        sleep(1);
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
        lock();
        printf("Reader tid: %ld, array: %s\n", tid, shared_array);
        last = finished;
        unlock();

        if (!last)
        {
            sleep(1);
        }
    }
    return NULL;
}

int main()
{
    pthread_t writer_thread;
    pthread_t reader_thread;

    if (sem_init(&semaphore, 0, 1) == -1)
    {
        fprintf(stderr, "%s: sem_init: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
    }

    check(pthread_create(&writer_thread, NULL, writer, NULL), "pthread_create");
    check(pthread_create(&reader_thread, NULL, reader, NULL), "pthread_create");

    check(pthread_join(writer_thread, NULL), "pthread_join");
    check(pthread_join(reader_thread, NULL), "pthread_join");

    sem_destroy(&semaphore);
    return 0;
}
