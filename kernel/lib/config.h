#ifndef CONFIG_H_
#define CONFIG_H_

#include <stdint.h>
#include <stdbool.h>

#include <drivers/fat32.h>
#include <locales/locales.h>
#include "drivers/ahci.h"
#include "lib/string.h"

extern bool sys_debug;
extern char sys_default_user[32];


// reading /SYSTEM/CONFIG/CONFIG.CFG and sets lang and global variables
bool config_init(void);

// writing current configuration back to config file
bool config_save(void);

// changeing current configuration via command (future plan)
bool config_set(const char *key, const char *value, bool save);

#endif