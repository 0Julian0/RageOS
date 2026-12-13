#ifndef LOCALE_H
#define LOCALE_H

typedef struct {
    // Kernel.c
    const char* RageOS_Start;
    const char* username;
    const char* error;
    const char* invalid_username;
    const char *password;
    const char *invalid_password;
    const char *login_successful;
    const char *logout;
    
    // Commands.c
    const char* ragequit;
    const char* shutting_down;
    const char* restarting_in;
    const char* seconds;
    const char* argerror;

    const char* system_info;
    const char* cpu;
    const char* cpu_load;
    const char* ram;
    const char* uptime;
    const char* invalid_time;
    const char* success;
    const char* not_enough_arguments;
    const char* file;
    const char* not_found;
    const char* directory;
    const char* dir;
    const char* unknown_command;

    const char *newusr_failed;
    const char *newusr_success;
    const char *general;
    const char *filesystem_editor;
    const char *users;
    const char *tools;
    const char *system_power;
    const char *command_overview;
    const char *cmd_cat;


    // Commands.c Help-Command
    const char *cmd_help;
    const char *cmd_datetime;
    const char *cmd_time;
    const char *cmd_ragequit;
    const char *cmd_quit;
    const char *cmd_reboot;
    const char *cmd_fontsize;
    const char *cmd_ragenote;
    const char *cmd_mkdir;
    const char *cmd_rmdir;
    const char *cmd_rm;
    const char *cmd_changedir;
    const char *cmd_listfiles;
    const char *cmd_sysinfo;
    const char *cmd_newusr;
    const char *cmd_logout;
    const char *cmd_rainbowscreen;
    const char *cmd_chmod;
    const char *cmd_clear;
    const char *cmd_calc;
    const char *calc_to_zero;
    const char *unknown_operator;
    const char *solution2;
    const char *not_enough_permissions;
    // fileeditor.c
    const char* page;
    const char* test;
    const char* key_controls;

    //healthcheck.c
    const char* ok_dir;
    const char* warn_dir;
    const char* fixed;
    const char* fail_at;
    const char* ok_file;
    const char* warn_file_missing;
    const char* fail_create_not_working;
    const char* fixed_createt;
    const char* healthcheck;
    const char* critical_fat32_not_found;
    const char* everything_fine;
    const char* warn_problems_found;
    
} Locale;

extern const Locale DE;
extern const Locale EN;
extern const Locale* lang;

#endif //LOCALE_H
