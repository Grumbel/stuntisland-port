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

/* Discards all high-resolution state, for example after guest memory was
   replaced by a quickload. The next draw rebuilds it from guest memory. */
void hires_reset(Hires *hires);

#endif
