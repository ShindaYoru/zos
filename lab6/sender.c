#define _DEFAULT_SOURCE

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

#define KEY_FILE "/tmp/prak9_key"
#define PROJ_ID  'S'
#define MSG_SIZE 128

#define PROGRAM_NAME "prak9_sender"

#define DELAY_SEC 3

/* Must be declared by the program, see man semctl */
union semun
{
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

volatile sig_atomic_t stop = 0;

void on_signal(int signo)
{
    (void)signo;
    stop = 1;
}

void fail(const char *what)
{
    fprintf(stderr, "%s: %s: %s\n", PROGRAM_NAME, what, strerror(errno));
    exit(EXIT_FAILURE);
}

/* op = -1 takes the semaphore, op = 1 releases it.
   SEM_UNDO releases it if the process dies while holding it */
int sem_change(int sem_id, short op)
{
    struct sembuf sb = {0, op, SEM_UNDO};
    return semop(sem_id, &sb, 1);
}

int main()
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGINT, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1)
    {
        fail("sigaction");
    }

    /* The file for ftok() is also a lock against a second sender */
    int fd = open(KEY_FILE, O_CREAT | O_RDWR, 0644);
    if (fd == -1)
    {
        fail("open");
    }
    if (flock(fd, LOCK_EX | LOCK_NB) == -1)
    {
        if (errno == EWOULDBLOCK)
        {
            fprintf(stderr, "%s: sender is already running\n", PROGRAM_NAME);
            exit(EXIT_FAILURE);
        }
        fail("flock");
    }

    key_t key = ftok(KEY_FILE, PROJ_ID);
    if (key == -1)
    {
        fail("ftok");
    }

    int shm_id = shmget(key, MSG_SIZE, IPC_CREAT | 0666);
    if (shm_id == -1)
    {
        fail("shmget");
    }
    char *shared = shmat(shm_id, NULL, 0);
    if (shared == (void *)-1)
    {
        fail("shmat");
    }

    /* A new semaphore gets value 1. An old one (after kill -9) is reused */
    int sem_id = semget(key, 1, IPC_CREAT | IPC_EXCL | 0666);
    if (sem_id != -1)
    {
        union semun arg;
        arg.val = 1;
        if (semctl(sem_id, 0, SETVAL, arg) == -1)
        {
            fail("semctl");
        }
    }
    else if (errno != EEXIST || (sem_id = semget(key, 1, 0666)) == -1)
    {
        fail("semget");
    }

    while (!stop)
    {
        if (sem_change(sem_id, -1) == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }
            fail("semop");
        }

        time_t now = time(NULL);
        char time_str[32];
        strftime(time_str, sizeof(time_str), "%H:%M:%S", localtime(&now));
        snprintf(shared, MSG_SIZE, "Sender time: %s, PID: %d", time_str, getpid());

        if (sem_change(sem_id, 1) == -1)
        {
            fail("semop");
        }

        sleep(DELAY_SEC);
    }

    /* Removing the semaphore also tells the receivers to stop */
    shmdt(shared);
    if (shmctl(shm_id, IPC_RMID, NULL) == -1)
    {
        fprintf(stderr, "%s: shmctl: %s\n", PROGRAM_NAME, strerror(errno));
    }
    if (semctl(sem_id, 0, IPC_RMID) == -1)
    {
        fprintf(stderr, "%s: semctl: %s\n", PROGRAM_NAME, strerror(errno));
    }
    close(fd);
    return 0;
}
