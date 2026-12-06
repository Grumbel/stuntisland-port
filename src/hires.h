/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#ifndef STUNT_HIRES_H
#define STUNT_HIRES_H

#include "render.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unicorn/unicorn.h>

enum { HIRES_MAX_SCALE = 8 };

/* Redraws the game's 3D primitives at a multiple of 320x200. See
   "Higher-resolution renderer" in docs/REVERSE_ENGINEERING.md. */
typedef struct Hires Hires;

/* Locates the renderer routines in the relocated image, which is loaded at
   the linear guest address image_address, and installs the hooks. Returns
   NULL when a routine is missing or a hook cannot be installed. */
Hires *hires_create(uc_engine *cpu, const uint8_t *image, size_t size, uint32_t image_address,
                    const Render *render, int scale);
void hires_destroy(Hires *hires);

int hires_scale(const Hires *hires);

/* Call on the flip's final ret, before presenting the frame. */
void hires_flip_done(Hires *hires, uc_engine *cpu);

/* Builds the displayed frame from VGA memory: the front buffer's
   high-resolution image wherever it agrees with VGA memory, scaled VGA
   pixels everywhere else. out holds 320x200 pixels times the scale
   squared. */
uc_err hires_compose(Hires *hires, uc_engine *cpu, const uint8_t *vga, uint8_t *out);

/* Widescreen side passes draw into the current draw buffer and are then
   undone. hires_pass_begin saves the high-resolution state of the draw
   buffer. hires_pass_end copies the scaled columns 0 to width - 1 of rows
   top to bottom that the pass drew into out, whose rows are pitch bytes
   apart and in scaled pixels, and restores the saved state. out may be
   NULL for a pass that did not finish. */
bool hires_pass_begin(Hires *hires);
void hires_pass_end(Hires *hires, int width, int top, int bottom, uint8_t *out, size_t pitch);

/* Discards all high-resolution state, for example after guest memory was
   replaced by a quickload. The next draw rebuilds it from guest memory. */
void hires_reset(Hires *hires);

#endif
