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
#include <string.h>

#include <Tehreer/Tehreer.h>

#include "Assets.h"
#include "Label.h"
#include "LabelScreen.h"

#define MARGIN              8.0f
#define SCROLL_STEP         40.0f
#define MAX_LINKS           16

#define LINK_ADOBE          "https://en.wikipedia.org/wiki/Adobe_Inc."
#define LINK_GLYPH          "https://en.wikipedia.org/wiki/Glyph"
#define LINK_MICROSOFT      "https://en.wikipedia.org/wiki/Microsoft"
#define LINK_UNICODE        "https://en.wikipedia.org/wiki/Unicode"

#define COLOR_NONE          0
#define COLOR_BLUE          TRColorMake(0xFF, 0x1E, 0x43, 0xA9)
#define COLOR_TEXT          TRColorMake(0xFF, 77, 153, 38)
#define COLOR_STROKE        TRColorMake(0xFF, 255, 128, 0)
#define COLOR_ACTIVE_LINK   TRColorMake(0xFF, 0xCC, 0xCC, 0xEE)

typedef struct _Span {
    TRColor color;
    const char *link;
    const char *string;
} Span;

static const Span ArticleSpans[] = {
    { COLOR_TEXT, NULL, "اوپن ٹائپ دراصل کمپیوٹر فونٹس کے لیے ایک قابل میزان فارمیٹ کو کہا جاتا ہے جسے ابتداء میں " },
    { COLOR_BLUE, LINK_MICROSOFT, "مائکروسافٹ" },
    { COLOR_TEXT, NULL, " نے تیار کیا تھا اور پھر بعد میں " },
    { COLOR_BLUE, LINK_ADOBE, "ایڈوبی سسٹم" },
    { COLOR_TEXT, NULL, " بھی اس میں شامل ہو گیا۔ گو انکا اعلان 1996ء میں کیا گیا تھا پر انکی قابل ذکر تعداد میں ترسیل 2000ء تا 2001ء تک دیکھنے میں آئی۔ " },
    { COLOR_BLUE, LINK_ADOBE, "ایڈوبی سسٹم" },
    { COLOR_TEXT, NULL, " نے اپنے فونٹس کے تمام تر کتب خانے کو اوپن ٹائپ میں تبدیل کرنے کا کام 2002ء تک مکمل کر لیا تھا۔ سن 2005ء کے آغاز تک 10،000 فونٹس اوپن ٹائپ میں دستیاب کرائے جاچکے تھے جن میں سے " },
    { COLOR_BLUE, LINK_ADOBE, "ایڈوبی سسٹم" },
    { COLOR_TEXT, NULL, " کے کتب خانے کا ایک تہائی حصہ بنتا تھا۔\nیہ فونٹس ونڈوز ، لینکس اور میک آپریٹنگ سسٹمز پر کام کرتے ہیں۔ ان میں 65 ہزار سے زیادہ " },
    { COLOR_BLUE, LINK_GLYPH, "منقوشات (glyphs)" },
    { COLOR_TEXT, NULL, " اور " },
    { COLOR_BLUE, LINK_UNICODE, "یونیکوڈ" },
    { COLOR_TEXT, NULL, "کی سہولت موجود ہے۔ ان میں لاطینیہ زبانوں کے ساتھ ساتھ غیرلاطینی ترسیمات و حروف رکھنے والی زبانوں کی تخطیط بھی کی جاسکتی ہے۔" }
};

/* A part of the article that opens a page when it is tapped. */
typedef struct _Link {
    LabelRange range;
    const char *url;
} Link;

/* The areas of the screen in points, as the storyboard of Tehreer-Cocoa arranges them. */
typedef struct _Layout {
    float width;
    float height;
    float labelWidth;
    float titleY;
    float scrollTop;
    float scrollBottom;
    float articleHeight;
    float referenceY;
} Layout;

typedef struct _LabelScreen {
    Screen base;
    TRTypefaceRef articleTypeface;
    TRTypefaceRef captionTypeface;
    LabelRef titleLabel;
    LabelRef articleLabel;
    LabelRef referenceLabel;
    Link links[MAX_LINKS];
    int linkCount;
    int activeLink;         /* Index of the link that is pressed, or -1. */
    bool isPressed;         /* Whether the left button is down. */
    bool isDragging;        /* Whether the pressed button is scrolling the article. */
    float dragY;
} LabelScreen;

/* ---------- Content ---------- */

static TRTypesetterRef CreateArticleText(LabelScreen *screen)
{
    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF8, NULL, 0);
    size_t count = sizeof(ArticleSpans) / sizeof(ArticleSpans[0]);
    TRUInteger start = 0;
    size_t index;

    /* The spans and their colors are added in one batch, so the text is shaped once. */
    TRTypesetterBeginEditing(text);

    for (index = 0; index < count; index++) {
        const Span *span = &ArticleSpans[index];
        TRUInteger length = (TRUInteger)strlen(span->string);

        TRTypesetterAppendCodeUnits(text, span->string, length);

        if (span->color != COLOR_NONE) {
            TRAttribute color;

            color.type = TRAttributeForegroundColor;
            color.value.foregroundColor = span->color;
            TRTypesetterSetAttribute(text, start, length, &color);
        }
        if (span->link && screen->linkCount < MAX_LINKS) {
            Link *link = &screen->links[screen->linkCount++];

            link->range.index = start;
            link->range.length = length;
            link->url = span->link;
        }

        start += length;
    }

    TRTypesetterEndEditing(text);

    return text;
}

static LabelRef CreateCaptionLabel(TRTypefaceRef typeface, const char *string, float textSize)
{
    LabelRef label = LabelCreate();
    TRTypesetterRef text = TRTypesetterCreate(string, (TRUInteger)strlen(string),
                                              TRStringEncodingUTF8, NULL, 0);

    LabelSetTypeface(label, typeface);
    LabelSetTextSize(label, textSize);
    LabelSetTextColor(label, COLOR_BLUE);
    LabelSetText(label, text);

    TRTypesetterRelease(text);

    return label;
}

static LabelRef CreateArticleLabel(LabelScreen *screen)
{
    LabelRef label = LabelCreate();
    TRTypesetterRef text = CreateArticleText(screen);

    LabelSetTypeface(label, screen->articleTypeface);
    LabelSetTextColor(label, COLOR_TEXT);
    LabelSetTextSize(label, 30.0f);
    LabelSetText(label, text);
    LabelSetInsets(label, 4.0f, 0.0f, 4.0f, 0.0f);
    LabelSetRenderingStyle(label, LabelRenderingStyleFillStroke);
    LabelSetStrokeColor(label, COLOR_STROKE);
    LabelSetStrokeWidth(label, 0.5f);

    TRTypesetterRelease(text);

    return label;
}

/* ---------- Layout and scrolling ---------- */

static Layout ResolveLayout(LabelScreen *screen, float width, float height)
{
    Layout layout;
    float titleHeight;
    float referenceHeight;

    layout.width = width;
    layout.height = height;
    layout.labelWidth = width - MARGIN * 2.0f;
    layout.titleY = MARGIN;

    LabelSetViewport(screen->titleLabel, layout.labelWidth, 0.0f);
    LabelSetViewport(screen->referenceLabel, layout.labelWidth, 0.0f);
    titleHeight = LabelGetContentHeight(screen->titleLabel);
    referenceHeight = LabelGetContentHeight(screen->referenceLabel);

    layout.scrollTop = layout.titleY + titleHeight + 4.0f;
    layout.referenceY = height - MARGIN - referenceHeight;
    layout.scrollBottom = layout.referenceY - MARGIN;

    /* The article scrolls in the area between the title and the reference. */
    LabelSetViewport(screen->articleLabel, layout.labelWidth,
                     layout.scrollBottom - layout.scrollTop);

    return layout;
}

/* Moves the article to an offset, and returns whether it is moved. */
static bool ScrollTo(LabelScreen *screen, float scroll)
{
    return LabelSetScrollOffset(screen->articleLabel, scroll);
}

static CanvasRect PointsToPixels(float left, float top, float right, float bottom, float scale)
{
    CanvasRect rect;

    rect.left = (int)(left * scale + 0.5f);
    rect.top = (int)(top * scale + 0.5f);
    rect.right = (int)(right * scale + 0.5f);
    rect.bottom = (int)(bottom * scale + 0.5f);

    return rect;
}

/* ---------- Links ---------- */

typedef struct _HitContext {
    float x;
    float y;
    bool isHit;
} HitContext;

static void TestRect(void *userData, TRRect rect, TRBoolean *stop)
{
    HitContext *context = userData;

    if (context->x >= rect.origin.x && context->x < rect.origin.x + rect.size.width
        && context->y >= rect.origin.y && context->y < rect.origin.y + rect.size.height) {
        context->isHit = true;
        *stop = TRTrue;
    }
}

/* Finds the link that a position of the window, in points, is on, or -1. */
static int FindLinkAt(LabelScreen *screen, const Layout *layout, float x, float y)
{
    int linkIndex = -1;
    int index;

    if (y >= layout->scrollTop && y < layout->scrollBottom) {
        HitContext context;

        context.x = x - MARGIN;
        context.y = y - layout->scrollTop;

        for (index = 0; index < screen->linkCount && linkIndex < 0; index++) {
            context.isHit = false;
            LabelEnumerateSelection(screen->articleLabel, screen->links[index].range, TestRect,
                                    &context);

            if (context.isHit) {
                linkIndex = index;
            }
        }
    }

    return linkIndex;
}

/* Presses a link, or releases the pressed one with -1, and returns whether the highlight changed. */
static bool SetActiveLink(LabelScreen *screen, int linkIndex)
{
    bool isChanged = (linkIndex != screen->activeLink);

    if (isChanged) {
        LabelRange range = { 0, 0 };

        screen->activeLink = linkIndex;
        if (linkIndex >= 0) {
            range = screen->links[linkIndex].range;
        }

        LabelSetHighlight(screen->articleLabel, range, COLOR_ACTIVE_LINK);
    }

    return isChanged;
}

/* ---------- Events ---------- */

static bool HandleMouseDown(LabelScreen *screen, const Layout *layout, const SDL_MouseButtonEvent *event)
{
    bool needsRedraw = false;

    if (event->button == SDL_BUTTON_LEFT) {
        int linkIndex = FindLinkAt(screen, layout, event->x, event->y);

        screen->isPressed = true;
        screen->isDragging = false;
        screen->dragY = event->y;

        needsRedraw = SetActiveLink(screen, linkIndex);
    }

    return needsRedraw;
}

static bool HandleMouseMotion(LabelScreen *screen, const Layout *layout, const SDL_MouseMotionEvent *event)
{
    bool needsRedraw = false;

    if (screen->isPressed) {
        if (screen->activeLink >= 0 && FindLinkAt(screen, layout, event->x, event->y) != screen->activeLink) {
            /* The pointer left the link, so the press becomes a drag. */
            screen->isDragging = true;
            needsRedraw = SetActiveLink(screen, -1);
        }
        if (screen->isDragging || screen->activeLink < 0) {
            screen->isDragging = true;
            needsRedraw = ScrollTo(screen, LabelGetScrollOffset(screen->articleLabel)
                                   - (event->y - screen->dragY)) || needsRedraw;
        }

        screen->dragY = event->y;
    }

    return needsRedraw;
}

static bool HandleMouseUp(LabelScreen *screen, const SDL_MouseButtonEvent *event)
{
    bool needsRedraw = false;

    if (event->button == SDL_BUTTON_LEFT && screen->isPressed) {
        const char *url = (screen->activeLink >= 0 ? screen->links[screen->activeLink].url : NULL);

        screen->isPressed = false;
        screen->isDragging = false;
        needsRedraw = SetActiveLink(screen, -1);

        if (url) {
            SDL_OpenURL(url);
        }
    }

    return needsRedraw;
}

static bool HandleKeyDown(LabelScreen *screen, const Layout *layout, const SDL_KeyboardEvent *event)
{
    float page = layout->scrollBottom - layout->scrollTop - SCROLL_STEP;
    float scroll = LabelGetScrollOffset(screen->articleLabel);
    bool needsRedraw = false;

    switch (event->key) {
    case SDLK_UP:
        needsRedraw = ScrollTo(screen, scroll - SCROLL_STEP);
        break;

    case SDLK_DOWN:
        needsRedraw = ScrollTo(screen, scroll + SCROLL_STEP);
        break;

    case SDLK_PAGEUP:
        needsRedraw = ScrollTo(screen, scroll - page);
        break;

    case SDLK_PAGEDOWN:
    case SDLK_SPACE:
        needsRedraw = ScrollTo(screen, scroll + page);
        break;

    case SDLK_HOME:
        needsRedraw = ScrollTo(screen, 0.0f);
        break;

    case SDLK_END:
        needsRedraw = ScrollTo(screen, LabelGetMaxScrollOffset(screen->articleLabel));
        break;

    default:
        break;
    }

    return needsRedraw;
}

static bool HandleEvent(ScreenRef base, const SDL_Event *event, float width, float height)
{
    LabelScreen *screen = (LabelScreen *)base;
    Layout layout = ResolveLayout(screen, width, height);
    bool needsRedraw = false;

    switch (event->type) {
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        needsRedraw = true;
        break;

    case SDL_EVENT_MOUSE_WHEEL:
        needsRedraw = ScrollTo(screen, LabelGetScrollOffset(screen->articleLabel)
                               - event->wheel.y * SCROLL_STEP);
        needsRedraw = SetActiveLink(screen, -1) || needsRedraw;
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        needsRedraw = HandleMouseDown(screen, &layout, &event->button);
        break;

    case SDL_EVENT_MOUSE_MOTION:
        needsRedraw = HandleMouseMotion(screen, &layout, &event->motion);
        break;

    case SDL_EVENT_MOUSE_BUTTON_UP:
        needsRedraw = HandleMouseUp(screen, &event->button);
        break;

    case SDL_EVENT_KEY_DOWN:
        needsRedraw = HandleKeyDown(screen, &layout, &event->key);
        break;

    default:
        break;
    }

    return needsRedraw;
}

/* ---------- Drawing ---------- */

static void Draw(ScreenRef base, CanvasRef canvas, float scale, float width, float height)
{
    LabelScreen *screen = (LabelScreen *)base;
    Layout layout = ResolveLayout(screen, width, height);
    CanvasRect fullClip = CanvasGetClip(canvas);
    CanvasRect scrollClip = PointsToPixels(0.0f, layout.scrollTop, layout.width, layout.scrollBottom,
                                           scale);

    LabelDraw(screen->titleLabel, canvas, scale, MARGIN, layout.titleY);
    LabelDraw(screen->referenceLabel, canvas, scale, MARGIN, layout.referenceY);

    CanvasSetClip(canvas, scrollClip);
    LabelDraw(screen->articleLabel, canvas, scale, MARGIN, layout.scrollTop);
    CanvasSetClip(canvas, fullClip);
}

static void Destroy(ScreenRef base)
{
    LabelScreen *screen = (LabelScreen *)base;

    LabelDestroy(screen->titleLabel);
    LabelDestroy(screen->articleLabel);
    LabelDestroy(screen->referenceLabel);
    TRTypefaceRelease(screen->articleTypeface);
    TRTypefaceRelease(screen->captionTypeface);

    free(screen);
}

static const ScreenInterface LabelScreenInterface = {
    "Tehreer Demo",
    Draw,
    HandleEvent,
    Destroy
};

ScreenRef LabelScreenCreate(void)
{
    LabelScreen *screen = NULL;
    TRTypefaceRef articleTypeface = AssetsLoadTypeface("JameelNooriNastaleeq.ttf");
    TRTypefaceRef robotoTypeface = AssetsLoadTypeface("RobotoItalic.ttf");

    if (articleTypeface && robotoTypeface) {
        screen = calloc(1, sizeof(LabelScreen));
    }

    if (screen) {
        screen->base.interface = &LabelScreenInterface;
        screen->activeLink = -1;
        screen->articleTypeface = TRTypefaceRetain(articleTypeface);
        screen->captionTypeface = TRTypefaceRetain(robotoTypeface);

        screen->titleLabel = CreateCaptionLabel(screen->captionTypeface, "OpenType", 28.0f);
        screen->referenceLabel = CreateCaptionLabel(screen->captionTypeface,
                                                    "https://ur.wikipedia.org/wiki/OpenType", 16.0f);
        screen->articleLabel = CreateArticleLabel(screen);
    }

    if (articleTypeface) {
        TRTypefaceRelease(articleTypeface);
    }
    if (robotoTypeface) {
        TRTypefaceRelease(robotoTypeface);
    }

    return (ScreenRef)screen;
}
