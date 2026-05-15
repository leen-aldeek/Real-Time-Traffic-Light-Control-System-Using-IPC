#ifndef EMERGENCY_H
#define EMERGENCY_H

#include "config.h"
#include "ipc.h"
#include <time.h>

/* Message types used for emergency module communication. */
#define MSG_EMERGENCY_DETECTED 3L
#define MSG_EMERGENCY_CLEARED  4L

/* Probability: numer/denom chance each cycle to trigger emergency. */
#define EMERGENCY_PROBABILITY_NUMER 1
#define EMERGENCY_PROBABILITY_DENOM 5

/* Default emergency priority used in messages/logging. */
#define EMERGENCY_PRIORITY 1

typedef enum
{
    DIR_NORTH = 0,
    DIR_SOUTH = 1,
    DIR_EAST  = 2,
    DIR_WEST  = 3,
    DIR_COUNT = 4
} Direction;

typedef struct
{
    int min_interval;
    int max_interval;
    int emergency_duration;
} EmergencyConfig;

typedef struct
{
    Direction direction;
    int priority;
    int active;
    time_t detected_at;
} EmergencyEvent;

const char *direction_name(Direction dir);
int generate_emergency(const Config *config, EmergencyEvent *event);
void send_emergency_detected(const EmergencyEvent *event);
void send_emergency_cleared(const EmergencyEvent *event);
void emergency_process_run(const Config *config);

#endif
