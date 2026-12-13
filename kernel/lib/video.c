#include "video.h"

#define FIXED_SCALE 4096

static uint32_t backbuffer_storage[1920 * 1080];
static uint32_t global_savebuffer[1920 * 1080];

uint32_t *backbuffer = backbuffer_storage;
struct limine_framebuffer *global_fb = NULL;
uint32_t *global_backbuffer = NULL;
volatile bool cube_enabled = false;
volatile bool screensaver_active = false;

static inline uint64_t read_tsc(void)
{
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}


static const int32_t sin_table[91] = {
    0, 71, 142, 214, 285, 356, 428, 499, 570, 641, 711, 781, 851, 921, 990, 1060, 1128, 1197, 1265, 1333,
    1400, 1468, 1534, 1600, 1665, 1730, 1795, 1859, 1922, 1985, 2048, 2109, 2170, 2230, 2290, 2349, 2407,
    2464, 2521, 2577, 2633, 2687, 2740, 2793, 2845, 2896, 2946, 2995, 3043, 3091, 3137, 3183, 3227, 3270,
    3313, 3354, 3394, 3433, 3471, 3508, 3543, 3578, 3611, 3643, 3674, 3703, 3731, 3758, 3784, 3808, 3831,
    3853, 3874, 3893, 3911, 3928, 3943, 3957, 3969, 3981, 3991, 3999, 4006, 4012, 4016, 4020, 4021, 4022,
    4022, 4021, 4019
};

static const Point3D cube_vertices[8] = {
    {-4096, -4096, -4096}, { 4096, -4096, -4096}, { 4096,  4096, -4096}, {-4096,  4096, -4096},
    {-4096, -4096,  4096}, { 4096, -4096,  4096}, { 4096,  4096,  4096}, {-4096,  4096,  4096}
};

static const int cube_edges[12][2] = {
    {0, 1}, {1, 2}, {2, 3}, {3, 0},
    {4, 5}, {5, 6}, {6, 7}, {7, 4},
    {0, 4}, {1, 5}, {2, 6}, {3, 7}
};

int32_t kernel_sin(int32_t deg) {
    deg = deg % 360;
    if (deg < 0) deg += 360;

    if (deg <= 90)   return sin_table[deg];
    if (deg <= 180)  return sin_table[180 - deg];
    if (deg <= 270)  return -sin_table[deg - 180];
    return -sin_table[360 - deg];
}

int32_t kernel_cos(int32_t deg) {
    return kernel_sin(deg + 90);
}

void draw_line(struct limine_framebuffer *fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color) {
    int32_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int32_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int32_t sx = (x0 < x1) ? 1 : -1;
    int32_t sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx - dy;

    uint32_t *fb_buffer = (uint32_t*)fb->address;

    while (1) {
        if (x0 >= 0 && x0 < (int32_t)fb->width && y0 >= 0 && y0 < (int32_t)fb->height) {
            fb_buffer[y0 * (fb->pitch / 4) + x0] = color;
        }

        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

void render_cube(struct limine_framebuffer *fb, int32_t angle_x, int32_t angle_y, uint32_t color) {
    Point2D projected[8];

    int32_t sin_x = kernel_sin(angle_x);
    int32_t cos_x = kernel_cos(angle_x);
    int32_t sin_y = kernel_sin(angle_y);
    int32_t cos_y = kernel_cos(angle_y);

    for (int i = 0; i < 8; i++) {
        Point3D p = cube_vertices[i];

        int32_t y1 = (p.y * cos_x - p.z * sin_x) / FIXED_SCALE;
        int32_t z1 = (p.y * sin_x + p.z * cos_x) / FIXED_SCALE;

        int32_t x2 = (p.x * cos_y + z1 * sin_y) / FIXED_SCALE;
        int32_t z2 = (-p.x * sin_y + z1 * cos_y) / FIXED_SCALE;

        int32_t target_z = z2 + 14336;
        if (target_z == 0) target_z = 1;

        int32_t fov = ((int32_t)fb->height * 6) / 10;
        projected[i].x = ((x2 * fov) / target_z) + ((int32_t)fb->width / 2);
        projected[i].y = ((y1 * fov) / target_z) + ((int32_t)fb->height / 2);
    }

    for (int i = 0; i < 12; i++) {
        int p0 = cube_edges[i][0];
        int p1 = cube_edges[i][1];
        draw_line(fb, projected[p0].x, projected[p0].y, projected[p1].x, projected[p1].y, color);
    }
}

void draw_line_to_buffer(struct limine_framebuffer *fb, uint32_t *buffer, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color) {
    int32_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int32_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int32_t sx = (x0 < x1) ? 1 : -1;
    int32_t sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx - dy;

    while (1) {
        if (x0 >= 0 && x0 < (int32_t)fb->width && y0 >= 0 && y0 < (int32_t)fb->height) {
            buffer[y0 * fb->width + x0] = color;
        }

        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

void render_cube_to_buffer(struct limine_framebuffer *fb, uint32_t *buffer, int32_t center_x, int32_t center_y, int32_t angle_x, int32_t angle_y, uint32_t color) {
    Point2D projected[8];

    int32_t sin_x = kernel_sin(angle_x);
    int32_t cos_x = kernel_cos(angle_x);
    int32_t sin_y = kernel_sin(angle_y);
    int32_t cos_y = kernel_cos(angle_y);

    // more compact FOV, cube fits better on the screen
    int32_t fov = 300; // Changeing  Cube Size 500 is funny

    for (int i = 0; i < 8; i++) {
        Point3D p = cube_vertices[i];

        int32_t y1 = (p.y * cos_x - p.z * sin_x) / FIXED_SCALE;
        int32_t z1 = (p.y * sin_x + p.z * cos_x) / FIXED_SCALE;

        int32_t x2 = (p.x * cos_y + z1 * sin_y) / FIXED_SCALE;
        int32_t z2 = (-p.x * sin_y + z1 * cos_y) / FIXED_SCALE;

        int32_t target_z = z2 + 14336;
        if (target_z == 0) target_z = 1;

        projected[i].x = ((x2 * fov) / target_z) + center_x;
        projected[i].y = ((y1 * fov) / target_z) + center_y;
    }

    for (int i = 0; i < 12; i++) {
        int p0 = cube_edges[i][0];
        int p1 = cube_edges[i][1];
        draw_line_to_buffer(fb, buffer, projected[p0].x, projected[p0].y, projected[p1].x, projected[p1].y, color);
    }
}

void clear_rect_buffer(struct limine_framebuffer *fb, uint32_t *backbuffer, uint32_t start_x, uint32_t start_y, uint32_t width, uint32_t height, uint32_t color) {
    if (start_x >= fb->width || start_y >= fb->height) return;
    if (start_x + width > fb->width) width = fb->width - start_x;
    if (start_y + height > fb->height) height = fb->height - start_y;

    // add 1 to the width if start_x is uneven, before rounding the coordinate!
    if (start_x & 1U) {
        start_x &= ~1U;
        width++;
    }

    uint64_t color64 = ((uint64_t)color << 32) | color;
    uint32_t quads_per_line = (width + 1) / 2;

    for (uint32_t y = start_y; y < start_y + height; y++) {
        uint64_t *dst64 = (uint64_t*)&backbuffer[y * fb->width + start_x];
        for (uint32_t i = 0; i < quads_per_line; i++) {
            dst64[i] = color64;
        }
    }
}

void swap_rect(struct limine_framebuffer *fb, uint32_t *backbuffer, uint32_t start_x, uint32_t start_y, uint32_t width, uint32_t height) {
    uint32_t *frontbuffer = (uint32_t*)fb->address;
    uint32_t pixels_per_pitch = fb->pitch / 4;

    start_x &= ~1U;
    uint32_t quads_per_line = (width + 1) / 2;

    for (uint32_t y = start_y; y < start_y + height; y++) {
        if (y >= fb->height) break;

        uint64_t *src64 = (uint64_t*)&backbuffer[y * fb->width + start_x];
        uint64_t *dst64 = (uint64_t*)&frontbuffer[y * pixels_per_pitch + start_x];

        for (uint32_t i = 0; i < quads_per_line; i++) {
            dst64[i] = src64[i];
        }
    }
}

// backups the current framebuffer
void save_screen_to_buffer(struct limine_framebuffer *fb, uint32_t *save_buffer) {
    uint32_t *frontbuffer = (uint32_t*)fb->address;
    uint32_t pixels_per_pitch = fb->pitch / 4;

    for (uint32_t y = 0; y < fb->height; y++) {
        for (uint32_t x = 0; x < fb->width; x++) {
            save_buffer[y * fb->width + x] = frontbuffer[y * pixels_per_pitch + x];
        }
    }
}

// restores the framebuffer, if the screen saver ends
void restore_screen_from_buffer(struct limine_framebuffer *fb, uint32_t *save_buffer) {
    uint32_t *frontbuffer = (uint32_t*)fb->address;
    uint32_t pixels_per_pitch = fb->pitch / 4;

    for (uint32_t y = 0; y < fb->height; y++) {
        for (uint32_t x = 0; x < fb->width; x++) {
            frontbuffer[y * pixels_per_pitch + x] = save_buffer[y * fb->width + x];
        }
    }
}


// Rainbow Screen!

 uint32_t hue_to_rgb(uint16_t hue) {
    uint8_t region = hue / 60;
    uint8_t remainder = (hue - (region * 60)) * 255 / 60;

    uint8_t q = 255 - remainder;
    uint8_t t = remainder;

    uint8_t r = 0, g = 0, b = 0;

    switch (region) {
        case 0:  r = 255; g = t;   b = 0;   break;
        case 1:  r = q;   g = 255; b = 0;   break;
        case 2:  r = 0;   g = 255; b = t;   break;
        case 3:  r = 0;   g = q;   b = 255; break;
        case 4:  r = t;   g = 0;   b = 255; break;
        default: r = 255; g = 0;   b = q;   break;
    }

    // shift different color values int RGB-format
    return (r << 16) | (g << 8) | b;
}


 void fill_screen(struct limine_framebuffer *fb, uint32_t color) {
    uint32_t *fb_ptr = (uint32_t *)fb->address;
    size_t pitch_in_pixels = fb->pitch / sizeof(uint32_t);

    for (size_t y = 0; y < fb->height; y++) {
        for (size_t x = 0; x < fb->width; x++) {
            fb_ptr[y * pitch_in_pixels + x] = color;
        }
    }
}


// New Screen

// 3. starts the screen saver with the cube drawn
void run_cube_screensaver(struct limine_framebuffer *fb, uint32_t *backbuffer, uint32_t *save_buffer, uint32_t cube_color) {
    // Schritt A: Bisherigen Bildschirm sichern (falls save_buffer übergeben wurde)
    if (save_buffer != NULL) {
        save_screen_to_buffer(fb, save_buffer);
    }

    // set screen black 
    clear_rect_buffer(fb, backbuffer, 0, 0, fb->width, fb->height, 0x00000000);
    swap_rect(fb, backbuffer, 0, 0, fb->width, fb->height);

    const int32_t box_size = 340;
    const int32_t half_box = (int32_t)(box_size / 2);

    // set starting position coordinates and speed
    int32_t center_x = fb->width / 2;
    int32_t center_y = fb->height / 2;
    int32_t vel_x = 3;
    int32_t vel_y = 2;

    int32_t angle_x = 0;
    int32_t angle_y = 0;

    while (1) {
        // make the area of the cube box black
        uint32_t old_x = (uint32_t)(center_x - half_box) & ~1U;
        uint32_t old_y = (uint32_t)(center_y - half_box);
        clear_rect_buffer(fb, backbuffer, old_x, old_y, box_size, box_size, 0x00000000);

        // calculate new position
        // if the cube reaches the edge of the screen, 'bounce' in the other direction
        center_x += vel_x;
        center_y += vel_y;

        if (center_x - half_box <= 2) {
            center_x = half_box + 2;
            vel_x = -vel_x;
        } else if (center_x + half_box >= (int32_t)fb->width - 2) {
            center_x = fb->width - half_box - 2;
            vel_x = -vel_x;
        }

        if (center_y - half_box <= 2) {
            center_y = half_box + 2;
            vel_y = -vel_y;
        } else if (center_y + half_box >= (int32_t)fb->height - 2) {
            center_y = fb->height - half_box - 2;
            vel_y = -vel_y;
        }

        // draw the cube on the new position
        render_cube_to_buffer(fb, backbuffer, center_x, center_y, angle_x, angle_y, cube_color);
        uint32_t new_x = (uint32_t)(center_x - half_box) & ~1U;
        uint32_t new_y = (uint32_t)(center_y - half_box);

        swap_rect(fb, backbuffer, old_x, old_y, box_size, box_size);
        swap_rect(fb, backbuffer, new_x, new_y, box_size, box_size);

        // calculate new rotation angles
        angle_x = (angle_x + 2) % 360;
        angle_y = (angle_y + 3) % 360;

        // wait
        for (volatile int d = 0; d < 3000000; d++);
    }
}

static void save_framebuffer(struct limine_framebuffer *fb, uint32_t *dst)
{
    uint32_t *src = (uint32_t *)fb->address;
    uint32_t pitch_pixels = fb->pitch / 4;
    uint32_t max_h = (fb->height > 1080) ? 1080 : fb->height;
    uint32_t max_w = (fb->width > 1920) ? 1920 : fb->width;

    for (uint32_t y = 0; y < max_h; y++)
    {
        for (uint32_t x = 0; x < max_w; x++)
        {
            dst[y * fb->width + x] = src[y * pitch_pixels + x];
        }
    }
}

static void restore_framebuffer(struct limine_framebuffer *fb, uint32_t *src)
{
    uint32_t *dst = (uint32_t *)fb->address;
    uint32_t pitch_pixels = fb->pitch / 4;
    uint32_t max_h = (fb->height > 1080) ? 1080 : fb->height;
    uint32_t max_w = (fb->width > 1920) ? 1920 : fb->width;

    for (uint32_t y = 0; y < max_h; y++)
    {
        for (uint32_t x = 0; x < max_w; x++)
        {
            dst[y * pitch_pixels + x] = src[y * fb->width + x];
        }
    }
}


uint32_t testcolor = 0x00FF006B;

void second_core_main(struct limine_mp_info *info)
{
    (void)info;

    // activate SSE on core 1
    uint64_t cr0, cr4;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 &= ~(1ULL << 2);
    cr0 |= (1ULL << 1);
    __asm__ volatile("mov %0, %%cr0" ::"r"(cr0));

    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1ULL << 9) | (1ULL << 10);
    __asm__ volatile("mov %0, %%cr4" ::"r"(cr4));

    while (global_fb == NULL || global_backbuffer == NULL)
    {
        __asm__ volatile("pause");
    }

    int32_t angle_x = 0;
    int32_t angle_y = 0;

    const uint32_t box_size = 350;
    const int32_t half_box = (int32_t)(box_size / 2);

    int32_t center_x = (int32_t)(global_fb->width / 2);
    int32_t center_y = (int32_t)(global_fb->height / 2);
    int32_t vel_x = 4;
    int32_t vel_y = 3;

    uint64_t last_frame = read_tsc();
    const uint64_t frame_cycles = 45000000ULL;

    while (true)
    {
        testcolor++;
        if (!cube_enabled)
        {
            if (screensaver_active)
            {
                // restore the shell
                restore_framebuffer(global_fb, global_savebuffer);
                screensaver_active = false;
            }
            for (int p = 0; p < 100; p++)
            {
                __asm__ volatile("pause" ::: "memory");
            }
            continue;
        }

        // activate the screen saver with Ctrl+L
        if (!screensaver_active)
        {
            // save current framebuffer
            save_framebuffer(global_fb, global_savebuffer);

            // overwrite framebuffer with black
            clear_rect_buffer(global_fb, global_backbuffer, 0, 0, global_fb->width, global_fb->height, 0x00000000);

            uint32_t *fb32 = (uint32_t *)global_fb->address;
            uint32_t pitch_pixels = global_fb->pitch / 4;
            for (uint32_t y = 0; y < global_fb->height; y++)
            {
                for (uint32_t x = 0; x < pitch_pixels; x++)
                {
                    fb32[y * pitch_pixels + x] = 0x00000000;
                }
            }

            center_x = (int32_t)(global_fb->width / 2);
            center_y = (int32_t)(global_fb->height / 2);
            last_frame = read_tsc();
            screensaver_active = true;
        }

        uint64_t now = read_tsc();
        if (now - last_frame >= frame_cycles)
        {
            last_frame = now;

            int32_t old_left = center_x - half_box;
            int32_t old_top = center_y - half_box;

            clear_rect_buffer(global_fb, global_backbuffer, (uint32_t)old_left, (uint32_t)old_top, box_size + 4, box_size + 4, 0x00000000);

            // get new position
            center_x += vel_x;
            center_y += vel_y;

            if (center_x - half_box <= 6)
            {
                center_x = half_box + 6;
                vel_x = -vel_x;
            }
            else if (center_x + half_box >= (int32_t)global_fb->width - 6)
            {
                center_x = (int32_t)global_fb->width - half_box - 6;
                vel_x = -vel_x;
            }

            if (center_y - half_box <= 6)
            {
                center_y = half_box + 6;
                vel_y = -vel_y;
            }
            else if (center_y + half_box >= (int32_t)global_fb->height - 6)
            {
                center_y = (int32_t)global_fb->height - half_box - 6;
                vel_y = -vel_y;

            }
             
            // draw cube in new position
            render_cube_to_buffer(global_fb, global_backbuffer, center_x, center_y, angle_x, angle_y, testcolor);

            int32_t new_left = center_x - half_box;
            int32_t new_top = center_y - half_box;

            int32_t min_x = (old_left < new_left) ? old_left : new_left;
            int32_t min_y = (old_top < new_top) ? old_top : new_top;
            int32_t max_x = ((old_left > new_left) ? old_left : new_left) + box_size + 4;
            int32_t max_y = ((old_top > new_top) ? old_top : new_top) + box_size + 4;

            if (min_x < 0)
                min_x = 0;
            if (min_y < 0)
                min_y = 0;
            if (max_x > (int32_t)global_fb->width)
                max_x = (int32_t)global_fb->width;
            if (max_y > (int32_t)global_fb->height)
                max_y = (int32_t)global_fb->height;

            // copy the current frame for later calculations
            swap_rect(global_fb, global_backbuffer, (uint32_t)min_x, (uint32_t)min_y, (uint32_t)(max_x - min_x), (uint32_t)(max_y - min_y));

            angle_x = (angle_x + 2) % 360;
            angle_y = (angle_y + 2) % 360;
        }

        __asm__ volatile("pause" ::: "memory");
    }
}
