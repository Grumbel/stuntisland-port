/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#ifndef STUNT_VIDEO_H
#define STUNT_VIDEO_H

#include <SDL3/SDL.h>

enum {
    STUNT_WIDTH = 320,
    STUNT_HEIGHT = 200,
    STUNT_DISPLAY_HEIGHT = 240,
    STUNT_FRAME_BYTES = STUNT_WIDTH * STUNT_HEIGHT,
    STUNT_PALETTE_BYTES = 256 * 3
};

typedef struct {
    SDL_Texture *texture;
    int width, height;
    Uint32 colors[256];
} StuntVideo;

/* The frame is scale times 320x200, shown at a 320x display_height logical
   size. */
bool stunt_video_init(StuntVideo *video, SDL_Renderer *renderer, int display_height, int scale);
bool stunt_video_fullscreen_key(SDL_Window *window, const SDL_KeyboardEvent *key);
bool stunt_video_set_palette(StuntVideo *video, const Uint8 *rgb6);
bool stunt_video_draw(StuntVideo *video, SDL_Renderer *renderer,
                      const Uint8 *indices);
void stunt_video_destroy(StuntVideo *video);

#endif
