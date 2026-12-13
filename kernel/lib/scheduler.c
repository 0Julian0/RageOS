#include "scheduler.h"

#define MAX_TASKS 32

static task_func_t tasks[MAX_TASKS];

static int task_count = 0;

static uint8_t last_cpu_usage = 0;

static volatile uint64_t active_cycles = 0;
static volatile uint64_t idle_cycles = 0;

void scheduler_add_task(task_func_t func)
{
    if(task_count >= MAX_TASKS)
        return;

    tasks[task_count++] = func;
}

uint8_t scheduler_get_cpu_usage(void)
{
    uint64_t act = active_cycles;
    uint64_t idl = idle_cycles;
    uint64_t total = act + idl;

    // restore counter to always show the actuall load
    active_cycles = 0;
    idle_cycles = 0;

    if (total == 0) return 0;
    return (uint8_t)((act * 100) / total);
}

void scheduler_run(void)
{
    uint64_t active_cycles = 0;
    uint64_t idle_cycles = 0;
    uint64_t last_sample_tick = get_timer_ticks();

    while (1)
    {
        uint64_t t0 = read_tsc();

        for (int i = 0; i < task_count; i++)
        {
            tasks[i]();
        }

        uint64_t t1 = read_tsc();
        active_cycles += (t1 - t0);

        // CPU sleeps untill next Interrupt
        __asm__ volatile("hlt");

        uint64_t t2 = read_tsc();
        idle_cycles += (t2 - t1);

        // 1 time a second (100 Ticks at 100 Hz)
        uint64_t now_tick = get_timer_ticks();
        if (now_tick - last_sample_tick >= 100)
        {
            uint64_t total = active_cycles + idle_cycles;
            if (total > 0)
            {
                last_cpu_usage = (uint8_t)((active_cycles * 100) / total);
            }
            active_cycles = 0;
            idle_cycles = 0;
            last_sample_tick = now_tick;
        }
    }
}