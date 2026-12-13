#ifndef _USERS_H_
#define _USERS_H_

#include <stddef.h>
#include "drivers/fat32.h"
#include "drivers/ahci.h"
#include "lib/commandline.h"
#include "lib/string.h"
#include "lib/serial.h"
#include "lib/shell.h"
#include "locales/locales.h"
#include "lib/hash.h"

typedef enum user_group{
    RAGEGOD,   // root = 0
    RAGEMASTER, // sudoer = 1
    RAGEBAITER // user = 2
} user_group;

typedef struct user{
    char *name;
    char *password; //encrypt this, pls
    user_group group;
    //last login time
    //etc
} user;

extern user* active_user;
extern int got_password; 

//internal helper functions
void read_line(file_descriptor_t *file, char *buf, char *line);
int get_user(char *username, user *usr);

//create standard user and user file, if they do not exist
int restore_user();

//login/logout functions
void login_user();
void validate_user();
void logout_user(); 

//user config
int new_user(char* name, char* password, user_group group); //+ other config parameters
int config_user_group(char* name, user_group group);
int create_user(char *name, char* password, char* group);
int delete_user(char* name);

extern user kernel_sys_user;

#endif //_USERS_H_