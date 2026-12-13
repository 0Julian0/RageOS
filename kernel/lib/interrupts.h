#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <stdint.h>

// Struct for Interrupt-Frame
struct interrupt_frame {
    uint64_t ip;
    uint64_t cs;
    uint64_t flags;
    uint64_t sp;
    uint64_t ss;
};

// Initalising IDT, PIC, Timer and activation Interrupts
void idt_init(uint64_t hhdm_offset);

// Getting Timer-Ticks from CPU
uint64_t get_timer_ticks(void);

#endif //INTERRUPTS_H
