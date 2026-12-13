#include "keyboard.h"

bool is_shift_active = false;
bool is_alt_active = false;
bool is_ctrl_active = false;
bool is_capslock_active = false;

// Buffer for interrupts
#define KB_BUFFER_SIZE 128
static volatile uint8_t scancode_buffer[KB_BUFFER_SIZE];
static volatile uint8_t buffer_head = 0; // Writing position (for IRQ1)
static volatile uint8_t buffer_tail = 0; // Reading position (for Task)

void keyboard_push_scancode(uint8_t scancode)
{
    uint8_t next_head = (buffer_head + 1) % KB_BUFFER_SIZE;

    //Only writing when Buffer is not full
    if (next_head != buffer_tail)
    {
        scancode_buffer[buffer_head] = scancode;
        buffer_head = next_head;
    }
}

//  read status register and check if data is available
bool kb_is_ready(void)
{
    // check, if the first bit of the status register = 1
    // return (inb(KEYBOARD_STATUS_PORT) & 0x01) != 0;
    return buffer_head != buffer_tail;
}

// poll inputted data from the scancode register
/*
a maximum try value/wait time could be implemented later, if necessary (0 = infinite tries)
this could prevent soft-locking the system, if no user input is given or technial problems occur
*/
uint8_t kb_get_scancode(void)
{
    if (!kb_is_ready())
    {
        return 0;
    }
    // return inb(KEYBOARD_SCANCODE_PORT);
    uint8_t scancode = scancode_buffer[buffer_tail];
    buffer_tail = (buffer_tail + 1) % KB_BUFFER_SIZE;
    return scancode;
}

// read an in putted character and translate it's scan code to an ASCII code
// the PS2-Controller uses either Set1 or Set2 encoding (most likely Set1, but this needs testing)
// ToDo: test and add other encodings, add support for control characters and SHIFT/ALT
uint16_t kb_get_char(void)
{
    static bool e0_prefix_active = false;

    // debug_printf("DEBUG: Got keyboard scancode: 0x%x\n", scancode);

    uint16_t scancode = (uint16_t)kb_get_scancode();
    if (scancode == 0)
    {
        return 0;
    }

    bool got_e0_prefix = false;
  
    if (scancode == 0xE0)
    {
        e0_prefix_active = true;
        return 0;
    }

    if (e0_prefix_active)
    {
        e0_prefix_active = false;
        // ignore break-codes of special keys (e.g. arrows)
        if (scancode & 0x80)
            return 0;

        return (0x8000 | scancode);
    }
    switch (scancode)
    {
    case 0x7F: // error handling
        // output buffer overflow error message
        debug_printf("ERROR: Keyboard buffer overflow!\n");
        return 0;
    case 0xFF:
        // output self-test failed error message
        debug_printf("ERROR: Keyboard self test failed!\n");
        return 0;
    case 0x1D: // assert ctrl with make codes
        is_ctrl_active = true;
        return 0;
    case 0x9D: // deassert ctrl with break codes
        is_ctrl_active = false;
        return 0;
    case 0x2A: // assert left SHIFT with make codes
    case 0x36: // assert right SHIFT with make codes
        is_shift_active = true;
        return 0;
    case 0xAA: // deassert left SHIFT with break codes
    case 0xB6: // deassert right SHIFT with break codes
        is_shift_active = false;
        return 0;
    case 0x3A: // assert caps lock with make codes
        is_capslock_active = !is_capslock_active;
        return 0;
    case 0x38: // assert left ALT with make code
        is_alt_active = true;
        return 0;
    case 0xB8: // deassert left ALT with break code
        is_alt_active = false;
        return 0;
    case 0xFA: // PS/2 Acknowledge
    case 0xFE: // PS/2 Resend
        return 0;
    }

    // get ascii character or action for scan code

    // index out of range of encoding array:
    // either unused code or break code -> ignore
    if (scancode & 0x80)
        return 0;

    uint16_t ascii_symbol = SCANCODES_TO_ASCII[scancode];

    if ((!is_shift_active && !is_alt_active && !is_ctrl_active && !is_capslock_active) ||
        (is_capslock_active && is_shift_active))
    {
        // just return the normal ascii symbol, if neiter SHIFT nor Alt Gr are asserted
        return ascii_symbol;
    }
    else if ((is_shift_active && !is_capslock_active) || (!is_shift_active && is_capslock_active))
    {
        // use special characters for some scancodes

        // uppercase letters
        if (ascii_symbol >= 97 && ascii_symbol <= 122)
        {
            return ascii_symbol - 32;
        }
        switch (ascii_symbol)
        {
        case '^':
            return 248;
        case '1':
            return '!';
        case '2':
            return '\"';
        case '3':
            return 245;
        case '4':
            return '$';
        case '5':
            return '%';
        case '6':
            return '&';
        case '7':
            return '/';
        case '8':
            return '(';
        case '9':
            return ')';
        case '0':
            return '=';
        case 225:
            return '?'; // shift + 'ß' ==> '?'
        case '+':
            return '*';
        case 129: // ü to Ü
            return 154;
        case 148: // ö to Ö
            return 153;
        case 132: // ä to Ä
            return 142;
        case '#':
            return '\'';
        case '-':
            return '_';
        case ',':
            return ';';
        case '.':
            return ':';
        case '<':
            return '>';
        default:
            // just return the normal character in all other cases
            return ascii_symbol;
        }
    }
    else if (is_alt_active)
    {
        // use special characters for some scancodes

        // todo: handle duplicate keys and other control codes
        switch (ascii_symbol)
        {
        case 'q':
            return '@';
        case 'e':
            return 238; // €
        case 'm':
            return 230; // µ
        case 'i':
            return 221;
        case 'o':
            return 222;
        case '2':
            return 253; // ²
        case '7':
            return '{';
        case '8':
            return '[';
        case '9':
            return ']';
        case '0':
            return '}';
        case 225:
            return '\\';
        case '+':
            return '~';
        case '<':
            return '|';
        default:
            // just return the normal character in all other cases
            return ascii_symbol;
        }
    }
    else if (is_ctrl_active)
    {
        return ascii_symbol;
    }
    return 0; // this should not happen
}