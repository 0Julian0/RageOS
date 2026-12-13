#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdbool.h>
#include "limine.h"
#include "lib/font.h"

#include "lib/serial.h"
#include "lib/io.h"
#include "lib/string.h"
#include "drivers/keyboard.h"
#include "drivers/time.h"
#include "lib/commandline.h"
#include "drivers/pci.h"
#include "drivers/ahci.h"
#include "drivers/fat32.h"
#include "lib/draw.h"
#include "lib/cursor.h"
#include "lib/shell.h"
#include "lib/commands.h"
#include "lib/tasks.h"
#include "lib/scheduler.h"
#include "lib/video.h"
#include "lib/interrupts.h"
#include "lib/healthcheck.h"
#include "lib/users.h"
#include "locales/locales.h"
#include "lib/config.h"

volatile uint32_t *fb_ptr;
size_t pitch_div4;

int64_t hhdm_offset;

struct limine_framebuffer *framebuffer = NULL;

// OS ASCII logo
static char rage_logo[] = " (                         )   (     \n )\\ )                   ( /(   )\\ )  \n(()/(    )  (  (     (  )\\()) (()/(  \n /(_))( /(  )\\))(   ))\\((_)\\   /(_)) \n(_))  )(_))((_))\\  /((_) ((_) (_))   \n| _ \\((_)_  (()(_)(_))  / _ \\ / __|  \n|   // _` |/ _` | / -_)| (_) |\\__ \\  \n|_|_\\\\__,_|\\__, | \\___| \\___/ |___/  \n           |___/                     \n";

static bool showstart = false;

__attribute__((used, section(".requests"))) static volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(2);

static void hcf(void)
{
    __asm__("cli");
    for (;;)
    {
        __asm__("hlt");
    }
}

__attribute__((used, section(".requests"))) static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0};

uint8_t get_current_core_id(void)
{
    uint32_t ebx;
    // CPUID mit EAX=1 aufrufen. Gibt die initiale APIC ID in EBX Bits 24-31 zurück
    __asm__ volatile("cpuid"
                     : "=b"(ebx)
                     : "a"(1)
                     : "ecx", "edx");
    return (uint8_t)(ebx >> 24);
}

void park_unused_core(struct limine_mp_info *info)
{
    (void)info;
    while (1)
    {
        __asm__ volatile("cli; hlt");
    }
}

__attribute__((used, section(".requests"))) static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0};

extern uint64_t get_total_ram_mb(void)
{
    if (memmap_request.response == NULL)
        return 0;

    uint64_t total_bytes = 0;
    struct limine_memmap_response *memmap = memmap_request.response;

    for (uint64_t i = 0; i < memmap->entry_count; i++)
    {
        struct limine_memmap_entry *entry = memmap->entries[i];
        if (entry->type == LIMINE_MEMMAP_USABLE ||
            entry->type == LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE)
        {
            total_bytes += entry->length;
        }
    }
    return total_bytes / (1024 * 1024);
}

__attribute__((used, section(".requests"))) static volatile struct limine_mp_request mp_request = {
    .id = LIMINE_MP_REQUEST_ID,
    .revision = 0};

void draw_uint8(struct limine_framebuffer *fb, uint8_t number, uint32_t color)
{
    draw_string(fb, "0x", color);

    uint8_t first_hex = (number & 0xF0) >> 4;
    if (first_hex <= 9)
    {
        draw_char(fb, (first_hex + 48), color);
    }
    else
    {
        draw_char(fb, (first_hex + 55), color);
    }

    uint8_t second_hex = (number & 0x0F);
    if (second_hex <= 9)
    {
        draw_char(fb, (second_hex + 48), color);
    }
    else
    {
        draw_char(fb, (second_hex + 55), color);
    }
}

void kernel_main(void)
{
    if (limine_base_revision[2] == 0)
    {
        hcf();
    }
    if (framebuffer_request.response == NULL || framebuffer_request.response->framebuffer_count < 1)
    {
        hcf();
    }

    framebuffer = framebuffer_request.response->framebuffers[0];
    fb_ptr = framebuffer->address;
    pitch_div4 = framebuffer->pitch / 4;

    global_fb = framebuffer;
    global_backbuffer = backbuffer;

    struct limine_mp_response *mp_response = mp_request.response;
    if (mp_response != NULL && mp_response->cpu_count > 1)
    {
        debug_printf("Starte Kern 1 (CPUs gesamt: %d)\n", (int)mp_response->cpu_count);
        for (uint64_t i = 1; i < mp_response->cpu_count; i++)
        {
            if (i == 1)
            {
                mp_response->cpus[i]->goto_address = second_core_main;
            }
            else
            {
                mp_response->cpus[i]->goto_address = park_unused_core;
            }
        }
    }
    else
    {
        debug_printf("FEHLER: MP-Response ist NULL oder nur 1 CPU!\n");
    }

    // // set entire screen black
    for (size_t y = 0; y < framebuffer->height; y++)
    {
        for (size_t x = 0; x < pitch_div4; x++)
        {
            fb_ptr[y * pitch_div4 + x] = 0x00000000;
        }
    }
    // draw blue block on the top rows
    for (size_t y = 20; y < 70; y++)
    {
        for (size_t x = 0; x < framebuffer->width; x++)
        { // Geht jetzt bis ganz nach rechts
            fb_ptr[y * pitch_div4 + x] = 0x000000FF;
        }
    }
    set_draw_pos(35, 38);
    draw_string(framebuffer, lang->RageOS_Start, 0x00FFFFFF);
    set_draw_pos(STRING_LEFT_OFFSET, draw_y_pos);
    draw_string(framebuffer, rage_logo, 0x00FF6B00);
    set_draw_pos(STRING_LEFT_OFFSET, 270);
    set_draw_pos(STRING_LEFT_OFFSET, 310);

    if (!showstart)
    {
        // draw_free_char(framebuffer, '>', STRING_LEFT_OFFSET - 2 * char_width, draw_y_pos, 0x00FFFFFF);
        draw_start(framebuffer);
        showstart = true;
    }

    uint32_t ahci_base_address = find_ahci_controller();
    if (ahci_base_address != 0)
    {
        ahci_init(ahci_base_address);
    }
    int fs_ok = fat32_init();
    if (fs_ok)
    {
        debug_printf("FAT32 erfolgreich gemountet.\n");
    }
    config_init();
    system_healthcheck(framebuffer, fs_ok != 0);
    restore_user();
    fat32_change_dir("/");

    if (fat32_change_dir("SYSTEM"))
    {

        fat32_delete_file(current_dir_cluster, "cmcache.txt");
    }

    shell_init(framebuffer, STRING_LEFT_OFFSET, draw_y_pos);

    newline(shell.framebuffer);

    if (!active_user)
    {
        draw_string(shell.framebuffer, lang->username, 0xFFFFFFFF);
        newline(shell.framebuffer);
        // aktualisiert shell.input_start_y, setzt andere Variablen auf 0
        shell_refresh();
    }

    // Tasks bei Scheduler registrieren
    // andere Prozesse kann man in tasks.h definieren
    scheduler_add_task(keyboard_task); // für die Verarbeitung von Tastatureingaben
    scheduler_add_task(command_task);  // für das Ausführen von Commands
    scheduler_add_task(cursor_task);   // für das Blinken des Cursors
    scheduler_add_task(screensleep_task);

    // Prozesse werden nacheinander ausgeführt
    // kehrt nicht zurück
    idt_init(hhdm_offset);
    if (inb(0x64) & 0x01)
    {
        keyboard_push_scancode(inb(0x60));
    }
    scheduler_run();

}
