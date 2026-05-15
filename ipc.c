/*=============================================================
 * ipc.c
 *============================================================*/

#include "ipc.h"

/*=============================================================
 * Global Variables
 *============================================================*/

int shm_id = -1;
int sem_id = -1;
int msg_id = -1;

SharedData *shared_data = NULL;

/*=============================================================
 * Shared Memory Initialization
 *============================================================*/

void init_shared_memory()
{
    key_t key;

    key = ftok(IPC_PATH, SHM_PROJ_ID);

    if (key == -1)
    {
        perror("ftok - shared memory");
        exit(EXIT_FAILURE);
    }

    shm_id = shmget(key,
                    sizeof(SharedData),
                    IPC_CREAT | 0666);

    if (shm_id == -1)
    {
        perror("shmget");
        exit(EXIT_FAILURE);
    }

    shared_data = (SharedData *) shmat(shm_id, NULL, 0);

    if (shared_data == (void *) -1)
    {
        perror("shmat");
        exit(EXIT_FAILURE);
    }

    /*
     * Initialize shared memory values
     */

    shared_data->north_south_light = GREEN;
    shared_data->east_west_light   = RED;

    shared_data->north_south_timer = 30;
    shared_data->east_west_timer   = 30;

    shared_data->pedestrian_request = 0;

    shared_data->emergency_vehicle = 0;
    shared_data->emergency_direction = -1;

    shared_data->system_status = SYSTEM_RUNNING;

    printf("[IPC] Shared memory initialized\n");
}

/*=============================================================
 * Detach Shared Memory
 *============================================================*/

void detach_shared_memory()
{
    if (shmdt(shared_data) == -1)
    {
        perror("shmdt");
    }
}

/*=============================================================
 * Semaphore Initialization
 *============================================================*/

void init_semaphores()
{
    key_t key;

    union semun arg;

    key = ftok(IPC_PATH, SEM_PROJ_ID);

    if (key == -1)
    {
        perror("ftok - semaphore");
        exit(EXIT_FAILURE);
    }

    sem_id = semget(key,
                    NUM_SEMAPHORES,
                    IPC_CREAT | 0666);

    if (sem_id == -1)
    {
        perror("semget");
        exit(EXIT_FAILURE);
    }

    /*
     * Initialize semaphore value
     * 1 => unlocked
     */

    arg.val = 1;

    if (semctl(sem_id,
               SEM_MUTEX,
               SETVAL,
               arg) == -1)
    {
        perror("semctl");
        exit(EXIT_FAILURE);
    }

    printf("[IPC] Semaphore initialized\n");
}

/*=============================================================
 * Semaphore WAIT (P)
 *============================================================*/

void semaphore_wait()
{
    struct sembuf operation;

    operation.sem_num = SEM_MUTEX;
    operation.sem_op  = -1;
    operation.sem_flg = SEM_UNDO;

    if (semop(sem_id, &operation, 1) == -1)
    {
        perror("semop wait");
        exit(EXIT_FAILURE);
    }
}

/*=============================================================
 * Semaphore SIGNAL (V)
 *============================================================*/

void semaphore_signal()
{
    struct sembuf operation;

    operation.sem_num = SEM_MUTEX;
    operation.sem_op  = 1;
    operation.sem_flg = SEM_UNDO;

    if (semop(sem_id, &operation, 1) == -1)
    {
        perror("semop signal");
        exit(EXIT_FAILURE);
    }
}

/*=============================================================
 * Message Queue Initialization
 *============================================================*/

void init_message_queue()
{
    key_t key;

    key = ftok(IPC_PATH, MSG_PROJ_ID);

    if (key == -1)
    {
        perror("ftok - message queue");
        exit(EXIT_FAILURE);
    }

    msg_id = msgget(key,
                    IPC_CREAT | 0666);

    if (msg_id == -1)
    {
        perror("msgget");
        exit(EXIT_FAILURE);
    }

    printf("[IPC] Message queue initialized\n");
}

/*=============================================================
 * Send Message
 *============================================================*/

void send_message(long type, const char *text)
{
    Message msg;

    msg.message_type = type;

    strncpy(msg.message_text,
            text,
            sizeof(msg.message_text));

    if (msgsnd(msg_id,
               &msg,
               sizeof(msg.message_text),
               0) == -1)
    {
        perror("msgsnd");
        exit(EXIT_FAILURE);
    }
}

/*=============================================================
 * Receive Message
 *============================================================*/

void receive_message(long type, Message *msg)
{
    if (msgrcv(msg_id,
               msg,
               sizeof(msg->message_text),
               type,
               0) == -1)
    {
        perror("msgrcv");
        exit(EXIT_FAILURE);
    }
}

/*=============================================================
 * Cleanup IPC Resources
 *============================================================*/

void cleanup_ipc()
{
    /*
     * Detach shared memory
     */

    detach_shared_memory();

    /*
     * Remove shared memory
     */

    if (shmctl(shm_id,
               IPC_RMID,
               NULL) == -1)
    {
        perror("shmctl");
    }

    /*
     * Remove semaphore
     */

    if (semctl(sem_id,
               0,
               IPC_RMID) == -1)
    {
        perror("semctl IPC_RMID");
    }

    /*
     * Remove message queue
     */

    if (msgctl(msg_id,
               IPC_RMID,
               NULL) == -1)
    {
        perror("msgctl");
    }

    printf("[IPC] IPC resources cleaned up\n");
}
