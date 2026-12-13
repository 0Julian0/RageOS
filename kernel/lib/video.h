#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>
#include <stddef.h>
#include "limine.h"
#include <stdbool.h>

extern uint32_t *backbuffer;
extern struct limine_framebuffer *global_fb;
extern uint32_t *global_backbuffer;
extern volatile bool cube_enabled;
extern volatile bool screensaver_active;


typedef struct {
    int32_t x;
    int32_t y;
    int32_t z;
} Point3D;

typedef struct {
    int32_t x;
    int32_t y;
} Point2D;

int32_t kernel_sin(int32_t deg);
int32_t kernel_cos(int32_t deg);

void draw_line(struct limine_framebuffer *fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color);
void render_cube(struct limine_framebuffer *fb, int32_t angle_x, int32_t angle_y, uint32_t color);

void draw_line_to_buffer(struct limine_framebuffer *fb, uint32_t *buffer, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color);
void render_cube_to_buffer(struct limine_framebuffer *fb, uint32_t *buffer, int32_t center_x, int32_t center_y, int32_t angle_x, int32_t angle_y, uint32_t color);

void clear_rect_buffer(struct limine_framebuffer *fb, uint32_t *backbuffer, uint32_t start_x, uint32_t start_y, uint32_t width, uint32_t height, uint32_t color);
void swap_rect(struct limine_framebuffer *fb, uint32_t *backbuffer, uint32_t start_x, uint32_t start_y, uint32_t width, uint32_t height);

void save_screen_to_buffer(struct limine_framebuffer *fb, uint32_t *save_buffer);
void restore_screen_from_buffer(struct limine_framebuffer *fb, uint32_t *save_buffer);
void run_cube_screensaver(struct limine_framebuffer *fb, uint32_t *backbuffer, uint32_t *save_buffer, uint32_t cube_color);

void second_core_main(struct limine_mp_info *info);
void fill_screen(struct limine_framebuffer *fb, uint32_t color);
uint32_t hue_to_rgb(uint16_t hue);

#endif // VIDEO_H 
