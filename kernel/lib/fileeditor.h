#ifndef FILEEDITOR_H
#define FILEEDITOR_H

#include <stdint.h>
#include <stdbool.h>
#include "lib/shell.h"
#include "lib/string.h"
#include "drivers/fat32.h"
#include "lib/users.h"
#include "lib/video.h"

// #define STRING_RIGHT_OFFSET (framebuffer->width - 100)
// #define ED_MAX_CHAR ((STRING_RIGHT_OFFSET - STRING_LEFT_OFFSET) / char_width)
#define EDITOR_TEXT_Y (30 + 4 * (char_height + 2))
#define INFO_LINES 6
#define MAX_BUFFER_SIZE 65536
#define MAX_PAGES 32
extern bool is_only_readable;

typedef struct
{
    bool active;

    char filename[256];
    file_descriptor_t file;
    char buffer[MAX_BUFFER_SIZE];
    uint32_t size;

    // cursor position in text
    int cursor_pos;
    int current_line;

    int scroll_line;

    int current_page;
    int page_count;
    int page_start[MAX_PAGES];
    int page_end[MAX_PAGES];

    uint32_t screen_backup[1920 * 1080];
    int saved_draw_x;
    int saved_draw_y;

} editor_t;


extern editor_t editor;

void editor_draw_page(void);
void editor_check_page_change(void);

void editor_get_xy(int pos, int *x, int *y);

void editor_clear_screen(void);

void editor_draw(void);
void editor_open(const char *filename);
void editor_close(void);
void editor_save(void);

void editor_keyboard_update(uint16_t kb_input);

//Keyboard functions:
void editor_char(uint8_t c);
void editor_backspace(void);
void editor_delete(void);
void editor_right_arrow(void);
void editor_left_arrow(void);
void editor_up_arrow(void);
void editor_down_arrow(void);
void editor_pos1(bool is_strg_active);
void editor_end(bool is_strg_active);
void editor_enter(void);

#endif // FILEEDITOR_H