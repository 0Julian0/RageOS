#include "draw.h"

int draw_x_pos = 0;
int draw_y_pos = 0;

int char_width = 12;
int char_height = 16;
int char_bytes = 32;

#define STRING_LEFT_OFFSET 50
int CURRENT_LINE = 0;

static font_type_t current_font = FONT_12X16;

void set_font(font_type_t type)
{
    current_font = type;

    switch (current_font)
    {
    case FONT_8X8:
        char_width = CHAR_WIDTH_8X8;
        char_height = CHAR_HEIGHT_8X8;
        char_bytes = CHAR_BYTES_8X8;
        break;
    case FONT_12X24:
        char_width = CHAR_WIDTH_12X24;
        char_height = CHAR_HEIGHT_12X24;
        char_bytes = CHAR_BYTES_12X24;
        break;
    case FONT_16X32:
        char_width = CHAR_WIDTH_16X32;
        char_height = CHAR_HEIGHT_16X32;
        char_bytes = CHAR_BYTES_16X32;
        break;
    default: // default font size is 12x16
        char_width = CHAR_WIDTH_12X16;
        char_height = CHAR_HEIGHT_12X16;
        char_bytes = CHAR_BYTES_12X16;
        break;
    }
}

int max_char_line(void)
{
    return (((framebuffer->width - 50) - STRING_LEFT_OFFSET) / char_width);
}

// prints an integer on the screen
void draw_int(struct limine_framebuffer *fb, int number, uint32_t color)
{
    int divisor = 1;
    // find the first digit
    while (number / divisor >= 10)
    {
        divisor *= 10;
    }

    // output digits from left to right
    while (divisor > 0)
    {
        int digit = number / divisor;
        draw_char(fb, digit + 48, color);

        number %= divisor;
        divisor /= 10;
    }
}

void draw_free_char(struct limine_framebuffer *fb, uint8_t c, int x, int y, uint32_t color)
{
    volatile uint32_t *fb_ptr = fb->address;
    size_t pitch_div4 = fb->pitch / 4;

    unsigned int font_index = (unsigned int)c * char_bytes;

    for (int row = 0; row < char_height; row++)
    {
        uint32_t bits = 0;

        uint8_t byte1;
        uint8_t byte2;
        uint8_t byte3;
        uint8_t byte4;
        
        switch (current_font) {
            case FONT_8X8:
                bits = console_font_8x8[font_index + row];
                bits <<= 8;
                break;

            case FONT_12X24:
                byte1 = console_font_12x24[font_index + (row * 2)];
                byte2 = console_font_12x24[font_index + (row * 2) + 1];
                byte3 = console_font_12x24[font_index + (row * 2) + 2];
                bits = (byte1 << 16) | (byte2 << 8) | byte3;
                break;

            case FONT_16X32:
                byte1 = console_font_16x32[font_index + (row * 2)];
                byte2 = console_font_16x32[font_index + (row * 2) + 1];
                byte3 = console_font_16x32[font_index + (row * 2) + 2];
                byte4 = console_font_16x32[font_index + (row * 2) + 3];
                bits = (byte4 << 24) | (byte3 << 16) | (byte1 << 8) | byte2;
                break;

            default:
                byte1 = console_font_12x16[font_index + (row * 2)];
                byte2 = console_font_12x16[font_index + (row * 2) + 1];
                bits = (byte1 << 8) | byte2;
                break;
        }

        for (int col = 0; col < char_width; col++)
        {
            if (bits & (0x8000 >> col))
            {
                fb_ptr[(y + row) * pitch_div4 + (x + col)] = color;
            }
        }
    }
}

void draw_char(struct limine_framebuffer *fb, uint8_t c, uint32_t color)
{
    volatile uint32_t *fb_ptr = fb->address;
    size_t pitch_div4 = fb->pitch / 4;

    unsigned int font_index = (unsigned int)c * char_bytes;

    for (int row = 0; row < char_height; row++)
    {
        uint32_t bits = 0;

        uint8_t byte1;
        uint8_t byte2;
        uint8_t byte3;
        uint8_t byte4;
        

        switch (current_font) {
            case FONT_8X8:
                bits = console_font_8x8[font_index + row];
                bits <<= 8;
                break;

            case FONT_12X24:
                byte1 = console_font_12x24[font_index + (row * 2)];
                byte2 = console_font_12x24[font_index + (row * 2) + 1];
                byte3 = console_font_12x24[font_index + (row * 2) + 2];
                bits = (byte3 << 16) | (byte1 << 8) | byte2;
                break;

            case FONT_16X32:
                byte1 = console_font_16x32[font_index + (row * 2)];
                byte2 = console_font_16x32[font_index + (row * 2) + 1];
                byte3 = console_font_16x32[font_index + (row * 2) + 2];
                byte4 = console_font_16x32[font_index + (row * 2) + 3];
                bits = (byte4 << 24) | (byte3 << 16) | (byte1 << 8) | byte2;
                break;

            default:
                byte1 = console_font_12x16[font_index + (row * 2)];
                byte2 = console_font_12x16[font_index + (row * 2) + 1];
                bits = (byte1 << 8) | byte2;
                break;
        }

        for (int col = 0; col < char_width; col++)
        {
            if (bits & (0x8000 >> col))
            {
                fb_ptr[(draw_y_pos + row) * pitch_div4 + (draw_x_pos + col)] = color;
            }
        }
    }
    
    draw_x_pos += char_width;
    if (draw_x_pos >= (framebuffer->width - 50))
    {
        if (draw_y_pos <= (fb->height - (char_height + 2) * 2))
        {
            draw_y_pos += char_height + 4;
            draw_x_pos = STRING_LEFT_OFFSET;
            CURRENT_LINE++;
        }
        else
        {
            draw_x_pos = STRING_LEFT_OFFSET;
            shift_framebuffer(fb);
            CURRENT_LINE++;
        }
    }
}

void clear_char(struct limine_framebuffer *fb, int draw_x_pos, int draw_y_pos)
{
    if (draw_x_pos < char_width)
        return;

    uint32_t *fb32 = (uint32_t *)fb->address;
    uint32_t pitch_div42 = fb->pitch / 4;

    size_t start_x = draw_x_pos - char_width;
    size_t start_y = draw_y_pos;

    size_t end_x = draw_x_pos;
    size_t end_y = draw_y_pos + char_height;

    for (size_t y = start_y; y < end_y; y++)
    {
        size_t row = y * pitch_div42;
        for (size_t x = start_x; x < end_x; x++)
        {
            fb32[row + x] = 0x00000000;
        }
    }
}

// shift the framebuffer contents one line upwards
void shift_framebuffer(struct limine_framebuffer *framebuffer)
{
    debug_printf("DEBUG: End of Screen detected, shifting framebuffer\n");
    volatile uint64_t *dest_ptr = framebuffer->address;
    volatile uint64_t *source_ptr = framebuffer->address + ((framebuffer->width) * 4 * (char_height + 2));
    unsigned int framebuffer_len = (framebuffer->height * framebuffer->width) * 4;

    while (source_ptr < (framebuffer->address + framebuffer_len - 1))
    {
        *dest_ptr = *source_ptr;
        source_ptr += 1;
        dest_ptr += 1;
    }
    // overwrite the last line with black
    while (dest_ptr < (framebuffer->address + framebuffer_len - 1))
    {
        *dest_ptr = 0x00000000;
        dest_ptr += 1;
    }
    return;
}

void set_draw_pos(int new_x, int new_y)
{
    draw_x_pos = new_x;
    draw_y_pos = new_y;
}

void draw_string(struct limine_framebuffer *fb, const char *str, uint32_t color)
{
    while (*str)
    {
        unsigned char c = (unsigned char)*str;

        // UTF-8 Umlaute (0xC3 xx) in CP437-Zeichencodes umwandeln
        if (c == 0xC3 && *(str + 1) != '\0')
        {
            unsigned char next = (unsigned char)*(str + 1);
            switch (next)
            {
                case 0xA4: c = 0x84; str++; break; // ä
                case 0xB6: c = 0x94; str++; break; // ö
                case 0xBC: c = 0x81; str++; break; // ü
                case 0x84: c = 0x8E; str++; break; // Ä
                case 0x96: c = 0x99; str++; break; // Ö
                case 0x9C: c = 0x9A; str++; break; // Ü
                case 0x9F: c = 0xE1; str++; break; // ß
            }
        }

        switch (c)
        {
        case '\n': // newline
            newline_str(fb);
            break;
        case '\t': // tab
            draw_string(fb, "    ", color);
            break;
        default:
            draw_char(fb, c, color);
            break;
        }
        str++;
    }
}

void newline(struct limine_framebuffer *framebuffer)
{
    draw_x_pos = STRING_LEFT_OFFSET;

    if (draw_y_pos <= (framebuffer->height - (char_height + 2) * 2))
    {
        draw_y_pos += char_height + 4;
    }
    else
    {
        shift_framebuffer(framebuffer);
    }

    // Draw the prompt ONCE
    draw_start(framebuffer);
}


void newline_str(struct limine_framebuffer *framebuffer)
{

    draw_x_pos = STRING_LEFT_OFFSET;
    if (draw_y_pos <= (framebuffer->height - (char_height + 2) * 2))
    {
        draw_y_pos += char_height + 4;
    }
    else
    {
        shift_framebuffer(framebuffer);
    }
}

void draw_start(struct limine_framebuffer *framebuffer)
{
    if (!framebuffer) return;

    uint32_t prompt_start_x = STRING_LEFT_OFFSET - (2 * char_width);
    draw_x_pos = prompt_start_x;

    // Only  directory path after login
    if (got_password == 1)
    {
        const char *path = (current_path[0] != '\0') ? current_path : "/";
        draw_string(framebuffer, path, 0x00FFFFFF);
        draw_string(framebuffer, "> ", 0x00FFFFFF);

        int path_len = strlen(path);
        shell.left_offset = prompt_start_x + ((path_len + 2) * char_width);
    }
    else
    {
        // clean at STRING_LEFT_OFFSET
        draw_string(framebuffer, "> ", 0x00FFFFFF);
        shell.left_offset = STRING_LEFT_OFFSET;
    }

    draw_x_pos = shell.left_offset;
    shell.input_start_y = draw_y_pos;
}

