/*=============================================================
 * ipc.h *
 * Handles:
 *   - Shared Memory
 *   - Semaphores
 *   - Message Queues
 *
 * Shared Memory stores:
 *   - Traffic light states
 *   - Timers
 *   - System status
 *   - Emergency flag
 *   - Pedestrian request
 *
 * Semaphores:
 *   - Protect shared memory from race conditions
 *
 * Message Queue:
 *   - Event communication between processes
 *
 *============================================================*/

#ifndef IPC_H
#define IPC_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/msg.h>

/*=============================================================
 * Constants
 *============================================================*/

#define IPC_PATH       "."
#define SHM_PROJ_ID    'S'
#define SEM_PROJ_ID    'M'
#define MSG_PROJ_ID    'Q'

#define NUM_SEMAPHORES 1

/* Traffic Light States */
#define RED     0
#define YELLOW  1
#define GREEN   2

/* System Status */
#define SYSTEM_RUNNING 1
#define SYSTEM_STOPPED 0


/* Semaphore Index */
enum
{
    SEM_MUTEX = 0
};

/*=============================================================
 * union semun
 *============================================================*/

union semun
{
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

/*=============================================================
 * Shared Memory Structure
 *============================================================*/

typedef struct
{
    int north_south_light;
    int east_west_light;

    int north_south_timer;
    int east_west_timer;

    int pedestrian_request;

    int emergency_vehicle;

    int system_status;
    int emergency_direction;


} SharedData;

/*=============================================================
 * Message Queue Structure
 *============================================================*/

typedef struct
{
    long message_type;

    char message_text[128];

} Message;

/*=============================================================
 * Global IPC IDs
 *============================================================*/

extern int shm_id;
extern int sem_id;
extern int msg_id;

extern SharedData *shared_data;

/*=============================================================
 * Function Prototypes
 *============================================================*/

/* Shared Memory */
void init_shared_memory();
void detach_shared_memory();

/* Semaphores */
void init_semaphores();

void semaphore_wait();
void semaphore_signal();

/* Message Queue */
void init_message_queue();

void send_message(long type, const char *text);
void receive_message(long type, Message *msg);

/* Cleanup */
void cleanup_ipc();

#endif
