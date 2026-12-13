#include "shell.h"

shell_state_t shell;

char history[MAX_HISTORY][MAX_CMD_LEN];
int history_count = 0;
int history_index = 0;

void shell_init(struct limine_framebuffer *fb, int left_offset, int start_y)
{
    shell.framebuffer = fb;
    shell.left_offset = left_offset;
    shell.input_start_y = start_y;

    shell.input_str[0] = '\0';
    shell.input_str_index = 0;
    shell.cursor_pos = 0;

    shell.is_command_ready = false;
}

void shell_refresh(void)
{
    shell.input_str[0] = '\0';
    shell.input_str_index = 0;
    shell.cursor_pos = 0;
    shell.is_command_ready = false;

    shell.input_start_y = draw_y_pos;
}


void blink_cursor_update(void)
{
    uint64_t now = read_tsc();

    const uint64_t blink_cycles = 1000000000ULL;

    if (now - cursor_last_blink < blink_cycles)
    {
        return;
    }

    cursor_last_blink = now;

    cursor_visible = !cursor_visible;

    if (cursor_visible)
    {
        draw_cursor(shell.framebuffer, 0);
    }
    else
    {
        clear_cursor(shell.framebuffer, 0);

        if (shell.cursor_pos >= shell.input_str_index)
        {
            return;
        }
        if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*',
                        draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        } else {
            draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                       draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        }
    }
}

int cursor_x(void)
{
    return shell.cursor_pos % max_char_line();
}

int cursor_y(void)
{
    return shell.cursor_pos / max_char_line();
}

void update_cursor_position(void)
{
    draw_x_pos = shell.left_offset + cursor_x() * char_width;
}

void clear_shell_command(void)
{
    int lines = (shell.input_str_index / max_char_line()) + 1; // max_char_line() is max. number of chars in a line 

    for (int line = 0; line < lines; line++)
    {
        int y = shell.input_start_y + line * (char_height + 4);

        for (int col = 0; col < max_char_line(); col++)
        {
            int x = shell.left_offset + col * char_width;

            clear_char(shell.framebuffer, x + char_width, y);
        }
    }
}

void redraw_shell_command(void)
{
    clear_shell_command();

    for (int i = 0; i < shell.input_str_index; i++)
    {
        int line = i / max_char_line();
        int column = i % max_char_line();

        int x = shell.left_offset + column * char_width;
        int y = shell.input_start_y + line * (char_height + 4);

        draw_free_char(shell.framebuffer, shell.input_str[i], x, y, 0xFFFFFFFF);
    }

    int cursor_column = cursor_x();
    int cursor_line = cursor_y();

    draw_x_pos = shell.left_offset + cursor_column * char_width;
    draw_y_pos = shell.input_start_y + cursor_line * (char_height + 4);

    activity_cursor_update();
}

void handle_char(uint8_t c)
{
    if (shell.input_str_index >= 499)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    // insert in the middle of text
    if (shell.cursor_pos < shell.input_str_index)
    {
        shell.input_str_index++;

        for (int i = shell.input_str_index; i > shell.cursor_pos; i--)
        {
            shell.input_str[i] = shell.input_str[i - 1];
        }

        shell.input_str[shell.cursor_pos] = c;

        for (int i = shell.cursor_pos; i <= shell.input_str_index; i++)
        {
            int line_now = i / max_char_line();
            int i_now = i % max_char_line();

            int x = shell.left_offset + i_now * char_width;
            int y = shell.input_start_y + (line_now * (char_height + 4));

            clear_char(shell.framebuffer, x + char_width, y);
            if(i < shell.input_str_index)
            {   
                if (active_user && !got_password) {
                    draw_free_char(shell.framebuffer, '*',
                        x, y, 0xFFFFFFFF);
                } else {
                    draw_free_char(shell.framebuffer, shell.input_str[i],
                        x, y, 0xFFFFFFFF);
                }
            }
        }

        shell.cursor_pos++;

        update_cursor_position();
        activity_cursor_update();

        return;
    }

    // insert in the end
    shell.input_str[shell.input_str_index] = c;
    shell.input_str_index++;
    shell.input_str[shell.input_str_index] = '\0';

    if (active_user && !got_password) {
        draw_char(shell.framebuffer, '*', 0xFFFFFFFF);
    } else {
        draw_char(shell.framebuffer, c, 0xFFFFFFFF);
    }

    shell.cursor_pos++;

    update_cursor_position();
    activity_cursor_update();
}

void handle_backspace(void)
{
    if (shell.cursor_pos <= 0)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    int delete_pos = shell.cursor_pos - 1;

    for (int i = delete_pos; i < shell.input_str_index; i++)
    {
        shell.input_str[i] = shell.input_str[i + 1];
    }

    shell.cursor_pos--;
    shell.input_str_index--;

    shell.input_str[shell.input_str_index] = '\0';

    for (int i = delete_pos; i <= shell.input_str_index; i++)
    {
        int line_now = i / max_char_line();
        int i_now = i % max_char_line();

        int x = shell.left_offset + i_now * char_width;

        int y = shell.input_start_y + line_now * (char_height + 4);

        clear_char(shell.framebuffer, x + char_width, y);

        if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*', x, y, 0xFFFFFFFF);
        } else {

            draw_free_char(shell.framebuffer, shell.input_str[i],
                        x, y, 0xFFFFFFFF);
        }
    }

    // delete last character
    {
        int x = shell.left_offset + (shell.input_str_index % max_char_line()) * char_width;
        int y = shell.input_start_y + (shell.input_str_index / max_char_line()) * (char_height + 4);

        clear_char(shell.framebuffer, x + char_width, y);
    }

    update_cursor_position();
    activity_cursor_update();
}


void handle_delete(void)
{
    if (shell.cursor_pos >= shell.input_str_index)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    for (int i = shell.cursor_pos; i < shell.input_str_index; i++)
    {
        shell.input_str[i] = shell.input_str[i + 1];
    }

    shell.input_str_index--;
    shell.input_str[shell.input_str_index] = '\0';

    for (int i = shell.cursor_pos; i <= shell.input_str_index; i++)
    {
        int line = i / max_char_line();
        int col = i % max_char_line();

        int x = shell.left_offset + col * char_width;

        int y = shell.input_start_y + line * (char_height + 4);

        clear_char(shell.framebuffer, x + char_width, y);
        if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*',
                        x, y, 0xFFFFFFFF);
        } else {
            draw_free_char(shell.framebuffer, shell.input_str[i],
                         x, y, 0xFFFFFFFF);
        }
    }

    // Delete the old char
    {
        int x = shell.left_offset + (shell.input_str_index % max_char_line()) * char_width;

        int y = shell.input_start_y + (shell.input_str_index / max_char_line()) * (char_height + 4);

        clear_char(shell.framebuffer, x + char_width, y);
    }

    update_cursor_position();
    activity_cursor_update();
}


void handle_enter(void)
{
    shell.input_str[shell.input_str_index] = '\0';

    clear_cursor(shell.framebuffer, 0);
    if(shell.cursor_pos < shell.input_str_index)
    {   
        if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*',
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        } else {
            draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        }
    }
    shell.cursor_pos = 0;

    newline(shell.framebuffer);

    if (got_password != 0)
    {
        if (shell.input_str_index > 0)
        {
            //Save current directory cluster AND current path string
            uint32_t saved_dir_cluster = current_dir_cluster;
            char saved_path[256];
            int p = 0;
            while (current_path[p] != '\0' && p < 255)
            {
                saved_path[p] = current_path[p];
                p++;
            }
            saved_path[p] = '\0';

            if (fat32_change_dir("/") && fat32_change_dir("SYSTEM"))
            {
                fat32_create_file("cmcache.txt");

                file_descriptor_t new_file;
                if (fat32_open_file(current_dir_cluster, "cmcache.txt", &new_file, FAT_O_RDWR))
                {
                    new_file.cursor = new_file.file_size;

                    fat32_write_file(&new_file, shell.input_str, shell.input_str_index);
                    fat32_write_file(&new_file, "\n", 1);

                    fat32_update_directory_entry(current_dir_cluster, "cmcache.txt",
                                                 new_file.file_size, new_file.start_cluster);
                    debug_printf("FILE wurde erfolgreich geupdated! \n");
                }
                else
                {
                    debug_printf("[FEHLER] Konnte File nicht öffnen!\n");
                }
            }

            //Restore current directory cluster AND current path string
            current_dir_cluster = saved_dir_cluster;
            p = 0;
            while (saved_path[p] != '\0')
            {
                current_path[p] = saved_path[p];
                p++;
            }
            current_path[p] = '\0';

            if (history_count < MAX_HISTORY)
            {
                int i = 0;
                while (shell.input_str[i] != '\0' && i < MAX_CMD_LEN - 1)
                {
                    history[history_count][i] = shell.input_str[i];
                    i++;
                }
                history[history_count][i] = '\0';
                history_count++;
            }
            history_index = history_count;
        }
    }

    shell.is_command_ready = true;
}

void shell_set_Input(const char *new_text)
{
    // 1. Move cursor to the very end of the current input
    if (shell.cursor_pos < shell.input_str_index)
    {
        clear_cursor(shell.framebuffer, 0);
        shell.cursor_pos = shell.input_str_index;
        update_cursor_position();
    }

    // 2. Delete all characters
    while (shell.input_str_index > 0)
    {
        handle_backspace();
    }

    // 3. Copy new text into the buffer
    int len = 0;
    int max_len = sizeof(shell.input_str) - 1;

    while (new_text[len] != '\0' && len < max_len)
    {
        if (new_text[len] == '\r' || new_text[len] == '\n')
        {
            break;
        }
        shell.input_str[len] = new_text[len];
        len++;
    }
    shell.input_str[len] = '\0';
    shell.input_str_index = len;
    shell.cursor_pos = len;

    // 4. Clear cursor
    clear_cursor(shell.framebuffer, 0);

    // 5. Draw each character
    for (int i = 0; i < len; i++)
    {
        int x = shell.left_offset + (i % max_char_line()) * char_width;
        int y = shell.input_start_y + (i / max_char_line()) * (char_height + 4);

        if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*',
                    x, y, 0xFFFFFFFF);
        } else {
            draw_free_char(shell.framebuffer, shell.input_str[i], x, y, 0xFFFFFFFF);
        }
    }

    // 6. Sync draw_x_pos / draw_y_pos and update cursor
    draw_x_pos = shell.left_offset + (len % max_char_line()) * char_width;
    draw_y_pos = shell.input_start_y + (len / max_char_line()) * (char_height + 4);

    update_cursor_position();
    activity_cursor_update();
}

void handle_left_arrow(void)
{
    if (shell.cursor_pos <= 0)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if (shell.cursor_pos < shell.input_str_index)
    {
         if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*',
                        draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        } else {
            draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                       draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        }
    }

    shell.cursor_pos--;
    update_cursor_position();
    activity_cursor_update();
}

void handle_up_arrow(void)
{

    if (history_count == 0 || history_index <= 0)
    {
        return;
    }

    history_index--;
    shell_set_Input(history[history_index]);
}

void handle_down_arrow(void)
{
    // if we are currently here at the end -> nothing is to do
    if (history_index >= history_count)
    {
        return;
    }

    history_index++;

    if (history_index == history_count)
    {
        // at the end so stopping now
        shell_set_Input("");
    }
    else
    {
        shell_set_Input(history[history_index]);
    }
}

void handle_right_arrow(void)
{
    if (shell.cursor_pos >= shell.input_str_index)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if (shell.cursor_pos < shell.input_str_index)
    {   
        if (active_user && !got_password) {
            draw_free_char(shell.framebuffer, '*',
                draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        } else {
            draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        }
    }

    shell.cursor_pos++;
    update_cursor_position();
    activity_cursor_update();
}

void handle_pos1(void)
{
    clear_cursor(shell.framebuffer, 0);
    if (active_user && !got_password) {
        draw_free_char(shell.framebuffer, '*',
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    } else {
        draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                   draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }
    draw_y_pos = shell.input_start_y;
    draw_x_pos = shell.left_offset;
    draw_cursor(shell.framebuffer, 0);

    shell.cursor_pos = 0;

    activity_cursor_update();
}

void handle_end(void)
{
    clear_cursor(shell.framebuffer, 0);

    if (active_user && !got_password) {
        draw_free_char(shell.framebuffer, '*',
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    } else {
        draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                   draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    draw_y_pos = shell.input_start_y;
    draw_y_pos += (shell.input_str_index / max_char_line()) * (char_height + 4);
    draw_x_pos = STRING_LEFT_OFFSET + (shell.input_str_index % max_char_line()) * (char_width);
    draw_cursor(shell.framebuffer, 0);
    shell.cursor_pos = shell.input_str_index;

    activity_cursor_update();
}

void handle_screensaver_start(void)
{
    clear_cursor(shell.framebuffer, 0);

    if (active_user && !got_password) {
        draw_free_char(shell.framebuffer, '*',
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    } else {
        draw_free_char(shell.framebuffer, shell.input_str[shell.cursor_pos],
                   draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    cube_enabled = true;
    while (!screensaver_active)
    {
        __asm__ volatile("pause" ::: "memory");
    }
}

void keyboard_update(uint16_t kb_input)
{
    if (kb_input == 0)
        return;

    if (kb_input == '\t')
        return; // this is just to prevent weird things to be written into the input_str right now

    if (is_ctrl_active && (kb_input == 'l' || kb_input == 'L'))
    {
        handle_screensaver_start();
        return;
    }
    
    switch (kb_input)
    {
    case '\b':
        handle_backspace();
        break;

    case '\n':
        handle_enter();
        break;

    case 0x804B:
        handle_left_arrow();
        break;

    case 0x8048:
        handle_up_arrow();
        break;

    case 0x8050:
        handle_down_arrow();
        break;

    case 0x804D:
        handle_right_arrow();
        break;

    case 0x8047:
        handle_pos1();
        break;

    case 0x804F:
        handle_end();
        break;

    case 0x8053:
        handle_delete();
        break;

    default:
        if ((kb_input & 0x8000) == 0)
        {
            handle_char((uint8_t)kb_input);
        }
        break;
    }
}

void shell_print_uint(uint32_t num)
{
    char buf[16];
    int i = 0;

    if (num == 0)
    {
        draw_string(shell.framebuffer, "0", 0xFFFFFFFF);
        return;
    }

    while (num > 0)
    {
        buf[i++] = '0' + (num % 10);
        num /= 10;
    }

    char out[16];
    int j = 0;
    while (i > 0)
    {
        out[j++] = buf[--i];
    }
    out[j] = '\0';

    draw_string(shell.framebuffer, out, 0xFFFFFFFF);
}
