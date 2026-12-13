#ifndef TASKS_H
#define TASKS_H

#include <stdint.h>
#include "lib/shell.h"
#include "lib/fileeditor.h"
#include "lib/commandline.h"
#include "lib/commands.h"
#include "lib/users.h"
#include "drivers/ahci.h"
#include "locales/locales.h"
#include "lib/serial.h"

typedef enum
{
    MODE_SHELL,
    MODE_EDITOR

} system_mode_t;

extern long last_activity;

extern system_mode_t current_mode;

void keyboard_task(void);
void cursor_task(void);
void command_task(void);
void screensleep_task(void); 

#endif