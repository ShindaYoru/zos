#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>

#define PROGRAM_NAME "prak7_receiver"
#define SHM_FILE     "/tmp/prak7_shm_key"
#define PROJ_ID      'P'
#define MSG_SIZE     128

typedef struct
{
    volatile unsigned seq;
    volatile int finished;
    char message[MSG_SIZE];
} shared_data;

int main(int argc, char** argv)
{
    int exit_status = EXIT_SUCCESS;

    /* Command line arguments */
    (void)argc;
    (void)argv;

    /* Waiting for the sender to create the file and the shared segment */
    int shm_id;
    while (true)
        {
        key_t key = ftok(SHM_FILE, PROJ_ID);
        if (key != (key_t)-1)
            {
            shm_id = shmget(key, sizeof(shared_data), 0);
            if (shm_id >= 0)
                break;
            }

        if (errno != ENOENT)
            {
            fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, SHM_FILE, strerror(errno));
            exit(EXIT_FAILURE);
            }

        struct timespec req = {0, 200000000};
        nanosleep(&req, NULL);
        }

    shared_data *shm_ptr = (shared_data *)shmat(shm_id, NULL, SHM_RDONLY);
    if (shm_ptr == (void *)-1)
        {
        fprintf(stderr, "%s: shmat: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
        }

    /* Main loop */
    while (!shm_ptr->finished)
        {
        char local[MSG_SIZE];
        unsigned s1, s2;

        /* Waiting for a consistent snapshot */
        while (true)
            {
            s1 = shm_ptr->seq;
            if (s1 & 1u)
                {
                /* The sender is writing (or was killed while writing) */
                struct timespec wait_req = {0, 1000000};
                nanosleep(&wait_req, NULL);
                continue;
                }
            __sync_synchronize();

            memcpy(local, shm_ptr->message, MSG_SIZE);

            __sync_synchronize();
            s2 = shm_ptr->seq;
            if (s1 == s2)
                break;
            }

        local[MSG_SIZE - 1] = '\0';

        time_t now = time(NULL);
        struct tm tm_now;
        localtime_r(&now, &tm_now);

        char timebuf[64];
        strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", &tm_now);

        printf("my_time=%s my_pid=%d received=\"%s\"\n",
               timebuf, (int)getpid(), local);
        fflush(stdout);

        struct timespec req = {0, 500000000};
        nanosleep(&req, NULL);
        }

    printf("%s: sender has stopped\n", PROGRAM_NAME);
    shmdt(shm_ptr);

    return exit_status;
}