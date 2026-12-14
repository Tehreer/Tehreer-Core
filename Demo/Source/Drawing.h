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

#ifndef _TEHREER_DEMO_DRAWING_H
#define _TEHREER_DEMO_DRAWING_H

#include <Tehreer/Tehreer.h>

#include "Canvas.h"

/**
 * Makes a renderer blend what it draws into a canvas. The renderer receives positions in pixels of
 * the canvas, so the render scale of the renderer has to be the number of pixels in a point.
 */
void DrawingAttachCanvas(TRRendererRef renderer, CanvasRef canvas);

/**
 * Fills a rectangle that is given in points, from the top left of the canvas, onto a canvas that has
 * some pixels in each point.
 */
void DrawingFillPointsRect(CanvasRef canvas, float scale, TRRect rect, TRColor color);

#endif
