#include "tasks.h"

system_mode_t current_mode = MODE_SHELL;

long last_activity = 0;

void keyboard_task(void)
{
    uint16_t kb_input;

    // every pressed key (no break code) ends the screen saver
    while ((kb_input = kb_get_char()) != 0)
    {
        RTC_TIME now = read_rtc();
        //Everything in Seconds for better calculations
        long current_seconds = (long)now.hour * 3600 + (long)now.minute * 60 + now.second;
        last_activity = current_seconds;

        // Wait until core 1 fully restored the previous framebuffer
        if (cube_enabled || screensaver_active)
        {
            if ((kb_input & 0x8000) == 0)
            {
                cube_enabled = false;
            }
            continue;
        }
        if (rainbow_active == 1)
        {
            rainbow_key_pressed = 1;
            continue;
        }

        if (editor.active == true)
        {
            current_mode = MODE_EDITOR;
        }
        else
        {
            current_mode = MODE_SHELL;
        }

        if (current_mode == MODE_SHELL)
        {
            // process keyboard input in shell
            keyboard_update(kb_input);
        }
        else if (current_mode == MODE_EDITOR)
        {
            // process keyboard input in editor
            editor_keyboard_update(kb_input);
        }
    }
}

void cursor_task(void)
{
    if (cube_enabled || screensaver_active)
    {
        return;
    }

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

        if (editor.active)
        {
            if (editor.cursor_pos >= editor.size)
            {
                return;
            }

            if (editor.buffer[editor.cursor_pos] == '\n')
            {
                return;
            }

            if (draw_y_pos < EDITOR_TEXT_Y)
            {
                return;
            }

            if (active_user && !got_password) {
                draw_free_char(shell.framebuffer, '*',
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
            } else {

                draw_free_char(shell.framebuffer, editor.buffer[editor.cursor_pos],
                    draw_x_pos, draw_y_pos, 0xFFFFFFFF);
            }
        }
        else
        {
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
}

void command_task(void)
{
    if (current_mode != MODE_SHELL)
    {
        return;
    }

    if (!shell.is_command_ready)
    {
        return;
    }

    debug_printf(
        "DEBUG: Finished reading input string: %s\n",
        shell.input_str);

    if (strlen(shell.input_str) > 0)
    {
        parsed_command_t cmd;

        parse_cmdline(shell.input_str, &cmd);

        if (cmd.argc > 0)
        {
            if (!active_user) {
                login_user();
            } else if (got_password == 0) {
                validate_user();
            } else {
                execute_command(&cmd);
            }
        }
    }

    //IMPORTANT: reset input buffer and ready flag for the next command!
    shell.input_str[0] = '\0';
    shell.input_str_index = 0;
    shell.is_command_ready = false;

    shell_refresh();
}

void screensleep_task(void)
{
    if(cube_enabled || screensaver_active)
    {
        return;
    }
    if(last_activity == 0)
    {
        RTC_TIME now = read_rtc();
        //Everything in Seconds for better calculations
        long current_seconds = (long)now.hour * 3600 + (long)now.minute * 60 + now.second;
        last_activity = current_seconds;
    }
    
    RTC_TIME now = read_rtc();
    //Everything in Seconds for better calculations
    long current_seconds = (long)now.hour * 3600 + (long)now.minute * 60 + now.second;

    if(current_seconds - last_activity < 120)
    {
        return;
    }

    last_activity = current_seconds;
    cube_enabled = true;
}

