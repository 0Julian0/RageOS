#include "cursor.h"

uint8_t cursor_char1 = '_';
uint8_t cursor_char2 = 221; // or 179
uint8_t cursor_char = 221;
bool is_cursor = true;
uint64_t cursor_last_blink = 0;
bool cursor_visible;

void draw_cursor(struct limine_framebuffer *fb, int i)
{
    draw_free_char(fb, cursor_char, draw_x_pos += i,
         draw_y_pos, 0xFFFFFF);
}

void clear_cursor(struct limine_framebuffer *fb, int i)
{
    draw_free_char(fb, 219, draw_x_pos += i,
         draw_y_pos, 0x000000);
}

void activity_cursor_update(void)
{
    cursor_visible = true;
    cursor_last_blink = read_tsc();

    draw_cursor(framebuffer, 0);
}