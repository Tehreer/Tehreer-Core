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

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <hb.h>
#include <hb-ot.h>

#include <SheenBidi/SheenBidi.h>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRFontFeatures.h>
#include <Tehreer/TRReplacement.h>
#include <Tehreer/TRShapingEngine.h>
#include <Tehreer/TRShapingResult.h>
#include <Tehreer/TRSheenBidi.h>
#include <Tehreer/TRTypeface.h>

#include <API/TRBase.h>
#include <API/TRFontFeatures.h>
#include <Layout/ShapedParagraph.h>
#include <Layout/TextBuffer.h>
#include <Layout/TextRun.h>
#include <Text/AttributeRegistry.h>

#include "ShapeResolver.h"

/* A run of the text that is shaped as a whole. */
typedef struct _UniformRun {
    TRUInteger start;
    TRUInteger end;
    TRUInt8 level;
    SBScript script;
    ShapingStyle style;
} UniformRun;

/*
 * The indexes of the runs are relative to the start of the paragraph that has them, and so are its
 * code units, which point into the text.
 */
typedef struct _ResolverContext {
    ShapedParagraph *paragraph;
    TRUInteger base;
    const TRUInt8 *codeUnits;
    TRStringEncoding encoding;
    TRShapingEngineRef engine;
    TRUInteger unitSize;
} ResolverContext;

/* Returns the OpenType tag of a script, which is the newest one if the script has more. */
static TRTag GetScriptTag(SBScript script)
{
    hb_script_t hbScript = hb_script_from_iso15924_tag(SBScriptGetUnicodeTag(script));
    unsigned int count = HB_OT_MAX_TAGS_PER_SCRIPT;
    hb_tag_t tags[HB_OT_MAX_TAGS_PER_SCRIPT];

    hb_ot_tags_from_script_and_language(hbScript, HB_LANGUAGE_INVALID, &count, tags, NULL, NULL);

    return (count > 0 ? tags[0] : TRTagMake('D', 'F', 'L', 'T'));
}

static void ApplyAttribute(ShapingStyle *style, const TRAttribute *item)
{
    switch (item->type) {
    case TRAttributeTypeface:
        style->typeface = item->value.typeface;
        break;
    case TRAttributeTypeSize:
        style->typeSize = item->value.typeSize;
        break;
    case TRAttributeScaleX:
        style->scaleX = item->value.scaleX;
        break;
    case TRAttributeScaleY:
        style->scaleY = item->value.scaleY;
        break;
    case TRAttributeBaselineOffset:
        style->baselineOffset = item->value.baselineOffset;
        break;
    case TRAttributeObliqueness:
        style->obliqueness = item->value.obliqueness;
        break;
    case TRAttributeReplacement:
        style->replacement = item->value.replacement;
        break;
    case TRAttributeLanguage:
        style->languageTag = item->value.language;
        break;
    case TRAttributeFontFeatures:
        style->fontFeatures = item->value.fontFeatures;
        break;
    }
}

static TRBoolean AppendRun(ResolverContext *context, TextRunRef textRun)
{
    return ArrayAppend(&context->paragraph->runs, &textRun);
}

/* Sets the features of the style on the engine, which are none if the style has no features. */
static TRBoolean SetupFeatures(TRShapingEngineRef engine, const ShapingStyle *style)
{
    const TROpenTypeFeature *features = NULL;
    TRUInteger count = 0;

    if (style->fontFeatures) {
        features = TRFontFeaturesGetItemsPtr(style->fontFeatures);
        count = TRFontFeaturesGetCount(style->fontFeatures);
    }

    return TRShapingEngineSetOpenTypeFeatures(engine, features, count);
}

static TextRunRef ShapeIntrinsicRun(ResolverContext *context, const UniformRun *run)
{
    TextRunRef textRun = NULL;
    const ShapingStyle *style = &run->style;
    TRTag scriptTag = GetScriptTag(run->script);
    TRTag languageTag = (style->languageTag ? style->languageTag : TRTagMake('d', 'f', 'l', 't'));
    TRWritingDirection direction = TRShapingEngineGetScriptDefaultDirection(scriptTag);
    TRBoolean isRTL = (run->level & 1) == 1;
    TRBoolean isBackward = (isRTL && direction == TRWritingDirectionLeftToRight)
                        || (!isRTL && direction == TRWritingDirectionRightToLeft);
    TRShapingOrder shapingOrder = (isBackward ? TRShapingOrderBackward : TRShapingOrderForward);
    TRShapingResultRef shapingResult = NULL;

    TRShapingEngineSetTypeface(context->engine, style->typeface);
    TRShapingEngineSetTypeSize(context->engine, style->typeSize);
    TRShapingEngineSetScriptTag(context->engine, scriptTag);
    TRShapingEngineSetLanguageTag(context->engine, languageTag);
    TRShapingEngineSetWritingDirection(context->engine, direction);
    TRShapingEngineSetShapingOrder(context->engine, shapingOrder);

    if (SetupFeatures(context->engine, style)) {
        shapingResult = TRShapingEngineCreateShapingResult(context->engine,
            context->codeUnits + (run->start * context->unitSize),
            run->end - run->start, context->encoding);
    }

    if (shapingResult) {
        textRun = TextRunCreateIntrinsic(run->start, run->end, run->level,
            style->typeface, style->typeSize, style->scaleX, style->scaleY,
            style->baselineOffset, style->obliqueness, shapingResult, direction);

        TRShapingResultRelease(shapingResult);
    }

    return textRun;
}

static TRBoolean ShapeRun(ResolverContext *context, const UniformRun *run)
{
    TRBoolean isShaped = TRFalse;
    const ShapingStyle *style = &run->style;

    if (style->typeface) {
        TextRunRef textRun = NULL;

        if (style->replacement) {
            /* The room is provisional here, as the frame that a line is in decides it. */
            textRun = TextRunCreateReplacement(run->start, run->end, run->level,
                style->replacement, style->typeface, style->typeSize, 0.0f);
        } else {
            textRun = ShapeIntrinsicRun(context, run);
        }

        if (textRun) {
            if (AppendRun(context, textRun)) {
                isShaped = TRTrue;
            } else {
                TextRunRelease(textRun);
            }
        }
    }

    return isShaped;
}

/*
 * Gets the style of a uniform run from the attributes of its characters, which have the values of
 * the defaults where nothing is set.
 */
static void ResolveStyle(SBAttributeListRef attributes, ShapingStyle *style)
{
    TRUInteger count = SBAttributeListGetCount(attributes);
    TRUInteger index;

    memset(style, 0, sizeof(ShapingStyle));

    for (index = 0; index < count; index++) {
        const TRAttribute *item = SBAttributeListGetTRAttribute(attributes, index);

        ApplyAttribute(style, item);
    }

    if (style->typeSize < 0.0f) {
        style->typeSize = 0.0f;
    }
}

/*
 * Returns the length of the replacement that starts at the index, which goes on as long as the
 * value and the bidirectional level stay the same, whatever else changes inside of it.
 */
static TRUInteger GetReplacementLength(SBTextRef sbText, TRUInteger index, TRUInteger maxLength)
{
    SBAttributeFilter filter;

    filter.attributeID = AttributeRegistryGetAttributeID(TRAttributeReplacement);
    filter.group = SBAttributeGroupNone;
    filter.scope = SBAttributeScopeAny;

    return SBTextGetRunInfo(sbText, index, maxLength,
        SBTextRunBoundaryLevel | SBTextRunBoundaryAttribute, &filter, NULL, NULL, NULL);
}

/*
 * Walks the uniform runs of the paragraph, which have a single bidirectional level, script and set
 * of values of the attributes that the filter selects, and shapes each of them. A replacement is
 * one run over its whole range, with the style of its first code unit.
 */
static TRBoolean ResolveParagraph(ResolverContext *context, SBTextRef sbText,
    const SBAttributeFilter *filter, SBAttributeListRef attributes, TRUInteger index,
    TRUInteger length)
{
    TRBoolean isResolved = TRTrue;
    TRUInteger paragraphEnd = index + length;
    TRUInteger runIndex = index;

    while (isResolved && runIndex < paragraphEnd) {
        TRUInteger runLength;
        SBLevel level;
        SBScript script;
        UniformRun run;

        runLength = SBTextGetRunInfo(sbText, runIndex, paragraphEnd - runIndex,
            SBTextRunBoundaryAll, filter, &level, &script, attributes);

        ResolveStyle(attributes, &run.style);

        if (run.style.replacement) {
            runLength = GetReplacementLength(sbText, runIndex, paragraphEnd - runIndex);
        }

        run.start = runIndex - context->base;
        run.end = run.start + runLength;
        run.level = level;
        run.script = script;

        isResolved = ShapeRun(context, &run);
        runIndex += runLength;
    }

    return isResolved;
}

/* Returns the code units of the paragraph at the index, which point into the text. */
static const TRUInt8 *GetParagraphCodeUnits(SBTextRef sbText, TRUInteger index)
{
    TRUInteger unitSize = TextBufferGetCodeUnitSize(SBTextGetEncoding(sbText));
    const TRUInt8 *textUnits = SBTextGetCodeUnitsPtr(sbText);

    /* An empty text has no code units, so there is nothing to offset. */
    return (textUnits ? textUnits + (index * unitSize) : NULL);
}

/*
 * Splits the paragraph into runs that have a single bidirectional level, script, typeface, size
 * and the other properties that decide the shape, and shapes them; a replacement is split by the
 * level only. The paragraph stays unshaped if a run has no typeface, or on failure.
 */
static void ShapeParagraph(ShapedParagraph *paragraph, SBTextRef sbText, TRUInteger index,
    TRUInteger length)
{
    SBAttributeListRef attributes = SBAttributeListCreate();
    TRShapingEngineRef engine = TRShapingEngineCreate();

    if (attributes && engine) {
        ResolverContext context;
        SBAttributeFilter filter;

        context.paragraph = paragraph;
        context.base = index;
        context.codeUnits = GetParagraphCodeUnits(sbText, index);
        context.encoding = SBTextGetEncoding(sbText);
        context.engine = engine;
        context.unitSize = TextBufferGetCodeUnitSize(context.encoding);

        /* Only the attributes of shaping decide the runs, not the paragraph ones nor the paint
         * ones. */
        filter.attributeID = SBAttributeIDNone;
        filter.group = AttributeGroupShaping;
        filter.scope = SBAttributeScopeCharacter;

        paragraph->isShaped = ResolveParagraph(&context, sbText, &filter, attributes, index,
            length);
    }

    if (engine) {
        TRShapingEngineRelease(engine);
    }
    if (attributes) {
        SBAttributeListRelease(attributes);
    }
}

TR_INTERNAL const void *ShapeResolverProvideParagraph(SBTextRef sbText, SBUInteger index,
    SBUInteger length, void *context)
{
    const TRUInt8 *codeUnits = GetParagraphCodeUnits(sbText, index);
    TRStringEncoding encoding = SBTextGetEncoding(sbText);
    ShapedParagraph *paragraph = ShapedParagraphCreate(codeUnits, length, encoding);

    /* The text has all that shaping needs. */
    (void)context;

    if (paragraph) {
        ShapeParagraph(paragraph, sbText, index, length);
        paragraph->isUnclaimed = TRTrue;
    }

    return paragraph;
}
