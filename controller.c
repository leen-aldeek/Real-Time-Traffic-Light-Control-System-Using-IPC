#include "controller.h"
#include "emergency.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/msg.h>

static void set_light(int *light_field, int new_state,const char *axis_name)
{
    *light_field = new_state;

    printf("[CONTROLLER] %s light -> %s\n",
           axis_name,
           (new_state == GREEN)  ? "GREEN"  :
           (new_state == YELLOW) ? "YELLOW" : "RED");
}


static int safe_timed_sleep(int seconds)
{
    int i;
    int status;
    for (i = 0; i < seconds; i++)
    {
        sleep(1);
        semaphore_wait();//lock the semaphore to check the system status after waking up from sleep.
        status = shared_data->system_status;
        semaphore_signal();// release the semaphore after checking the status.
        if (status == SYSTEM_STOPPED)
        {
            return 1;   
        }
    }
    return 0;   
}
// to clean the message queue of any pending MSG_EMERGENCY_CLEARED messages that might have been sent during the emergency handling but not yet processed by the controller.
static void drain_emergency_cleared(void)
{
    Message msg;
    msgrcv(msg_id,&msg,sizeof(msg.message_text),MSG_EMERGENCY_CLEARED,IPC_NOWAIT);
}

int check_emergency_flag(int *out_direction)
{
    int active;
    int dir;
    semaphore_wait();
    active = shared_data->emergency_vehicle;
    dir    = shared_data->emergency_direction;
    semaphore_signal();
    if (out_direction != NULL)
    {
        *out_direction = (active != 0) ? dir : -1;
    }

    return (active != 0) ? 1 : 0;
}

int controller_check_emergency_message(void)
{
    // here we check the message queue for any pending emergency messages. even if we check the shared memory flag every cycle, we might miss an emergency that was just detected but not yet reflected in shared memory due to scheduling delays. by checking the message queue, we can catch any new emergencies that have been signaled by the emergency process and ensure we respond to them promptly.
    Message msg;
    int     ret;
    ret = msgrcv(msg_id,&msg,sizeof(msg.message_text),MSG_EMERGENCY_DETECTED,IPC_NOWAIT);
    if (ret == -1)
    {
        return 0;
    }
    printf("[CONTROLLER] Emergency message received: %s\n",msg.message_text);
    return 1;
}

void handle_emergency(const Config *config, int emerg_dir)
{
    int emerg_axis_is_NS;   // emergency on NS axis = 1, EW = 0.
    emerg_axis_is_NS = (emerg_dir == DIR_NORTH || emerg_dir == DIR_SOUTH) ? 1 : 0;

    printf("[CONTROLLER] === EMERGENCY HANDLING START ===\n");
    printf("[CONTROLLER] Emergency vehicle from: %s  (axis: %s)\n",direction_name((Direction) emerg_dir),emerg_axis_is_NS ? "NORTH-SOUTH" : "EAST-WEST");
     // Suppress pedestrian crossing immediately.
    semaphore_wait();
    shared_data->pedestrian_request = 0;
    semaphore_signal();
    printf("[CONTROLLER] Pedestrian requests suppressed.\n");
    semaphore_wait();
    if (shared_data->north_south_light == GREEN)
    {
        set_light(&shared_data->north_south_light,
                  YELLOW, "NORTH-SOUTH");
    }
    if (shared_data->east_west_light == GREEN)
    {
        set_light(&shared_data->east_west_light,
                  YELLOW, "EAST-WEST");
    }

    semaphore_signal();
    printf("[CONTROLLER] Yellow phase: %d s\n",
           config->yellow_time);

    if (safe_timed_sleep(config->yellow_time))
    {
        /* System stopped during yellow — abort cleanly */
        printf("[CONTROLLER] Shutdown during emergency yellow phase.\n");
        return;
    }
    semaphore_wait();
    set_light(&shared_data->north_south_light, RED, "NORTH-SOUTH");
    set_light(&shared_data->east_west_light,   RED, "EAST-WEST");
    semaphore_signal();
    printf("[CONTROLLER] All-RED safety gap: %d s\n",config->all_red_time);
    if (safe_timed_sleep(config->all_red_time))
    {
        printf("[CONTROLLER] Shutdown during all-red gap.\n");
        return;
    }
     // Grant GREEN to the emergency axis only.
    semaphore_wait();
    if (emerg_axis_is_NS)
    {
        set_light(&shared_data->north_south_light, GREEN, "NORTH-SOUTH");
        set_light(&shared_data->east_west_light,   RED,   "EAST-WEST");
    }
    else
    {
        set_light(&shared_data->east_west_light,   GREEN, "EAST-WEST");
        set_light(&shared_data->north_south_light, RED,   "NORTH-SOUTH");
    }

    semaphore_signal();
    printf("[CONTROLLER] Emergency GREEN granted to %s axis.\n",emerg_axis_is_NS ? "NORTH-SOUTH" : "EAST-WEST");
     // Hold emergency GREEN for emergency_time.
    printf("[CONTROLLER] Emergency phase: %d s\n",
           config->emergency_time);

    if (safe_timed_sleep(config->emergency_time))
    {
        printf("[CONTROLLER] Shutdown during emergency green phase.\n");
        // Still do the safe RED transition before exit */
        semaphore_wait();
        set_light(&shared_data->north_south_light, RED, "NORTH-SOUTH");
        set_light(&shared_data->east_west_light,   RED, "EAST-WEST");
        semaphore_signal();
        drain_emergency_cleared();
        return;
    }
     //Emergency axis: GREEN -> YELLOW -> RED, after the emergency phase ends, we transition the emergency axis from GREEN to YELLOW, then to RED.
    semaphore_wait();
    if (emerg_axis_is_NS)
    {
        set_light(&shared_data->north_south_light, YELLOW, "NORTH-SOUTH");
    }
    else
    {
        set_light(&shared_data->east_west_light, YELLOW, "EAST-WEST");
    }
    semaphore_signal();
    printf("[CONTROLLER] Emergency YELLOW: %d s\n",
           config->yellow_time);

    if (safe_timed_sleep(config->yellow_time))
    {
        printf("[CONTROLLER] Shutdown during emergency yellow (end).\n");

        semaphore_wait();
        set_light(&shared_data->north_south_light, RED, "NORTH-SOUTH");
        set_light(&shared_data->east_west_light,   RED, "EAST-WEST");
        semaphore_signal();

        drain_emergency_cleared();
        return;
    }
    semaphore_wait();
    set_light(&shared_data->north_south_light, RED, "NORTH-SOUTH");
    set_light(&shared_data->east_west_light,   RED, "EAST-WEST");
    semaphore_signal();
     // All-red gap before returning to normal.
    printf("[CONTROLLER] Post-emergency all-RED gap: %d s\n",config->all_red_time);
    safe_timed_sleep(config->all_red_time);
     // Drain MSG_EMERGENCY_CLEARED from the queue.
    drain_emergency_cleared();
    // Log end of emergency.
    printf("[CONTROLLER] === EMERGENCY HANDLING END ===\n");
    printf("[CONTROLLER] Resuming normal traffic schedule.\n");
}

void controller_process_run(const Config *config)
{
    int direction = -1;

    if (config == NULL)
    {
        printf("[CONTROLLER] config is NULL\n");
        return;
    }

    printf("[CONTROLLER] Process started.\n");

    while (1)
    {
        semaphore_wait();
        if (shared_data->system_status == SYSTEM_STOPPED)
        {
            semaphore_signal();
            break;
        }
        semaphore_signal();

        /* Pull new emergency detect messages quickly. */
        if (controller_check_emergency_message())
        {
            if (check_emergency_flag(&direction) && direction >= 0)
            {
                handle_emergency(config, direction);
            }
        }

        usleep(100000);
    }

    printf("[CONTROLLER] Process exiting.\n");
}
