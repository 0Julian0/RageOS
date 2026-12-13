#ifndef FONT_H_
#define FONT_H_

#include <stdint.h>

typedef struct {
    unsigned char_width;
    unsigned char_height;
    const char * font_name;
    unsigned char first_char;
    unsigned char last_char;
    unsigned char * font_bitmap;
} font_t;

// global variables for font arrays from c-files
extern unsigned char console_font_8x8[];
extern unsigned char console_font_12x16[];
extern unsigned char console_font_12x24[];
extern unsigned char console_font_16x32[];

#endif /* FONT_H_ */
