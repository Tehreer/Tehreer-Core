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

#ifndef _TEHREER_DEMO_CANVAS_H
#define _TEHREER_DEMO_CANVAS_H

#include <stdint.h>

#include <Tehreer/Tehreer.h>

/**
 * A software surface of premultiplied ARGB pixels, which the glyph images of Tehreer are blended
 * into. Its pixel layout matches `SDL_PIXELFORMAT_ARGB8888`, so it can be uploaded to a texture
 * as it is.
 */
typedef struct _CanvasRect {
    int left;
    int top;
    int right;
    int bottom;
} CanvasRect;

typedef struct _Canvas {
    int width;
    int height;
    uint32_t *pixels;
    CanvasRect clip;
} Canvas, *CanvasRef;

/**
 * Creates a canvas that is cleared to transparent, or `NULL` on failure.
 */
CanvasRef CanvasCreate(int width, int height);

/**
 * Fills the whole canvas with a color.
 */
void CanvasClear(CanvasRef canvas, TRColor color);

/**
 * Returns the intersection of two rectangles, which is empty if they do not overlap.
 */
CanvasRect CanvasRectIntersect(CanvasRect a, CanvasRect b);

/**
 * Gets and sets the rectangle, in pixels, that drawing is limited to. A new canvas is clipped to its
 * bounds, and a clip that is set is limited to them too.
 */
CanvasRect CanvasGetClip(CanvasRef canvas);
void CanvasSetClip(CanvasRef canvas, CanvasRect clip);

/**
 * Blends a color over a rectangle of pixels.
 */
void CanvasFillRect(CanvasRef canvas, CanvasRect rect, TRColor color);

/**
 * Blends an image of a glyph with its top-left corner at a pixel position. Images that hold only
 * coverage are painted with the color, while those that hold colors are blended as they are.
 */
void CanvasDrawGlyphImage(CanvasRef canvas, TRGlyphImageRef image, int x, int y, TRColor color);

/**
 * Destroys the canvas.
 */
void CanvasDestroy(CanvasRef canvas);

#endif
