#ifndef IO_H

#define IO_H

#include <stdint.h>

void outb(uint8_t data, uint16_t port);
uint8_t inb(uint16_t port);

void outw(uint16_t data, uint16_t port);
uint16_t inw(uint16_t port);

void outl(uint16_t port, uint32_t data);
uint32_t inl(uint16_t port);

#endif // IO_H
