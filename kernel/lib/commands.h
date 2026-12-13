#ifndef COMMANDS_H_
#define COMMANDS_H_
#include "limine.h"
#include "string.h"
#include "stdbool.h"
#include "drivers/time.h"
#include "lib/fileeditor.h"
#include "lib/commandline.h"
#include "draw.h"
#include "lib/string.h"
#include "lib/string.h"
#include "drivers/fat32.h"
#include "drivers/ahci.h"
#include "lib/interrupts.h"
#include "lib/scheduler.h"
#include "lib/video.h"
#include "lib/tasks.h"
#include "locales/locales.h"
#include "lib/users.h"
#include "lib/shell.h"
#include "lib/hash.h"

// argc = number of arguments, argv = array of arguments
typedef void (*command_handler_t)(int argc, char** argv);

typedef struct {
    const char* name;           
    command_handler_t handler;  
    size_t help_offset;           
} command_t;

extern volatile int rainbow_key_pressed;
extern volatile int rainbow_active;
extern command_t cmd_table[];
extern const int cmd_table_size;

struct parsed_command_t;

void execute_command(struct parsed_command_t* cmd);

#endif