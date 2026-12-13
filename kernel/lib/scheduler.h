#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>
#include "drivers/time.h"
#include "lib/interrupts.h"

typedef void (*task_func_t)(void);

void scheduler_add_task(task_func_t func);
void scheduler_run(void);
uint8_t scheduler_get_cpu_usage(void);

#endif
