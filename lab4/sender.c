#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/file.h>

#define PROGRAM_NAME "prak7_sender"
#define SHM_FILE     "/tmp/prak7_shm_key"
#define PROJ_ID      'P'
#define MSG_SIZE     128

typedef struct
{
    volatile unsigned seq;
    volatile int finished;
    char message[MSG_SIZE];
} shared_data;

static volatile sig_atomic_t stop = 0;

static void on_signal(int signo)
{
    (void)signo;
    stop = 1;
}

int main(int argc, char** argv)
{
    int exit_status = EXIT_SUCCESS;

    /* Command line arguments */
    (void)argc;
    (void)argv;

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGINT, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1)
        {
        fprintf(stderr, "%s: sigaction: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
        }


    int fd = open(SHM_FILE, O_CREAT | O_RDWR, 0644);
    if (fd < 0)
        {
        fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, SHM_FILE, strerror(errno));
        exit(EXIT_FAILURE);
        }


    if (flock(fd, LOCK_EX | LOCK_NB) == -1)
        {
        if (errno == EWOULDBLOCK)
            fprintf(stderr, "%s: sender is already running\n", PROGRAM_NAME);
        else
            fprintf(stderr, "%s: flock: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
        }

    /* Creating the shared memory segment */
    key_t key = ftok(SHM_FILE, PROJ_ID);
    if (key < 0)
        {
        fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, SHM_FILE, strerror(errno));
        exit(EXIT_FAILURE);
        }

    int shm_id = shmget(key, sizeof(shared_data), IPC_CREAT | 0666);
    if (shm_id < 0)
        {
        fprintf(stderr, "%s: shmget: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
        }

    shared_data *shm_ptr = (shared_data *)shmat(shm_id, NULL, 0);
    if (shm_ptr == (void *)-1)
        {
        fprintf(stderr, "%s: shmat: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
        }

    shm_ptr->seq = 0;
    shm_ptr->finished = 0;
    shm_ptr->message[0] = '\0';

    /* Main loop */
    while (!stop)
        {
        time_t now = time(NULL);
        struct tm tm_now;
        localtime_r(&now, &tm_now);

        char timebuf[64];
        strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", &tm_now);

        unsigned seq = shm_ptr->seq;
        shm_ptr->seq = seq + 1;

        snprintf(shm_ptr->message, MSG_SIZE, "time=%s pid=%d",
                 timebuf, (int)getpid());

        shm_ptr->seq = seq + 2;

        sleep(1);
        }

    shm_ptr->finished = 1;

    if (shmdt(shm_ptr) == -1)
        {
        fprintf(stderr, "%s: shmdt: %s\n", PROGRAM_NAME, strerror(errno));
        exit_status = EXIT_FAILURE;
        }
    if (shmctl(shm_id, IPC_RMID, NULL) == -1)
        {
        fprintf(stderr, "%s: shmctl: %s\n", PROGRAM_NAME, strerror(errno));
        exit_status = EXIT_FAILURE;
        }
    close(fd);

    return exit_status;
}