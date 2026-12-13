#include "commands.h"

extern uint64_t get_total_ram_mb(void);

static void cmd_help(int argc, char **argv)
{
    if (argc == 1)
    {
        draw_string(framebuffer, lang->command_overview, 0x0000FF00);
        newline(framebuffer);

        for (int i = 0; i < cmd_table_size; i++)
        {
            const char *name = cmd_table[i].name;

            if (strcmp(name, "help") == 0)
            {
                draw_string(framebuffer, lang->general, 0x00FFAA00);
                newline(framebuffer);
            }
            else if (strcmp(name, "ls") == 0)
            {
                newline(framebuffer);
                draw_string(framebuffer, lang->filesystem_editor, 0x00FFAA00);
                newline(framebuffer);
            }
            else if (strcmp(name, "newusr") == 0)
            {
                newline(framebuffer);
                draw_string(framebuffer, lang->users, 0x00FFAA00);
                newline(framebuffer);
            }
            else if (strcmp(name, "calc") == 0)
            {
                newline(framebuffer);
                draw_string(framebuffer, lang->tools, 0x00FFAA00);
                newline(framebuffer);
            }
            else if (strcmp(name, "reboot") == 0)
            {
                newline(framebuffer);
                draw_string(framebuffer, lang->system_power, 0x00FFAA00);
                newline(framebuffer);
            }

            if (strcmp(name, "restart") == 0 || strcmp(name, "shitdown") == 0)
            {
                continue;
            }

            int pad = 10 - (int)strlen(name);
            for (int j = 0; j < pad; j++)
            {
                draw_string(framebuffer, " ", 0xFFFFFFFF);
            }

            draw_string(framebuffer, name, 0x0055FFFF);
            draw_string(framebuffer, ":  ", 0xFFFFFFFF);

            const char *desc = *(const char **)((const char *)lang + cmd_table[i].help_offset);
            draw_string(framebuffer, desc, 0xFFFFFFFF);

            if (strcmp(name, "reboot") == 0)
            {
                draw_string(framebuffer, " (alias: restart)", 0x00888888);
            }
            else if (strcmp(name, "quit") == 0)
            {
                draw_string(framebuffer, " (alias: shitdown)", 0x00888888);
            }

            newline(framebuffer);
        }

        newline(framebuffer);
        return;
    }

    const char *target_cmd = argv[1];
    for (int i = 0; i < cmd_table_size; i++)
    {
        if (strcmp(target_cmd, cmd_table[i].name) == 0)
        {
            draw_string(framebuffer, cmd_table[i].name, 0x0055FFFF);
            draw_string(framebuffer, ": ", 0xFFFFFFFF);
            const char *desc = *(const char **)((const char *)lang + cmd_table[i].help_offset);
            draw_string(framebuffer, desc, 0xFFFFFFFF);
            newline(framebuffer);
            return;
        }
    }

    draw_string(framebuffer, lang->unknown_command, 0x00FF5555);
    newline(framebuffer);
}

static void cmd_time()
{

    RTC_TIME t = read_rtc();
    draw_int(framebuffer, t.hour, 0xFFFFFFFF);
    draw_char(framebuffer, ':', 0xFFFFFFFF);
    draw_int(framebuffer, t.minute, 0xFFFFFFFF);
    draw_char(framebuffer, ':', 0xFFFFFFFF);
    draw_int(framebuffer, t.second, 0xFFFFFFFF);
    newline(framebuffer);
}

// Renamed to cmd_time to avoid conflicts with other headers
static void cmd_datetime()
{
    RTC_TIME t = read_rtc();

    // Changed 'framebuffer' to your global pointer from draw.h (e.g., global_framebuffer)
    draw_int(framebuffer, t.day, 0xFFFFFFFF);
    draw_char(framebuffer, '.', 0xFFFFFFFF);
    draw_int(framebuffer, t.month, 0xFFFFFFFF);
    draw_char(framebuffer, '.', 0xFFFFFFFF);
    draw_int(framebuffer, t.year, 0xFFFFFFFF);
    draw_char(framebuffer, ' ', 0xFFFFFFFF);
    draw_int(framebuffer, t.hour, 0xFFFFFFFF);
    draw_char(framebuffer, ':', 0xFFFFFFFF);
    draw_int(framebuffer, t.minute, 0xFFFFFFFF);
    draw_char(framebuffer, ':', 0xFFFFFFFF);
    draw_int(framebuffer, t.second, 0xFFFFFFFF);
    newline(framebuffer);
}

static void cmd_ragequit()
{
    // force-quit the OS without doing any cleanups, buffer transfers, etc.
    // currently draws a blue-screen-of-death-like screen (uncomment lines to get the standard color scheme)
    // reset framebuffer to all black
    for (size_t y = 0; y < framebuffer->height; y++)
    {
        for (size_t x = 0; x < pitch_div4; x++)
        {
            fb_ptr[y * pitch_div4 + x] = 0x000000A8;
            // fb_ptr[y * pitch_div4 + x] = 0x00000000;
        }
    }
    set_draw_pos(STRING_LEFT_OFFSET, 300);
    draw_string(framebuffer, lang->ragequit, 0xFFFFFFFF);
    active_user = NULL;
    active_user->group = 2; // trigger a page fault to stop kernel >:)
    return;
}

static void cmd_quit()
{

    draw_string(framebuffer, lang->shutting_down, 0xFFFFFFFF);
    // do all necessary cleanups here

    // reset framebuffer to all black
    for (size_t y = 0; y < framebuffer->height; y++)
    {
        for (size_t x = 0; x < pitch_div4; x++)
        {
            fb_ptr[y * pitch_div4 + x] = 0x00000000;
        }
    }

    if (fat32_change_dir("/") && fat32_change_dir("SYSTEM"))
    {

        fat32_delete_file(current_dir_cluster, "cmcache.txt");
    }

    outw(0x2000, 0x604); // Quemu Shutdown Code

    // Safety: If hardware shutdown fails, freeze the CPU
    while (1)
    {
        __asm__("cli; hlt");
    }
}

static void cmd_reboot(int argc, char **argv)
{

    int seconds = 10;
    debug_printf("ARGUMENTEN ANZAHL: %d", argc);
    if (argc >= 2)
    {

        if (is_numeric(argv[1]))
        {

            seconds = atoi(argv[1]);
            debug_printf("Sekunden lauten: %d", seconds);
            draw_string(framebuffer, lang->restarting_in, 0xFFFFFFFF);
            draw_int(framebuffer, seconds, 0xFFFFFFFF);
            draw_string(framebuffer, lang->seconds, 0xFFFFFFFF);
            wait_seconds(seconds);
        }
        else
        {
            draw_string(framebuffer, lang->invalid_time, 0xFFFFFFFF);
            newline(framebuffer);
        }
    }

    if (seconds > 0 && argc < 2)
    {
        debug_printf("Standard Sekunden lauten: %d", seconds);
        draw_string(framebuffer, lang->restarting_in, 0xFFFFFFFF);
        draw_int(framebuffer, seconds, 0xFFFFFFFF);
        draw_string(framebuffer, lang->seconds, 0xFFFFFFFF);
        wait_seconds(seconds);
    }

    for (size_t y = 0; y < framebuffer->height; y++)
    {

        for (size_t x = 0; x < pitch_div4; x++)
        {

            fb_ptr[y * pitch_div4 + x] = 0x00000000;
        }
    }

    if (fat32_change_dir("/") && fat32_change_dir("SYSTEM"))
    {

        fat32_delete_file(current_dir_cluster, "cmcache.txt");
    }

    __asm__ volatile("cli");

    uint8_t status;
    do
    {
        __asm__ volatile("inb $0x64, %0" : "=a"(status));
    } while (status & 0x02);

    // reset signal (0xFE) to port 0x64
    __asm__ volatile("outb %0, $0x64" : : "a"((uint8_t)0xFE));

    while (1)
    {
        __asm__ volatile("hlt");
    }
}

static void cmd_fontsize(int argc, char **argv)
{

    if (argc < 2)
    {
        return;
    }
    if (strcmp(argv[1], "8x8") == 0)
    {
        set_font(FONT_8X8);
    }
    else if (strcmp(argv[1], "12x24") == 0)
    {
        set_font(FONT_12X24);
    }
    else if (strcmp(argv[1], "16x32") == 0)
    {
        set_font(FONT_16X32);
    }
    else
    {
        set_font(FONT_12X16);
    }
}

static void cmd_ragenote(int argc, char **argv)
{
    if (argc != 2)
    {
        debug_printf("Usage: editor <filename>\n");
        return;
    }

    int perm = fat32_check_permissions(argv[1], 0); // Leserecht prüfen
    if (perm == 0)
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }
    if (perm == -1 && !fat32_check_dir_access(current_dir_cluster, 1))
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    editor_open(argv[1]);
}

static void cmd_mkdir(int argc, char **argv)
{
    if (argc < 2)
    {
        debug_printf("Usage: mkdir <dirname>\n");
        return;
    }

    if (!fat32_check_dir_access(current_dir_cluster, 1))
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    if (!fat32_create_dir(argv[1]))
    {
        debug_printf("Fehler: Konnte Verzeichnis '%s' nicht erstellen.\n", argv[1]);
        return;
    }

    debug_printf("Verzeichnis '%s' erfolgreich erstellt.\n", argv[1]);
}

static void cmd_rmdir(int argc, char **argv)
{
    if (argc < 2 || argv[1][0] == '\0')
    {
        debug_printf("Usage: rmdir <dirname>\n");
        return;
    }

    if ((argv[1][0] == '.' && argv[1][1] == '\0') ||
        (argv[1][0] == '.' && argv[1][1] == '.' && argv[1][2] == '\0'))
    {
        debug_printf("Error: Cannot remove '.' or '..'.\n");
        return;
    }

    if (fat32_check_permissions(argv[1], 1) == 0 || !fat32_check_dir_access(current_dir_cluster, 1))
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    if (fat32_delete_dir(current_dir_cluster, argv[1]))
    {
        debug_printf("Directory '%s' removed.\n", argv[1]);
    }
    else
    {
        debug_printf("Error: Could not remove '%s' (not found, not a directory, or not empty).\n", argv[1]);
    }
}

static void get_cpu_brand(char *brand_out)
{
    uint32_t *regs = (uint32_t *)brand_out;
    uint32_t eax, ebx, ecx, edx;

    // check, if Extended CPUID is supported
    __asm__ volatile("cpuid" : "=a"(eax) : "a"(0x80000000) : "ebx", "ecx", "edx");
    if (eax < 0x80000004)
    {
        const char *fallback = "x86_64 Virtual CPU";
        for (int i = 0; i < 19; i++)
            brand_out[i] = fallback[i];
        return;
    }

    // 3x 16 Bytes = 48 chars CPU-Name
    for (uint32_t i = 0; i < 3; i++)
    {
        __asm__ volatile("cpuid"
                         : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                         : "a"(0x80000002 + i));
        regs[i * 4 + 0] = eax;
        regs[i * 4 + 1] = ebx;
        regs[i * 4 + 2] = ecx;
        regs[i * 4 + 3] = edx;
    }
    brand_out[48] = '\0';
}

static void cmd_sysinfo(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    char cpu_name[49];
    get_cpu_brand(cpu_name);

    // skip leading spaces in the cpu name (for some INTEL CPUs)
    char *clean_cpu_name = cpu_name;
    while (*clean_cpu_name == ' ')
    {
        clean_cpu_name++;
    }

    uint8_t cpu_load = scheduler_get_cpu_usage();
    uint64_t total_ram = get_total_ram_mb();
    uint64_t uptime_s = get_timer_ticks() / 100; // for 100 Hz timer

    draw_string(framebuffer, lang->system_info, 0x0000FF00);
    newline(framebuffer);

    // CPU Model
    draw_string(framebuffer, lang->cpu, 0xFFFFFFFF);
    draw_string(framebuffer, clean_cpu_name, 0xFFFFFFFF);
    newline(framebuffer);

    // CPU load
    draw_string(framebuffer, lang->cpu_load, 0xFFFFFFFF);
    draw_int(framebuffer, (int)cpu_load, 0xFFFFFFFF);
    draw_string(framebuffer, "%", 0xFFFFFFFF);
    newline(framebuffer);

    // RAM usage (QEMU instance)
    draw_string(framebuffer, lang->ram, 0xFFFFFFFF);
    draw_int(framebuffer, (int)total_ram, 0xFFFFFFFF);
    draw_string(framebuffer, " MB", 0xFFFFFFFF);
    newline(framebuffer);

    // 4. Uptime
    draw_string(framebuffer, lang->uptime, 0xFFFFFFFF);
    draw_int(framebuffer, (int)uptime_s, 0xFFFFFFFF);
    draw_string(framebuffer, "s", 0xFFFFFFFF);
    newline(framebuffer);
}
static void cmd_rm(int argc, char **argv)
{
    if (argc == 2)
    {
        int perm = fat32_check_permissions(argv[1], 1);
        if (perm == 0)
        {
            draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
            newline(framebuffer);
            return;
        }

        if (perm == -1 || fat32_delete_file(current_dir_cluster, argv[1]) == 0)
        {
            draw_string(framebuffer, lang->file, 0xFFFFFFFF);
            draw_string(framebuffer, argv[1], 0xFFFFFFFF);
            draw_string(framebuffer, lang->not_found, 0xFFFFFFFF);
            newline(framebuffer);
        }
        else
        {
            draw_string(framebuffer, lang->success, 0xFFFFFFFF);
            newline(framebuffer);
        }
    }
    else
    {
        draw_string(framebuffer, lang->not_enough_arguments, 0xFFFFFFFF);
        newline(framebuffer);
    }
}

static void cmd_changedir(int argc, char **argv)
{
    if (argc != 2)
    {
        draw_string(framebuffer, lang->argerror, 0xFFFFFFFF);
        newline(framebuffer);
        return;
    }

    if (argv[1][0] != '/' && fat32_check_permissions(argv[1], 0) == 0)
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    if (fat32_change_dir(argv[1]) == 0)
    {
        draw_string(framebuffer, lang->directory, 0xFFFFFFFF);
        draw_string(framebuffer, argv[1], 0xFFFFFFFF);
        draw_string(framebuffer, lang->not_found, 0xFFFFFFFF);
        newline(framebuffer);
    }
    else
    {
        newline(framebuffer);
    }
}

static uint32_t screen_backup[1920 * 1080];
volatile int rainbow_key_pressed = 0;
volatile int rainbow_active = 0;

static void cmd_rainbowscreen(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!framebuffer)
    {
        return;
    }

    save_screen_to_buffer(framebuffer, screen_backup);

    rainbow_key_pressed = 0;
    rainbow_active = 1;

    uint16_t hue = 0;

    while (rainbow_key_pressed == 0)
    {
        keyboard_task();

        uint32_t color = hue_to_rgb(hue);
        fill_screen(framebuffer, color);

        hue = (hue + 2) % 360;

        for (volatile int i = 0; i < 1000000; i++)
        {
            __asm__ volatile("nop");
        }
    }

    rainbow_key_pressed = 0;
    rainbow_active = 0;
    restore_screen_from_buffer(framebuffer, screen_backup);
}

static void cmd_logout(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    logout_user();
}

static void cmd_listfiles(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t cluster_buf[4096];
    uint32_t entries_per_cluster = cluster_size / sizeof(fat32_dir_entry_t);

    uint32_t current = current_dir_cluster;

    while (current < 0x0FFFFFF8 && current >= 2)
    {
        if (!fat32_read_cluster(current, cluster_buf))
        {
            return;
        }

        fat32_dir_entry_t *entries = (fat32_dir_entry_t *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++)
        {
            uint8_t first_byte = (uint8_t)entries[i].name[0];

            // 0x00 = End of Directory
            if (first_byte == 0x00)
            {
                return;
            }

            // 0xE5 = Deleted File-> ignoring
            if (first_byte == 0xE5)
            {
                continue;
            }

            // 0x0F = Long File Name (LFN), 0x08 = Volume ID -> ignoring
            if (entries[i].attr == 0x0F || (entries[i].attr & 0x08))
            {
                continue;
            }

            // 8.3 Format File-Name (z.B. "CMCACHE TXT" -> "CMCACHE.TXT")
            char readable_name[13];
            int pos = 0;

            for (int j = 0; j < 8 && entries[i].name[j] != ' '; j++)
            {
                readable_name[pos++] = entries[i].name[j];
            }

            if (entries[i].name[8] != ' ')
            {
                readable_name[pos++] = '.';
                for (int j = 8; j < 11 && entries[i].name[j] != ' '; j++)
                {
                    readable_name[pos++] = entries[i].name[j];
                }
            }
            readable_name[pos] = '\0';

            // Printing Information in CMD
            if (entries[i].attr & 0x10)
            {
                draw_string(shell.framebuffer, lang->dir, 0x0055FFFF);
                draw_string(shell.framebuffer, readable_name, 0x0055FFFF);
                const char *grp_names[3] = {"GOD", "MASTER", "BAITER"};
                uint8_t r_grp = entries[i].nt_res & PERM_READ_MASK;
                uint8_t w_grp = (entries[i].nt_res & PERM_WRITE_MASK) >> 2;

                draw_string(shell.framebuffer, " [R:", 0x00888888);
                draw_string(shell.framebuffer, (r_grp < 3) ? grp_names[r_grp] : "?", 0x00888888);
                draw_string(shell.framebuffer, " W:", 0x00888888);
                draw_string(shell.framebuffer, (w_grp < 3) ? grp_names[w_grp] : "?", 0x00888888);
                if (entries[i].attr & FAT_ATTR_READ_ONLY)
                    draw_string(shell.framebuffer, " RO", 0x00FF5555);
                draw_string(shell.framebuffer, "]", 0x00888888);
                newline(shell.framebuffer);
            }
            else
            {
                draw_string(shell.framebuffer, lang->file, 0xFFFFFFFF);
                draw_string(shell.framebuffer, readable_name, 0xFFFFFFFF);
                draw_string(shell.framebuffer, " (", 0x00AAAAAA);
                shell_print_uint(entries[i].file_size);
                draw_string(shell.framebuffer, " Bytes)", 0x00AAAAAA);
                const char *grp_names[3] = {"GOD", "MASTER", "BAITER"};
                uint8_t r_grp = entries[i].nt_res & PERM_READ_MASK;
                uint8_t w_grp = (entries[i].nt_res & PERM_WRITE_MASK) >> 2;

                draw_string(shell.framebuffer, " [R:", 0x00888888);
                draw_string(shell.framebuffer, (r_grp < 3) ? grp_names[r_grp] : "?", 0x00888888);
                draw_string(shell.framebuffer, " W:", 0x00888888);
                draw_string(shell.framebuffer, (w_grp < 3) ? grp_names[w_grp] : "?", 0x00888888);
                if (entries[i].attr & FAT_ATTR_READ_ONLY)
                    draw_string(shell.framebuffer, " RO", 0x00FF5555);
                draw_string(shell.framebuffer, "]", 0x00888888);
                newline(shell.framebuffer);
            }
        }
        current = fat32_get_next_cluster(current);
    }
}

void cmd_clear(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    clear_cursor(shell.framebuffer, 0);

    uint32_t *fb_pixels = (uint32_t *)shell.framebuffer->address;
    uint32_t total_pixels = (shell.framebuffer->pitch / 4) * shell.framebuffer->height;

    for (uint32_t i = 0; i < total_pixels; i++)
    {
        fb_pixels[i] = 0x00000000;
    }

    // Resetting the Coordinates
    draw_x_pos = shell.left_offset;
    draw_y_pos = 16; // Y Start Coordinate
    shell.input_start_y = draw_y_pos;

    // Resetting the buffer
    shell.input_str[0] = '\0';
    shell.input_str_index = 0;
    shell.cursor_pos = 0;

    // Update the cursor

    // draw_free_char(framebuffer, '>', STRING_LEFT_OFFSET - 2 * char_width, draw_y_pos, 0x00FFFFFF);
    draw_start(framebuffer);
    update_cursor_position();
    activity_cursor_update();
}

static void cmd_newusr(int argc, char **argv)
{
    if (argc != 4)
    {
        draw_string(framebuffer, lang->newusr_failed, 0xFFFFFFFF);
        newline(framebuffer);
        return;
    }

    char buffer[65];

    string_to_sha256(argv[2], buffer);

    create_user(argv[1], buffer, argv[3]);
    draw_string(framebuffer, lang->newusr_success, 0xFFFFFFFF);
    newline(framebuffer);
}

static int parse_group_arg(const char *arg, uint8_t *out_grp)
{
    if (strcmp(arg, "god") == 0 || strcmp(arg, "RAGEGOD") == 0 || strcmp(arg, "0") == 0)
    {
        *out_grp = RAGEGOD;
        return 1;
    }
    if (strcmp(arg, "master") == 0 || strcmp(arg, "RAGEMASTER") == 0 || strcmp(arg, "1") == 0)
    {
        *out_grp = RAGEMASTER;
        return 1;
    }
    if (strcmp(arg, "baiter") == 0 || strcmp(arg, "RAGEBAITER") == 0 || strcmp(arg, "2") == 0)
    {
        *out_grp = RAGEBAITER;
        return 1;
    }
    return 0;
}

static void cmd_chmod(int argc, char **argv)
{
    if (argc < 3)
    {
        draw_string(framebuffer, "Usage: chmod <name> <read_grp> <write_grp> [ro|rw]\n", 0x00FFAA00);
        draw_string(framebuffer, "   or: chmod <name> <default|system|secret> [ro|rw]\n", 0x00FFAA00);
        draw_string(framebuffer, "Groups: god (0), master (1), baiter (2)\n", 0x00AAAAAA);
        return;
    }

    if (!active_user || active_user->group != RAGEGOD)
    {
        draw_string(framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(framebuffer);
        return;
    }

    const char *target = argv[1];
    uint8_t perms = 0;
    int read_only = 0;

    // Preset name ("default", "system", "secret")
    if (strcmp(argv[2], "default") == 0)
    {
        perms = PERM_DEFAULT_USER;
        if (argc >= 4 && strcmp(argv[3], "ro") == 0)
            read_only = 1;
    }
    else if (strcmp(argv[2], "system") == 0)
    {
        perms = PERM_SYSTEM_FILE;
        if (argc >= 4 && strcmp(argv[3], "ro") == 0)
            read_only = 1;
    }
    else if (strcmp(argv[2], "secret") == 0)
    {
        perms = PERM_SECRET_FILE;
        if (argc >= 4 && strcmp(argv[3], "ro") == 0)
            read_only = 1;
    }
    // explicit read and write group
    else
    {
        if (argc < 4)
        {
            draw_string(framebuffer, "Error: Missing write group!\n", 0x00FF5555);
            return;
        }

        uint8_t r_grp = 0, w_grp = 0;
        if (!parse_group_arg(argv[2], &r_grp) || !parse_group_arg(argv[3], &w_grp))
        {
            draw_string(framebuffer, "Error: Invalid group (use god, master, baiter or 0..2)\n", 0x00FF5555);
            return;
        }

        perms = FAT32_MAKE_PERMS(r_grp, w_grp);

        if (argc >= 5 && strcmp(argv[4], "ro") == 0)
        {
            read_only = 1;
        }
    }

    if (fat32_set_permissions(current_dir_cluster, target, perms, read_only))
    {
        draw_string(framebuffer, "Permissions updated for ", 0x0055FF55);
        draw_string(framebuffer, target, 0xFFFFFFFF);
        newline(framebuffer);
    }
    else
    {
        draw_string(framebuffer, "Error: Target not found or update failed.\n", 0x00FF5555);
    }
}

static void cmd_calc(int argc, char **argv)
{
    if (argc != 4)
    {
        debug_printf("not enough arguments!");
        return;
    }

    char symbol = argv[2][0];
    int result = 0;

    int number1 = atoi(argv[1]);
    int number2 = atoi(argv[3]);

    switch (symbol)
    {
    case '+':
        result = number1 + number2;
        break;
    case '-':
        result = number1 - number2;
        break;
    case 'x':
    case '*':
        result = number1 * number2;
        break;
    case '/':
        if (number2 == 0)
        {
            draw_string(framebuffer, lang->calc_to_zero, 0xFFFFFFFF);
            newline(framebuffer);
            return;
        }
        result = number1 / number2;
        break;
    default:
        draw_string(framebuffer, lang->unknown_operator, 0xFFFFFFFF);
        newline(framebuffer);
        return;
    }

    char buffer[16];
    intToStr(result, 16, buffer);
    draw_string(framebuffer, lang->solution2, 0xFFFFFFFF);
    draw_string(framebuffer, buffer, 0xFFFFFFFF);
    newline(framebuffer);
}

static void cmd_cat(int argc, char **argv)
{
    if (argc < 2)
    {
        draw_string(shell.framebuffer, lang->not_enough_arguments, 0x00FF5555);
        newline(shell.framebuffer);
        return;
    }

    const char *filename = argv[1];

    // Check read permissions (1 = Read) via permission system
    if (!fat32_check_permissions(filename, 1))
    {
        draw_string(shell.framebuffer, lang->not_enough_permissions, 0x00FF5555);
        newline(shell.framebuffer);
        return;
    }

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t cluster_buf[4096];
    uint32_t entries_per_cluster = cluster_size / sizeof(fat32_dir_entry_t);
    uint32_t current = current_dir_cluster;

    // 1. Search for the file in the current directory
    while (current < 0x0FFFFFF8 && current >= 2)
    {
        if (!fat32_read_cluster(current, cluster_buf))
        {
            break;
        }

        fat32_dir_entry_t *entries = (fat32_dir_entry_t *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++)
        {
            uint8_t first_byte = (uint8_t)entries[i].name[0];
            if (first_byte == 0x00)
            {
                goto not_found;
            }
            if (first_byte == 0xE5 || entries[i].attr == 0x0F || (entries[i].attr & 0x08))
            {
                continue;
            }

            // Convert 8.3 name into a readable filename
            char readable_name[13];
            int pos = 0;
            for (int j = 0; j < 8 && entries[i].name[j] != ' '; j++)
            {
                readable_name[pos++] = entries[i].name[j];
            }
            if (entries[i].name[8] != ' ')
            {
                readable_name[pos++] = '.';
                for (int j = 8; j < 11 && entries[i].name[j] != ' '; j++)
                {
                    readable_name[pos++] = entries[i].name[j];
                }
            }
            readable_name[pos] = '\0';

            // Case-insensitive comparison with argv[1]
            bool match = true;
            int k = 0;
            while (readable_name[k] != '\0' || filename[k] != '\0')
            {
                char c1 = readable_name[k];
                char c2 = filename[k];
                if (c1 >= 'a' && c1 <= 'z')
                    c1 -= 32;
                if (c2 >= 'a' && c2 <= 'z')
                    c2 -= 32;
                if (c1 != c2)
                {
                    match = false;
                    break;
                }
                k++;
            }

            if (match)
            {
                // Check if the target is a directory
                if (entries[i].attr & 0x10)
                {
                    draw_string(shell.framebuffer, lang->directory, 0x00FF5555);
                    draw_string(shell.framebuffer, filename, 0x00FF5555);
                    newline(shell.framebuffer);
                    return;
                }

                // 2. Read and print the file's cluster chain
                uint32_t file_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;
                uint32_t remaining = entries[i].file_size;
                newline(shell.framebuffer);
                while (file_cluster < 0x0FFFFFF8 && file_cluster >= 2 && remaining > 0)
                {
                    if (!fat32_read_cluster(file_cluster, cluster_buf))
                    {
                        break;
                    }

                    uint32_t to_print = (remaining < cluster_size) ? remaining : cluster_size;
                    char out_buf[4097];
                    for (uint32_t b = 0; b < to_print; b++)
                    {
                        out_buf[b] = (char)cluster_buf[b];
                    }
                    out_buf[to_print] = '\0';

                    draw_string(shell.framebuffer, out_buf, 0xFFFFFFFF);

                    remaining -= to_print;
                    file_cluster = fat32_get_next_cluster(file_cluster);
                }

                newline(shell.framebuffer);
                return;
            }
        }

        current = fat32_get_next_cluster(current);
    }

not_found:
    draw_string(shell.framebuffer, lang->file, 0x00FF5555);
    draw_string(shell.framebuffer, filename, 0x00FF5555);
    draw_string(shell.framebuffer, lang->not_found, 0x00FF5555);
    newline(shell.framebuffer);
}

// --- THE COMMAND TABLE ---
command_t cmd_table[] = {
    // Allgemein & Anzeige
    {"help", cmd_help, offsetof(Locale, cmd_help)},
    {"clear", cmd_clear, offsetof(Locale, cmd_clear)},
    {"fontsize", cmd_fontsize, offsetof(Locale, cmd_fontsize)},
    {"sysinfo", cmd_sysinfo, offsetof(Locale, cmd_sysinfo)},
    {"datetime", cmd_datetime, offsetof(Locale, cmd_datetime)},
    {"time", cmd_time, offsetof(Locale, cmd_time)},

    // Dateisystem & Editor
    {"ls", cmd_listfiles, offsetof(Locale, cmd_listfiles)},
    {"cd", cmd_changedir, offsetof(Locale, cmd_changedir)},
    {"mkdir", cmd_mkdir, offsetof(Locale, cmd_mkdir)},
    {"cat", cmd_cat, offsetof(Locale, cmd_cat)},
    {"rmdir", cmd_rmdir, offsetof(Locale, cmd_rmdir)},
    {"rm", cmd_rm, offsetof(Locale, cmd_rm)},
    {"chmod", cmd_chmod, offsetof(Locale, cmd_chmod)},
    {"ragenote", cmd_ragenote, offsetof(Locale, cmd_ragenote)},

    // Benutzerverwaltung
    {"newusr", cmd_newusr, offsetof(Locale, cmd_newusr)},
    {"logout", cmd_logout, offsetof(Locale, cmd_logout)},

    // Tools & Extras
    {"calc", cmd_calc, offsetof(Locale, cmd_calc)},
    {"rainbow", cmd_rainbowscreen, offsetof(Locale, cmd_rainbowscreen)},

    // Systemsteuerung & Power
    {"reboot", cmd_reboot, offsetof(Locale, cmd_reboot)},
    {"restart", cmd_reboot, offsetof(Locale, cmd_reboot)},
    {"quit", cmd_quit, offsetof(Locale, cmd_quit)},
    {"shitdown", cmd_quit, offsetof(Locale, cmd_quit)},
    {"ragequit", cmd_ragequit, offsetof(Locale, cmd_ragequit)},
};

// Automatically calculate the number of registered commands at compile time
const int cmd_table_size = sizeof(cmd_table) / sizeof(command_t);

void execute_command(struct parsed_command_t *cmd)
{
    if (cmd == NULL || cmd->argc == 0)
    {
        return; // Nothing to do
    }

    const char *cmd_name = cmd->argv[0];

    for (int i = 0; i < cmd_table_size; i++)
    {
        if (strcmp(cmd_name, cmd_table[i].name) == 0)
        {
            cmd_table[i].handler(cmd->argc, cmd->argv);
            return;
        }
    }
    draw_string(framebuffer, lang->unknown_command, 0xFFFFFFFF);
    newline(framebuffer);
    // If the loop finishes without returning, no command found
    // kprintf("Command '%s' unknown. Type 'help'.\n", cmd_name);
}
