#ifndef DRAW_H_
#define DRAW_H_

#include "limine.h"  
#include <stdint.h>
#include <stddef.h>
#include "lib/font.h"
#include "lib/io.h"
#include "lib/serial.h"
#include "drivers/fat32.h"
#include "lib/shell.h"

// string output constants
#define STRING_LEFT_OFFSET 50
// small font
#define CHAR_WIDTH_8X8 8
#define CHAR_HEIGHT_8X8 8
#define CHAR_BYTES_8X8 8
// big font
#define CHAR_WIDTH_12X16 12
#define CHAR_HEIGHT_12X16 16
#define CHAR_BYTES_12X16 32
//bigger font
#define CHAR_WIDTH_12X24 12
#define CHAR_HEIGHT_12X24 24
#define CHAR_BYTES_12X24 48

#define CHAR_WIDTH_16X32 16
#define CHAR_HEIGHT_16X32 32
#define CHAR_BYTES_16X32 64

extern struct limine_framebuffer *framebuffer;
extern int draw_x_pos;
extern int draw_y_pos;

extern int char_width;
extern int char_height;
extern int char_bytes;
extern volatile uint32_t *fb_ptr;
extern size_t pitch_div4;


//Font-Settings

typedef enum
{
    FONT_8X8,
    FONT_12X16,
    FONT_12X24,
    FONT_16X32
} font_type_t;

void set_font(font_type_t type);

int max_char_line(void);

void draw_string(struct limine_framebuffer *fb, const char *str, uint32_t color);
void draw_char(struct limine_framebuffer *fb, uint8_t c, uint32_t color);
void clear_char(struct limine_framebuffer *fb, int draw_x_pos, int draw_y_pos);
void newline(struct limine_framebuffer *framebuffer);
void newline_str(struct limine_framebuffer *framebuffer);
void draw_int(struct limine_framebuffer *fb, int number, uint32_t color);

void draw_free_char(struct limine_framebuffer *fb, uint8_t c, int x, int y, uint32_t color);
void shift_framebuffer(struct limine_framebuffer *framebuffer);
void set_draw_pos(int new_x, int new_y);
 void draw_start(struct limine_framebuffer *framebuffer);

#endif // DRAW_H_
