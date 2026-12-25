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

#include <SheenBidi/SheenBidi.h>
#include <SheenBidi/SBTextConfig.h>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRAttributeList.h>
#include <Tehreer/TRBase.h>
#include <Tehreer/TRSheenBidi.h>

#include <API/TRAssert.h>
#include <API/TRAttributeList.h>
#include <API/TRBase.h>
#include <API/TRGlyphRun.h>
#include <Core/Array.h>
#include <Layout/ShapeResolver.h>
#include <Layout/TextBuffer.h>
#include <Layout/TextRun.h>
#include <Text/AttributeRegistry.h>
#include <Text/BreakClassifier.h>

#include "TextSource.h"

/* What the runs of a line are collected into while SheenBidi enumerates them. */
typedef struct _VisualRunCollector {
    Array *visualRuns;
    TRBoolean isAdded;
} VisualRunCollector;

/* Selects the attributes of painting, so that a change of the others does not split a span. */
static const SBAttributeFilter PaintFilter = {
    SBAttributeIDNone, AttributeGroupPaint, SBAttributeScopeAny
};

static const SBAttributeFilter ParagraphFilter = {
    SBAttributeIDNone, SBAttributeGroupNone, SBAttributeScopeParagraph
};

/*
 * Creates the config of a text, whose paragraphs are shaped by the provider. The config is the
 * caller's to release.
 */
static SBTextConfigRef CreateConfig(const TRAttribute *defaultAttributes,
    TRUInteger defaultAttributeCount)
{
    SBTextConfigRef config = AttributeRegistryCreateConfig(defaultAttributes,
        defaultAttributeCount);

    if (config) {
        SBParagraphUserInfoProtocol protocol;

        protocol.provide = ShapeResolverProvideParagraph;
        protocol.retain = ShapedParagraphRetainUserInfo;
        protocol.release = ShapedParagraphReleaseUserInfo;

        SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, NULL);
    }

    return config;
}

/*
 * Returns the code units of a paragraph, which point into the text, so a search stays inside of the
 * paragraph as it did when the paragraph was shaped.
 */
static TextBuffer GetParagraphBuffer(TextSourceRef source, const ParagraphInfo *paragraph)
{
    TRStringEncoding encoding = SBTextGetEncoding(source->_sbText);
    TRUInteger unitSize = TextBufferGetCodeUnitSize(encoding);
    const TRUInt8 *textUnits = SBTextGetCodeUnitsPtr(source->_sbText);
    TextBuffer buffer;

    buffer.codeUnits = textUnits + (paragraph->start * unitSize);
    buffer.length = paragraph->end - paragraph->start;
    buffer.encoding = encoding;

    return buffer;
}

static void SetCursorRun(RunCursor *cursor, TRUInteger runIndex)
{
    TextRunRef textRun = ShapedParagraphGetRun(cursor->paragraph.shaped, runIndex);

    cursor->runIndex = runIndex;
    cursor->textRun = textRun;
    cursor->start = cursor->paragraph.start + textRun->codeUnitStart;
    cursor->end = cursor->paragraph.start + textRun->codeUnitEnd;
}

/* Appends a run of a line, stopping the enumeration if it cannot be appended. */
static SBBoolean CollectVisualRun(const SBRun *sbRun, void *info)
{
    VisualRunCollector *collector = info;
    VisualRun visualRun;

    visualRun.start = sbRun->offset;
    visualRun.end = sbRun->offset + sbRun->length;
    visualRun.level = sbRun->level;

    collector->isAdded = ArrayAppend(collector->visualRuns, &visualRun);

    return collector->isAdded;
}

/* Takes over a SheenBidi list and gives all that it has as a list of Core, or NULL. */
static TRAttributeListRef CreateList(SBAttributeListRef sbList)
{
    TRAttributeListRef list = TRAttributeListCreate(sbList, NULL);

    if (sbList) {
        SBAttributeListRelease(sbList);
    }

    return list;
}

/*
 * Creates the list of the registered attributes that a glyph run starting at the index has, or NULL
 * if it has none or on failure. The list of SheenBidi is filled with all attributes of the index.
 */
static TRAttributeListRef CreateRunAttributes(TextSourceRef source, TRUInteger index,
    SBAttributeListRef sbList)
{
    TRAttributeListRef list = NULL;
    TRUInteger count;
    TRUInteger itemIndex;

    SBTextGetEffectiveAttributes(source->_sbText, index, NULL, sbList, NULL, NULL);
    count = SBAttributeListGetCount(sbList);

    /* Most runs have none, and are not to allocate for that. */
    for (itemIndex = 0; itemIndex < count; itemIndex++) {
        const TRAttribute *item = SBAttributeListGetTRAttribute(sbList, itemIndex);

        if (AttributeRegistryIsUniformInRun(item)) {
            list = TRAttributeListCreate(sbList, AttributeRegistryIsUniformInRun);
            break;
        }
    }

    return list;
}

/* Applies an attribute to what the text is painted with, if the attribute is about painting. */
static void ApplyAttributeToPaint(GlyphRunPaint *paint, const TRAttribute *item)
{
    if (item->type == TRAttributeForegroundColor) {
        paint->flags |= TRGlyphRunFlagForegroundColor;
        paint->foregroundColor = item->value.foregroundColor;
    } else if (item->type == TRAttributeBackgroundColor) {
        paint->flags |= TRGlyphRunFlagBackgroundColor;
        paint->backgroundColor = item->value.backgroundColor;
    } else if (item->type == TRAttributeUnderline && item->value.underline) {
        paint->flags |= TRGlyphRunFlagUnderline;
    } else if (item->type == TRAttributeStrikethrough && item->value.strikethrough) {
        paint->flags |= TRGlyphRunFlagStrikethrough;
    } else if (item->type == TRAttributeDecorationColor) {
        paint->flags |= TRGlyphRunFlagDecorationColor;
        paint->decorationColor = item->value.decorationColor;
    } else if (item->type == TRAttributeUserData) {
        paint->userData = item->value.userData;
    }
}

TR_INTERNAL TRBoolean TextSourceInitialize(TextSource *source, const void *string,
    TRUInteger length, TRStringEncoding encoding, const TRAttribute *defaultAttributes,
    TRUInteger defaultAttributeCount, TRBoolean isMutable)
{
    TRBoolean isInitialized = TRFalse;
    SBTextConfigRef config = CreateConfig(defaultAttributes, defaultAttributeCount);

    if (config) {
        if (isMutable) {
            source->_sbText = SBTextCreateMutable(encoding, config);
        } else {
            source->_sbText = (SBMutableTextRef)SBTextCreate(string, length, encoding, config);
        }

        isInitialized = (source->_sbText != NULL);

        SBTextConfigRelease(config);
    }

    return isInitialized;
}

TR_INTERNAL TRBoolean TextSourceInitializeCopy(TextSource *source, TextSourceRef original,
    TRBoolean isMutable)
{
    if (isMutable) {
        source->_sbText = SBTextCreateMutableCopy(original->_sbText);
    } else {
        source->_sbText = (SBMutableTextRef)SBTextCreateCopy(original->_sbText);
    }

    return (source->_sbText != NULL);
}

TR_INTERNAL void TextSourceFinalize(TextSource *source)
{
    SBTextRelease(source->_sbText);
}

TR_INTERNAL TRBoolean TextSourceIsEqual(TextSourceRef first, TextSourceRef second)
{
    return (SBTextIsEqual(first->_sbText, second->_sbText) != SBFalse);
}

TR_INTERNAL SBTextRef TextSourceGetSheenBidiText(TextSourceRef source)
{
    return source->_sbText;
}

TR_INTERNAL TRStringEncoding TextSourceGetEncoding(TextSourceRef source)
{
    return SBTextGetEncoding(source->_sbText);
}

TR_INTERNAL TRUInteger TextSourceGetLength(TextSourceRef source)
{
    return SBTextGetCodeUnitCount(source->_sbText);
}

TR_INTERNAL void TextSourceReadCodeUnits(TextSourceRef source, TRUInteger index, TRUInteger length,
    void *buffer)
{
    if (length > 0) {
        SBTextGetCodeUnits(source->_sbText, index, length, buffer);
    }
}

TR_INTERNAL const void *TextSourceGetCodeUnitsPtr(TextSourceRef source)
{
    return SBTextGetCodeUnitsPtr(source->_sbText);
}

TR_INTERNAL TRAttributeListRef TextSourceCopyAttributes(TextSourceRef source, TRUInteger index,
    TRUInteger *length)
{
    SBAttributeListRef sbList;

    /* The code unit MUST be within the text. */
    TRAssert(index < SBTextGetCodeUnitCount(source->_sbText));

    sbList = SBAttributeListCreate();
    *length = 0;

    if (sbList) {
        SBUInteger rangeOffset;
        SBUInteger rangeLength;

        /* SheenBidi joins the equal ranges, so the run goes on to the end of this one. */
        SBTextGetExplicitAttributes(source->_sbText, index, NULL, sbList, &rangeOffset,
            &rangeLength);
        *length = (rangeOffset + rangeLength) - index;
    }

    return CreateList(sbList);
}

TR_INTERNAL TRAttributeListRef TextSourceCopyParagraphAttributes(TextSourceRef source,
    TRUInteger index)
{
    SBAttributeListRef sbList;

    /* The code unit MUST be within the text. */
    TRAssert(index < SBTextGetCodeUnitCount(source->_sbText));

    sbList = SBAttributeListCreate();

    if (sbList) {
        SBTextGetEffectiveAttributes(source->_sbText, index, &ParagraphFilter, sbList, NULL, NULL);
    }

    return CreateList(sbList);
}

TR_INTERNAL TRAttributeListRef TextSourceCopyDefaultPaintAttributes(TextSourceRef source)
{
    SBAttributeListRef sbList = SBAttributeListCreate();

    if (sbList) {
        SBTextGetDefaultAttributes(source->_sbText, &PaintFilter, sbList);
    }

    return CreateList(sbList);
}

TR_INTERNAL void TextSourceBeginEditing(TextSource *source)
{
    SBTextBeginEditing(source->_sbText);
}

TR_INTERNAL void TextSourceEndEditing(TextSource *source)
{
    SBTextEndEditing(source->_sbText);
}

TR_INTERNAL void TextSourceAppendCodeUnits(TextSource *source, const void *buffer,
    TRUInteger count)
{
    if (count > 0) {
        SBTextAppendCodeUnits(source->_sbText, buffer, count);
    }
}

TR_INTERNAL void TextSourceInsertCodeUnits(TextSource *source, TRUInteger index,
    const void *buffer, TRUInteger count)
{
    if (count > 0) {
        SBTextInsertCodeUnits(source->_sbText, index, buffer, count);
    }
}

TR_INTERNAL void TextSourceDeleteCodeUnits(TextSource *source, TRUInteger index,
    TRUInteger length)
{
    if (length > 0) {
        SBTextDeleteCodeUnits(source->_sbText, index, length);
    }
}

TR_INTERNAL void TextSourceSetCodeUnits(TextSource *source, const void *buffer, TRUInteger count)
{
    SBTextSetCodeUnits(source->_sbText, buffer, count);
}

TR_INTERNAL void TextSourceReplaceCodeUnits(TextSource *source, TRUInteger index,
    TRUInteger length, const void *buffer, TRUInteger count)
{
    if (count == 0) {
        TextSourceDeleteCodeUnits(source, index, length);
    } else {
        SBTextReplaceCodeUnits(source->_sbText, index, length, buffer, count);
    }
}

TR_INTERNAL TRBoolean TextSourceSetAttribute(TextSource *source, TRUInteger index,
    TRUInteger length, const TRAttribute *attribute)
{
    SBAttributeID attributeID = AttributeRegistryGetAttributeID(attribute->type);
    TRBoolean isSet = (attributeID != SBAttributeIDNone && AttributeRegistryHasValue(attribute));

    if (isSet && length > 0) {
        SBTextSetAttribute(source->_sbText, index, length, attributeID, attribute);
    }

    return isSet;
}

TR_INTERNAL TRBoolean TextSourceRemoveAttribute(TextSource *source, TRUInteger index,
    TRUInteger length, TRAttributeType type)
{
    SBAttributeID attributeID = AttributeRegistryGetAttributeID(type);
    TRBoolean isRemoved = (attributeID != SBAttributeIDNone);

    if (isRemoved && length > 0) {
        SBTextRemoveAttribute(source->_sbText, index, length, attributeID);
    }

    return isRemoved;
}

TR_INTERNAL void TextSourceGetParagraph(TextSourceRef source, TRUInteger index,
    ParagraphInfo *paragraph)
{
    SBParagraphInfo sbParagraph;

    /* The code unit MUST be within the text. */
    TRAssert(index < SBTextGetCodeUnitCount(source->_sbText));

    SBTextGetParagraphInfo(source->_sbText, index, &sbParagraph);

    paragraph->start = sbParagraph.offset;
    paragraph->end = sbParagraph.offset + sbParagraph.length;
    paragraph->baseLevel = sbParagraph.baseLevel;
    paragraph->shaped = (ShapedParagraphRef)sbParagraph.userInfo;
}

TR_INTERNAL TRBoolean TextSourceIsShaped(TextSourceRef source, TRUInteger start,
    TRUInteger end)
{
    TRBoolean isShaped = TRTrue;
    TRUInteger index = start;

    while (isShaped && index < end) {
        ParagraphInfo paragraph;

        TextSourceGetParagraph(source, index, &paragraph);

        isShaped = (paragraph.shaped && paragraph.shaped->isShaped);
        index = paragraph.end;
    }

    return isShaped;
}

TR_INTERNAL TRBoolean TextSourceFindRun(TextSourceRef source, TRUInteger index,
    RunCursor *cursor)
{
    TRBoolean isFound = TRFalse;

    if (index < SBTextGetCodeUnitCount(source->_sbText)) {
        TRUInteger runIndex = TRInvalidIndex;

        TextSourceGetParagraph(source, index, &cursor->paragraph);

        if (cursor->paragraph.shaped) {
            runIndex = ShapedParagraphFindRun(cursor->paragraph.shaped,
                index - cursor->paragraph.start);
        }
        if (runIndex != TRInvalidIndex) {
            SetCursorRun(cursor, runIndex);
            isFound = TRTrue;
        }
    }

    return isFound;
}

TR_INTERNAL TRBoolean TextSourceMoveToNextRun(TextSourceRef source, RunCursor *cursor)
{
    TRBoolean isMoved = TRFalse;

    if (cursor->runIndex + 1 < ArrayGetCount(&cursor->paragraph.shaped->runs)) {
        SetCursorRun(cursor, cursor->runIndex + 1);
        isMoved = TRTrue;
    } else if (cursor->paragraph.end < SBTextGetCodeUnitCount(source->_sbText)) {
        TextSourceGetParagraph(source, cursor->paragraph.end, &cursor->paragraph);

        if (cursor->paragraph.shaped && ArrayGetCount(&cursor->paragraph.shaped->runs) > 0) {
            SetCursorRun(cursor, 0);
            isMoved = TRTrue;
        }
    }

    return isMoved;
}

TR_INTERNAL TRBoolean TextSourceMoveToPreviousRun(TextSourceRef source,
    RunCursor *cursor)
{
    TRBoolean isMoved = TRFalse;

    if (cursor->runIndex > 0) {
        SetCursorRun(cursor, cursor->runIndex - 1);
        isMoved = TRTrue;
    } else if (cursor->paragraph.start > 0) {
        TextSourceGetParagraph(source, cursor->paragraph.start - 1, &cursor->paragraph);

        if (cursor->paragraph.shaped && ArrayGetCount(&cursor->paragraph.shaped->runs) > 0) {
            SetCursorRun(cursor, ArrayGetCount(&cursor->paragraph.shaped->runs) - 1);
            isMoved = TRTrue;
        }
    }

    return isMoved;
}

TR_INTERNAL TRFloat TextSourceMeasureRange(TextSourceRef source, TRUInteger start,
    TRUInteger end)
{
    TRFloat extent = 0.0f;

    if (start < end) {
        RunCursor cursor;
        TRBoolean hasRun;

        hasRun = TextSourceFindRun(source, start, &cursor);

        /* The range MUST be within shaped paragraphs. */
        TRAssert(hasRun);

        while (hasRun) {
            TRUInteger base = cursor.paragraph.start;
            TRUInteger segmentEnd = NumberMin(end, cursor.end);

            extent += TextRunGetDistance(cursor.textRun, start - base, segmentEnd - base);

            start = segmentEnd;
            hasRun = (start < end && TextSourceMoveToNextRun(source, &cursor));
        }
    }

    return extent;
}

TR_INTERNAL TRUInteger TextSourceGetForwardBreak(TextSourceRef source, BreakType type,
    TRUInteger from, TRUInteger to)
{
    ParagraphInfo paragraph;
    TRUInteger limit;

    TextSourceGetParagraph(source, from, &paragraph);
    limit = NumberMin(to, paragraph.end);

    /* The paragraph MUST be shaped. */
    TRAssert(paragraph.shaped);

    return paragraph.start + BreakClassifierGetForwardBreak(paragraph.shaped->breaks, type,
        from - paragraph.start, limit - paragraph.start);
}

TR_INTERNAL TRUInteger TextSourceGetBackwardBreak(TextSourceRef source, BreakType type,
    TRUInteger from, TRUInteger to)
{
    ParagraphInfo paragraph;
    TRUInteger limit;

    TextSourceGetParagraph(source, from - 1, &paragraph);
    limit = NumberMax(to, paragraph.start);

    /* The paragraph MUST be shaped. */
    TRAssert(paragraph.shaped);

    return paragraph.start + BreakClassifierGetBackwardBreak(paragraph.shaped->breaks, type,
        from - paragraph.start, limit - paragraph.start);
}

TR_INTERNAL TRUInt32 TextSourceGetCodeUnit(TextSourceRef source, TRUInteger index)
{
    ParagraphInfo paragraph;
    TextBuffer buffer;

    TextSourceGetParagraph(source, index, &paragraph);
    buffer = GetParagraphBuffer(source, &paragraph);

    return TextBufferGetCodeUnit(&buffer, index - paragraph.start);
}

TR_INTERNAL TRUInt32 TextSourceGetCodePoint(TextSourceRef source, TRUInteger index)
{
    ParagraphInfo paragraph;
    TextBuffer buffer;

    TextSourceGetParagraph(source, index, &paragraph);
    buffer = GetParagraphBuffer(source, &paragraph);

    return TextBufferGetCodePoint(&buffer, index - paragraph.start);
}

TR_INTERNAL TRUInteger TextSourceGetLeadingWhitespaceEnd(TextSourceRef source,
    TRUInteger start, TRUInteger end)
{
    TRUInteger whitespaceEnd = end;
    TRUInteger index = start;

    while (index < end) {
        ParagraphInfo paragraph;
        TextBuffer buffer;
        TRUInteger segmentEnd;
        TRUInteger found;

        TextSourceGetParagraph(source, index, &paragraph);
        buffer = GetParagraphBuffer(source, &paragraph);
        segmentEnd = NumberMin(end, paragraph.end);
        found = paragraph.start + TextBufferGetLeadingWhitespaceEnd(&buffer,
            index - paragraph.start, segmentEnd - paragraph.start);

        if (found < segmentEnd) {
            whitespaceEnd = found;
            break;
        }

        index = segmentEnd;
    }

    return whitespaceEnd;
}

TR_INTERNAL TRUInteger TextSourceGetTrailingWhitespaceStart(TextSourceRef source,
    TRUInteger start, TRUInteger end)
{
    TRUInteger whitespaceStart = start;
    TRUInteger index = end;

    while (index > start) {
        ParagraphInfo paragraph;
        TextBuffer buffer;
        TRUInteger segmentStart;
        TRUInteger found;

        TextSourceGetParagraph(source, index - 1, &paragraph);
        buffer = GetParagraphBuffer(source, &paragraph);
        segmentStart = NumberMax(start, paragraph.start);
        found = paragraph.start + TextBufferGetTrailingWhitespaceStart(&buffer,
            segmentStart - paragraph.start, index - paragraph.start);

        if (found > segmentStart) {
            whitespaceStart = found;
            break;
        }

        index = segmentStart;
    }

    return whitespaceStart;
}

TR_INTERNAL TRUInteger TextSourceFindWhitespace(TextSourceRef source, TRUInteger start,
    TRUInteger end)
{
    TRUInteger whitespaceStart = end;
    TRUInteger index = start;

    while (index < end) {
        ParagraphInfo paragraph;
        TextBuffer buffer;
        TRUInteger segmentEnd;
        TRUInteger found;

        TextSourceGetParagraph(source, index, &paragraph);
        buffer = GetParagraphBuffer(source, &paragraph);
        segmentEnd = NumberMin(end, paragraph.end);
        found = paragraph.start + TextBufferFindWhitespace(&buffer,
            index - paragraph.start, segmentEnd - paragraph.start);

        if (found < segmentEnd) {
            whitespaceStart = found;
            break;
        }

        index = segmentEnd;
    }

    return whitespaceStart;
}

TR_INTERNAL TRBoolean TextSourceAddVisualRuns(TextSourceRef source, TRUInteger start,
    TRUInteger end, Array *visualRuns)
{
    VisualRunCollector collector;

    collector.visualRuns = visualRuns;
    collector.isAdded = TRTrue;

    SBTextEnumerateVisualRuns(source->_sbText, start, end - start, CollectVisualRun, &collector);

    return collector.isAdded;
}

TR_INTERNAL TRUInteger TextSourceGetPaint(TextSourceRef source, TRUInteger index,
    SBAttributeListRef sbAttributes, GlyphRunPaint *paint)
{
    TRUInteger length = 0;

    paint->flags = 0;
    paint->foregroundColor = 0;
    paint->backgroundColor = 0;
    paint->decorationColor = 0;
    paint->userData = NULL;
    paint->attributes = NULL;

    if (sbAttributes) {
        TRUInteger textLength = SBTextGetCodeUnitCount(source->_sbText);
        TRUInteger count;
        TRUInteger itemIndex;

        length = SBTextGetRunInfo(source->_sbText, index, textLength - index,
            SBTextRunBoundaryAttribute, &PaintFilter, NULL, NULL, sbAttributes);
        count = SBAttributeListGetCount(sbAttributes);

        for (itemIndex = 0; itemIndex < count; itemIndex++) {
            const TRAttribute *item = SBAttributeListGetTRAttribute(sbAttributes, itemIndex);

            ApplyAttributeToPaint(paint, item);
        }

        if (AttributeRegistryHasCustom()) {
            paint->attributes = CreateRunAttributes(source, index, sbAttributes);
        }
    }

    return length;
}
