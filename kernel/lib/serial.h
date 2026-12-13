#ifndef SERIAL_H
#define SERIAL_H

#include "io.h"     
#include <stddef.h>
#include <stdarg.h>  
#include "lib/config.h"

void init_serial(void);
void write_serial(char a);
void print_serial(const char* str);
void debug_printf(const char* format, ...);
void vdebug_printf(const char* format, va_list args);
void debug_printf(const char* format, ...);

#endif // SERIAL_H
