#ifndef CURSOR_H
#define CURSOR_H

#include <stdint.h>
#include <stdbool.h>

#include "lib/draw.h"
#include "drivers/time.h"

extern uint8_t cursor_char1;
extern uint8_t cursor_char2; // or 179
extern uint8_t cursor_char;
extern bool is_cursor;
extern uint64_t cursor_last_blink;

extern bool cursor_visible;

void draw_cursor(struct limine_framebuffer *fb, int i);
void clear_cursor(struct limine_framebuffer *fb, int i);

void activity_cursor_update(void);


#endif