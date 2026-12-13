#include "config.h"
#include "users.h"

bool sys_debug = false;
char sys_default_user[32] = "root";

static user *enter_kernel_privilege(void)
{
    user *prev = active_user;
    active_user = &kernel_sys_user;
    return prev;
}

static void exit_kernel_privilege(user *prev)
{
    active_user = prev;
}

// checking for right permissions
static bool cfg_has_permission(void)
{
    if (!active_user)
        return false;
    return (active_user == &kernel_sys_user || active_user->group == RAGEGOD || strcmp(active_user->name, "root") == 0);
}

// Entfernt Leerzeichen, Tabs und Zeilenumbrüche am Anfang und Ende
static char *cfg_trim(char *str)
{
    while (*str == ' ' || *str == '\t' || *str == '\r' || *str == '\n')
        str++;
    char *end = str;
    while (*end != '\0')
        end++;
    while (end > str && (*(end - 1) == ' ' || *(end - 1) == '\t' || *(end - 1) == '\r' || *(end - 1) == '\n'))
    {
        end--;
    }
    *end = '\0';
    return str;
}

//saving old cluster and changeing to /SYSTEM/CONFIG
static bool cfg_goto_dir(uint32_t *saved_cluster, char *saved_path)
{
    *saved_cluster = current_dir_cluster;
    strcpy(saved_path, current_path, 256);

    current_dir_cluster = fat32_root_cluster;
    if (!fat32_change_dir("SYSTEM") || !fat32_change_dir("CONFIG"))
    {
        current_dir_cluster = *saved_cluster;
        strcpy(current_path, saved_path, 256);
        return false;
    }
    return true;
}

// returns the old path
static void cfg_restore_dir(uint32_t saved_cluster, const char *saved_path)
{
    current_dir_cluster = saved_cluster;
    strcpy(current_path, saved_path, 256);
}

//key value on global variable
bool config_set(const char *key, const char *value, bool save)
{
    if (!cfg_has_permission())
    {
        debug_printf("[CONFIG] Zugriff verweigert: Keine Berechtigung.\n");
        return false;
    }

    if (strcmp(key, "language") == 0)
    {
        if (strcmp(value, "en") == 0)
        {
            lang = &EN;
        }
        else
        {
            lang = &DE;
        }
    }
    else if (strcmp(key, "debug") == 0)
    {
        if (strcmp(value, "on") == 0 || strcmp(value, "1") == 0 || strcmp(value, "true") == 0)
        {
            sys_debug = true;
        }
        else
        {
            sys_debug = false;
        }
    }
    else if (strcmp(key, "default_user") == 0)
    {
        strcpy(sys_default_user, value, 32);
    }
    else
    {
        return false;
    }

    if (save)
    {
        return config_save();
    }
    return true;
}

// Reading /SYSTEM/CONFIG/CONFIG.CFG and writing on lang + global variables
bool config_init(void)
{
    user *prev_user = enter_kernel_privilege();

    uint32_t old_cluster;
    char old_path[256];

    if (!cfg_goto_dir(&old_cluster, old_path))
    {
        debug_printf("[CONFIG] Ordner /SYSTEM/CONFIG fehlt -> nutze Standardwerte.\n");
        exit_kernel_privilege(prev_user);
        return false;
    }

    file_descriptor_t fd;
    if (!fat32_open_file(current_dir_cluster, "CONFIG.CFG", &fd, FAT_O_RDONLY))
    {
        debug_printf("[CONFIG] CONFIG.CFG fehlt -> erstelle Standard-Config.\n");
        cfg_restore_dir(old_cluster, old_path);
        bool saved = config_save(); // active_user = kernel_user
        exit_kernel_privilege(prev_user);
        return saved;
    }

    if (fd.file_size == 0)
    {
        debug_printf("[CONFIG] CONFIG.CFG ist leer -> schreibe Standardwerte.\n");
        cfg_restore_dir(old_cluster, old_path);
        bool saved = config_save();
        exit_kernel_privilege(prev_user);
        return saved;
    }

    char *buf = (char *)dma_alloc(fd.file_size + 1, 16);
    if (!buf)
    {
        cfg_restore_dir(old_cluster, old_path);
        exit_kernel_privilege(prev_user);
        return false;
    }

    for (uint32_t i = 0; i <= fd.file_size; i++)
        buf[i] = 0;
    fat32_read_file(&fd, buf, fd.file_size);

    // Cutting rowwise  (Format: key = value)
    char *line = buf;
    while (*line)
    {
        char *next = line;
        while (*next && *next != '\n')
            next++;
        if (*next == '\n')
        {
            *next = '\0';
            next++;
        }

        char *clean = cfg_trim(line);
        if (clean[0] != '\0' && clean[0] != '#')
        {
            char *eq = clean;
            while (*eq && *eq != '=')
                eq++;

            if (*eq == '=')
            {
                *eq = '\0';
                char *k = cfg_trim(clean);
                char *v = cfg_trim(eq + 1);
                config_set(k, v, false);
            }
        }
        line = next;
    }

    dma_free(buf);
    cfg_restore_dir(old_cluster, old_path);
    exit_kernel_privilege(prev_user);

    debug_printf("[CONFIG] System-Konfiguration erfolgreich geladen.\n");
    return true;
}

// saves the current configuration /SYSTEM/CONFIG/CONFIG.CFG
bool config_save(void)
{
    if (!cfg_has_permission())
    {
        debug_printf("[CONFIG] Zugriff verweigert: Keine Berechtigung zum Speichern.\n");
        return false;
    }

    user *prev_user = enter_kernel_privilege();

    uint32_t old_cluster;
    char old_path[256];

    if (!cfg_goto_dir(&old_cluster, old_path))
    {
        exit_kernel_privilege(prev_user);
        return false;
    }

    fat32_delete_file(current_dir_cluster, "CONFIG.CFG");
    if (!fat32_create_file("CONFIG.CFG"))
    {
        cfg_restore_dir(old_cluster, old_path);
        exit_kernel_privilege(prev_user);
        return false;
    }

    file_descriptor_t fd;
    if (!fat32_open_file(current_dir_cluster, "CONFIG.CFG", &fd, FAT_O_WRONLY))
    {
        cfg_restore_dir(old_cluster, old_path);
        exit_kernel_privilege(prev_user);
        return false;
    }

    char out[256];
    int pos = 0;

    // Content of Config File
    const char *l1 = "language = ";
    while (*l1)
        out[pos++] = *l1++;
    const char *v1 = (lang == &EN) ? "en" : "de";
    while (*v1)
        out[pos++] = *v1++;
    out[pos++] = '\n';

    const char *l2 = "debug = ";
    while (*l2)
        out[pos++] = *l2++;
    const char *v2 = sys_debug ? "on" : "off";
    while (*v2)
        out[pos++] = *v2++;
    out[pos++] = '\n';

    // const char *l3 = "default_user = ";
    // while (*l3)
    //     out[pos++] = *l3++;
    // const char *v3 = sys_default_user;
    // while (*v3)
    //     out[pos++] = *v3++;
    // out[pos++] = '\n';

    fat32_write_file(&fd, out, pos);
    fat32_update_directory_entry(current_dir_cluster, "CONFIG.CFG", fd.file_size, fd.start_cluster);

    cfg_restore_dir(old_cluster, old_path);
    exit_kernel_privilege(prev_user);
    return true;
}
