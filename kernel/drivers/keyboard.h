#ifndef KEYBOARD_H_
#define KEYBOARD_H_

#include <stdint.h>
#include <stdbool.h>

#include "/opt/limine-projekt/RageOS/kernel/lib/io.h"
#include "/opt/limine-projekt/RageOS/kernel/lib/serial.h"

#define KEYBOARD_STATUS_PORT 0x64
#define KEYBOARD_SCANCODE_PORT 0x60

extern bool is_shift_active;
extern bool is_alt_active;
extern bool is_ctrl_active;
extern bool is_capslock_active;
extern bool got_e0_prefix;

static const uint8_t SCANCODES_TO_ASCII[100] = {
    //[0x00] ignore: ASCII '/0' (End of String) (cannot be inputted by keyboard; use as indication for control characters instead)
    [0x01] = 27, // ASCII: ESC
    [0x02] = '1',
    [0x03] = '2',
    [0x04] = '3',
    [0x05] = '4',
    [0x06] = '5',
    [0x07] = '6',
    [0x08] = '7',
    [0x09] = '8',
    [0x0A] = '9',
    [0x0B] = '0',
    [0x0C] = 225,
    [0x0D] = '`',
    [0x0E] = '\b', // ASCII: BACKSPACE
    [0x0F] = '\t', // ASCII: TAB
    [0x10] = 'q',
    [0x11] = 'w',
    [0x12] = 'e',
    [0x13] = 'r',
    [0x14] = 't',
    [0x15] = 'z',
    [0x16] = 'u',
    [0x17] = 'i',
    [0x18] = 'o',
    [0x19] = 'p',
    [0x1A] = 129, //ü
    [0x1B] = '+',
    [0x1C] = '\n', // ASCII newline or ENTER; with E0 prefix: ENTER on Numpad
    //[0x1D] control: LEFT CTRL; with E0 prefix: RIGHT CTRL
    [0x1E] = 'a',
    [0x1F] = 's',
    [0x20] = 'd',
    [0x21] = 'f',
    [0x22] = 'g',
    [0x23] = 'h',
    [0x24] = 'j',
    [0x25] = 'k',
    [0x26] = 'l',
    [0x27] = 148, //ö
    [0x28] = 132, //ä
    [0x29] = '^',
    //[0x2A] control: LEFT SHIFT
    [0x2B] = '#',
    [0x2C] = 'y',
    [0x2D] = 'x',
    [0x2E] = 'c',
    [0x2F] = 'v',
    [0x30] = 'b',
    [0x31] = 'n',
    [0x32] = 'm',
    [0x33] = ',',
    [0x34] = '.',
    [0x35] = '-', // with E0 prefix: numpad /
    //[0x36] control: RIGHT SHIFT
    [0x37] = '*', // numpad *;
    //[0x38] control: LEFT ALT; with E0 prefix: RIGHT ALT
    [0x39] = ' ',
    //[0x3A] control: CAPSLOCK
    //[0x3B] control: F1
    //[0x3C] control: F2
    //[0x3D] control: F3
    //[0x3E] control: F4
    //[0x3F] control: F5
    //[0x40] control: F6
    //[0x41] control: F7
    //[0x42] control: F8
    //[0x43] control: F9
    //[0x44] control: F10
    //[0x45] control: NUMLOCK
    //[0x46] control: SCROLL
    [0x47] = '7', // numpad 7; with E0 prefix: HOME (POS 1) //done
    [0x48] = '8', // numpad 8; with E0 prefix: UP ARROW
    [0x49] = '9', // numpad 9; with E0 prefix: PAGE UP
    [0x4A] = '-', // numpad -
    [0x4B] = '4', // numpad 4; with E0 prefix: LEFT ARROW   //done
    [0x4C] = '5', // numpad 5; with E0 prefix:
    [0x4D] = '6', // numpad 6; with E0 prefix: RIGHT ARROW  //done
    [0x4E] = '+', // numpad +
    [0x4F] = '1', // numpad 1; with E0 prefix: END          //done
    [0x50] = '2', // numpad 2; with E0 prefix: DOWN ARROW
    [0x51] = '3', // numpad 3; with E0 prefix: PAGE DOWN
    [0x52] = '0', // numpad 0; with E0 prefix: INSERT
    [0x53] = '.', // numpad .; with E0 prefix: DELETE       //done
    //[0x54] control: SysReq (low-level OS command injection)
    //[0x55] ignore unused
    [0x56] = '<', // special key on german kb: <, > and |M52t4dfg43ii
    
    //[0x57] control: F11
    //[0x58] control: F12
    //[0x59] unused
    //[0x5A] unused
    //[0x5B] control with E0 prefix: LEFT GUI
    //[0x5C] control with E0 prefix: RIGHT GUI
    //[0x5D] control with E0 prefix: APPS
    //[0x5E] control with E0 prefix: POWER
    //[0x5F] control with E0 prefix: SLEEP
    //[0x60] unused
    //[0x61] unused
    //[0x62] unused
    //[0x63] control with E0 prefix: WAKE
    /*
    everything else (0x64-0xFF) is either unused, only important for not implemented multimedia functions or break-codes
    the only important exceptions are:
    //[0xE0] control: byte sequence prefix (2 bytes total or 4 for PRINT SCREEN)
    //[0xE1] control: pause byte sequence prefix (6 bytes total)
    //[0x7F] control: ERROR buffer overflow
    //[0xFF] control: ERROR self-test failed
    */
};

bool kb_is_ready(void);
uint8_t kb_get_scancode(void);
uint16_t kb_get_char(void);
void keyboard_push_scancode(uint8_t scancode);

#endif /* KEYBOARD_H_ */