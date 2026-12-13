#include "serial.h"
extern bool sys_debug;

#define PORT 0x3F8      // COM1

void init_serial(void) {
    outb(0x00, PORT + 1);    // Deactivating interrupts
    outb(0x80, PORT + 3);    // activating DLAB
    outb(0x03, PORT + 0);    // Baudrate to 38400 (lo byte)
    outb(0x00, PORT + 1);    //                          (hi byte)
    outb(0x03, PORT + 3);    // 8 Bits, no parity, 1 stop-bit
    outb(0xC7, PORT + 2);    // activating FIFO and clear
    outb(0x0B, PORT + 4);    // activating IRQs , setting RTS/DSR 
}

static int is_transmit_empty(void) {
    return inb(PORT + 5) & 0x20;
}

void write_serial(char a) {
    while (is_transmit_empty() == 0);
    outb(a, PORT); 
}

void print_serial(const char* str) {
    for (size_t i = 0; str[i] != '\0'; i++) {
        write_serial(str[i]);
    }
}

static void serial_itoa(uint64_t num, int base, int is_signed) {
    char buf[32]; // Deleting Buffer for numbers
    int i = 0;

    if (is_signed && base == 10 && (int64_t)num < 0) {
        write_serial('-');
        num = -(int64_t)num;
    }

    if (num == 0) {
        write_serial('0');
        return;
    }

    const char* digits = "0123456789abcdef";
    while (num > 0) {
        buf[i++] = digits[num % base];
        num /= base;
    }

    // string from back to front
    for (int j = i - 1; j >= 0; j--) {
        write_serial(buf[j]);
    }
}

// New print function for text and variables
void serial_printf(const char* format, ...) {
    va_list args;
    va_start(args, format);

    for (size_t i = 0; format[i] != '\0'; i++) {
        if (format[i] == '%') {
            i++; // format specifier
            
            switch (format[i]) {
                case 'c': { // one character
                    char c = (char)va_arg(args, int);
                    write_serial(c);
                    break;
                }
                case 's': { // String
                    char* s = va_arg(args, char*);
                    if (!s) s = "(null)";
                    print_serial(s);
                    break;
                }
                case 'd': { // Int
                    int d = va_arg(args, int);
                    serial_itoa(d, 10, 1);
                    break;
                }
                case 'x':   // Hex
                case 'p': { // Pointer / Hex
                    if (format[i] == 'p') print_serial("0x");
                    uint64_t x = va_arg(args, uint64_t);
                    serial_itoa(x, 16, 0);
                    break;
                }
                case '%': { 
                    write_serial('%');
                    break;
                }
                default: // unknown format
                    write_serial('%');
                    write_serial(format[i]);
                    break;
            }
        } else {
            write_serial(format[i]);
        }
    }

    va_end(args);
}

void vserial_printf(const char* format, va_list args) {
    for (size_t i = 0; format[i] != '\0'; i++) {
        if (format[i] == '%') {
            i++;
            
            switch (format[i]) {
                case 'c': {
                    char c = (char)va_arg(args, int);
                    write_serial(c);
                    break;
                }
                case 's': {
                    char* s = va_arg(args, char*);
                    if (!s) s = "(null)";
                    print_serial(s);
                    break;
                }
                case 'd': {
                    int d = va_arg(args, int);
                    serial_itoa(d, 10, 1);
                    break;
                }
                case 'x':
                case 'p': {
                    if (format[i] == 'p') print_serial("0x");
                    uint64_t x = va_arg(args, uint64_t);
                    serial_itoa(x, 16, 0);
                    break;
                }
                case '%': { 
                    write_serial('%');
                    break;
                }
                default:
                    write_serial('%');
                    write_serial(format[i]);
                    break;
            }
        } else {
            write_serial(format[i]);
        }
    }
}

void debug_printf(const char* format, ...) {
    if (!sys_debug) return;

    print_serial("[DEBUG] ");

    va_list args;
    va_start(args, format);
    vserial_printf(format, args);
    va_end(args);
}