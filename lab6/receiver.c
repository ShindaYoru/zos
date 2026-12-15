#define _DEFAULT_SOURCE

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#define KEY_FILE "/tmp/prak9_key"
#define PROJ_ID  'S'
#define MSG_SIZE 128

#define PROGRAM_NAME "prak9_receiver"

/* op = -1 takes the semaphore, op = 1 releases it */
int sem_change(int sem_id, short op)
{
    struct sembuf sb = {0, op, SEM_UNDO};
    return semop(sem_id, &sb, 1);
}

int main()
{
    key_t key = ftok(KEY_FILE, PROJ_ID);
    if (key == -1)
    {
        fprintf(stderr, "%s: no key file: start sender first\n", PROGRAM_NAME);
        exit(EXIT_FAILURE);
    }

    int shm_id = shmget(key, MSG_SIZE, 0);
    int sem_id = semget(key, 1, 0);
    if (shm_id == -1 || sem_id == -1)
    {
        fprintf(stderr, "%s: no shared memory: start sender first\n", PROGRAM_NAME);
        exit(EXIT_FAILURE);
    }

    char *shared = shmat(shm_id, NULL, SHM_RDONLY);
    if (shared == (void *)-1)
    {
        fprintf(stderr, "%s: shmat: %s\n", PROGRAM_NAME, strerror(errno));
        exit(EXIT_FAILURE);
    }

    char last[MSG_SIZE] = "";

    while (1)
    {
        if (sem_change(sem_id, -1) == -1)
        {
            break;
        }

        /* Reading and printing are both done under the semaphore */
        if (strncmp(last, shared, MSG_SIZE) != 0)
        {
            snprintf(last, MSG_SIZE, "%s", shared);

            time_t now = time(NULL);
            char time_str[32];
            strftime(time_str, sizeof(time_str), "%H:%M:%S", localtime(&now));
            printf("Receiver time: %s, PID: %d, received: %s\n",
                   time_str, getpid(), last);
            fflush(stdout);
        }

        if (sem_change(sem_id, 1) == -1)
        {
            break;
        }

        usleep(200000);
    }

    /* EIDRM or EINVAL mean that the sender removed the semaphore */
    if (errno != EIDRM && errno != EINVAL)
    {
        fprintf(stderr, "%s: semop: %s\n", PROGRAM_NAME, strerror(errno));
        shmdt(shared);
        return EXIT_FAILURE;
    }
    printf("Sender has stopped\n");
    shmdt(shared);
    return 0;
}
