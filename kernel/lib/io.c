#include "io.h"

// 8 Bit Read -- Writing

void outb(uint8_t data, uint16_t port) {
    __asm__ __volatile__ ("outb %0, %1" : : "a"(data), "Nd"(port));
}

uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ __volatile__ ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

// 16 Bit Read / Write

void outw(uint16_t data, uint16_t port) {
    __asm__ __volatile__("outw %0, %1" : : "a"(data), "Nd"(port));
}

uint16_t inw(uint16_t port){
    uint16_t ret;
    __asm__ __volatile__("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

// 32 Bit Read / Write

void outl(uint16_t port, uint32_t data) {
    __asm__ volatile("outl %0, %1" :: "a"(data), "Nd"(port));
}

uint32_t inl(uint16_t port) {
    uint32_t value;
    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
