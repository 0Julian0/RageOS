#ifndef SHELL_H
#define SHELL_H

#include <stdint.h>
#include <stdbool.h>

#include "drivers/keyboard.h"
#include "lib/draw.h"
#include "lib/cursor.h"
#include "lib/video.h"
#include "lib/commands.h"


#define MAX_HISTORY 64
#define MAX_CMD_LEN 128

extern char history[MAX_HISTORY][MAX_CMD_LEN];
extern int history_count;
extern int history_index;

typedef struct
{
    char input_str[500];
    struct limine_framebuffer *framebuffer;

    int input_str_index;

    int cursor_pos;

    int left_offset;
    int input_start_y;

    bool is_command_ready;
} shell_state_t;

extern shell_state_t shell;


void shell_init(struct limine_framebuffer *fb, int left_offset, int start_y);
void shell_refresh(void);

void blink_cursor_update(void);


int cursor_x(void);
int cursor_y(void);
void update_cursor_position(void);

void clear_shell_command(void);
void redraw_shell_command(void);

void handle_char(uint8_t c);
void handle_backspace(void);
void handle_delete(void);
void handle_enter(void);
void handle_left_arrow(void);
void handle_right_arrow(void);
void handle_pos1(void);
void handle_end(void);
void handle_screensaver_start(void);

void keyboard_update(uint16_t kb_input);
void shell_print_uint(uint32_t num);

#endif