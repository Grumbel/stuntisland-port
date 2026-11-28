/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#include "video.h"

#include <stdio.h>
#include <string.h>

static bool load_frame(const char *path, Uint8 *indices, Uint8 *rgb6)
{
    size_t size;
    Uint8 *data = SDL_LoadFile(path, &size);
    if (!data)
        return false;

    if (size != STUNT_FRAME_BYTES + STUNT_PALETTE_BYTES) {
        SDL_free(data);
        return SDL_SetError("Expected %d index bytes followed by %d palette bytes",
                            STUNT_FRAME_BYTES, STUNT_PALETTE_BYTES);
    }

    memcpy(indices, data, STUNT_FRAME_BYTES);
    memcpy(rgb6, data + STUNT_FRAME_BYTES, STUNT_PALETTE_BYTES);
    SDL_free(data);
    return true;
}

static bool save_frame(SDL_Renderer *renderer, const char *path)
{
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
    if (!surface)
        return false;

    bool saved = SDL_SaveBMP(surface, path);
    SDL_DestroySurface(surface);
    return saved;
}

static bool display_frame(StuntVideo *video, SDL_Renderer *renderer, SDL_Window *window,
                          const Uint8 *indices)
{
    if (!stunt_video_draw(video, renderer, indices) || !SDL_RenderPresent(renderer))
        return false;

    SDL_Event event;
    while (SDL_WaitEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT ||
            (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
            return true;

        if (event.type == SDL_EVENT_KEY_DOWN &&
            stunt_video_fullscreen_key(window, &event.key))
            continue;

        if (event.type == SDL_EVENT_WINDOW_EXPOSED ||
            event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
            event.type == SDL_EVENT_RENDER_TARGETS_RESET) {
            if (!stunt_video_draw(video, renderer, indices) ||
                !SDL_RenderPresent(renderer))
                return false;
        }
    }
    return false;
}

int main(int argc, char **argv)
{
    bool help = argc == 2 && strcmp(argv[1], "--help") == 0;
    if (help || (argc != 2 && argc != 3)) {
        fprintf(help ? stdout : stderr, "Usage: %s FRAME [OUTPUT.bmp]\n", argv[0]);
        return help ? 0 : 2;
    }

    Uint8 indices[STUNT_FRAME_BYTES];
    Uint8 palette[STUNT_PALETTE_BYTES];
    if (!load_frame(argv[1], indices, palette) || !SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }

    bool snapshot = argc == 3;
    int scale = snapshot ? 1 : 2;
    int display_height = snapshot ? STUNT_HEIGHT : STUNT_DISPLAY_HEIGHT;
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    StuntVideo video = {0};

    bool ok = SDL_CreateWindowAndRenderer("Stunt Island framebuffer [Alt+Enter fullscreen]",
                                          STUNT_WIDTH * scale, display_height * scale,
                                          snapshot ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE,
                                          &window, &renderer) &&
              stunt_video_init(&video, renderer, display_height) &&
              stunt_video_set_palette(&video, palette);
    if (ok) {
        if (snapshot)
            ok = stunt_video_draw(&video, renderer, indices) && save_frame(renderer, argv[2]);
        else
            ok = display_frame(&video, renderer, window, indices);
    }
    if (!ok)
        fprintf(stderr, "%s\n", SDL_GetError());

    stunt_video_destroy(&video);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}
