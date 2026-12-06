/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#include "report.h"
#include "signature.h"

#include <SDL3/SDL_stdinc.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/* The offsets in the comments are in the original release, where the main
   code segment is 1000h and the main data segment is 2486h. */

/* af3e: the main loop. Without a key waiting it calls the idle handler
   [350a]; a key goes to the key handler [350c]. Each mode installs its own
   pair, so the pair names the mode. */
static const Signature dispatch = SIGNATURE(
    0xff, 0x16, ANY, ANY,                     /* afaf: call [key handler] */
    0xeb, ANY,                                /* jmp loop */
    0xff, 0x16, ANY, ANY,                     /* afb5: call [idle handler] */
    0xe8);                                    /* call */
enum { DISPATCH_KEY = 2, DISPATCH_HOOK = 6, DISPATCH_IDLE = 8 };

/* 6511: renders one 3D view. BX is the scene record and AX the index of the
   object that carries the camera. */
static const Signature view = SIGNATURE(
    0x50, 0x53,                               /* push ax; push bx */
    0x8b, 0x87, ANY, ANY,                     /* mov ax,[bx+objects] */
    0xe8, ANY, ANY,                           /* call */
    0x5b, 0x58, 0x53,                         /* pop bx; pop ax; push bx */
    0xe8, ANY, ANY,                           /* call camera */
    0xbe, ANY, ANY,                           /* mov si,matrix */
    0x80, 0x3e, ANY, ANY, 0x00);              /* cmp byte [flat sky],0 */

/* 67c3: camera setup. Takes the camera object and its zoom from the scene
   record and normalizes the zoom into a mantissa and a shift. */
static const Signature camera = SIGNATURE(
    0x8b, 0xf0, 0xd1, 0xe6,                   /* mov si,ax; shl si,1 */
    0x8b, 0x40, ANY,                          /* mov ax,[bx+si+zooms] */
    0x8b, 0x70, ANY,                          /* mov si,[bx+si+objects] */
    0x89, 0x36, ANY, ANY,                     /* mov [camera object],si */
    0xf7, 0x26, ANY, ANY,                     /* mul [global zoom] */
    0xb9, 0x03, 0x00,
    0xf7, 0xc2, 0x00, 0x40, 0x75, 0x0a,
    0xd1, 0xe0, 0xd1, 0xd2, 0xf7, 0xc2, 0x00, 0x40, 0xe1, 0xf6,
    0x8b, 0xc2,
    0xa3, ANY, ANY,                           /* mov [zoom mantissa],ax */
    0x89, 0x0e, ANY, ANY);                    /* mov [zoom shift],cx */
enum { CAMERA_ZOOMS = 6, CAMERA_OBJECTS = 9, CAMERA_GLOBAL_ZOOM = 16 };

/* 6833: the look direction, 0 ahead, 1 left, 2 right, 3 behind, and 4 a
   view chosen elsewhere. */
static const Signature look = SIGNATURE(
    0x8b, 0x74, 0x14,                         /* mov si,[si+14h] */
    0xa0, ANY, ANY,                           /* mov al,[look] */
    0x84, 0xc0, 0x74, ANY, 0xfe, 0xc8, 0x74, ANY, 0xfe, 0xc8, 0x74);
enum { LOOK_OFFSET = 4 };

/* 6718: sets the viewport from AX, BX (left, top) and CX, DX (width,
   height): the clip rectangle in both data segments and the projection
   center in the renderer's. */
static const Signature viewport = SIGNATURE(
    0x8b, 0xe9, 0xd1, 0xed, 0x03, 0xe8,       /* bp = ax + cx/2 */
    0x8b, 0xfa, 0xd1, 0xef, 0x03, 0xfb,       /* di = bx + dx/2 */
    0x06, 0x8e, 0x06, ANY, ANY,               /* push es; mov es,[renderer ds] */
    0x26, 0xa3, ANY, ANY,                     /* mov es:[clip left],ax */
    0xa3, ANY, ANY,                           /* mov [left],ax */
    0x26, 0x89, 0x1e, ANY, ANY,
    0x89, 0x1e, ANY, ANY,                     /* mov [top],bx */
    0x03, 0xc1, 0x03, 0xda, 0x48, 0x4b,
    0x26, 0xa3, ANY, ANY,
    0xa3, ANY, ANY,                           /* mov [right],ax */
    0x26, 0x89, 0x1e, ANY, ANY,
    0x89, 0x1e, ANY, ANY,                     /* mov [bottom],bx */
    0x26, 0x89, 0x2e, ANY, ANY,               /* mov es:[center x],bp */
    0x26, 0x89, 0x3e, ANY, ANY);              /* mov es:[center y],di */
enum {
    VIEWPORT_RENDERER = 15, VIEWPORT_LEFT = 22, VIEWPORT_TOP = 31, VIEWPORT_RIGHT = 44,
    VIEWPORT_BOTTOM = 53, VIEWPORT_CENTER_X = 58, VIEWPORT_CENTER_Y = 63
};

typedef struct {
    uint16_t handler;
    const char *name;
} HandlerName;

/* Handlers of the original release, named after the screens where they
   were seen. Several screens share a handler, so the pair names the
   mode. */
static const HandlerName original_idle[] = {
    { 0x2ef3, "intro reel" },
    { 0x8780, "screen" },               /* flips the draw buffer when it changed */
    { 0x10f8, "animated screen" },      /* island menu animations, then 8780 */
    { 0x4a65, "speaking screen" },      /* plays the voice clip list, then 8780 */
    { 0x40a3, "stunt coordinator" },
    { 0xe46a, "set design" },
    { 0x3c9a, "scouting flight" },
    { 0x464e, "stunt flight" },
    { 0x32cd, "theatre playback" },
    { 0x18ab, "editing room playback" },
};

static const HandlerName original_key[] = {
    { 0x2f26, "intro reel" },
    { 0xbde0, "buttons" },              /* stores the key for the screen's buttons */
    { 0x9c39, "yes/no box" },
    { 0x9c43, "message box" },
    { 0x2fbd, "escape cancels" },
    { 0x0c10, "file box" },
    { 0x36e2, "aircraft list" },
    { 0x41cd, "stunt list" },
    { 0x3cf1, "scouting flight" },
    { 0x4683, "stunt flight" },
    { 0x33aa, "theatre playback" },
    { 0x1841, "editing room playback" },
};
enum { ORIGINAL_DISPATCH = 0xafb5 };

typedef struct {
    uint16_t scene, object, index, look, zoom;
    uint16_t left, top, right, bottom, center_x, center_y;
} ViewState;

struct Report {
    uc_engine *cpu;
    uc_hook dispatch_hook, view_hook;
    int level;
    bool original;
    uint64_t now;
    uint16_t key_handler, idle_handler;
    uint16_t zooms, objects, global_zoom, look;
    uint16_t renderer, left, top, right, bottom, center_x, center_y;
    uint16_t last_idle, last_key;
    bool mode_known;
    ViewState last_view;
    bool view_known;
    unsigned views;
    uint64_t next_summary;
};

static uint16_t image_word(const uint8_t *image, size_t offset)
{
    return (uint16_t)(image[offset] | image[offset + 1] << 8);
}

static uint16_t guest_word(uc_engine *cpu, uint32_t segment, uint16_t offset)
{
    uint8_t bytes[2] = { 0, 0 };
    uc_mem_read(cpu, segment * 16 + offset, bytes, 2);
    return (uint16_t)(bytes[0] | bytes[1] << 8);
}

static uint32_t guest_dword(uc_engine *cpu, uint32_t segment, uint16_t offset)
{
    return guest_word(cpu, segment, offset) |
           (uint32_t)guest_word(cpu, segment, (uint16_t)(offset + 2)) << 16;
}

static uint16_t reg16(uc_engine *cpu, int reg)
{
    uint32_t value = 0;
    uc_reg_read(cpu, reg, &value);
    return (uint16_t)value;
}

static void stamp(const Report *report)
{
    printf("[%7.2f] ", (double)report->now / 1e9);
}

static const char *handler_name(const Report *report, const HandlerName *names, size_t count,
                                uint16_t handler)
{
    for (size_t index = 0; report->original && index < count; ++index) {
        if (names[index].handler == handler)
            return names[index].name;
    }
    return "?";
}

static void on_dispatch(uc_engine *cpu, uint64_t address, uint32_t size, void *user)
{
    (void)address;
    (void)size;
    Report *report = user;
    uint16_t ds = reg16(cpu, UC_X86_REG_DS);
    uint16_t idle = guest_word(cpu, ds, report->idle_handler);
    uint16_t key = guest_word(cpu, ds, report->key_handler);
    if (report->mode_known && idle == report->last_idle && key == report->last_key)
        return;
    report->mode_known = true;
    report->last_idle = idle;
    report->last_key = key;
    uint16_t cs = reg16(cpu, UC_X86_REG_CS);
    stamp(report);
    printf("mode: idle %04x:%04x %s, key %04x:%04x %s\n",
           cs, idle, handler_name(report, original_idle, SDL_arraysize(original_idle), idle),
           cs, key, handler_name(report, original_key, SDL_arraysize(original_key), key));
    fflush(stdout);
}

static const char *look_name(uint16_t look)
{
    static const char *names[] = { "ahead", "left", "right", "behind" };
    return look < 4 ? names[look] : "other";
}

static double degrees(uint16_t angle)
{
    return angle * (360.0 / 65536.0);
}

static void on_view(uc_engine *cpu, uint64_t address, uint32_t size, void *user)
{
    (void)address;
    (void)size;
    Report *report = user;
    uint16_t ds = reg16(cpu, UC_X86_REG_DS);
    uint16_t scene = reg16(cpu, UC_X86_REG_BX);
    uint16_t index = reg16(cpu, UC_X86_REG_AX);
    uint16_t slot = (uint16_t)(scene + 2 * index);
    ViewState state = {
        .scene = scene,
        .index = index,
        .object = guest_word(cpu, ds, (uint16_t)(slot + report->objects)),
        .zoom = guest_word(cpu, ds, (uint16_t)(slot + report->zooms)),
        .look = guest_word(cpu, ds, report->look) & 0xff,
        .left = guest_word(cpu, ds, report->left),
        .top = guest_word(cpu, ds, report->top),
        .right = guest_word(cpu, ds, report->right),
        .bottom = guest_word(cpu, ds, report->bottom),
    };
    uint16_t renderer = guest_word(cpu, ds, report->renderer);
    state.center_x = guest_word(cpu, renderer, report->center_x);
    state.center_y = guest_word(cpu, renderer, report->center_y);
    ++report->views;

    ViewState *last = &report->last_view;
    if (!report->view_known || state.scene != last->scene || state.index != last->index ||
        state.object != last->object || state.zoom != last->zoom || state.look != last->look ||
        state.left != last->left || state.top != last->top || state.right != last->right ||
        state.bottom != last->bottom || state.center_x != last->center_x ||
        state.center_y != last->center_y) {
        stamp(report);
        printf("view: scene %04x camera %u (object %04x) look %s zoom %04x*%04x "
               "viewport %d,%d-%d,%d center %d,%d\n",
               scene, index, state.object, look_name(state.look), state.zoom,
               guest_word(cpu, ds, report->global_zoom),
               (int16_t)state.left, (int16_t)state.top, (int16_t)state.right,
               (int16_t)state.bottom, (int16_t)state.center_x, (int16_t)state.center_y);
        fflush(stdout);
        *last = state;
        report->view_known = true;
    }

    if (report->level < 2 || report->now < report->next_summary)
        return;
    uint64_t elapsed = report->now + UINT64_C(1000000000) - report->next_summary;
    report->next_summary = report->now + UINT64_C(1000000000);
    /* Camera object: 16.16 fixed-point x, y, z at +4, angles at +10h, +12h,
       and +14h. */
    uint16_t object = state.object;
    stamp(report);
    printf("camera: %.1f views/s eye %.2f,%.2f,%.2f angles %.1f,%.1f,%.1f\n",
           report->views * 1e9 / (double)elapsed,
           (int32_t)guest_dword(cpu, ds, (uint16_t)(object + 4)) / 65536.0,
           (int32_t)guest_dword(cpu, ds, (uint16_t)(object + 8)) / 65536.0,
           (int32_t)guest_dword(cpu, ds, (uint16_t)(object + 12)) / 65536.0,
           degrees(guest_word(cpu, ds, (uint16_t)(object + 0x10))),
           degrees(guest_word(cpu, ds, (uint16_t)(object + 0x12))),
           degrees(guest_word(cpu, ds, (uint16_t)(object + 0x14))));
    fflush(stdout);
    report->views = 0;
}

Report *report_create(uc_engine *cpu, const uint8_t *image, size_t size,
                      uint32_t image_address, int level)
{
    size_t dispatch_at, view_at, camera_at, look_at, viewport_at;
    if (!signature_find_unique(image, size, &dispatch, &dispatch_at) ||
        !signature_find_unique(image, size, &view, &view_at) ||
        !signature_find_unique(image, size, &camera, &camera_at) ||
        !signature_find_unique(image, size, &look, &look_at) ||
        !signature_find_unique(image, size, &viewport, &viewport_at))
        return NULL;

    Report *report = calloc(1, sizeof(*report));
    if (!report)
        return NULL;
    report->cpu = cpu;
    report->level = level;
    report->original = dispatch_at + DISPATCH_HOOK == ORIGINAL_DISPATCH;
    report->key_handler = image_word(image, dispatch_at + DISPATCH_KEY);
    report->idle_handler = image_word(image, dispatch_at + DISPATCH_IDLE);
    report->zooms = image[camera_at + CAMERA_ZOOMS];
    report->objects = image[camera_at + CAMERA_OBJECTS];
    report->global_zoom = image_word(image, camera_at + CAMERA_GLOBAL_ZOOM);
    report->look = image_word(image, look_at + LOOK_OFFSET);
    report->renderer = image_word(image, viewport_at + VIEWPORT_RENDERER);
    report->left = image_word(image, viewport_at + VIEWPORT_LEFT);
    report->top = image_word(image, viewport_at + VIEWPORT_TOP);
    report->right = image_word(image, viewport_at + VIEWPORT_RIGHT);
    report->bottom = image_word(image, viewport_at + VIEWPORT_BOTTOM);
    report->center_x = image_word(image, viewport_at + VIEWPORT_CENTER_X);
    report->center_y = image_word(image, viewport_at + VIEWPORT_CENTER_Y);

    uint64_t dispatch_address = image_address + dispatch_at + DISPATCH_HOOK;
    uint64_t view_address = image_address + view_at;
    if (uc_hook_add(cpu, &report->dispatch_hook, UC_HOOK_CODE, on_dispatch, report,
                    dispatch_address, dispatch_address) != UC_ERR_OK) {
        free(report);
        return NULL;
    }
    if (uc_hook_add(cpu, &report->view_hook, UC_HOOK_CODE, on_view, report,
                    view_address, view_address) != UC_ERR_OK) {
        uc_hook_del(cpu, report->dispatch_hook);
        free(report);
        return NULL;
    }
    return report;
}

void report_destroy(Report *report)
{
    if (!report)
        return;
    uc_hook_del(report->cpu, report->dispatch_hook);
    uc_hook_del(report->cpu, report->view_hook);
    free(report);
}

void report_set_time(Report *report, uint64_t guest_ns)
{
    if (report)
        report->now = guest_ns;
}
