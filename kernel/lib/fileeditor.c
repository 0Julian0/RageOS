#include "lib/fileeditor.h"

bool is_only_readable = false;

editor_t editor = {
    .scroll_line = 0,
    .current_page = 1,
};


static inline int editor_max_lines(void)
{
    return (shell.framebuffer->height - EDITOR_TEXT_Y - 2 * (char_height + 2)) / (char_height + 2);
}

int editor_get_current_line(void)
{
    int col;
    int row;

    editor_get_xy(editor.cursor_pos, &col, &row);

    return row - (editor.current_page * editor_max_lines());
}

void editor_build_pages(void)
{
    if(editor.size == 0)
    {
        editor.page_count = 1;
        editor.page_start[0] = 0;
        editor.page_end[0] = 0;
        return;
    }

    int row = 0;
    int col = 0;

    editor.page_count = 1;
    editor.page_start[0] = 0;

    for(int i = 0; i < editor.size; i++)
    {
        if(editor.buffer[i] == '\n')
        {
            row++;
            col = 0;
        }
        else
        {
            col++;

            if(col >= max_char_line())
            {
                col = 0;
                row++;
            }
        }

        if(row >= editor_max_lines())
        {
            editor.page_end[editor.page_count - 1] = i;
            editor.page_start[editor.page_count++] = i + 1;

            row = 0;
            col = 0;
        }
    }
    editor.page_end[editor.page_count - 1] = editor.size - 1;
}

void editor_draw_page(void)
{
    // write the number of the page
    int i = (max_char_line() / 2);
    set_draw_pos(STRING_LEFT_OFFSET, EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2));
    for(i - 7; i > 0; i--)
    {
        draw_free_char(shell.framebuffer, '_',
         draw_x_pos, draw_y_pos, 0x00FF6B00);
        draw_x_pos += char_width;
    }
    draw_string(shell.framebuffer, "PAGE ", 0x00FF6B00);
    draw_free_char(shell.framebuffer, ((editor.current_page + 1) / 10 + '0'),
         draw_x_pos, draw_y_pos, 0x00FF6B00);
    draw_x_pos += char_width;
    draw_free_char(shell.framebuffer, ((editor.current_page + 1) % 10 + '0'),
        draw_x_pos, draw_y_pos, 0x00FF6B00);
    draw_x_pos += char_width;
    for(draw_x_pos; draw_x_pos < (framebuffer->width - 50); draw_x_pos += char_width)
    {
        draw_free_char(shell.framebuffer, '_', draw_x_pos, draw_y_pos, 0x00FF6B00);
    }

    int x = STRING_LEFT_OFFSET;
    int y = EDITOR_TEXT_Y;

    int start = editor.page_start[editor.current_page];
    int end   = editor.page_end[editor.current_page];

    for(int i = start; i <= end; i++)
    {
        char c = editor.buffer[i];

        if(c == '\n')
        {
            x = STRING_LEFT_OFFSET;
            y += char_height + 2;
            continue;
        }

        draw_free_char(shell.framebuffer, c, x, y, 0xFFFFFFFF);

        x += char_width;

        if(x >= STRING_LEFT_OFFSET + max_char_line() * char_width)
        {
            x = STRING_LEFT_OFFSET;
            y += char_height + 2;
        }
    }
}

void editor_update_pages(void)
{
    if(editor_get_current_line() >= editor_max_lines())
    {
        editor.current_page++;

        editor_draw();
    }
    else if(editor_get_current_line() < 0 && editor.current_page > 0)
    {
        editor.current_page--;

        editor_draw();
    }
}

static inline void editor_set_xy(int pos)
{
    int col;
    int row;

    editor_get_xy(pos, &col, &row);

    int page_row = row - (editor.current_page * editor_max_lines());
    if(page_row < 0) page_row = 0;

    draw_x_pos = STRING_LEFT_OFFSET + col * char_width;
    draw_y_pos = EDITOR_TEXT_Y + page_row * (char_height + 2);
}


void editor_get_xy(int pos, int *x, int *y)
{
    int col = 0;
    int row = 0;

    for(int i = 0; i < pos; i++)
    {
        if(editor.buffer[i] == '\n')
        {
            col = 0;
            row++;
            continue;
        }

        col++;

        if(col >= max_char_line())
        {
            col = 0;
            row++;
        }
    }

    *x = col;
    *y = row;
}


void editor_clear_screen(void)
{
    uint32_t *fb = (uint32_t*)shell.framebuffer->address;

    uint32_t pitch_pixels = shell.framebuffer->pitch / 4;

    for(uint32_t y = 0; y < shell.framebuffer->height; y++)
    {
        for(uint32_t x = 0; x < pitch_pixels; x++)
        {
            fb[y * pitch_pixels + x] = 0x00000000;
        }
    }
}


void editor_draw()
{
    editor_clear_screen();

    set_draw_pos(STRING_LEFT_OFFSET, 30);
    int i = (max_char_line() / 2);
    for(i - 5; i > 0; i--)
    {
        draw_free_char(shell.framebuffer, '_',
         draw_x_pos, draw_y_pos, 0x00FF6B00);
        draw_x_pos += char_width;
    }
    draw_string(framebuffer, "RAGENOTE", 0x00FF6B00);
    for(draw_x_pos; draw_x_pos < (framebuffer->width - 50); draw_x_pos += char_width)
    {
        draw_free_char(shell.framebuffer, '_', draw_x_pos, draw_y_pos, 0x00FF6B00);
    }
    draw_string(framebuffer, "\n\n", 0x00FF6B00);

    draw_string(framebuffer, lang->file, 0x00FF6B00);
    draw_string(shell.framebuffer, editor.filename, 0x00FF6B00);

    if (is_only_readable)
    {
        draw_string(shell.framebuffer, " [READ-ONLY]", 0x00FF5555);
    }

    draw_x_pos = (framebuffer->width - 50) - (46 * char_width);
    draw_string(framebuffer, lang->key_controls, 0x00FF6B00);

    editor_build_pages();
    editor_draw_page();
    
    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}


void editor_open(const char *filename)
{
    int read_perm = fat32_check_permissions(filename, 0);
    int write_perm = fat32_check_permissions(filename, 1);

    // 1. Datei existiert, aber kein Leserecht vorhanden
    if (read_perm == 0)
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    // 2. Datei existiert noch nicht, aber kein Schreibrecht im aktuellen Verzeichnis
    if (read_perm == -1 && !fat32_check_dir_access(current_dir_cluster, 1))
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    strcpy(editor.filename, filename, sizeof(editor.filename));

    // Read-Only-Flag setzen, wenn Datei existiert (write_perm == 0) und nicht beschreibbar ist
    if (write_perm == 0)
    {
        is_only_readable = true;
    }
    else
    {
        is_only_readable = false;
    }

    uint8_t open_mode = is_only_readable ? FAT_O_RDONLY : FAT_O_RDWR;

    if (!fat32_open_file(current_dir_cluster, filename, &editor.file, open_mode))
    {
        // Nur neu erstellen, wenn die Datei noch nicht existierte und Schreibrechte da sind
        if (read_perm == -1 && !is_only_readable)
        {
            debug_printf("File does not exist. Creating...\n");
            if (!fat32_create_file(filename) ||
                !fat32_open_file(current_dir_cluster, filename, &editor.file, FAT_O_RDWR))
            {
                debug_printf("Failed to create file.\n");
                return;
            }
        }
        else
        {
            debug_printf("Failed to open file.\n");
            return;
        }
    }

    debug_printf("File opened... (read_only=%d)\n", is_only_readable);
    debug_printf("OPEN FILE SIZE=%d\n", editor.file.file_size);

    save_screen_to_buffer(shell.framebuffer, editor.screen_backup);
    editor.saved_draw_x = draw_x_pos;
    editor.saved_draw_y = draw_y_pos;

    editor.size = fat32_read_file(&editor.file, editor.buffer, sizeof(editor.buffer) - 1);
    debug_printf("READ BYTES=%d\n", editor.size);

    editor.buffer[editor.size] = '\0';
    editor.current_page = 0;
    editor.cursor_pos = 0;
    editor.active = true;

    editor_update_pages();
    editor_draw();
    
    editor.cursor_pos = 0;
    editor_set_xy(editor.cursor_pos);

    debug_printf("OPEN cursor=%d size=%d\n", editor.cursor_pos, editor.size);
}

void editor_close(void)
{
    restore_screen_from_buffer(shell.framebuffer, editor.screen_backup);
    draw_x_pos = editor.saved_draw_x;
    draw_y_pos = editor.saved_draw_y;
    
    editor.current_page = 0;
    editor.active = false;

    shell_refresh();
}

void editor_save(void)
{
    if (is_only_readable || fat32_check_permissions(editor.filename, 1) == 0)
    {
        debug_printf("SAVE DENIED: Read-only or missing write permissions.\n");
        return;
    }

    debug_printf("SAVE size=%d file_size=%d\n", editor.size, editor.file.file_size);

    editor.file.cursor = 0;
    fat32_write_file(&editor.file, editor.buffer, editor.size);

    editor.file.file_size = editor.size;
    fat32_update_directory_entry(current_dir_cluster, editor.filename,
        editor.file.file_size, editor.file.start_cluster);
    
    debug_printf("SIZE=%d\n", editor.file.file_size);
}


void editor_keyboard_update(uint16_t kb_input)
{
    
    if (kb_input == 0)
        return;

    if (kb_input == '\t' && !is_only_readable) 
    {
        for(int i = 0; i < 4; i++)
        {
            editor_char(' ');

        }
        return;
    }

    if(is_ctrl_active)
    {
        if(kb_input == 'l' || kb_input == 'L')
        {
            handle_screensaver_start();
            return;
        }
          if(kb_input == 's' || kb_input == 'S')
        {
            if (is_only_readable || fat32_check_permissions(editor.filename, 1) == 0)
            {
                set_draw_pos(STRING_LEFT_OFFSET, 30 + 2 * (char_height + 2));
                draw_string(shell.framebuffer, lang->not_enough_permissions, 0x00FF5555);
                editor_set_xy(editor.cursor_pos);
                return;
            }

            editor_save();
            editor_draw();  // for visual effects
            return;
        }
        if(kb_input == 'q' || kb_input == 'Q')
        {
            editor_close();
            return;
        }
    }


    switch(kb_input)
    {
        case '\b':
            if(!is_only_readable)
            {
                editor_backspace();
            }
            break;
        case '\n':
            if((editor.size < MAX_BUFFER_SIZE) && !is_only_readable)
            {
                editor_enter();
                debug_printf("%d\n", draw_y_pos);
            }
            break;
        case 0x804B:
            editor_left_arrow();
            break;
        case 0x804D:
            editor_right_arrow();
            break;
        case 0x8048:
            editor_up_arrow();
            break;
        case 0x8049: //page up
            if(editor.current_page != 0)
            {
                editor.current_page--;
                editor.cursor_pos = editor.page_end[editor.current_page];
                editor_draw();
            }
            break;
        case 0x8050:
            editor_down_arrow();
            break;
        case 0x8051: //page down
            if(editor.current_page < editor.page_count - 1)
            {
                editor.current_page++;
                editor.cursor_pos = editor.page_start[editor.current_page];
                editor_draw();
            }
            break;
        case 0x8047:
            editor_pos1(is_ctrl_active);
            break;
        case 0x804F:
            editor_end(is_ctrl_active);
            break;

        case 0x8053:
            if(!is_only_readable)
            {
                editor_delete();
            }
            break;

        default:
            if((kb_input & 0x8000) == 0 && (editor.size < MAX_BUFFER_SIZE)
                && !is_only_readable)
            {
                editor_char(kb_input);
            }
            break;
    }
}


//Keyboard function

void editor_char(uint8_t c)
{
    // stop, if the length if the text is eqals/bigger than
    // the buffer (-1 for \0 at the end)
    // or if the maximum index of the buffer has been reached
    if(editor.size >= sizeof(editor.buffer) - 1
     || editor.size + 1 >= MAX_BUFFER_SIZE)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    int new_size = editor.size + 1;

    // delete old character
    for(int i = editor.cursor_pos; i < new_size; i++)
    {
        editor_set_xy(i);
        
        if(draw_y_pos == EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2))
        {
            break;
        }
        
        clear_char(shell.framebuffer, draw_x_pos + char_width, draw_y_pos);
    }

    // writing character after insert to the right
    for(int i = new_size; i > editor.cursor_pos; i--)
    {
        editor.buffer[i] = editor.buffer[i - 1];
    }
    // insert current symbol at the current position into the buffer
    editor.buffer[editor.cursor_pos] = c;
    editor.buffer[new_size] = '\0';
    
    editor.size = new_size;
    editor.cursor_pos++;
    //new character
    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }
    else
    {
        // drawing new character
        for(int i = editor.cursor_pos - 1; i < new_size; i++)
        {
            editor_set_xy(i);
            
            if(draw_y_pos == EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2))
            {
                break;
            }

            if(editor.buffer[i] != '\n' && editor.buffer[i] != '\0')
            {
                draw_free_char(shell.framebuffer, editor.buffer[i],
                     draw_x_pos, draw_y_pos, 0xFFFFFFFF);
            }
        }
    }

    
    // curso behind the newest charcter
    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}


void editor_backspace(void)
{
    if(editor.cursor_pos <= 0)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    int delete_pos = editor.cursor_pos - 1;

    // deleting old character
    for(int i = delete_pos; i <= editor.size; i++)
    {
        editor_set_xy(i);
        
        if(draw_y_pos == EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2))
        {
            break;
        }

        clear_char(shell.framebuffer, draw_x_pos + char_width, draw_y_pos);
    }
    // changeing buffer
    for(int i = delete_pos; i < editor.size; i++)
    {
        editor.buffer[i] = editor.buffer[i + 1];
    }
    editor.buffer[--editor.size] = '\0';

    editor.cursor_pos--;
    //new character
    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }
    else
    {
        //drawing new character
        for(int i = delete_pos; i <= editor.size; i++)
        {
            editor_set_xy(i);

            if(draw_y_pos == EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2))
            {
                break;
            }
            
            if(editor.buffer[i] != '\n' && editor.buffer[i] != '\0')
            {
                draw_free_char(shell.framebuffer, editor.buffer[i],
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
            }
        }
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}



void editor_delete(void)
{
    if(editor.cursor_pos >= editor.size)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);
    
    // drawing area new
    for(int i = editor.cursor_pos; i <= editor.size; i++)
    {
        editor_set_xy(i);

        if(draw_y_pos == EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2))
        {
            break;
        }

        clear_char(shell.framebuffer, draw_x_pos + char_width, draw_y_pos);
    }
    // changing buffer
    for(int i = editor.cursor_pos; i < editor.size; i++)
    {
        editor.buffer[i] = editor.buffer[i + 1];
    }
    editor.buffer[--editor.size] = '\0';

    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }
    else
    {
        // redrawing area
        for(int i = editor.cursor_pos; i <= editor.size; i++)
        {
            editor_set_xy(i);

            if(draw_y_pos == EDITOR_TEXT_Y + editor_max_lines() * (char_height + 2))
            {
                break;
            }

            if(editor.buffer[i] != '\n' && editor.buffer[i] != '\0')
            {
                draw_free_char(shell.framebuffer, editor.buffer[i],
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
            }
        }
    }
    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_right_arrow(void)
{
    if(editor.cursor_pos >= editor.size)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if(editor.buffer[editor.cursor_pos] != '\n')
    {
        draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
            draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    editor.cursor_pos++;
    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_left_arrow(void)
{
    if(editor.cursor_pos <= 0)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if(editor.buffer[editor.cursor_pos] != '\n')
    {
        draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
            draw_x_pos, draw_y_pos, 0xFFFFFFFF);
        
    }

    editor.cursor_pos--;
    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_up_arrow(void)          // could be better
{
    if(editor.cursor_pos <= 0)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if(editor.buffer[editor.cursor_pos] != '\n')
    {
        draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
             draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    int count = 0;

    while(editor.cursor_pos > 0)
    {
        editor.cursor_pos--;

        if(editor.buffer[editor.cursor_pos] == '\n')
        {
            break;
        }

        count++;

        if(count >= max_char_line())
        {
            break;
        }
    }

    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_down_arrow(void)            //could also be better
{
    if(editor.cursor_pos >= editor.size)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if(editor.cursor_pos < editor.size 
        && editor.buffer[editor.cursor_pos] != '\n')
    {
        draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
             draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    int count = 0;

    // till the next \n
    while(editor.cursor_pos < editor.size)
    {
        editor.cursor_pos++;

        if(editor.buffer[editor.cursor_pos] == '\n')
        {
            break;
        }
    }

    // till the end of the next row
    while(editor.cursor_pos < editor.size)
    {
        if(editor.buffer[editor.cursor_pos] == '\n')
        {
            break;
        }

        editor.cursor_pos++;

        count++;

        if(count >= max_char_line())
        {
            break;
        }
    }

    if((editor_get_current_line() >= editor_max_lines()) || (editor_get_current_line() < 0))
    {
        editor_update_pages();
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_pos1(bool is_strg_active)
{
    if(editor.cursor_pos <= 0)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if(editor.buffer[editor.cursor_pos] != '\n')
    {
        draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
             draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    if(is_strg_active)
    {
        editor.cursor_pos = editor.page_start[0];
        editor.current_page = 0;
        editor_draw();
    }
    else
    {
        int count = 0;

        while(editor.cursor_pos > 0)
        {
            editor.cursor_pos--;

            if(editor.buffer[editor.cursor_pos] == '\n')
            {
                editor.cursor_pos++;
                break;
            }

            count++;
            if(count >= max_char_line())
            {
                break;
            }
        }
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_end(bool is_strg_active)
{
    if(editor.cursor_pos >= editor.size)
    {
        return;
    }

    clear_cursor(shell.framebuffer, 0);

    if(editor.buffer[editor.cursor_pos] != '\n')
    {
        draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
             draw_x_pos, draw_y_pos, 0xFFFFFFFF);
    }

    if(is_strg_active)
    {
        editor_build_pages();
        editor.current_page = editor.page_count - 1;
        editor.cursor_pos = editor.page_end[editor.current_page] + 1;
        editor_draw();
    }
    else
    {
        int count = 0;

        // until the next \n
        while(editor.cursor_pos < editor.size)
        {
            if(editor.buffer[editor.cursor_pos] == '\n')
            {
                break;
            }
            editor.cursor_pos++;
        }

        // until the next line
        while(editor.cursor_pos < editor.size)
        {
            if(editor.buffer[editor.cursor_pos] == '\n')
            {
                break;
            }
            editor.cursor_pos++;

            count++;
            if(count >= max_char_line())
            {
                break;
            }
        }
    }

    editor_set_xy(editor.cursor_pos);
    activity_cursor_update();
}

void editor_enter(void)
{
    editor_char('\n');
}