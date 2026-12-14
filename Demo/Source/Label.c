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

#include "Drawing.h"
#include "Label.h"

typedef struct _Label {
    /* What the text looks like. */
    TRTypefaceRef typeface;
    TRFloat textSize;
    TRColor textColor;
    TRTypesetterRef text;
    LabelRenderingStyle renderingStyle;
    TRColor strokeColor;
    TRFloat strokeWidth;
    LabelRange highlightRange;
    TRColor highlightColor;
    TRRendererRef renderer;
    /* How the text is laid out in the viewport. */
    TRTypesetterRef typesetter;     /* The text with the typeface and the size, which is shaped. */
    TRFrameResolverRef resolver;
    TRComposedFrameRef frame;
    TRFloat frameHeight;            /* The height that the resolver has by default. */
    TRFloat viewportWidth;
    TRFloat viewportHeight;
    TRFloat insetTop;
    TRFloat insetLeft;
    TRFloat insetBottom;
    TRFloat insetRight;
    TRFloat scrollOffset;
    bool isLayoutCurrent;
} Label;

/* A function that is passed the rectangles of a range, moved by an origin. */
typedef struct _OffsetContext {
    TRSelectionFunc func;
    void *userData;
    TRPoint origin;
} OffsetContext;

/* ---------- Text ---------- */

/*
 * Makes a typesetter that has the code units and the attributes of the source, and the default
 * attributes given, since a typesetter takes them when it is created. The code units are read in
 * place, and the attributes are set in the same batch, so the text is shaped once.
 */
static TRTypesetterRef CreateTypesetter(TRTypesetterRef source, const TRAttribute *defaults,
    TRUInteger defaultCount)
{
    TRUInteger length = TRTypesetterGetLength(source);
    TRMutableTypesetterRef typesetter = TRTypesetterCreateMutable(TRTypesetterGetEncoding(source),
                                                                  defaults, defaultCount);

    if (typesetter && length > 0) {
        TRUInteger index = 0;

        TRTypesetterBeginEditing(typesetter);
        TRTypesetterAppendCodeUnits(typesetter, TRTypesetterGetCodeUnitsPtr(source), length);

        while (index < length) {
            TRUInteger runLength = 0;
            TRAttributeListRef list = TRTypesetterCopyAttributes(source, index, &runLength);
            TRUInteger count = (list ? TRAttributeListGetCount(list) : 0);
            TRUInteger item;

            for (item = 0; item < count; item++) {
                TRTypesetterSetAttribute(typesetter, index, runLength,
                                         TRAttributeListGetItem(list, item));
            }

            if (list) {
                TRAttributeListRelease(list);
            }

            index += (runLength > 0 ? runLength : length);
        }

        TRTypesetterEndEditing(typesetter);
    }

    return typesetter;
}

/* Drops the frame, so that the text is laid out again when it is needed. */
static void ReleaseLayout(LabelRef label)
{
    if (label->frame) {
        TRComposedFrameRelease(label->frame);
        label->frame = NULL;
    }

    label->isLayoutCurrent = false;
}

/* Drops the shaped text, so that it is made again from a new text, typeface or size. */
static void ReleaseTypesetter(LabelRef label)
{
    if (label->resolver) {
        TRFrameResolverSetTypesetter(label->resolver, NULL);
    }
    if (label->typesetter) {
        TRTypesetterRelease(label->typesetter);
        label->typesetter = NULL;
    }

    ReleaseLayout(label);
}

static void EnsureTypesetter(LabelRef label)
{
    if (!label->typesetter && label->text && label->typeface) {
        TRAttribute attributes[2];

        attributes[0].type = TRAttributeTypeface;
        attributes[0].value.typeface = label->typeface;
        attributes[1].type = TRAttributeTypeSize;
        attributes[1].value.typeSize = label->textSize;

        label->typesetter = CreateTypesetter(label->text, attributes, 2);
        TRFrameResolverSetTypesetter(label->resolver, label->typesetter);
    }
}

/* ---------- Layout ---------- */

/* Returns the height of the frame with the top and bottom insets, or zero if there is no frame. */
static TRFloat GetContentHeight(LabelRef label)
{
    TRFloat height = 0.0f;

    if (label->frame) {
        height = label->insetTop + TRComposedFrameGetHeight(label->frame) + label->insetBottom;
    }

    return height;
}

static TRFloat GetMaxScrollOffset(LabelRef label)
{
    TRFloat contentHeight = GetContentHeight(label);

    return (contentHeight > label->viewportHeight ? contentHeight - label->viewportHeight : 0.0f);
}

/* Keeps an offset between zero and the maximum, and returns whether the offset changed. */
static bool ClampScrollOffset(LabelRef label, TRFloat offset)
{
    TRFloat maxOffset = GetMaxScrollOffset(label);
    TRFloat clamped = offset;
    bool isChanged;

    if (!(clamped > 0.0f)) {
        clamped = 0.0f;
    } else if (clamped > maxOffset) {
        clamped = maxOffset;
    }

    isChanged = (clamped != label->scrollOffset);
    label->scrollOffset = clamped;

    return isChanged;
}

/*
 * Makes the text and lays it out again if a setting dropped it, or the viewport became wider or
 * narrower, in a frame as wide as the viewport less its insets and as tall as its lines.
 */
static void EnsureLayout(LabelRef label)
{
    EnsureTypesetter(label);

    if (!label->isLayoutCurrent) {
        TRUInteger length = (label->typesetter ? TRTypesetterGetLength(label->typesetter) : 0);

        if (length > 0) {
            TRFloat width = label->viewportWidth - label->insetLeft - label->insetRight;
            TRSize size;

            size.width = (width > 0.0f ? width : 0.0f);
            size.height = label->frameHeight;

            TRFrameResolverSetFrameSize(label->resolver, size);
            label->frame = TRFrameResolverCreateFrame(label->resolver, 0, length);
        }

        label->isLayoutCurrent = true;
        ClampScrollOffset(label, label->scrollOffset);
    }
}

/* Returns the position of the top left of the frame in the viewport, which moves with the scroll. */
static TRPoint GetFrameOrigin(LabelRef label)
{
    TRPoint origin;

    origin.x = label->insetLeft;
    origin.y = label->insetTop - label->scrollOffset;

    return origin;
}

/* ---------- Selection ---------- */

static void OffsetSelectionRect(void *userData, TRRect rect, TRBoolean *stop)
{
    OffsetContext *context = userData;

    rect.origin.x += context->origin.x;
    rect.origin.y += context->origin.y;

    context->func(context->userData, rect, stop);
}

/* Passes the rectangles of a range in the frame to the function, moved by an origin. */
static void EnumerateRects(LabelRef label, LabelRange range, TRPoint origin,
    TRSelectionFunc func, void *userData)
{
    if (label->frame && range.length > 0) {
        OffsetContext context;

        context.func = func;
        context.userData = userData;
        context.origin = origin;

        TRComposedFrameEnumerateSelection(label->frame, range.index, range.length,
                                          OffsetSelectionRect, &context);
    }
}

/* ---------- Drawing ---------- */

static TRDrawStyle GetDrawStyle(LabelRenderingStyle renderingStyle)
{
    TRDrawStyle drawStyle = TRDrawStyleFill;

    if (renderingStyle == LabelRenderingStyleStroke) {
        drawStyle = TRDrawStyleStroke;
    } else if (renderingStyle == LabelRenderingStyleFillStroke) {
        drawStyle = TRDrawStyleFillStroke;
    }

    return drawStyle;
}

static void PrepareRenderer(LabelRef label, CanvasRef canvas, TRFloat scale)
{
    TRRendererRef renderer = label->renderer;

    TRRendererSetRenderScale(renderer, scale);
    TRRendererSetForegroundColor(renderer, label->textColor);
    TRRendererSetStrokeColor(renderer, label->strokeColor);
    TRRendererSetStrokeRadius(renderer, (label->strokeWidth * scale) / 2.0f);
    TRRendererSetStrokeCap(renderer, TRStrokeCapRound);
    TRRendererSetStrokeJoin(renderer, TRStrokeJoinRound);
    TRRendererSetDrawStyle(renderer, GetDrawStyle(label->renderingStyle));
    DrawingAttachCanvas(renderer, canvas);
}

typedef struct _HighlightContext {
    CanvasRef canvas;
    TRFloat scale;
    TRColor color;
} HighlightContext;

static void FillHighlightRect(void *userData, TRRect rect, TRBoolean *stop)
{
    HighlightContext *context = userData;

    (void)stop;

    DrawingFillPointsRect(context->canvas, context->scale, rect, context->color);
}

/* ---------- Public ---------- */

LabelRef LabelCreate(void)
{
    LabelRef label = calloc(1, sizeof(Label));

    if (label) {
        label->renderer = TRRendererCreate();
        label->resolver = TRFrameResolverCreate();
        label->textSize = 16.0f;
        label->textColor = TRColorMake(0xFF, 0x00, 0x00, 0x00);
        label->renderingStyle = LabelRenderingStyleFill;
        label->strokeColor = TRColorMake(0xFF, 0x00, 0x00, 0x00);
        label->strokeWidth = 1.0f;

        if (label->renderer && label->resolver) {
            label->frameHeight = TRFrameResolverGetFrameSize(label->resolver).height;
            TRFrameResolverSetFitsVertically(label->resolver, TRTrue);
        } else {
            LabelDestroy(label);
            label = NULL;
        }
    }

    return label;
}

void LabelSetTypeface(LabelRef label, TRTypefaceRef typeface)
{
    if (typeface != label->typeface) {
        TRTypefaceRef retained = (typeface ? TRTypefaceRetain(typeface) : NULL);

        if (label->typeface) {
            TRTypefaceRelease(label->typeface);
        }

        label->typeface = retained;
        ReleaseTypesetter(label);
    }
}

void LabelSetTextSize(LabelRef label, TRFloat textSize)
{
    if (textSize != label->textSize) {
        label->textSize = textSize;
        ReleaseTypesetter(label);
    }
}

void LabelSetTextColor(LabelRef label, TRColor textColor)
{
    label->textColor = textColor;
}

void LabelSetText(LabelRef label, TRTypesetterRef text)
{
    if (text != label->text) {
        TRTypesetterRef retained = (text ? TRTypesetterRetain(text) : NULL);

        if (label->text) {
            TRTypesetterRelease(label->text);
        }

        label->text = retained;
        ReleaseTypesetter(label);
    }
}

void LabelSetRenderingStyle(LabelRef label, LabelRenderingStyle renderingStyle)
{
    label->renderingStyle = renderingStyle;
}

void LabelSetStrokeColor(LabelRef label, TRColor strokeColor)
{
    label->strokeColor = strokeColor;
}

void LabelSetStrokeWidth(LabelRef label, TRFloat strokeWidth)
{
    label->strokeWidth = strokeWidth;
}

void LabelSetTextAlignment(LabelRef label, TRTextAlignment textAlignment)
{
    if (textAlignment != TRFrameResolverGetTextAlignment(label->resolver)) {
        TRFrameResolverSetTextAlignment(label->resolver, textAlignment);
        ReleaseLayout(label);
    }
}

void LabelSetHighlight(LabelRef label, LabelRange range, TRColor color)
{
    label->highlightRange = range;
    label->highlightColor = color;
}

void LabelSetViewport(LabelRef label, TRFloat width, TRFloat height)
{
    if (width != label->viewportWidth) {
        ReleaseLayout(label);
    }

    label->viewportWidth = width;
    label->viewportHeight = height;

    if (label->isLayoutCurrent) {
        ClampScrollOffset(label, label->scrollOffset);
    }
}

void LabelSetInsets(LabelRef label, TRFloat top, TRFloat left, TRFloat bottom, TRFloat right)
{
    if (left != label->insetLeft || right != label->insetRight) {
        ReleaseLayout(label);
    }

    label->insetTop = top;
    label->insetLeft = left;
    label->insetBottom = bottom;
    label->insetRight = right;
}

TRFloat LabelGetContentHeight(LabelRef label)
{
    EnsureLayout(label);

    return GetContentHeight(label);
}

TRFloat LabelGetScrollOffset(LabelRef label)
{
    EnsureLayout(label);

    return label->scrollOffset;
}

TRFloat LabelGetMaxScrollOffset(LabelRef label)
{
    EnsureLayout(label);

    return GetMaxScrollOffset(label);
}

bool LabelSetScrollOffset(LabelRef label, TRFloat offset)
{
    EnsureLayout(label);

    return ClampScrollOffset(label, offset);
}

void LabelEnumerateSelection(LabelRef label, LabelRange range, TRSelectionFunc func, void *userData)
{
    EnsureLayout(label);
    EnumerateRects(label, range, GetFrameOrigin(label), func, userData);
}

void LabelDraw(LabelRef label, CanvasRef canvas, TRFloat scale, TRFloat x, TRFloat y)
{
    EnsureLayout(label);

    if (label->frame) {
        TRPoint origin = GetFrameOrigin(label);

        origin.x += x;
        origin.y += y;

        if (label->highlightRange.length > 0) {
            HighlightContext context = { canvas, scale, label->highlightColor };

            EnumerateRects(label, label->highlightRange, origin, FillHighlightRect, &context);
        }

        PrepareRenderer(label, canvas, scale);
        TRComposedFrameDraw(label->frame, label->renderer, origin);
    }
}

void LabelDestroy(LabelRef label)
{
    if (label) {
        ReleaseTypesetter(label);
        if (label->resolver) {
            TRFrameResolverRelease(label->resolver);
        }
        if (label->renderer) {
            TRRendererRelease(label->renderer);
        }
        if (label->typeface) {
            TRTypefaceRelease(label->typeface);
        }
        if (label->text) {
            TRTypesetterRelease(label->text);
        }

        free(label);
    }
}
