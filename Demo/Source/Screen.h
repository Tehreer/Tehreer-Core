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

#ifndef _TEHREER_DEMO_SCREEN_H
#define _TEHREER_DEMO_SCREEN_H

#include <stdbool.h>

#include <SDL3/SDL.h>

#include "Canvas.h"

typedef struct _Screen *ScreenRef;

/**
 * The operations of a screen. A screen owns its content and its state, while the application only
 * gives it a canvas to draw on and the events of the window.
 */
typedef struct _ScreenInterface {
    /** Title of the window while the screen is shown. */
    const char *title;

    /**
     * Draws the screen. The canvas is cleared to white by the application, and has `scale` pixels in
     * each point. The width and height are in points.
     */
    void (*draw)(ScreenRef screen, CanvasRef canvas, float scale, float width, float height);

    /**
     * Handles an event of the window, whose size is given in points. The result is true if the
     * screen has to be drawn again.
     */
    bool (*handleEvent)(ScreenRef screen, const SDL_Event *event, float width, float height);

    /** Destroys the screen. */
    void (*destroy)(ScreenRef screen);
} ScreenInterface;

/**
 * The base of every screen, which has to be the first member of the structure of a screen.
 */
typedef struct _Screen {
    const ScreenInterface *interface;
} Screen;

#endif
