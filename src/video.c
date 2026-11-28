/* SPDX-FileCopyrightText: Ingo Ruhnke <grumbel@gmail.com> */

#include "video.h"

bool stunt_video_init(StuntVideo *video, SDL_Renderer *renderer, int display_height)
{
    video->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                       SDL_TEXTUREACCESS_STREAMING,
                                       STUNT_WIDTH, STUNT_HEIGHT);
    if (!video->texture)
        return false;

    return SDL_SetTextureScaleMode(video->texture, SDL_SCALEMODE_NEAREST) &&
           SDL_SetRenderLogicalPresentation(renderer, STUNT_WIDTH, display_height,
                                            SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

bool stunt_video_fullscreen_key(SDL_Window *window, const SDL_KeyboardEvent *key)
{
    if (!(key->mod & SDL_KMOD_ALT) ||
        (key->key != SDLK_RETURN && key->key != SDLK_KP_ENTER))
        return false;

    bool fullscreen = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    if (!key->repeat && !SDL_SetWindowFullscreen(window, !fullscreen))
        SDL_LogWarn(SDL_LOG_CATEGORY_VIDEO, "Fullscreen: %s", SDL_GetError());
    return true;
}

static Uint32 expand_dac(Uint8 component)
{
    return (Uint32)((component << 2) | (component >> 4));
}

bool stunt_video_set_palette(StuntVideo *video, const Uint8 *rgb6)
{
    for (int component = 0; component < STUNT_PALETTE_BYTES; ++component) {
        if (rgb6[component] > 63)
            return SDL_SetError("VGA DAC component %d is outside 0–63", component);
    }

    for (int index = 0; index < 256; ++index) {
        const Uint8 *rgb = rgb6 + index * 3;
        video->colors[index] = 0xff000000u | (expand_dac(rgb[0]) << 16) |
                               (expand_dac(rgb[1]) << 8) | expand_dac(rgb[2]);
    }
    return true;
}

bool stunt_video_draw(StuntVideo *video, SDL_Renderer *renderer,
                      const Uint8 *indices)
{
    void *pixels;
    int pitch;
    if (!SDL_LockTexture(video->texture, NULL, &pixels, &pitch))
        return false;

    for (int y = 0; y < STUNT_HEIGHT; ++y) {
        Uint32 *row = (Uint32 *)((Uint8 *)pixels + y * pitch);
        for (int x = 0; x < STUNT_WIDTH; ++x)
            row[x] = video->colors[indices[y * STUNT_WIDTH + x]];
    }
    SDL_UnlockTexture(video->texture);

    return SDL_RenderClear(renderer) &&
           SDL_RenderTexture(renderer, video->texture, NULL, NULL);
}

void stunt_video_destroy(StuntVideo *video)
{
    if (video->texture)
        SDL_DestroyTexture(video->texture);
}
