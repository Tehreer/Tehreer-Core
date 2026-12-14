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

#include <stdlib.h>

#include "Canvas.h"

static uint32_t PremultiplyColor(TRColor color)
{
    uint32_t alpha = (color >> 24) & 0xFF;
    uint32_t red = ((color >> 16) & 0xFF) * alpha / 255;
    uint32_t green = ((color >> 8) & 0xFF) * alpha / 255;
    uint32_t blue = (color & 0xFF) * alpha / 255;

    return (alpha << 24) | (red << 16) | (green << 8) | blue;
}

/* Blends a premultiplied source pixel over a premultiplied destination one. */
static uint32_t BlendPixel(uint32_t source, uint32_t destination)
{
    uint32_t inverse = 255 - (source >> 24);
    uint32_t alpha = (source >> 24) + ((destination >> 24) * inverse + 127) / 255;
    uint32_t red = ((source >> 16) & 0xFF) + (((destination >> 16) & 0xFF) * inverse + 127) / 255;
    uint32_t green = ((source >> 8) & 0xFF) + (((destination >> 8) & 0xFF) * inverse + 127) / 255;
    uint32_t blue = (source & 0xFF) + ((destination & 0xFF) * inverse + 127) / 255;

    return (alpha << 24) | (red << 16) | (green << 8) | blue;
}

static uint32_t ScalePixel(uint32_t pixel, uint32_t coverage)
{
    uint32_t alpha = ((pixel >> 24) * coverage + 127) / 255;
    uint32_t red = (((pixel >> 16) & 0xFF) * coverage + 127) / 255;
    uint32_t green = (((pixel >> 8) & 0xFF) * coverage + 127) / 255;
    uint32_t blue = ((pixel & 0xFF) * coverage + 127) / 255;

    return (alpha << 24) | (red << 16) | (green << 8) | blue;
}

CanvasRef CanvasCreate(int width, int height)
{
    CanvasRef canvas = NULL;

    if (width > 0 && height > 0) {
        canvas = malloc(sizeof(Canvas));

        if (canvas) {
            canvas->width = width;
            canvas->height = height;
            canvas->clip.left = 0;
            canvas->clip.top = 0;
            canvas->clip.right = width;
            canvas->clip.bottom = height;
            canvas->pixels = calloc((size_t)width * (size_t)height, sizeof(uint32_t));

            if (!canvas->pixels) {
                free(canvas);
                canvas = NULL;
            }
        }
    }

    return canvas;
}

void CanvasClear(CanvasRef canvas, TRColor color)
{
    uint32_t pixel = PremultiplyColor(color);
    size_t count = (size_t)canvas->width * (size_t)canvas->height;
    size_t index;

    for (index = 0; index < count; index++) {
        canvas->pixels[index] = pixel;
    }
}

CanvasRect CanvasRectIntersect(CanvasRect a, CanvasRect b)
{
    CanvasRect rect;

    rect.left = (a.left > b.left ? a.left : b.left);
    rect.top = (a.top > b.top ? a.top : b.top);
    rect.right = (a.right < b.right ? a.right : b.right);
    rect.bottom = (a.bottom < b.bottom ? a.bottom : b.bottom);

    if (rect.right < rect.left) {
        rect.right = rect.left;
    }
    if (rect.bottom < rect.top) {
        rect.bottom = rect.top;
    }

    return rect;
}

CanvasRect CanvasGetClip(CanvasRef canvas)
{
    return canvas->clip;
}

void CanvasSetClip(CanvasRef canvas, CanvasRect clip)
{
    CanvasRect bounds = { 0, 0, canvas->width, canvas->height };

    canvas->clip = CanvasRectIntersect(clip, bounds);
}

void CanvasFillRect(CanvasRef canvas, CanvasRect rect, TRColor color)
{
    CanvasRect area = CanvasRectIntersect(rect, canvas->clip);
    uint32_t paint = PremultiplyColor(color);
    int row;
    int column;

    for (row = area.top; row < area.bottom; row++) {
        uint32_t *destination = &canvas->pixels[(size_t)row * (size_t)canvas->width];

        for (column = area.left; column < area.right; column++) {
            destination[column] = BlendPixel(paint, destination[column]);
        }
    }
}

void CanvasDrawGlyphImage(CanvasRef canvas, TRGlyphImageRef image, int x, int y, TRColor color)
{
    TRGlyphImageFormat format = TRGlyphImageGetFormat(image);
    const uint8_t *pixels = TRGlyphImageGetPixelsPtr(image);
    int imageWidth = (int)TRGlyphImageGetWidth(image);
    int imageHeight = (int)TRGlyphImageGetHeight(image);
    CanvasRect bounds = { x, y, x + imageWidth, y + imageHeight };
    CanvasRect area = CanvasRectIntersect(bounds, canvas->clip);
    uint32_t paint = PremultiplyColor(color);
    int row;
    int column;

    for (row = area.top; row < area.bottom; row++) {
        uint32_t *destination = &canvas->pixels[(size_t)row * (size_t)canvas->width];
        size_t imageRow = (size_t)(row - y) * (size_t)imageWidth;

        for (column = area.left; column < area.right; column++) {
            size_t imageColumn = imageRow + (size_t)(column - x);
            uint32_t source;

            if (format == TRGlyphImageFormatAlpha) {
                source = ScalePixel(paint, pixels[imageColumn]);
            } else {
                const uint8_t *argb = &pixels[imageColumn * 4];
                source = ((uint32_t)argb[0] << 24) | ((uint32_t)argb[1] << 16)
                       | ((uint32_t)argb[2] << 8) | argb[3];
            }

            destination[column] = BlendPixel(source, destination[column]);
        }
    }
}

void CanvasDestroy(CanvasRef canvas)
{
    if (canvas) {
        free(canvas->pixels);
        free(canvas);
    }
}
