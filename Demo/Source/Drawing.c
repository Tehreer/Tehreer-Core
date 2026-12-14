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

#include <math.h>
#include <stddef.h>

#include "Drawing.h"

static void DrawGlyphImage(void *userData, TRGlyphImageRef image, TRPoint origin, TRFloat scaleX,
    TRFloat scaleY, TRColor color, const TRRect *clip)
{
    CanvasRef canvas = userData;
    CanvasRect savedClip = CanvasGetClip(canvas);
    int x = (int)origin.x;
    int y = (int)origin.y;

    (void)scaleX;
    (void)scaleY;

    if (clip) {
        CanvasRect area;

        area.left = (int)clip->origin.x;
        area.top = (int)clip->origin.y;
        area.right = (int)(clip->origin.x + clip->size.width);
        area.bottom = (int)(clip->origin.y + clip->size.height);

        CanvasSetClip(canvas, CanvasRectIntersect(savedClip, area));
    }

    CanvasDrawGlyphImage(canvas, image, x, y, color);
    CanvasSetClip(canvas, savedClip);
}

static void FillRect(void *userData, TRRect rect, TRColor color)
{
    CanvasRef canvas = userData;
    CanvasRect area;

    area.left = (int)rect.origin.x;
    area.top = (int)rect.origin.y;
    area.right = (int)(rect.origin.x + rect.size.width);
    area.bottom = (int)(rect.origin.y + rect.size.height);

    CanvasFillRect(canvas, area, color);
}

void DrawingAttachCanvas(TRRendererRef renderer, CanvasRef canvas)
{
    TRDrawCallbacks callbacks;

    callbacks.drawGlyphImage = DrawGlyphImage;
    callbacks.drawGlyphPath = NULL;
    callbacks.fillRect = FillRect;
    callbacks.drawReplacement = NULL;

    TRRendererSetDrawCallbacks(renderer, &callbacks, canvas);
}

void DrawingFillPointsRect(CanvasRef canvas, float scale, TRRect rect, TRColor color)
{
    CanvasRect area;

    area.left = (int)floorf(rect.origin.x * scale + 0.5f);
    area.top = (int)floorf(rect.origin.y * scale + 0.5f);
    area.right = (int)floorf((rect.origin.x + rect.size.width) * scale + 0.5f);
    area.bottom = (int)floorf((rect.origin.y + rect.size.height) * scale + 0.5f);

    CanvasFillRect(canvas, area, color);
}
