#ifndef HEALTHCHECK_H
#define HEALTHCHECK_H

#include <stdbool.h>
#include <limine.h>
#include <lib/string.h>


bool system_healthcheck(struct limine_framebuffer *fb, bool fat32_mounted);

#endif