#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "config.h"
#include "ipc.h"

/* Run main controller loop, including emergency handling. */
void controller_process_run(const Config *config);

#endif
