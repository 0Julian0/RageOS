#include "lib/users.h"

user *active_user = NULL;
int got_password = 0;
user kernel_sys_user = {.group = RAGEGOD};

 user *enter_kernel_privilege(void)
{
    user *prev = active_user;
    active_user = &kernel_sys_user;
    return prev;
}

 void exit_kernel_privilege(user *prev)
{
    active_user = prev;
}

void login_user()
{
    user *usr = (user *)dma_alloc(sizeof(user), 16);
    if (get_user(shell.input_str, usr))
    {
        active_user = usr;

        draw_string(shell.framebuffer, lang->password, 0xFFFFFFFFF);
        newline(shell.framebuffer);
    }
    else
    {
        dma_free(usr);
        draw_string(shell.framebuffer, lang->invalid_username, 0xFFFFFFFFF);
        newline(shell.framebuffer);
    }
}

void validate_user()
{
    if (!active_user)
    {
        return;
    }

     char buffer[65];

    string_to_sha256(shell.input_str, buffer);

    if (strequal(active_user->password, buffer))
    {
        debug_printf("Got valid password:  %s\n", buffer);
        got_password = 1;
        fat32_change_dir("/");
        fat32_change_dir("user");
        fat32_change_dir(active_user->name);

        draw_string(shell.framebuffer, lang->login_successful, 0xFFFFFFFFF);
        newline_str(shell.framebuffer);
        newline(shell.framebuffer);
        return;
    }
    else
    {
        draw_string(shell.framebuffer, lang->invalid_password, 0xFFFFFFFFF);
        newline(shell.framebuffer);
    }
}

void logout_user()
{
    fat32_change_dir("/");

    got_password = 0;
    dma_free(active_user);
    active_user = NULL;

    draw_string(shell.framebuffer, lang->logout, 0xFFFFFFFFF);


    newline_str(shell.framebuffer);
    newline(shell.framebuffer);
    draw_string(shell.framebuffer, lang->username, 0xFFFFFFFFF);
    newline(shell.framebuffer);
}

// creates a dummy user with standard login info, if user file is missing
int restore_user()
{
    user *saved_usr = enter_kernel_privilege();
    debug_printf("Checking, if user information exists...\n");

    // try to change to user config dir
    fat32_change_dir("/");
    int success = fat32_change_dir("SYSTEM");
    success = fat32_change_dir("USER");
    if (!success)
    {
        debug_printf("Could not open path to user file /SYSTEM/USER\n");
        fat32_change_dir("/");
        exit_kernel_privilege(saved_usr);
        return 0;
    }

    // try to open users.cfg, return and change nothing, if the file already exists and has an entry
    file_descriptor_t file;
    success = fat32_open_file(current_dir_cluster, "users.cfg", &file, FAT_O_RDWR);
    if (success && file.file_size > 0)
    {
        debug_printf("[OK] users.cfg already exists and is not empty!\n");
        fat32_change_dir("/");
        exit_kernel_privilege(saved_usr);
        return 1;
    }

    // try to create a new users.cfg
    fat32_create_file("users.cfg");

    // open newly created user file
    success = fat32_open_file(current_dir_cluster, "users.cfg", &file, FAT_O_RDWR);
    if (!success)
    {
        debug_printf("[ERROR] New users.cfg could not be opened!\n");
        fat32_change_dir("/");
        exit_kernel_privilege(saved_usr);
        return 0;
    }

    // write dummy user info into user.cfg
    char *dummy_user = "user 5e884898da28047151d0e56f8dc6292773603d0d6aabbdd62a11ef721d1542d8 0\n";
    success = fat32_write_file(&file, dummy_user, strlen(dummy_user));
    fat32_update_directory_entry(current_dir_cluster, "users.cfg", file.file_size, file.start_cluster);
    if (success)
    {
        debug_printf("[OK] Written dummy user into users.cfg!\n");
        fat32_change_dir("/");
        fat32_change_dir("user");
        fat32_create_dir("user");
        fat32_change_dir("/");
        exit_kernel_privilege(saved_usr);
        return 1;
    }
    debug_printf("[ERROR] Could not write dummy user into users.cfg!\n");
    fat32_change_dir("/");
    exit_kernel_privilege(saved_usr);
    return 0;
}

// reads the lines from the user file
void read_line(file_descriptor_t *file, char *buf, char *line)
{

    int pos = 0;

    while (buf[file->cursor] != '\n' && file->cursor < file->file_size && pos < 78)
    {
        line[pos] = buf[file->cursor];
        pos++;
        file->cursor++;
    }

    file->cursor++; // if last char was a \n, go to next char to avoid conflicts in next line
    line[pos] = '\0';
}

// ToDo: check that user with username doesn't already exist
int create_user(char *name, char *password, char *group)
{
    uint32_t saved_cluster = current_dir_cluster;
    char saved_path[256];
    strcpy(saved_path, current_path, 256);

    user *saved_usr = enter_kernel_privilege();
    fat32_change_dir("/");
    int success = fat32_change_dir("SYSTEM");
    success = fat32_change_dir("USER");
    if (!success)
    {
        debug_printf("Could not open path to user file /SYSTEM/USER\n");
        current_dir_cluster = saved_cluster;
        strcpy(current_path, saved_path, 256);
        exit_kernel_privilege(saved_usr);
        return 0;
    }

    // try to open user.cfg
    file_descriptor_t file;
    success = fat32_open_file(current_dir_cluster, "users.cfg", &file, FAT_O_RDWR);
    if (!success)
    {
        // user file missing or empty
        debug_printf("Could not open user file!\n");
        current_dir_cluster = saved_cluster;
        strcpy(current_path, saved_path, 256);
        exit_kernel_privilege(saved_usr);
        return 0;
    }

    // copy file contents to RAM
    uint64_t new_buf_size = file.file_size + strlen(name) + strlen(password) + 4;
    char *buf = (char *)dma_alloc(new_buf_size, 16);
    fat32_read_file(&file, buf, file.file_size);

    // go to the end of the file
    uint64_t cursor = file.file_size;

    debug_printf("Creating user with the following info: %s, %s, %s\n", name, password, group);

    //append new user info
    for (int i = 0; name[i] != '\0'; ++i)
    {
        buf[cursor] = name[i];
        cursor++;
    }
    buf[cursor] = ' ';
    cursor++;

    for (int i = 0; password[i] != '\0'; ++i)
    {
        buf[cursor] = password[i];
        cursor++;
    }
    buf[cursor] = ' ';
    cursor++;

    buf[cursor] = group[0];
    cursor++;
    buf[cursor] = '\n';

    file.cursor = 0;

    fat32_write_file(&file, buf, new_buf_size);
    fat32_update_directory_entry(current_dir_cluster, "users.cfg", file.file_size, file.start_cluster);

    dma_free(buf);
    fat32_change_dir("/");
    fat32_change_dir("user");
    fat32_create_dir(name);
    current_dir_cluster = saved_cluster;
    strcpy(current_path, saved_path, 256);
    exit_kernel_privilege(saved_usr);
    return 1;
}

// gets user information from the user file
int get_user(char *username, user *usr)
{
    uint32_t saved_cluster = current_dir_cluster;
    char saved_path[256];
    strcpy(saved_path, current_path, 256);

    user *saved_usr = enter_kernel_privilege();
    fat32_change_dir("/");
    int success = fat32_change_dir("SYSTEM");
    success = fat32_change_dir("USER");
    if (!success)
    {
        debug_printf("Could not open path to user file /SYSTEM/USER\n");
        current_dir_cluster = saved_cluster;
        strcpy(current_path, saved_path, 256);
        exit_kernel_privilege(saved_usr);
        return 0;

    }

    // try to open user.cfg
    file_descriptor_t file;
    success = fat32_open_file(current_dir_cluster, "users.cfg", &file, FAT_O_RDWR);
    if (!success || file.file_size == 0)
    {
        // user file missing or empty
        debug_printf("Could not open user file or file is empty!\n");
        current_dir_cluster = saved_cluster;
        strcpy(current_path, saved_path, 256);
        exit_kernel_privilege(saved_usr);
        return 0;
    }

    // copy file contents to RAM
    char *buf = (char *)dma_alloc(file.file_size, 16);

    debug_printf("Der Bufferinhalt %d \n", file.file_size);

    fat32_read_file(&file, buf, file.file_size);

    debug_printf("It`s reading the file!\n");

    // read lines in file to find username
    char *line = (char *)dma_alloc(100, 16);

    debug_printf("WAS ist LINE? %s \n", line);

    parsed_command_t user_args;

    file.cursor = 0;
    success = 0;

    while (file.cursor < file.file_size - 1)
    {
        debug_printf("WAS tust du hier drinnen?\n");
        read_line(&file, buf, line);
        debug_printf("Read line: %s\n", line);
        // parse line, get username and compare username, if username == found string:
        //  -fill usr data structure with other arguments from the line
        //  -break
        parse_cmdline(line, &user_args);
        if (user_args.argc > 0 && strequal(user_args.argv[0], username))
        {
            usr->name = user_args.argv[0];
            usr->password = user_args.argv[1];
            usr->group = atoi(user_args.argv[2]);
            success = 1;
            debug_printf("Successfully read user name: %s\n", username);
            break;
        }
    }

    // free all data structures
    dma_free(line);
    dma_free(buf);
    debug_printf("DAS WIR BIS HIER ALLES RICHTIG AUSGEFÜHRT!\n");

    // go back to root directory
    current_dir_cluster = saved_cluster;
    strcpy(current_path, saved_path, 256);
    exit_kernel_privilege(saved_usr);
    return success;
}