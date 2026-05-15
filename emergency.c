#include "emergency.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

 // Internal helpers, static mean they are private to this file and not visible outside.
static int  random_interval(int min, int max);
static Direction random_direction(void);

 // direction_name, for logging purposes, is not static because it's also used by the controller process when parsing messages from the emergency process.
const char *direction_name(Direction dir)
{
    switch (dir)
    {
        case DIR_NORTH: return "NORTH";
        case DIR_SOUTH: return "SOUTH";
        case DIR_EAST:  return "EAST";
        case DIR_WEST:  return "WEST";
        default:        return "UNKNOWN";
    }
}

int generate_emergency(const Config *config, EmergencyEvent *event)
{
    
    int roll = rand() % EMERGENCY_PROBABILITY_DENOM;// [0, DENOM), e.g. if DENOM=20, roll is in [0, 19]
    if (roll >= EMERGENCY_PROBABILITY_NUMER)
    {
        // No emergency this time, because the roll did not fall within the "fire" range.
        return 0;
    }
     // if an emergency vehicle has appeared,Pick a random incoming direction.
    event->direction   = random_direction();
    event->detected_at = time(NULL);// unix timestamp of detection.
    event->priority    = EMERGENCY_PRIORITY;
    event->active      = 1;// mark the event as active so the main loop knows to hold the emergency phase for the configured duration.
    printf("[EMERGENCY] Emergency vehicle detected from %s ""(priority=%d)\n",direction_name(event->direction),event->priority);
    return 1;
    /* suppress unused-parameter warning */
    (void) config;// for warning suppression.
}

void send_emergency_detected(const EmergencyEvent *event)
{
    char text[128];
   // Shared memory (protected by semaphore), "locked".
    semaphore_wait();
    shared_data->emergency_vehicle = 1;// Emergency active. The controller process will see this flag and know to prioritize the emergency direction.
    shared_data->emergency_direction = (int) event->direction;

    semaphore_signal();// unlock the semaphore.
    // Message queue: send a message with the event details for logging and debugging purposes.
    snprintf(text, sizeof(text),
             "EMERGENCY_DETECTED dir=%s priority=%d time=%ld",
             direction_name(event->direction),
             event->priority,
             (long) event->detected_at);

    send_message(MSG_EMERGENCY_DETECTED, text);

    printf("[EMERGENCY] Signal sent to controller: %s\n", text);
}
// stop the emergency phase by clearing the flag in shared memory and sending a message to the controller so it can resume normal operation.
void send_emergency_cleared(const EmergencyEvent *event)
{
    char text[128];
    semaphore_wait();
    shared_data->emergency_vehicle = 0;
    shared_data->emergency_direction = -1;
    semaphore_signal();
    snprintf(text, sizeof(text),
             "EMERGENCY_CLEARED dir=%s time=%ld",
             direction_name(event->direction),
             (long) time(NULL));

    send_message(MSG_EMERGENCY_CLEARED, text);

    printf("[EMERGENCY] Emergency cleared: %s\n", text);
}

void emergency_process_run(const Config *config)
{
    EmergencyEvent event;

    printf("[EMERGENCY] Emergency process started  "
           "(interval: %d-%d s, fire probability: %d/%d)\n",
           config->emergency_min_interval,
           config->emergency_max_interval,
           EMERGENCY_PROBABILITY_NUMER,
           EMERGENCY_PROBABILITY_DENOM);

    srand((unsigned int) (time(NULL) ^ getpid()));

    while (1)
    {

//so the emergency process wakes up much less frequently than the vehicle process.
// random_interval is a function that generates a random number between the configured min and max interval for emergencies.      
int sleep_time = random_interval(
                             config->emergency_min_interval,
                             config->emergency_max_interval);

        printf("[EMERGENCY] Next check in %d s\n", sleep_time);
        sleep((unsigned int) sleep_time);
        semaphore_wait();
        int status = shared_data->system_status;
        semaphore_signal();
        if (status == SYSTEM_STOPPED)
        {
            printf("[EMERGENCY] System stopped — exiting process.\n");
            break;
        }
        memset(&event, 0, sizeof(event));
        if (!generate_emergency(config, &event))
        {
            // No emergency this cycle — back to sleep.
            printf("[EMERGENCY] No emergency this cycle.\n");
            continue;
        }

        semaphore_wait();
        int already_active = shared_data->emergency_vehicle;
        semaphore_signal();

        if (already_active != 0)
        {
            printf("[EMERGENCY] Emergency already active — "
                   "skipping new event.\n");
            continue;
        }
        send_emergency_detected(&event);
        printf("[EMERGENCY] Emergency active for %d s "
               "(direction: %s)\n",
               config->emergency_time,
               direction_name(event.direction));

        sleep((unsigned int) config->emergency_time);
        event.active = 0;
        send_emergency_cleared(&event);
        printf("[EMERGENCY] Emergency phase ended.\n");
        semaphore_wait();
        status = shared_data->system_status;
        semaphore_signal();
        if (status == SYSTEM_STOPPED)
        {
            printf("[EMERGENCY] System stopped — exiting process.\n");
            break;
        }
    }
    printf("[EMERGENCY] Emergency process exiting.\n");
}

//
static int random_interval(int min, int max)
{
    if (max <= min)
    {
        return min;
    }

    return min + (rand() % (max - min + 1));
}

static Direction random_direction(void)
{
    return (Direction) (rand() % DIR_COUNT);
}
