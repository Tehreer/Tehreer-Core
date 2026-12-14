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

#ifndef _TEHREER_DEMO_LABEL_H
#define _TEHREER_DEMO_LABEL_H

#include <stdbool.h>

#include <Tehreer/Tehreer.h>

#include "Canvas.h"

/**
 * How the glyphs of a label are painted.
 */
typedef enum _LabelRenderingStyle {
    LabelRenderingStyleFill,        /* Only the insides of the glyphs are painted. */
    LabelRenderingStyleStroke,      /* Only the outlines of the glyphs are painted. */
    LabelRenderingStyleFillStroke   /* The insides are painted first, and then the outlines. */
} LabelRenderingStyle;

/**
 * A label shows a paragraph of text that wraps at a width, in the way that `TLabel` of
 * Tehreer-Cocoa does. Distances are in points, and a canvas is drawn with some pixels in each point.
 */
typedef struct _Label *LabelRef;

/* A range of code units of the text of a label. */
typedef struct _LabelRange {
    TRUInteger index;
    TRUInteger length;
} LabelRange;

/**
 * Creates a label with no text, a type size of 16 points, black text, and a fill style.
 */
LabelRef LabelCreate(void);

/**
 * Sets the typeface of the text, which the label retains. All of the text is shaped with it.
 */
void LabelSetTypeface(LabelRef label, TRTypefaceRef typeface);

/**
 * Sets the size of the em square, in points.
 */
void LabelSetTextSize(LabelRef label, TRFloat textSize);

/**
 * Sets the color of the text that does not have a foreground color of its own.
 */
void LabelSetTextColor(LabelRef label, TRColor textColor);

/**
 * Sets the text to show, which the label retains. The text is a typesetter that has the code units
 * and the attributes to show, without a typeface or a size, which the label gives to the copy that
 * it shapes. Its foreground color attributes override the text color of the label.
 */
void LabelSetText(LabelRef label, TRTypesetterRef text);

/**
 * Sets how the glyphs are painted.
 */
void LabelSetRenderingStyle(LabelRef label, LabelRenderingStyle renderingStyle);

/**
 * Sets the color and the width of the outlines of the glyphs, which only the stroke styles use.
 */
void LabelSetStrokeColor(LabelRef label, TRColor strokeColor);
void LabelSetStrokeWidth(LabelRef label, TRFloat strokeWidth);

/**
 * Sets the alignment of the lines. The leading alignment follows the direction of the paragraph, so
 * it is on the right for right-to-left text.
 */
void LabelSetTextAlignment(LabelRef label, TRTextAlignment textAlignment);

/**
 * Sets a range of the text to paint a color behind, as a selection is, or an empty range to remove
 * it. The range is in code units.
 */
void LabelSetHighlight(LabelRef label, LabelRange range, TRColor color);

/**
 * Sets the size of the area that the label shows, in points. The text wraps at the width, and the
 * height decides how far the text can be scrolled.
 */
void LabelSetViewport(LabelRef label, TRFloat width, TRFloat height);

/**
 * Sets the distance of the text from the edges of the viewport, in points.
 */
void LabelSetInsets(LabelRef label, TRFloat top, TRFloat left, TRFloat bottom, TRFloat right);

/**
 * Returns the height of the text with its insets, or zero if there is nothing to show.
 */
TRFloat LabelGetContentHeight(LabelRef label);

/**
 * Gets and sets how far the text is scrolled upward, in points. A new offset is kept within the
 * text, and the result tells whether the label scrolled.
 */
TRFloat LabelGetScrollOffset(LabelRef label);
TRFloat LabelGetMaxScrollOffset(LabelRef label);
bool LabelSetScrollOffset(LabelRef label, TRFloat offset);

/**
 * Passes the rectangles that cover a range of code units to the function, in points from the top
 * left of the viewport. It is used to find where a part of the text, such as a link, is.
 */
void LabelEnumerateSelection(LabelRef label, LabelRange range, TRSelectionFunc func,
    void *userData);

/**
 * Draws the viewport with its top left at a position of the canvas. The text is not clipped to the
 * viewport, so the caller sets the clip of the canvas.
 *
 * @param label
 *      The label.
 * @param canvas
 *      The canvas to draw into.
 * @param scale
 *      The number of pixels in a point of the canvas.
 * @param x
 *      Distance of the viewport from the left of the canvas, in points.
 * @param y
 *      Distance of the viewport from the top of the canvas, in points.
 */
void LabelDraw(LabelRef label, CanvasRef canvas, TRFloat scale, TRFloat x, TRFloat y);

/**
 * Destroys the label.
 */
void LabelDestroy(LabelRef label);

#endif
