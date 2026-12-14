/*
 * Copyright (C) 2026 Muhammad Tayyab Akram
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <stdio.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "Canvas.h"
#include "LabelScreen.h"

#define WINDOW_WIDTH        414
#define WINDOW_HEIGHT       667
#define COLOR_BACKGROUND    TRColorMake(0xFF, 0xFF, 0xFF, 0xFF)

typedef struct _Window {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
} Window;

/* Draws the screen on a canvas, which is sized by the pixels of the window, and presents it. */
static void Present(Window *window, ScreenRef screen)
{
    int pixelWidth = 0;
    int pixelHeight = 0;
    int width = 0;
    int height = 0;

    SDL_GetWindowSizeInPixels(window->window, &pixelWidth, &pixelHeight);
    SDL_GetWindowSize(window->window, &width, &height);

    if (pixelWidth > 0 && pixelHeight > 0 && width > 0) {
        CanvasRef canvas = CanvasCreate(pixelWidth, pixelHeight);

        if (canvas) {
            float scale = (float)pixelWidth / (float)width;

            if (window->texture && (window->texture->w != pixelWidth || window->texture->h != pixelHeight)) {
                SDL_DestroyTexture(window->texture);
                window->texture = NULL;
            }
            if (!window->texture) {
                window->texture = SDL_CreateTexture(window->renderer, SDL_PIXELFORMAT_ARGB8888,
                                                    SDL_TEXTUREACCESS_STREAMING, pixelWidth,
                                                    pixelHeight);
            }

            CanvasClear(canvas, COLOR_BACKGROUND);
            screen->interface->draw(screen, canvas, scale, (float)width, (float)height);

            if (window->texture) {
                SDL_UpdateTexture(window->texture, NULL, canvas->pixels,
                                  pixelWidth * (int)sizeof(uint32_t));
            }

            CanvasDestroy(canvas);
        }

        SDL_RenderClear(window->renderer);
        if (window->texture) {
            SDL_RenderTexture(window->renderer, window->texture, NULL, NULL);
        }
        SDL_RenderPresent(window->renderer);
    }
}

static void RunEventLoop(Window *window, ScreenRef screen)
{
    bool isRunning = true;

    Present(window, screen);

    while (isRunning) {
        SDL_Event event;

        if (SDL_WaitEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                isRunning = false;
            } else {
                int width = 0;
                int height = 0;

                SDL_GetWindowSize(window->window, &width, &height);

                if (screen->interface->handleEvent(screen, &event, (float)width, (float)height)) {
                    Present(window, screen);
                }
            }
        }
    }
}

int main(int argc, char *argv[])
{
    int status = 1;
    ScreenRef screen = NULL;

    (void)argc;
    (void)argv;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "Could not initialize SDL: %s\n", SDL_GetError());
    } else {
        screen = LabelScreenCreate();

        if (!screen) {
            fprintf(stderr, "Could not create the screen.\n");
        } else {
            Window window = { NULL, NULL, NULL };

            if (!SDL_CreateWindowAndRenderer(screen->interface->title, WINDOW_WIDTH, WINDOW_HEIGHT,
                                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY,
                                             &window.window, &window.renderer)) {
                fprintf(stderr, "Could not create the window: %s\n", SDL_GetError());
            } else {
                SDL_StartTextInput(window.window);
                RunEventLoop(&window, screen);

                if (window.texture) {
                    SDL_DestroyTexture(window.texture);
                }
                SDL_DestroyRenderer(window.renderer);
                SDL_DestroyWindow(window.window);
                status = 0;
            }

            screen->interface->destroy(screen);
        }

        SDL_Quit();
    }

    return status;
}
