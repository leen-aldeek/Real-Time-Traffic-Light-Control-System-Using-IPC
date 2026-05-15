#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "config.h"
#include "ipc.h"
#include "controller.h"
#include "emergency.h"

static volatile sig_atomic_t g_stop_requested = 0;

static void handle_signal(int signo)
{
    (void)signo;
    g_stop_requested = 1;
}


int main(int argc, char *argv[])
{
    Config config;
    pid_t controller_pid = -1;
    pid_t emergency_pid = -1;
    int status;

    if (argc != 2)
    {
        printf("Usage: %s <config_file>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    if (load_config(argv[1], &config) == -1)
    {
        printf("Failed to load configuration.\n");
        exit(EXIT_FAILURE);
    }

    if (validate_config(&config) == -1)
    {
        printf("Configuration validation failed.\n");
        exit(EXIT_FAILURE);
    }

    print_config(&config);

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    init_shared_memory();
    init_semaphores();
    init_message_queue();

    controller_pid = fork();
    if (controller_pid < 0)
    {
        perror("fork controller");
        cleanup_ipc();
        exit(EXIT_FAILURE);
    }
    if (controller_pid == 0)
    {
        controller_process_run(&config);
        exit(EXIT_SUCCESS);
    }

    emergency_pid = fork();
    if (emergency_pid < 0)
    {
        perror("fork emergency");
        kill(controller_pid, SIGTERM);
        waitpid(controller_pid, NULL, 0);
        cleanup_ipc();
        exit(EXIT_FAILURE);
    }
    if (emergency_pid == 0)
    {
        emergency_process_run(&config);
        exit(EXIT_SUCCESS);
    }

    printf("\nSystem initialized successfully. Press Ctrl+C to stop.\n");

    while (!g_stop_requested)
    {
        pid_t exited = waitpid(-1, &status, WNOHANG);
        if (exited == controller_pid || exited == emergency_pid)
        {
            printf("[MAIN] Child process exited. Stopping system.\n");
            g_stop_requested = 1;
            break;
        }
        sleep(1);
    }

    semaphore_wait();
    shared_data->system_status = SYSTEM_STOPPED;
    semaphore_signal();

    if (controller_pid > 0)
        kill(controller_pid, SIGTERM);
    if (emergency_pid > 0)
        kill(emergency_pid, SIGTERM);

    waitpid(controller_pid, NULL, 0);
    waitpid(emergency_pid, NULL, 0);
    cleanup_ipc();
    printf("[MAIN] System shutdown complete.\n");

    return 0;
}
