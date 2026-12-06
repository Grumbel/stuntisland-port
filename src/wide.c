/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#include "wide.h"
#include "scene.h"

#include <SDL3/SDL_stdinc.h>

#include <stdlib.h>
#include <string.h>

enum {
    MEMORY_SIZE = 1024 * 1024,
    PAGE_SIZE = 4096,
    WIDTH = 320,
    HEIGHT = 200,
    PASS_FAULT_LIMIT = 16
};

typedef struct {
    bool valid[2];
    int side, top, bottom;
    /* Left and right strips at the frame scale, WIDE_MAX_SIDE times the
       scale bytes per row. The left strip ends at the view's left edge and
       the right strip starts at its right edge. */
    uint8_t *pixels[2];
} Strips;

struct Wide {
    uc_engine *cpu;
    uc_hook hook, done_hook;
    Hires *hires;
    /* The scale of the strips: the --hires scale, or 1. */
    int scale;
    SceneMap map;
    uint16_t draw_buffer;
    int side;
    bool pending, passing, pass_started, pass_done, skip;
    uc_context *context;
    uint8_t *memory;
    Strips drawn, frame;
};

static uint16_t guest_word(uc_engine *cpu, uint32_t segment, uint16_t offset)
{
    uint8_t bytes[2] = { 0, 0 };
    uc_mem_read(cpu, segment * 16 + offset, bytes, 2);
    return (uint16_t)(bytes[0] | bytes[1] << 8);
}

static uc_err put_word(uc_engine *cpu, uint32_t segment, uint16_t offset, int value)
{
    uint8_t bytes[2] = { (uint8_t)value, (uint8_t)(value >> 8) };
    return uc_mem_write(cpu, segment * 16 + offset, bytes, 2);
}

static uint16_t reg16(uc_engine *cpu, int reg)
{
    uint32_t value = 0;
    uc_reg_read(cpu, reg, &value);
    return (uint16_t)value;
}

/* Runs at 651c, before the camera setup. Takes the snapshot here, where
   the guest state is exact, and stops emulation for wide_run. */
static void on_camera_setup(uc_engine *cpu, uint64_t address, uint32_t size, void *user)
{
    (void)address;
    (void)size;
    Wide *wide = user;
    /* A pass starts here. A pass that comes back here left the view and
       would go on to draw the next one. */
    if (wide->passing) {
        if (wide->pass_started)
            uc_emu_stop(cpu);
        wide->pass_started = true;
        return;
    }
    if (wide->skip) {
        wide->skip = false;
        return;
    }
    if (!wide->side)
        return;
    uint16_t ds = reg16(cpu, UC_X86_REG_DS);
    if ((int16_t)guest_word(cpu, ds, wide->map.left) != 0 ||
        (int16_t)guest_word(cpu, ds, wide->map.right) != WIDTH - 1)
        return;
    if (uc_context_save(cpu, wide->context) != UC_ERR_OK ||
        uc_mem_read(cpu, 0, wide->memory, MEMORY_SIZE) != UC_ERR_OK)
        return;
    wide->pending = true;
    uc_emu_stop(cpu);
}

/* Runs at 6541, after the scene traversal, and ends a side pass. The
   until address of uc_emu_start is not reliable here: blocks translated
   before it was set do not check it. */
static void on_scene_done(uc_engine *cpu, uint64_t address, uint32_t size, void *user)
{
    (void)address;
    (void)size;
    Wide *wide = user;
    if (wide->passing) {
        wide->pass_done = true;
        uc_emu_stop(cpu);
    }
}

/* Writes back only the pages a pass changed, so that unchanged code pages
   keep their translations. */
static uc_err restore_guest(Wide *wide, uc_engine *cpu)
{
    uint8_t page[PAGE_SIZE];
    for (uint32_t address = 0; address < MEMORY_SIZE; address += PAGE_SIZE) {
        uc_err error = uc_mem_read(cpu, address, page, sizeof(page));
        if (error == UC_ERR_OK && memcmp(page, wide->memory + address, sizeof(page)) != 0)
            error = uc_mem_write(cpu, address, wide->memory + address, sizeof(page));
        if (error != UC_ERR_OK)
            return error;
    }
    return uc_context_restore(cpu, wide->context);
}

/* Draws one strip into columns 0 to side - 1 of the draw buffer. The
   strip's projection center lies outside it, so the clip rectangle holds
   only the strip while the projection matches the full view's. */
static uc_err run_pass(Wide *wide, uc_engine *cpu, int which, WideFault fault, void *user,
                       bool *drawn)
{
    *drawn = false;
    const SceneMap *map = &wide->map;
    uint16_t ds = reg16(cpu, UC_X86_REG_DS);
    uint16_t renderer = guest_word(cpu, ds, map->renderer);
    int side = wide->side;
    int center_x = (int16_t)guest_word(cpu, renderer, map->center_x);
    int center = which == 0 ? center_x + side : center_x - WIDTH;
    int reach = SDL_max(side - 1 - center, center);
    if (reach > 255)
        return UC_ERR_OK;

    uc_err error = put_word(cpu, renderer, map->clip_left, 0);
    if (error == UC_ERR_OK)
        error = put_word(cpu, ds, map->left, 0);
    if (error == UC_ERR_OK)
        error = put_word(cpu, renderer, map->clip_right, side - 1);
    if (error == UC_ERR_OK)
        error = put_word(cpu, ds, map->right, side - 1);
    if (error == UC_ERR_OK)
        error = put_word(cpu, renderer, map->center_x, center);
    if (error == UC_ERR_OK)
        error = put_word(cpu, ds, map->frustum_x, reach << 8);

    uint64_t start = map->camera_setup;
    wide->pass_started = false;
    for (int faults = 0; error == UC_ERR_OK; ++faults) {
        wide->pass_done = false;
        error = uc_emu_start(cpu, start, map->scene_done, 0, 0);
        if (error != UC_ERR_OK)
            break;
        if (wide->pass_done) {
            *drawn = true;
            break;
        }
        if (faults == PASS_FAULT_LIMIT || !fault || !fault(user, cpu, &start))
            break;
    }
    if (error != UC_ERR_OK || !*drawn)
        return error;

    int top = SDL_max(0, wide->drawn.top);
    int bottom = SDL_min(HEIGHT - 1, wide->drawn.bottom);
    uint8_t *pixels = wide->drawn.pixels[which];
    if (wide->hires) {
        hires_pass_end(wide->hires, side, top, bottom, pixels,
                       (size_t)WIDE_MAX_SIDE * wide->scale);
        return UC_ERR_OK;
    }
    uint16_t buffer = guest_word(cpu, ds, wide->draw_buffer);
    for (int y = top; y <= bottom && error == UC_ERR_OK; ++y)
        error = uc_mem_read(cpu, (uint32_t)buffer * 16 + (uint32_t)y * WIDTH,
                            pixels + y * WIDE_MAX_SIDE, (size_t)side);
    return error;
}

uc_err wide_run(Wide *wide, uc_engine *cpu, WideFault fault, void *user, uint64_t *resume)
{
    wide->pending = false;
    uc_err error = restore_guest(wide, cpu);
    if (error != UC_ERR_OK)
        return error;
    uint16_t ds = reg16(cpu, UC_X86_REG_DS);
    wide->drawn.side = wide->side;
    wide->drawn.top = (int16_t)guest_word(cpu, ds, wide->map.top);
    wide->drawn.bottom = (int16_t)guest_word(cpu, ds, wide->map.bottom);

    wide->passing = true;
    for (int which = 0; which < 2 && error == UC_ERR_OK; ++which) {
        bool drawn = false;
        if (!wide->hires || hires_pass_begin(wide->hires))
            error = run_pass(wide, cpu, which, fault, user, &drawn);
        /* Undoes a pass that did not finish. */
        if (wide->hires)
            hires_pass_end(wide->hires, 0, 0, 0, NULL, 0);
        wide->drawn.valid[which] = drawn;
        uc_err restored = restore_guest(wide, cpu);
        if (error == UC_ERR_OK)
            error = restored;
    }
    wide->passing = false;

    wide->skip = true;
    *resume = wide->map.camera_setup;
    return error;
}

bool wide_flip_done(Wide *wide)
{
    bool changed = wide->frame.valid[0] || wide->frame.valid[1] ||
                   wide->drawn.valid[0] || wide->drawn.valid[1];
    Strips frame = wide->frame;
    wide->frame = wide->drawn;
    wide->drawn = frame;
    wide->drawn.valid[0] = wide->drawn.valid[1] = false;
    return changed;
}

void wide_compose(const Wide *wide, const uint8_t *center, uint8_t *out)
{
    const Strips *frame = &wide->frame;
    size_t k = (size_t)wide->scale;
    size_t side = (size_t)wide->side * k, width = WIDTH * k, stride = width + 2 * side;
    size_t strip_pitch = WIDE_MAX_SIDE * k;
    /* After a resize the strips can be narrower or wider than the frame's
       sides. The left strip stays aligned to the view's left edge. */
    size_t count = (size_t)SDL_min(wide->side, frame->side) * k;
    size_t first = (size_t)SDL_max(frame->top, 0) * k;
    size_t last = (size_t)(SDL_min(frame->bottom, HEIGHT - 1) + 1) * k;
    for (size_t y = 0; y < HEIGHT * k; ++y) {
        uint8_t *row = out + y * stride;
        memset(row, 0, side);
        memcpy(row + side, center + y * width, width);
        memset(row + side + width, 0, side);
        if (y < first || y >= last)
            continue;
        const uint8_t *left = frame->pixels[0] + y * strip_pitch;
        const uint8_t *right = frame->pixels[1] + y * strip_pitch;
        if (frame->valid[0])
            memcpy(row + side - count, left + (size_t)frame->side * k - count, count);
        if (frame->valid[1])
            memcpy(row + side + width, right, count);
    }
}

void wide_set_side(Wide *wide, int side)
{
    wide->side = SDL_clamp(side, 0, WIDE_MAX_SIDE);
}

int wide_side(const Wide *wide)
{
    return wide->side;
}

bool wide_in_pass(const Wide *wide)
{
    return wide && wide->passing;
}

bool wide_pending(const Wide *wide)
{
    return wide && wide->pending;
}

void wide_reset(Wide *wide)
{
    wide->pending = wide->skip = false;
    memset(&wide->drawn.valid, 0, sizeof(wide->drawn.valid));
    memset(&wide->frame.valid, 0, sizeof(wide->frame.valid));
}

static void free_wide(Wide *wide)
{
    for (int which = 0; which < 2; ++which) {
        free(wide->drawn.pixels[which]);
        free(wide->frame.pixels[which]);
    }
    uc_context_free(wide->context);
    free(wide->memory);
    free(wide);
}

Wide *wide_create(uc_engine *cpu, const uint8_t *image, size_t size, uint32_t image_address,
                  const Render *render, Hires *hires)
{
    if (!render->active)
        return NULL;
    Wide *wide = calloc(1, sizeof(*wide));
    if (!wide)
        return NULL;
    wide->cpu = cpu;
    wide->hires = hires;
    wide->scale = hires ? hires_scale(hires) : 1;
    wide->draw_buffer = render->draw_buffer;
    wide->memory = malloc(MEMORY_SIZE);
    bool ok = wide->memory != NULL;
    size_t strip = (size_t)HEIGHT * WIDE_MAX_SIDE * wide->scale * wide->scale;
    for (int which = 0; which < 2 && ok; ++which) {
        wide->drawn.pixels[which] = malloc(strip);
        wide->frame.pixels[which] = malloc(strip);
        ok = wide->drawn.pixels[which] && wide->frame.pixels[which];
    }
    if (!ok || !scene_find(image, size, image_address, &wide->map) ||
        uc_context_alloc(cpu, &wide->context) != UC_ERR_OK) {
        free_wide(wide);
        return NULL;
    }
    if (uc_hook_add(cpu, &wide->hook, UC_HOOK_CODE, on_camera_setup, wide,
                    wide->map.camera_setup, wide->map.camera_setup) != UC_ERR_OK) {
        free_wide(wide);
        return NULL;
    }
    if (uc_hook_add(cpu, &wide->done_hook, UC_HOOK_CODE, on_scene_done, wide,
                    wide->map.scene_done, wide->map.scene_done) != UC_ERR_OK) {
        uc_hook_del(cpu, wide->hook);
        free_wide(wide);
        return NULL;
    }
    return wide;
}

void wide_destroy(Wide *wide)
{
    if (!wide)
        return;
    uc_hook_del(wide->cpu, wide->hook);
    uc_hook_del(wide->cpu, wide->done_hook);
    free_wide(wide);
}
