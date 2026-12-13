#pragma GCC target("general-regs-only")

#include "lib/interrupts.h"
#include "lib/io.h"
#include "lib/serial.h"
#include "drivers/keyboard.h"

#define IDT_ENTRIES 256
#define LAPIC_BASE 0xFEE00000ULL
#define IOAPIC_BASE 0xFEC00000ULL

struct idt_entry
{
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} __attribute__((packed));

struct idt_ptr
{
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct idt_entry idt[IDT_ENTRIES];
static struct idt_ptr idtr;
static volatile uint64_t timer_ticks = 0;
static uint64_t virt_lapic = 0;
static uint64_t virt_ioapic = 0;

// --- APIC & IOAPIC in one function ---
static inline void lapic_write(uint32_t reg, uint32_t val)
{
    *(volatile uint32_t *)(virt_lapic + reg) = val;
}

static inline uint32_t lapic_read(uint32_t reg)
{
    return *(volatile uint32_t *)(virt_lapic + reg);
}

static void ioapic_write(uint8_t reg, uint32_t val)
{
    *(volatile uint32_t *)(virt_ioapic + 0x00) = reg;
    *(volatile uint32_t *)(virt_ioapic + 0x10) = val;
}

static uint32_t ioapic_read(uint8_t reg)
{
    *(volatile uint32_t *)(virt_ioapic + 0x00) = reg;
    return *(volatile uint32_t *)(virt_ioapic + 0x10);
}

// routes a Hardware-IRQ (e.g. IRQ 1) to a IDT-vector (e.g. 33) to CPU 0
static void ioapic_set_irq(uint8_t irq, uint8_t vector, uint32_t lapic_id)
{
    uint32_t low_index = 0x10 + irq * 2;
    uint32_t high_index = 0x10 + irq * 2 + 1;

    // Goal-CPU (Local APIC ID) to High-Register (Bits 24-31)
    uint32_t high = ioapic_read(high_index);
    high &= ~0xFF000000;
    high |= (lapic_id << 24);
    ioapic_write(high_index, high);

    // Setting Vector and deleting mask (Bit 16) 
    uint32_t low = ioapic_read(low_index);
    low &= ~0x000100FF; 
    low |= vector;      
    ioapic_write(low_index, low);
}

// --- IDT SETUP ---
static uint16_t get_limine_cs(void)
{
    uint16_t cs;
    __asm__ volatile("mov %%cs, %0" : "=r"(cs));
    return cs;
}

static void idt_set_descriptor(uint8_t vector, void *isr, uint8_t flags)
{
    uint64_t addr = (uint64_t)isr;
    idt[vector].offset_low = addr & 0xFFFF;
    idt[vector].selector = get_limine_cs();
    idt[vector].ist = 0;
    idt[vector].type_attr = flags;
    idt[vector].offset_mid = (addr >> 16) & 0xFFFF;
    idt[vector].offset_high = (addr >> 32) & 0xFFFFFFFF;
    idt[vector].zero = 0;
}

// --- EXCEPTION HANDLER ---
__attribute__((interrupt)) static void gpf_handler(struct interrupt_frame *frame, uint64_t error_code)
{
    debug_printf("EXCEPTION #13 GPF! Error: 0x%x, RIP: 0x%x\n", (uint32_t)error_code, (uint32_t)frame->ip);
    __asm__ volatile("cli; hlt");
    while (1)
        ;
}

__attribute__((interrupt)) static void page_fault_handler(struct interrupt_frame *frame, uint64_t error_code)
{
    uint64_t cr2;
    __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
    debug_printf("EXCEPTION #14 Page Fault! CR2: 0x%x, RIP: 0x%x\n", (uint32_t)cr2, (uint32_t)frame->ip);
    __asm__ volatile("cli; hlt");
    while (1)
        ;
}

__attribute__((interrupt)) static void exception_handler(struct interrupt_frame *frame)
{
    debug_printf("CPU EXCEPTION (0-31)! RIP: 0x%x\n", (uint32_t)frame->ip);
    __asm__ volatile("cli; hlt");
    while (1)
        ;
}

// --- HARDWARE IRQ HANDLER ---
__attribute__((interrupt)) static void irq0_timer_handler(struct interrupt_frame *frame)
{
    (void)frame;
    if (timer_ticks == 0)
    {
        debug_printf("SUCCESS: APIC/PIT Timer feuert!\n");
    }
    timer_ticks++;
    lapic_write(0xB0, 0); // APIC End-Of-Interrupt (EOI)
}

__attribute__((interrupt)) static void irq1_keyboard_handler(struct interrupt_frame *frame)
{
    (void)frame;
    uint8_t scancode = inb(0x60);
    keyboard_push_scancode(scancode);
    lapic_write(0xB0, 0); // APIC End-Of-Interrupt (EOI)
}

__attribute__((interrupt)) static void spurious_handler(struct interrupt_frame *frame)
{
    (void)frame;
}

static void lapic_timer_init(void)
{
    lapic_write(0x3E0, 0x03);         // divisor 16
    lapic_write(0x320, 0x20000 | 32); // Periodic Mode + Vektor 32
    lapic_write(0x380, 1000000);      // ~10 ms at 100 MHz APIC-Bus-Takt
}
void idt_init(uint64_t hhdm_offset)
{
    virt_lapic = hhdm_offset + LAPIC_BASE;
    virt_ioapic = hhdm_offset + IOAPIC_BASE;

    debug_printf("Initialisiere IDT & IOAPIC (HHDM=0x%llx)...\n", hhdm_offset);

    for (int i = 0; i < IDT_ENTRIES; i++)
    {
        idt_set_descriptor((uint8_t)i, exception_handler, 0x8E);
    }
    idt_set_descriptor(13, gpf_handler, 0x8E);
    idt_set_descriptor(14, page_fault_handler, 0x8E);

    // mask old 8259-PIC  (deactivate)
    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);

    // activate local APIC
    idt_set_descriptor(0xFF, spurious_handler, 0x8E);
    lapic_write(0xF0, lapic_read(0xF0) | 0x1FF);

    // intern Local-APIC-Timer to ~100 Hz (Vektor 32)
    idt_set_descriptor(32, irq0_timer_handler, 0x8E);
    lapic_timer_init();

    // Keyboard-Handler to IDT
    idt_set_descriptor(33, irq1_keyboard_handler, 0x8E);

    // PS/2 Controller not blocking activate (without waiting for port 0x64!)
    outb(0x64, 0xAE);

    // clearing the rest of the bytes
    while (inb(0x64) & 0x01)
    {
        inb(0x60);
    }

    idtr.limit = sizeof(idt) - 1;
    idtr.base = (uint64_t)&idt;

    __asm__ volatile("lidt %0" : : "m"(idtr));

    // Activate IOAPIC for Keyboard (IRQ 1 -> Vektor 33)
    uint32_t bsp_lapic_id = (lapic_read(0x20) >> 24) & 0xFF;
    ioapic_set_irq(1, 33, bsp_lapic_id);

    // Starting interrupt immediately
    __asm__ volatile("sti");
    debug_printf("IDT & IOAPIC erfolgreich aktiviert!\n");
}


uint64_t get_timer_ticks(void)
{
    return timer_ticks;
}
