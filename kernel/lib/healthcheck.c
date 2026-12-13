#include "lib/healthcheck.h"
#include "lib/serial.h"
#include "drivers/fat32.h"
#include "lib/draw.h"

extern uint32_t fat32_root_cluster;
extern uint32_t current_dir_cluster;

// Checking if all needed Directories are availble
static bool ensure_dir(struct limine_framebuffer *fb, const char *dirname, const char *display_path)
{
    if (fat32_entry_exists(current_dir_cluster, dirname))
    {
        draw_string(fb, lang->ok_dir, 0xFF44FF44);
        draw_string(fb, display_path, 0xFFFFFFFF);
        newline(fb);
        debug_printf("[HEALTHCHECK] OK Dir: %s\n", display_path);
        return true;
    }

    draw_string(fb, lang->warn_dir, 0xFFFFAA00);
    draw_string(fb, display_path, 0xFFFFFFFF);
    newline(fb);
    debug_printf("[HEALTHCHECK] WARN: %s fehlt -> erstelle neu...\n", display_path);

    if (fat32_create_dir(dirname))
    {
        draw_string(fb, lang->fixed, 0xFF44FF44);
        draw_string(fb, display_path, 0xFFFFFFFF);
        newline(fb);
        debug_printf("[HEALTHCHECK] FIXED Dir: %s\n", display_path);
        return true;
    }

    draw_string(fb, lang->fail_at, 0xFFFF4444);
    draw_string(fb, display_path, 0xFFFFFFFF);
    newline(fb);
    debug_printf("[HEALTHCHECK] FAIL Dir: %s\n", display_path);
    return false;
}

// Is every Direcotry avaible and there?
static bool ensure_file(struct limine_framebuffer *fb, const char *filename, const char *display_path, const char *default_content)
{
    if (fat32_entry_exists(current_dir_cluster, filename))
    {
        draw_string(fb, lang->ok_file, 0xFF44FF44);
        draw_string(fb, display_path, 0xFFFFFFFF);
        newline(fb);
        debug_printf("[HEALTHCHECK] OK File: %s\n", display_path);
        return true;
    }

    draw_string(fb, lang->warn_file_missing, 0xFFFFAA00);
    draw_string(fb, display_path, 0xFFFFFFFF);
    newline(fb);
    debug_printf("[HEALTHCHECK] WARN File fehlt: %s -> schreibe Standard...\n", display_path);

    if (!fat32_create_file(filename))
    {
        draw_string(fb, lang->fail_create_not_working, 0xFFFF4444);
        draw_string(fb, display_path, 0xFFFFFFFF);
        newline(fb);
        return false;
    }

    // Open the file and write default content
    file_descriptor_t fd;
    if (fat32_open_file(current_dir_cluster, filename, &fd, FAT_O_RDWR))
    {
        uint32_t content_len = strlen(default_content);
        if (content_len > 0)
        {
            // Write the default text into the file
            uint32_t written = fat32_write_file(&fd, default_content, content_len);

            // Convert filename to 8.3 format and updating file
            char name_83[11];
            fat32_to_83_name(filename, name_83);
            fat32_update_directory_entry(current_dir_cluster, name_83, written, fd.start_cluster);
        }
    }

    draw_string(fb, lang->fixed_createt, 0xFF44FF44);
    draw_string(fb, display_path, 0xFFFFFFFF);
    newline(fb);
    debug_printf("[HEALTHCHECK] FIXED File: %s\n", display_path);
    return true;
}

bool system_healthcheck(struct limine_framebuffer *fb, bool fat32_mounted)
{
    user *saved_user = active_user;
    user kernel_god = {.group = RAGEGOD};
    active_user = &kernel_god;

    bool all_ok = true;

    draw_string(fb, lang->healthcheck, 0xFFAAAAAA);
    debug_printf("=== RageOS System Healthcheck ===\n");

    if (!fat32_mounted || fat32_root_cluster == 0)
    {
        draw_string(fb, lang->critical_fat32_not_found, 0xFFFF4444);
        debug_printf("[HEALTHCHECK] CRITICAL: FAT32 nicht gemountet!\n");
        return false;
    }

    // back to root
    current_dir_cluster = fat32_root_cluster;

    // All Directories in Root? (/SYSTEM, /DATA, /USER, /TEMP)
    all_ok &= ensure_dir(fb, "SYSTEM", "SYSTEM");
    fat32_set_permissions(fat32_root_cluster, "SYSTEM", PERM_SYSTEM_FILE, 0);

    all_ok &= ensure_dir(fb, "DATA", "DATA");
    all_ok &= ensure_dir(fb, "USER", "USER");
    fat32_set_permissions(fat32_root_cluster, "USER", PERM_SYSTEM_FILE, 0);

    all_ok &= ensure_dir(fb, "TEMP", "TEMP");

    // /SYSTEM -> /SYSTEM/USER -> /SYSTEM/USER/CONFIG
    if (fat32_change_dir("SYSTEM"))
    {
        uint32_t system_cluster = current_dir_cluster;

        // Creating /SYSTEM/USER/USERS.CFG
        all_ok &= ensure_dir(fb, "USER", "/SYSTEM/USER");
        fat32_set_permissions(system_cluster, "USER", PERM_SECRET_FILE, 0);

        if (fat32_change_dir("USER"))
        {
            uint32_t user_cluster = current_dir_cluster;

            all_ok &= ensure_file(
                fb,
                "USERS.CFG",
                "/SYSTEM/USER/USERS.CFG",
                "root:rageos\n");
            fat32_set_permissions(user_cluster, "USERS.CFG", PERM_SECRET_FILE, 0);
        }

        // Back to Root
        current_dir_cluster = system_cluster;

        // Creating /SYSTEM/CONFIG/CONFIG.CFG
        all_ok &= ensure_dir(fb, "CONFIG", "/SYSTEM/CONFIG");
        fat32_set_permissions(system_cluster, "CONFIG", PERM_SYSTEM_FILE, 0);

        if (fat32_change_dir("CONFIG"))
        {
            uint32_t config_cluster = current_dir_cluster;

            all_ok &= ensure_file(
                fb,
                "CONFIG.CFG",
                "/SYSTEM/CONFIG/CONFIG.CFG",
                "language = de\ndebug = off\ndefault_user = root\n");

            fat32_set_permissions(config_cluster, "CONFIG.CFG", PERM_SYSTEM_FILE, 0);
        }
    }
    // Back to root directory
    current_dir_cluster = fat32_root_cluster;

    // Home Directory for user
    if (fat32_change_dir("USER"))
    {
        all_ok &= ensure_dir(fb, "ROOT", "/USER/ROOT");
    }

    // Back to root directory
    current_dir_cluster = fat32_root_cluster;
    active_user = saved_user;

    if (all_ok)
    {
        draw_string(fb, lang->everything_fine, 0xFF44FF44);
        debug_printf("[HEALTHCHECK] Alle Pfade & User-Daten bereit.\n");
    }
    else
    {
        draw_string(fb, lang->warn_problems_found, 0xFFFF4444);
        debug_printf("[HEALTHCHECK] Warnung: Pruefung unvollstaendig!\n");
    }

    return all_ok;
}
