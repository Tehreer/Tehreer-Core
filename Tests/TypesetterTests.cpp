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

#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRFontFeatures.h>
#include <Tehreer/TRReplacement.h>
#include <Tehreer/TRString.h>
#include <Tehreer/TRShapingEngine.h>
#include <Tehreer/TRSheenBidi.h>
#include <Tehreer/TRTypesetter.h>

extern "C" {
#include <API/TRFontFeatures.h>
#include <API/TRReplacement.h>
#include <API/TRTypeface.h>
#include <API/TRTypesetter.h>
#include <Core/AtomicUInt.h>
#include <Layout/ShapedParagraph.h>
#include <Layout/TextRun.h>
#include <Layout/TextSource.h>
}

#include "TestText.h"
#include "TestTypeface.h"

#include "TypesetterTests.h"

using namespace std;
using namespace Tehreer;

void TypesetterTests::run() {
    testCreateInvalid();
    testDefaultAttributes();
    testSingleRun();
    testEmptyText();
    testRunsFollowShapingAttributes();
    testPaintAttributesDoNotSplitRuns();
    testScaleAndBaselineOffset();
    testBidirectionalRuns();
    testParagraphs();
    testRightToLeftParagraph();
    testReplacementRuns();
    testReplacementsSpanChanges();
    testBlockReplacements();
    testTextIsCopied();
    testFindRunsAndParagraphs();
    testMeasureRange();
    testRunQueries();
    testEncodings();
    testUnknownScriptsAndNotdef();
    testLanguageAndFeatureAttributes();
    testRangesAreChecked();
    testEditReshapesOnlyTouchedParagraph();
    testEditsShiftUntouchedParagraphs();
    testCopiesShareParagraphs();
    testEditingBatch();
    testLaterParagraphsMatchTheFirst();
    testHelpersCrossParagraphs();
    testEqualContent();
    testUnequalText();
    testUnequalAttributes();
    testAttributeRanges();
    testEqualityOfDefaults();
    testDefaultsInSheenBidiText();
    testEqualityAcrossEdits();
    testNullObjectValues();
    testEqualityOfEditedTexts();
    testRetainCounts();
}

/*
 * In the test font, the glyphs 'a', 'b' and 'c' are 1114, 1149 and 1072 units wide, and every other
 * character shows the notdef glyph that is 908 units wide. The units per em are 2048, so a point
 * size of 2048 gives these widths as they are.
 */
constexpr TRFloat EmSize = 2048.0f;
constexpr TRFloat A = 1114.0f;
constexpr TRFloat B = 1149.0f;
constexpr TRFloat C = 1072.0f;
constexpr TRFloat Notdef = 908.0f;

/*
 * Creates a typesetter with a copy of the code units and the attributes of the source, which fall
 * back to the default attributes where they do not set anything.
 */
static TRTypesetterRef create(TRTypesetterRef source, const TRAttribute *defaults = nullptr, TRUInteger count = 0) {
    if (!defaults) {
        return TRTypesetterCreateCopy(source);
    }

    TRUInteger length = TRTypesetterGetLength(source);
    TRStringEncoding encoding = TRTypesetterGetEncoding(source);
    vector<char> units(length * (encoding == TRStringEncodingUTF8 ? 1 : encoding == TRStringEncodingUTF16 ? 2 : 4) + 1);
    TRTypesetterGetCodeUnits(source, 0, length, units.data());

    TRMutableTypesetterRef copy = TRTypesetterCreateMutable(encoding, defaults, count);
    TRTypesetterAppendCodeUnits(copy, units.data(), length);

    for (TRUInteger index = 0; index < length;) {
        TRUInteger runLength = 0;
        TRAttributeListRef list = TRTypesetterCopyAttributes(source, index, &runLength);

        for (TRUInteger item = 0; item < TRAttributeListGetCount(list); item++) {
            TRTypesetterSetAttribute(copy, index, runLength, TRAttributeListGetItem(list, item));
        }

        TRAttributeListRelease(list);
        index += runLength;
    }

    return copy;
}

/* A text run with the indexes of the text, instead of those of its paragraph. */
struct RunView {
    TextRunRef run;
    TextRun absolute;

    const TextRun *operator->() const { return &absolute; }
    operator TextRunRef() const { return run; }
};

static vector<RunView> runsOf(TRTypesetterRef typesetter) {
    vector<RunView> runs;
    RunCursor cursor;

    if (TRTypesetterGetLength(typesetter) > 0
            && TextSourceFindRun(&typesetter->source, 0, &cursor)) {
        do {
            RunView view;
            view.run = cursor.textRun;
            view.absolute = *cursor.textRun;
            view.absolute.codeUnitStart = cursor.start;
            view.absolute.codeUnitEnd = cursor.end;

            runs.push_back(view);
        } while (TextSourceMoveToNextRun(&typesetter->source, &cursor));
    }

    return runs;
}

static size_t runCount(TRTypesetterRef typesetter) {
    return runsOf(typesetter).size();
}

static RunView runAt(TRTypesetterRef typesetter, size_t index) {
    return runsOf(typesetter).at(index);
}

/* The paragraphs of the text of a typesetter, which are found from the code units. */
static vector<ParagraphInfo> paragraphsOf(TRTypesetterRef typesetter) {
    vector<ParagraphInfo> paragraphs;

    for (TRUInteger index = 0; index < TRTypesetterGetLength(typesetter);) {
        ParagraphInfo paragraph;
        TextSourceGetParagraph(&typesetter->source, index, &paragraph);

        paragraphs.push_back(paragraph);
        index = paragraph.end;
    }

    return paragraphs;
}

static vector<TRFloat> advancesOf(TextRunRef run) {
    return vector<TRFloat>(run->glyphAdvances, run->glyphAdvances + run->glyphCount);
}

void TypesetterTests::testCreateInvalid() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");

    assert(TRTypesetterCreate(nullptr, 3, TRStringEncodingUTF8, nullptr, 0) == nullptr);
    assert(TRTypesetterCreate("abc", 3, 0xFFFF, nullptr, 0) == nullptr);

    /* Text with no typeface at all cannot be shaped, so no line can be made over it. */
    TRMutableTypesetterRef noTypeface = makeTestText(u"abc");
    assert(TRTypesetterGetLength(noTypeface) == 3);
    assert(TRTypesetterCreateSimpleLine(noTypeface, 0, 3, 0.0f) == nullptr);
    assert(TRTypesetterSuggestForwardBreak(noTypeface, 0, 3, 100.0f, TRBreakModeLine) == TRInvalidIndex);

    /* One part of it without a typeface is enough, and it takes the whole paragraph with it. */
    TRMutableTypesetterRef partial = makeTestText(u"abc");
    TRAttribute attribute = {};
    attribute.type = TRAttributeTypeface;
    attribute.value.typeface = typeface;
    TRTypesetterSetAttribute(partial, 0, 2, &attribute);
    assert(TRTypesetterCreateSimpleLine(partial, 0, 2, 0.0f) == nullptr);

    /* The default attributes can supply it. */
    TRTypesetterRef typesetter = create(partial, &attribute, 1);
    assert(typesetter != nullptr);
    TRComposedLineRef line = TRTypesetterCreateSimpleLine(typesetter, 0, 3, 0.0f);
    assert(line != nullptr);
    TRComposedLineRelease(line);
    TRTypesetterRelease(typesetter);

    /* Setting the typeface of the rest of the text makes it shapable. */
    TRTypesetterSetAttribute(partial, 2, 1, &attribute);
    line = TRTypesetterCreateSimpleLine(partial, 0, 3, 0.0f);
    assert(line != nullptr);
    TRComposedLineRelease(line);

    TRTypesetterRelease(partial);
    TRTypesetterRelease(noTypeface);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testDefaultAttributes() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abc");

    TRAttribute defaults[2] = {};
    defaults[0].type = TRAttributeTypeface;
    defaults[0].value.typeface = typeface;
    defaults[1].type = TRAttributeTypeSize;
    defaults[1].value.typeSize = EmSize;

    TRTypesetterRef typesetter = create(text, defaults, 2);
    assert(typesetter != nullptr);
    assert(runCount(typesetter) == 1);
    assert(runAt(typesetter, 0)->typeSize == EmSize);
    assert((advancesOf(runAt(typesetter, 0)) == vector<TRFloat>{ A, B, C }));
    TRTypesetterRelease(typesetter);

    /* Without a size, it is 16, and what the text sets wins over the defaults. */
    defaults[1].value.typeSize = 0.0f;
    TRTypesetterRelease(text);
    text = makeTestText(u"abc");
    typesetter = create(text, defaults, 1);
    assert(runAt(typesetter, 0)->typeSize == 16.0f);
    TRTypesetterRelease(typesetter);

    setTestFloat(text, 1, 2, TRAttributeTypeSize, 100.0f);
    TRAttribute onlyTypeface = defaults[0];
    typesetter = create(text, &onlyTypeface, 1);
    assert(runCount(typesetter) == 2);
    assert(runAt(typesetter, 0)->typeSize == 16.0f);
    assert(runAt(typesetter, 1)->typeSize == 100.0f);
    TRTypesetterRelease(typesetter);

    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testSingleRun() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abc", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    assert(typesetter != nullptr);
    assert(TRTypesetterGetLength(typesetter) == 3);

    assert(paragraphsOf(typesetter).size() == 1);
    assert(paragraphsOf(typesetter)[0].start == 0 && paragraphsOf(typesetter)[0].end == 3);
    assert(paragraphsOf(typesetter)[0].baseLevel == 0);

    assert(runCount(typesetter) == 1);
    TextRunRef run = runAt(typesetter, 0);
    assert(run->kind == TextRunKindIntrinsic);
    assert(run->codeUnitStart == 0 && run->codeUnitEnd == 3);
    assert(run->bidiLevel == 0 && !run->isBackward);
    assert(run->writingDirection == TRWritingDirectionLeftToRight);
    assert(run->typeface == typeface && run->typeSize == EmSize);

    /* The metrics of the typeface at the size of the em square are the ones of its units. */
    assert(run->ascent == 1900.0f && run->descent == 500.0f && run->leading == 0.0f);

    assert(run->glyphCount == 3);
    assert((vector<TRGlyphID>(run->glyphIDs, run->glyphIDs + 3) == vector<TRGlyphID>{ 1, 2, 3 }));
    assert((advancesOf(run) == vector<TRFloat>{ A, B, C }));
    assert((vector<TRUInteger>(run->clusterMap, run->clusterMap + 3) == vector<TRUInteger>{ 0, 1, 2 }));
    assert((vector<TRFloat>(run->caretEdges, run->caretEdges + 4) == vector<TRFloat>{ 0, A, A + B, A + B + C }));
    assert(TextRunGetWidth(run) == A + B + C);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testEmptyText() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    assert(typesetter != nullptr);
    assert(TRTypesetterGetLength(typesetter) == 0);
    assert(paragraphsOf(typesetter).size() == 0 && runCount(typesetter) == 0);
    RunCursor cursor;
    assert(!TextSourceFindRun(&typesetter->source, 0, &cursor));

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testRunsFollowShapingAttributes() {
    TRTypefaceRef regular = createTestTypeface("Roboto-Regular.abc.ttf");
    TRTypefaceRef other = createTestTypeface("Roboto-Variable.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abcabcabc", regular, EmSize);

    /* A size, a scale, an offset and an obliqueness each have their own runs. */
    setTestFloat(text, 3, 1, TRAttributeTypeSize, 1024.0f);
    setTestFloat(text, 4, 1, TRAttributeScaleX, 2.0f);
    setTestFloat(text, 5, 1, TRAttributeScaleY, 2.0f);
    setTestFloat(text, 6, 1, TRAttributeBaselineOffset, 5.0f);
    setTestFloat(text, 7, 1, TRAttributeObliqueness, 0.2f);

    TRAttribute typefaceAttribute = {};
    typefaceAttribute.type = TRAttributeTypeface;
    typefaceAttribute.value.typeface = other;
    TRTypesetterSetAttribute(text, 8, 1, &typefaceAttribute);

    TRTypesetterRef typesetter = create(text);
    assert(typesetter != nullptr);
    assert(runCount(typesetter) == 7);

    const size_t starts[] = { 0, 3, 4, 5, 6, 7, 8 };
    for (size_t i = 0; i < 7; i++) {
        assert(runAt(typesetter, i)->codeUnitStart == starts[i]);
    }
    assert(runAt(typesetter, 6)->typeface == other);
    assert(runAt(typesetter, 1)->typeSize == 1024.0f);

    TRTypesetterRelease(typesetter);

    /* Equal values on neighbors are shaped together, even if they were set one by one. */
    TRMutableTypesetterRef merged = makeTestText(u"abcabc", regular, EmSize);
    setTestFloat(merged, 0, 2, TRAttributeScaleX, 1.5f);
    setTestFloat(merged, 2, 2, TRAttributeScaleX, 1.5f);
    setTestFloat(merged, 4, 2, TRAttributeScaleX, 1.5f);

    typesetter = create(merged);
    assert(runCount(typesetter) == 1);
    assert(runAt(typesetter, 0)->scaleX == 1.5f);
    TRTypesetterRelease(typesetter);

    /* A value that is the same as the default does not split either. */
    TRMutableTypesetterRef same = makeTestText(u"abcabc", regular, EmSize);
    setTestFloat(same, 2, 2, TRAttributeScaleX, 1.0f);
    setTestFloat(same, 4, 1, TRAttributeTypeSize, EmSize);

    typesetter = create(same);
    assert(runCount(typesetter) == 1);
    TRTypesetterRelease(typesetter);

    TRTypesetterRelease(same);
    TRTypesetterRelease(merged);
    TRTypesetterRelease(text);
    TRTypefaceRelease(other);
    TRTypefaceRelease(regular);
}

void TypesetterTests::testPaintAttributesDoNotSplitRuns() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abcabc", typeface, EmSize);
    int first = 1;
    int second = 2;

    TRAttribute color = {};
    color.type = TRAttributeForegroundColor;
    color.value.foregroundColor = TRColorMake(0xFF, 0xFF, 0x00, 0x00);
    TRTypesetterSetAttribute(text, 1, 2, &color);

    TRAttribute userData = {};
    userData.type = TRAttributeUserData;
    userData.value.userData = &first;
    TRTypesetterSetAttribute(text, 0, 3, &userData);
    userData.value.userData = &second;
    TRTypesetterSetAttribute(text, 3, 3, &userData);

    TRAttribute background = {};
    background.type = TRAttributeBackgroundColor;
    background.value.backgroundColor = TRColorMake(0xFF, 0x00, 0xFF, 0x00);
    TRTypesetterSetAttribute(text, 0, 2, &background);

    TRAttribute underline = {};
    underline.type = TRAttributeUnderline;
    underline.value.underline = TRTrue;
    TRTypesetterSetAttribute(text, 2, 2, &underline);

    TRAttribute strikethrough = {};
    strikethrough.type = TRAttributeStrikethrough;
    strikethrough.value.strikethrough = TRTrue;
    TRTypesetterSetAttribute(text, 4, 1, &strikethrough);

    TRAttribute decoration = {};
    decoration.type = TRAttributeDecorationColor;
    decoration.value.decorationColor = TRColorMake(0xFF, 0x00, 0x00, 0xFF);
    TRTypesetterSetAttribute(text, 3, 3, &decoration);

    /* The text is shaped as a whole, since colors, decorations and user data do not change glyphs. */
    TRTypesetterRef typesetter = create(text);
    assert(runCount(typesetter) == 1);
    assert(runAt(typesetter, 0)->codeUnitStart == 0 && runAt(typesetter, 0)->codeUnitEnd == 6);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testScaleAndBaselineOffset() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"ab", typeface, EmSize);
    setTestFloat(text, 0, 1, TRAttributeScaleX, 2.0f);
    setTestFloat(text, 0, 1, TRAttributeScaleY, 0.5f);
    setTestFloat(text, 1, 1, TRAttributeBaselineOffset, 7.0f);

    TRTypesetterRef typesetter = create(text);
    assert(runCount(typesetter) == 2);

    TextRunRef scaled = runAt(typesetter, 0);
    assert(scaled->glyphAdvances[0] == A * 2.0f);
    assert(scaled->glyphOffsets[0].x == 0.0f && scaled->glyphOffsets[0].y == 0.0f);
    /* The vertical scale applies to the metrics. */
    assert(scaled->ascent == 950.0f && scaled->descent == 250.0f);
    assert(scaled->scaleX == 2.0f && scaled->scaleY == 0.5f);
    assert(scaled->caretEdges[1] == A * 2.0f);

    /* The baseline offset raises the glyphs. */
    TextRunRef raised = runAt(typesetter, 1);
    assert(raised->glyphAdvances[0] == B);
    assert(raised->glyphOffsets[0].y == 7.0f);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testBidirectionalRuns() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    /* "ab " then four Hebrew letters, then " cd". */
    TRMutableTypesetterRef text = makeTestText(u"ab \u05E9\u05DC\u05D5\u05DD cd", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    assert(paragraphsOf(typesetter).size() == 1);
    assert(paragraphsOf(typesetter)[0].baseLevel == 0);
    assert(runCount(typesetter) == 4);

    TextRunRef latin = runAt(typesetter, 0);
    assert(latin->codeUnitStart == 0 && latin->codeUnitEnd == 3 && latin->bidiLevel == 0);
    assert(!latin->isBackward && latin->writingDirection == TRWritingDirectionLeftToRight);

    /* Hebrew is shaped right to left at an odd level, which flows with the direction. */
    TextRunRef hebrew = runAt(typesetter, 1);
    assert(hebrew->codeUnitStart == 3 && hebrew->codeUnitEnd == 7 && hebrew->bidiLevel == 1);
    assert(!hebrew->isBackward && hebrew->writingDirection == TRWritingDirectionRightToLeft);
    assert(TextRunIsRTL(hebrew));
    assert(hebrew->glyphCount == 4);

    /* The runs cover the text without gaps. */
    assert(runAt(typesetter, 2)->codeUnitStart == 7);
    assert(runAt(typesetter, 3)->codeUnitEnd == 10);
    for (size_t i = 1; i < runCount(typesetter); i++) {
        assert(runAt(typesetter, i)->codeUnitStart == runAt(typesetter, i - 1)->codeUnitEnd);
    }

    /* A run at an even level whose script goes right to left is shaped backward. */
    TextRunRef space = runAt(typesetter, 2);
    assert(space->bidiLevel == 0);
    assert(space->isBackward == (space->writingDirection == TRWritingDirectionRightToLeft));

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testParagraphs() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"ab\ncd\n\nef", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    /* A newline belongs to the paragraph that it ends, and runs do not cross paragraphs. */
    assert(paragraphsOf(typesetter).size() == 4);
    const size_t starts[] = { 0, 3, 6, 7 };
    const size_t ends[] = { 3, 6, 7, 9 };
    for (size_t i = 0; i < 4; i++) {
        assert(paragraphsOf(typesetter)[i].start == starts[i]);
        assert(paragraphsOf(typesetter)[i].end == ends[i]);
    }

    assert(runCount(typesetter) == 4);
    for (size_t i = 0; i < 4; i++) {
        assert(runAt(typesetter, i)->codeUnitStart == starts[i]);
        assert(runAt(typesetter, i)->codeUnitEnd == ends[i]);
    }

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testRightToLeftParagraph() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"\u05E9\u05DC ab\nx", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    /* The base level comes from the first strong character of each paragraph. */
    assert(paragraphsOf(typesetter).size() == 2);
    assert(paragraphsOf(typesetter)[0].baseLevel == 1);
    assert(paragraphsOf(typesetter)[1].baseLevel == 0);

    /* The Latin letters are embedded at the level above the base. */
    TextRunRef latin = runAt(typesetter, 1);
    assert(latin->codeUnitStart == 3 && latin->codeUnitEnd == 5 && latin->bidiLevel == 2);
    assert(!latin->isBackward);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

namespace {

struct ReplacementState {
    TRFloat width = 0.0f;
    int roomCalls = 0;
    TRFloat lastLayoutWidth = -1.0f;
};

void computeRoom(void *userData, TRFloat layoutWidth, TRReplacementRoom *room) {
    auto *state = static_cast<ReplacementState *>(userData);
    state->roomCalls++;
    state->lastLayoutWidth = layoutWidth;

    room->ascent = 30.0f;
    room->descent = 6.0f;
    room->extent = state->width;
}

TRReplacementRef createReplacement(ReplacementState *state, bool isBlock) {
    TRReplacementCallbacks callbacks = { computeRoom, nullptr };
    return TRReplacementCreate(&callbacks, state,
        isBlock ? TRReplacementKindBlock : TRReplacementKindInline);
}

}

void TypesetterTests::testReplacementRuns() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    state.width = 50.0f;
    TRReplacementRef replacement = createReplacement(&state, false);

    TRMutableTypesetterRef text = makeTestText(u"a\uFFFCb", typeface, EmSize);
    TRAttribute attribute = {};
    attribute.type = TRAttributeReplacement;
    attribute.value.replacement = replacement;
    TRTypesetterSetAttribute(text, 1, 1, &attribute);

    TRTypesetterRef typesetter = create(text);
    assert(runCount(typesetter) == 3);
    for (TRUInteger i = 0; i < runCount(typesetter); i++) {
        assert(!TextRunIsBlock(runAt(typesetter, i)));
    }

    TextRunRef run = runAt(typesetter, 1);
    assert(run->kind == TextRunKindReplacement);
    assert(run->codeUnitStart == 1 && run->codeUnitEnd == 2);
    assert(run->replacement == replacement);

    /* The room is asked for when the text is typeset, without any layout width. */
    assert(state.roomCalls == 1 && state.lastLayoutWidth == 0.0f);
    assert(run->ascent == 30.0f && run->descent == 6.0f && run->leading == 0.0f);
    assert(run->extent == 50.0f && TextRunGetWidth(run) == 50.0f);

    /* It has a single glyph, which is a space as wide as the replacement. */
    assert(run->glyphCount == 1);
    assert(run->glyphIDs[0] == TRTypefaceGetGlyphID(typeface, 0x20));
    assert(run->glyphAdvances[0] == 50.0f);
    assert(run->clusterMap[0] == 0);

    /* Its clusters and glyphs are the whole run. */
    assert(TextRunGetClusterStart(run, 1) == 1 && TextRunGetClusterEnd(run, 1) == 2);
    assert(TextRunGetLeadingGlyphIndex(run, 1) == 0 && TextRunGetTrailingGlyphIndex(run, 1) == 0);
    TRUInteger glyphStart, glyphEnd;
    TextRunGetGlyphRange(run, 1, 2, &glyphStart, &glyphEnd);
    assert(glyphStart == 0 && glyphEnd == 1);

    /* The extent is at the end of the run in its direction. */
    assert(run->caretEdges[0] == 0.0f && run->caretEdges[1] == 50.0f);

    /* For another layout width, the run takes the room that is asked for. */
    state.width = 80.0f;
    TextRunRef forFrame = TextRunCreateForLayoutWidth(run, 120.0f);
    assert(state.lastLayoutWidth == 120.0f);
    assert(forFrame->extent == 80.0f && forFrame->leading == 0.0f);
    assert(forFrame->replacement == replacement);
    assert(run->extent == 50.0f);
    TextRunRelease(forFrame);

    /* A run that is not a replacement is returned as it is. */
    TextRunRef same = TextRunCreateForLayoutWidth(runAt(typesetter, 0), 120.0f);
    assert(same == runAt(typesetter, 0));
    TextRunRelease(same);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testReplacementsSpanChanges() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRTypefaceRef other = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    state.width = 50.0f;
    TRReplacementRef replacement = createReplacement(&state, false);
    TRReplacementRef second = createReplacement(&state, false);

    auto set = [](TRMutableTypesetterRef text, TRUInteger index, TRUInteger length,
        TRReplacementRef value) {
        TRAttribute attribute = {};
        attribute.type = TRAttributeReplacement;
        attribute.value.replacement = value;
        assert(TRTypesetterSetAttribute(text, index, length, &attribute));
    };

    /* The ranges of the runs, and whether each of them is a replacement. */
    auto check = [](TRTypesetterRef text, const vector<pair<TRUInteger, TRUInteger>> &ranges,
        const vector<bool> &replaced) {
        assert(runCount(text) == ranges.size());

        for (size_t i = 0; i < ranges.size(); i++) {
            RunView run = runAt(text, i);

            assert(run->codeUnitStart == ranges[i].first && run->codeUnitEnd == ranges[i].second);
            assert((run->kind == TextRunKindReplacement) == replaced[i]);
        }
    };

    /* Neither the script nor another attribute splits a replacement. */
    for (const char16_t *string : { u"abab", u"ab\u03B1\u03B2" }) {
        TRMutableTypesetterRef text = makeTestText(string, typeface, EmSize);
        set(text, 0, 4, replacement);
        check(text, { {0, 4} }, { true });

        setTestFloat(text, 2, 2, TRAttributeBaselineOffset, 3.0f);
        setTestFloat(text, 2, 2, TRAttributeTypeSize, 10.0f);
        setTestFloat(text, 1, 2, TRAttributeScaleX, 2.0f);
        TRAttribute attribute = {};
        attribute.type = TRAttributeTypeface;
        attribute.value.typeface = other;
        assert(TRTypesetterSetAttribute(text, 2, 2, &attribute));

        check(text, { {0, 4} }, { true });
        /* The values are those of the first code unit. */
        assert(runAt(text, 0)->typeface == typeface && runAt(text, 0)->typeSize == EmSize);

        TRComposedLineRef line = TRTypesetterCreateSimpleLine(text, 0, 4, 0.0f);
        assert(TRComposedLineGetWidth(line) == 50.0f);
        assert(TRComposedLineGetGlyphRunCount(line) == 1);
        TRComposedLineRelease(line);

        TRTypesetterRelease(text);
    }

    /* The paint is that of the first code unit too. */
    TRMutableTypesetterRef text = makeTestText(u"abab", typeface, EmSize);
    set(text, 0, 4, replacement);
    TRAttribute color = {};
    color.type = TRAttributeForegroundColor;
    color.value.foregroundColor = 7;
    assert(TRTypesetterSetAttribute(text, 2, 2, &color));

    TRColor found = 0;
    TRComposedLineRef line = TRTypesetterCreateSimpleLine(text, 0, 4, 0.0f);
    assert(TRComposedLineGetGlyphRunCount(line) == 1);
    assert(!TRGlyphRunGetForegroundColor(TRComposedLineGetGlyphRun(line, 0), &found));
    TRComposedLineRelease(line);

    /* Another replacement, or a gap without one, ends the run. */
    set(text, 2, 2, second);
    check(text, { {0, 2}, {2, 4} }, { true, true });
    set(text, 2, 2, replacement);
    check(text, { {0, 4} }, { true });
    assert(TRTypesetterRemoveAttribute(text, 1, 2, TRAttributeReplacement));
    check(text, { {0, 1}, {1, 3}, {3, 4} }, { true, false, true });
    TRTypesetterRelease(text);

    /* A change of the bidirectional level or the end of a paragraph does too. */
    text = makeTestText(u"ab\u05D0\u05D1", typeface, EmSize);
    set(text, 0, 4, replacement);
    check(text, { {0, 2}, {2, 4} }, { true, true });
    TRTypesetterRelease(text);

    text = makeTestText(u"ab\nab", typeface, EmSize);
    set(text, 0, 5, replacement);
    check(text, { {0, 3}, {3, 5} }, { true, true });
    TRTypesetterRelease(text);

    /* Only the typeface of the first code unit counts, and a replacement needs it. */
    text = makeTestText(u"abab");
    set(text, 0, 4, replacement);
    assert(TRTypesetterCreateSimpleLine(text, 0, 4, 0.0f) == nullptr);

    TRAttribute attribute = {};
    attribute.type = TRAttributeTypeface;
    attribute.value.typeface = typeface;
    assert(TRTypesetterSetAttribute(text, 1, 3, &attribute));
    assert(TRTypesetterCreateSimpleLine(text, 0, 4, 0.0f) == nullptr);

    assert(TRTypesetterRemoveAttribute(text, 0, 4, TRAttributeTypeface));
    assert(TRTypesetterSetAttribute(text, 0, 1, &attribute));
    check(text, { {0, 4} }, { true });
    TRTypesetterRelease(text);

    TRReplacementRelease(second);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(other);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testBlockReplacements() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    TRReplacementRef inlineOne = createReplacement(&state, false);
    TRReplacementRef block = createReplacement(&state, true);

    TRMutableTypesetterRef text = makeTestText(u"a\uFFFCb\uFFFCc", typeface, EmSize);
    TRAttribute attribute = {};
    attribute.type = TRAttributeReplacement;
    attribute.value.replacement = inlineOne;
    TRTypesetterSetAttribute(text, 1, 1, &attribute);
    attribute.value.replacement = block;
    TRTypesetterSetAttribute(text, 3, 1, &attribute);

    TRTypesetterRef typesetter = create(text);
    assert(runCount(typesetter) == 5);

    /* Only the run of the block replacement is a block. */
    size_t blockCount = 0;
    for (TRUInteger i = 0; i < runCount(typesetter); i++) {
        blockCount += (TextRunIsBlock(runAt(typesetter, i)) ? 1 : 0);
    }
    assert(blockCount == 1);
    assert(TextRunIsBlock(runAt(typesetter, 3)));
    assert(!TextRunIsBlock(runAt(typesetter, 1)));
    assert(!TextRunIsBlock(runAt(typesetter, 0)));

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRReplacementRelease(block);
    TRReplacementRelease(inlineOne);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testTextIsCopied() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abc", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    /* Changing the text afterwards does not change what was typeset. */
    TRTypesetterReplaceCodeUnits(text, 0, 3, u"cba cba", 7);
    assert(TRTypesetterGetLength(text) == 7);
    assert(TRTypesetterGetLength(typesetter) == 3);
    assert(runCount(typesetter) == 1);
    assert(runAt(typesetter, 0)->glyphIDs[0] == 1);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testFindRunsAndParagraphs() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"ab\ncde\nf", typeface, EmSize);
    setTestFloat(text, 4, 1, TRAttributeTypeSize, 1024.0f);
    TRTypesetterRef typesetter = create(text);

    /* Paragraphs are [0, 3), [3, 7) and [7, 8), and the second one has three runs. */
    assert(paragraphsOf(typesetter).size() == 3);
    const size_t paragraphOf[] = { 0, 0, 0, 1, 1, 1, 1, 2 };
    for (size_t i = 0; i < 8; i++) {
        ParagraphInfo paragraph;
        TextSourceGetParagraph(&typesetter->source, i, &paragraph);

        assert(paragraph.start == paragraphsOf(typesetter)[paragraphOf[i]].start);
        assert(paragraph.end == paragraphsOf(typesetter)[paragraphOf[i]].end);
    }

    assert(runCount(typesetter) == 5);
    const size_t runOf[] = { 0, 0, 0, 1, 2, 3, 3, 4 };
    vector<RunView> runs = runsOf(typesetter);
    for (size_t i = 0; i < 8; i++) {
        RunCursor cursor;
        assert(TextSourceFindRun(&typesetter->source, i, &cursor));
        assert(cursor.textRun == runs[runOf[i]].run);
        assert(cursor.start <= i && i < cursor.end);
    }

    RunCursor cursor;
    assert(!TextSourceFindRun(&typesetter->source, 8, &cursor));

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testMeasureRange() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abcabc", typeface, EmSize);
    setTestFloat(text, 3, 3, TRAttributeTypeSize, 1024.0f);
    TRTypesetterRef typesetter = create(text);

    assert(runCount(typesetter) == 2);
    assert(TextSourceMeasureRange(&typesetter->source, 0, 0) == 0.0f);
    assert(TextSourceMeasureRange(&typesetter->source, 0, 1) == A);
    assert(TextSourceMeasureRange(&typesetter->source, 1, 3) == B + C);
    assert(TextSourceMeasureRange(&typesetter->source, 0, 3) == A + B + C);
    assert(TextSourceMeasureRange(&typesetter->source, 3, 6) == (A + B + C) / 2.0f);

    /* A range across two runs adds up what each of them has in it. */
    assert(TextSourceMeasureRange(&typesetter->source, 2, 5) == C + (A + B) / 2.0f);
    assert(TextSourceMeasureRange(&typesetter->source, 0, 6) == (A + B + C) * 1.5f);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testRunQueries() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abc", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);
    TextRunRef run = runAt(typesetter, 0);

    /* One glyph for each code unit, so each cluster is a single code unit. */
    for (size_t i = 0; i < 3; i++) {
        assert(TextRunGetClusterStart(run, i) == i);
        assert(TextRunGetClusterEnd(run, i) == i + 1);
        assert(TextRunGetLeadingGlyphIndex(run, i) == i);
        assert(TextRunGetTrailingGlyphIndex(run, i) == i);
        assert(TextRunGetCaretEdge(run, i) == (i == 0 ? 0.0f : (i == 1 ? A : A + B)));
    }
    assert(TextRunGetCaretEdge(run, 3) == A + B + C);

    TRUInteger glyphStart, glyphEnd;
    TextRunGetGlyphRange(run, 1, 3, &glyphStart, &glyphEnd);
    assert(glyphStart == 1 && glyphEnd == 3);
    TextRunGetGlyphRange(run, 0, 3, &glyphStart, &glyphEnd);
    assert(glyphStart == 0 && glyphEnd == 3);

    assert(TextRunGetDistance(run, 1, 3) == B + C);
    assert(TextRunGetCaretBoundary(run, 1, 3) == A);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testEncodings() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");

    TRAttribute attributes[2] = {};
    attributes[0].type = TRAttributeTypeface;
    attributes[0].value.typeface = typeface;
    attributes[1].type = TRAttributeTypeSize;
    attributes[1].value.typeSize = EmSize;

    /* The same text in each encoding is shaped alike, and counts its own code units. */
    TRTypesetterRef utf8 = TRTypesetterCreate("ab\xC3\xA9" "c", 5, TRStringEncodingUTF8, nullptr, 0);
    TRTypesetterRef utf16 = TRTypesetterCreate(u"ab\u00E9" "c", 4, TRStringEncodingUTF16, nullptr, 0);
    TRTypesetterRef utf32 = TRTypesetterCreate(U"ab\u00E9" "c", 4, TRStringEncodingUTF32, nullptr, 0);

    TRTypesetterRef byBytes = create(utf8, attributes, 2);
    TRTypesetterRef byUnits = create(utf16, attributes, 2);
    TRTypesetterRef byWords = create(utf32, attributes, 2);

    assert(TRTypesetterGetLength(byBytes) == 5);
    assert(TRTypesetterGetLength(byUnits) == 4);
    assert(TRTypesetterGetLength(byWords) == 4);

    const vector<TRFloat> expected = { A, B, Notdef, C };
    assert(advancesOf(runAt(byBytes, 0)) == expected);
    assert(advancesOf(runAt(byUnits, 0)) == expected);
    assert(advancesOf(runAt(byWords, 0)) == expected);

    /* Each code unit of the bytes has an entry in the cluster map. */
    assert((vector<TRUInteger>(runAt(byBytes, 0)->clusterMap, runAt(byBytes, 0)->clusterMap + 5)
            == vector<TRUInteger>{ 0, 1, 2, 2, 3 }));

    TRTypesetterRelease(byWords);
    TRTypesetterRelease(byUnits);
    TRTypesetterRelease(byBytes);
    TRTypesetterRelease(utf32);
    TRTypesetterRelease(utf16);
    TRTypesetterRelease(utf8);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testUnknownScriptsAndNotdef() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");

    /* Characters of scripts that the font has nothing for still get runs and metrics. */
    TRMutableTypesetterRef text = makeTestText(u"\u0627\u0644\u0639\u0631\u0628\u064A \u0939\u093F\u0928\u094D\u0926\u0940 \u4E2D\u6587", typeface, EmSize);
    TRTypesetterRef typesetter = create(text);

    assert(typesetter != nullptr);
    assert(runCount(typesetter) >= 3);
    for (size_t i = 0; i < runCount(typesetter); i++) {
        TextRunRef run = runAt(typesetter, i);
        assert(run->glyphCount > 0);
        assert(TextRunGetWidth(run) > 0.0f);
        assert(run->codeUnitEnd > run->codeUnitStart);
    }

    /* The runs cover the text exactly once. */
    assert(runAt(typesetter, 0)->codeUnitStart == 0);
    assert(runAt(typesetter, runCount(typesetter) - 1)->codeUnitEnd == TRTypesetterGetLength(text));

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testLanguageAndFeatureAttributes() {
    TRTypefaceRef regular = createTestTypeface("Roboto-Regular.abc.ttf");

    /* The language is a tag, which the name of a language gives. */
    assert(TRShapingEngineGetLanguageTagForName("ur-PK") == TRTagMake('U', 'R', 'D', ' '));
    assert(TRShapingEngineGetLanguageTagForName("tr") == TRTagMake('T', 'R', 'K', ' '));
    assert(TRShapingEngineGetLanguageTagForName(nullptr) == TRTagMake('d', 'f', 'l', 't'));

    TRMutableTypesetterRef text = makeTestText(u"abcabcabc", regular, EmSize);

    TRAttribute language = {};
    language.type = TRAttributeLanguage;
    language.value.language = TRTagMake('T', 'R', 'K', ' ');
    TRTypesetterSetAttribute(text, 3, 3, &language);

    TROpenTypeFeature smallCaps = { TRTagMake('s', 'm', 'c', 'p'), 1 };
    TRFontFeaturesRef features = TRFontFeaturesCreate(&smallCaps, 1);
    TRFontFeaturesRef sameFeatures = TRFontFeaturesCreate(&smallCaps, 1);
    assert(features != nullptr && sameFeatures != nullptr && features != sameFeatures);

    TRAttribute featureAttribute = {};
    featureAttribute.type = TRAttributeFontFeatures;
    featureAttribute.value.fontFeatures = features;
    TRTypesetterSetAttribute(text, 6, 1, &featureAttribute);

    /* A set that has the same settings as its neighbor is shaped together with it. */
    featureAttribute.value.fontFeatures = sameFeatures;
    TRTypesetterSetAttribute(text, 7, 2, &featureAttribute);

    /* The text keeps what it needs, so the sets can go. */
    TRFontFeaturesRelease(features);
    TRFontFeaturesRelease(sameFeatures);

    TRTypesetterRef typesetter = create(text);
    assert(typesetter != nullptr);
    assert(runCount(typesetter) == 3);
    assert(runAt(typesetter, 0)->codeUnitEnd == 3);
    assert(runAt(typesetter, 1)->codeUnitEnd == 6);
    assert(runAt(typesetter, 2)->codeUnitStart == 6 && runAt(typesetter, 2)->codeUnitEnd == 9);
    TRTypesetterRelease(typesetter);

    /* Another set of settings, or a different value, is a different run. */
    TROpenTypeFeature tabular[] = { { TRTagMake('t', 'n', 'u', 'm'), 1 } };
    TRFontFeaturesRef other = TRFontFeaturesCreate(tabular, 1);
    featureAttribute.value.fontFeatures = other;
    TRTypesetterSetAttribute(text, 8, 1, &featureAttribute);
    TRFontFeaturesRelease(other);

    typesetter = create(text);
    assert(runCount(typesetter) == 4);
    TRTypesetterRelease(typesetter);

    /* The default attributes can give them as well. */
    TRMutableTypesetterRef plain = makeTestText(u"abc", regular, EmSize);
    TRAttribute defaults[2] = {};
    defaults[0].type = TRAttributeLanguage;
    defaults[0].value.language = TRTagMake('E', 'N', 'G', ' ');
    TRFontFeaturesRef none = TRFontFeaturesCreate(nullptr, 0);
    assert(none != nullptr && TRFontFeaturesGetCount(none) == 0);
    defaults[1].type = TRAttributeFontFeatures;
    defaults[1].value.fontFeatures = none;
    typesetter = create(plain, defaults, 2);
    assert(typesetter != nullptr && runCount(typesetter) == 1);
    TRTypesetterRelease(typesetter);

    TRFontFeaturesRelease(none);
    TRTypesetterRelease(plain);
    TRTypesetterRelease(text);
    TRTypefaceRelease(regular);
}

void TypesetterTests::testRangesAreChecked() {
    const TRUInteger max = TRInvalidIndex;
    TRTypefaceRef regular = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abc abc", regular, EmSize);
    TRTypesetterRef typesetter = create(text);

    /* A range that is within the text is the line, up to the end of the text. */
    TRComposedLineRef line = TRTypesetterCreateSimpleLine(typesetter, 4, 3, 0.0f);
    assert(line != nullptr);
    assert(TRComposedLineGetStartIndex(line) == 4);
    assert(TRComposedLineGetEndIndex(line) == 7);
    TRComposedLineRelease(line);

    line = TRTypesetterCreateSimpleLine(typesetter, 2, 5, 10000.0f);
    assert(line != nullptr && TRComposedLineGetEndIndex(line) == 7);
    TRComposedLineRelease(line);

    line = TRTypesetterCreateJustifiedLine(typesetter, 0, 7, 1.0f, 10000.0f);
    assert(line != nullptr && TRComposedLineGetEndIndex(line) == 7);
    TRComposedLineRelease(line);

    /* Nothing is made of a range that is empty or is not within the text, however big it is. */
    assert(TRTypesetterCreateSimpleLine(typesetter, 4, 4, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 0, 8, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 7, 1, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 8, 1, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 99, 3, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 2, 0, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 0, max, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, max, max, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 2, max - 1, 0.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 9, 1, 100.0f) == nullptr);
    assert(TRTypesetterCreateSimpleLine(typesetter, 0, 9, 100.0f) == nullptr);
    assert(TRTypesetterCreateJustifiedLine(typesetter, 7, 1, 1.0f, 100.0f) == nullptr);
    assert(TRTypesetterCreateJustifiedLine(typesetter, 0, max, 1.0f, 100.0f) == nullptr);
    assert(TRTypesetterCreateTruncationToken(typesetter, 8, 1, TRTruncationPlaceEnd, nullptr, 0,
        TRStringEncodingUTF16) == nullptr);
    assert(TRTypesetterCreateTruncationToken(typesetter, 0, 99, TRTruncationPlaceEnd, nullptr, 0,
        TRStringEncodingUTF16) == nullptr);

    /* The encoding of a token that is given has to be known. */
    assert(TRTypesetterCreateTruncationToken(typesetter, 0, 7, TRTruncationPlaceEnd, u"...", 3,
        3) == nullptr);

    /* The encoding is not used if there is no token string, so it is not checked either. */
    TRComposedLineRef defaultToken = TRTypesetterCreateTruncationToken(typesetter, 0, 7,
        TRTruncationPlaceEnd, nullptr, 0, 3);
    assert(defaultToken != nullptr);
    TRComposedLineRelease(defaultToken);

    /* A truncated line needs its token, and its range is checked as well. */
    assert(TRTypesetterCreateTruncatedLine(typesetter, 0, 7, 1000.0f, TRBreakModeCharacter,
        TRTruncationPlaceEnd, nullptr) == nullptr);

    TRComposedLineRef token = TRTypesetterCreateTruncationToken(typesetter, 0, 7,
        TRTruncationPlaceEnd, nullptr, 0, TRStringEncodingUTF16);
    assert(token != nullptr);
    assert(TRTypesetterCreateTruncatedLine(typesetter, 0, 8, 3000.0f, TRBreakModeCharacter,
        TRTruncationPlaceEnd, token) == nullptr);
    line = TRTypesetterCreateTruncatedLine(typesetter, 0, 7, 3000.0f, TRBreakModeCharacter,
        TRTruncationPlaceEnd, token);
    assert(line != nullptr && TRComposedLineIsTruncated(line));
    TRComposedLineRelease(line);
    TRComposedLineRelease(token);

    /* There is no break to suggest in a range that is empty or is not within the text. */
    assert(TRTypesetterSuggestForwardBreak(typesetter, 99, 3, 1000.0f, TRBreakModeCharacter)
        == TRInvalidIndex);
    assert(TRTypesetterSuggestForwardBreak(typesetter, 3, 0, 1000.0f, TRBreakModeCharacter)
        == TRInvalidIndex);
    assert(TRTypesetterSuggestForwardBreak(typesetter, 0, max, 1000.0f, TRBreakModeLine)
        == TRInvalidIndex);
    assert(TRTypesetterSuggestBackwardBreak(typesetter, 99, 3, 1000.0f, TRBreakModeCharacter)
        == TRInvalidIndex);
    assert(TRTypesetterSuggestBackwardBreak(typesetter, 3, 0, 1000.0f, TRBreakModeCharacter)
        == TRInvalidIndex);
    assert(TRTypesetterSuggestBackwardBreak(typesetter, 5, 3, 1000.0f, TRBreakModeLine)
        == TRInvalidIndex);

    /* A range that is within the text breaks as it did. */
    assert(TRTypesetterSuggestForwardBreak(typesetter, 0, 7, 100000.0f, TRBreakModeLine) == 7);
    assert(TRTypesetterSuggestBackwardBreak(typesetter, 0, 7, 100000.0f, TRBreakModeLine) == 0);

    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);
    TRTypefaceRelease(regular);
}

#ifdef STANDALONE_TESTING

int main() {
    TypesetterTests tests;
    tests.run();

    return 0;
}

#endif

/* The shaped paragraph of a typesetter at an index, which stays alive until it is released. */
static ShapedParagraphRef retainParagraph(TRTypesetterRef typesetter, TRUInteger index) {
    ParagraphInfo paragraph;
    TextSourceGetParagraph(&typesetter->source, index, &paragraph);
    assert(paragraph.shaped != nullptr && paragraph.shaped->isShaped);

    return ShapedParagraphRetain(paragraph.shaped);
}

void TypesetterTests::testEditReshapesOnlyTouchedParagraph() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"ab\ncd\nef", typeface, EmSize);

    /* The records are held, so that a record that is replaced cannot give its address to the new one. */
    ShapedParagraphRef first = retainParagraph(text, 0);
    ShapedParagraphRef second = retainParagraph(text, 3);
    ShapedParagraphRef third = retainParagraph(text, 6);
    assert(first != second && second != third);

    const char16_t inserted[] = u"xyz";
    TRTypesetterInsertCodeUnits(text, 4, inserted, 3);

    ParagraphInfo paragraph;
    TextSourceGetParagraph(&text->source, 0, &paragraph);
    assert(paragraph.shaped == first);
    TextSourceGetParagraph(&text->source, 3, &paragraph);
    assert(paragraph.shaped != second && paragraph.shaped->isShaped);
    assert(paragraph.end - paragraph.start == 6);
    TextSourceGetParagraph(&text->source, 9, &paragraph);
    assert(paragraph.shaped == third);

    /* A change of a shaping attribute replaces the records of the paragraphs it covers. */
    ShapedParagraphRef shapedFirst = retainParagraph(text, 0);
    setTestFloat(text, 3, 1, TRAttributeTypeSize, 1024.0f);
    TextSourceGetParagraph(&text->source, 0, &paragraph);
    assert(paragraph.shaped == shapedFirst);
    TextSourceGetParagraph(&text->source, 3, &paragraph);
    assert(ArrayGetCount(&paragraph.shaped->runs) == 2);

    ShapedParagraphRelease(shapedFirst);
    ShapedParagraphRelease(first);
    ShapedParagraphRelease(second);
    ShapedParagraphRelease(third);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testEditsShiftUntouchedParagraphs() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"ab\nabc", typeface, EmSize);

    TRComposedLineRef before = TRTypesetterCreateSimpleLine(text, 3, 3, 0.0f);
    assert(before != nullptr);
    assert(TRComposedLineGetStartIndex(before) == 3 && TRComposedLineGetEndIndex(before) == 6);
    assert(TRComposedLineGetWidth(before) == A + B + C);

    /* An insertion before the second paragraph moves it without shaping it again. */
    ShapedParagraphRef second = retainParagraph(text, 3);
    const char16_t inserted[] = u"cc";
    TRTypesetterInsertCodeUnits(text, 0, inserted, 2);

    ParagraphInfo paragraph;
    TextSourceGetParagraph(&text->source, 5, &paragraph);
    assert(paragraph.start == 5 && paragraph.end == 8);
    assert(paragraph.shaped == second);

    TRComposedLineRef after = TRTypesetterCreateSimpleLine(text, 5, 3, 0.0f);
    assert(after != nullptr);
    assert(TRComposedLineGetStartIndex(after) == 5 && TRComposedLineGetEndIndex(after) == 8);
    assert(TRComposedLineGetWidth(after) == A + B + C);

    /* The run of the line keeps the indexes of the text it was made for. */
    TRGlyphRunRef glyphRun = TRComposedLineGetGlyphRun(after, 0);
    assert(TRGlyphRunGetStartIndex(glyphRun) == 5 && TRGlyphRunGetEndIndex(glyphRun) == 8);
    assert(TRGlyphRunGetClusterStart(glyphRun, 6) == 6 && TRGlyphRunGetClusterEnd(glyphRun, 6) == 7);

    /* The line made before is unaffected by the edit. */
    assert(TRComposedLineGetStartIndex(before) == 3 && TRComposedLineGetWidth(before) == A + B + C);
    glyphRun = TRComposedLineGetGlyphRun(before, 0);
    assert(TRGlyphRunGetClusterStart(glyphRun, 4) == 4);

    TRComposedLineRelease(after);
    TRComposedLineRelease(before);
    ShapedParagraphRelease(second);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testCopiesShareParagraphs() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRAttribute defaults[2] = {};
    defaults[0].type = TRAttributeTypeface;
    defaults[0].value.typeface = typeface;
    defaults[1].type = TRAttributeTypeSize;
    defaults[1].value.typeSize = EmSize;

    /* The typeface and the size are defaults, so text that is set later is shaped with them. */
    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults, 2);
    TRTypesetterAppendCodeUnits(text, u"ab\ncd", 5);
    TRTypesetterRef copy = TRTypesetterCreateCopy(text);
    TRMutableTypesetterRef mutableCopy = TRTypesetterCreateMutableCopy(copy);

    for (TRUInteger index = 0; index < 5; index += 3) {
        ParagraphInfo original;
        ParagraphInfo shared;
        ParagraphInfo editable;
        TextSourceGetParagraph(&text->source, index, &original);
        TextSourceGetParagraph(&copy->source, index, &shared);
        TextSourceGetParagraph(&mutableCopy->source, index, &editable);

        assert(original.shaped == shared.shaped && shared.shaped == editable.shaped);
    }

    /* Editing the source changes neither the copy nor the copy of the copy. */
    ShapedParagraphRef second = retainParagraph(copy, 3);
    const char16_t inserted[] = u"abc";
    TRTypesetterInsertCodeUnits(text, 4, inserted, 3);

    assert(TRTypesetterGetLength(copy) == 5 && TRTypesetterGetLength(text) == 8);
    ParagraphInfo paragraph;
    TextSourceGetParagraph(&copy->source, 3, &paragraph);
    assert(paragraph.shaped == second);

    TRComposedLineRef line = TRTypesetterCreateSimpleLine(copy, 3, 2, 0.0f);
    assert(line != nullptr && TRComposedLineGetEndIndex(line) == 5);
    TRComposedLineRelease(line);

    /* The mutable copy shapes what it gets with the default attributes of the source. */
    TRTypesetterSetCodeUnits(mutableCopy, u"ba", 2);
    line = TRTypesetterCreateSimpleLine(mutableCopy, 0, 2, 0.0f);
    assert(line != nullptr && TRComposedLineGetWidth(line) == A + B);
    TRComposedLineRelease(line);

    ShapedParagraphRelease(second);
    TRTypesetterRelease(mutableCopy);
    TRTypesetterRelease(copy);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testEditingBatch() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRAttribute defaults[2] = {};
    defaults[0].type = TRAttributeTypeface;
    defaults[0].value.typeface = typeface;
    defaults[1].type = TRAttributeTypeSize;
    defaults[1].value.typeSize = EmSize;

    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults, 2);
    TRTypefaceRelease(typeface);

    /* The defaults are kept by the typesetter, so the text can be shaped without any attribute. */
    TRTypesetterBeginEditing(text);
    TRTypesetterAppendCodeUnits(text, u"ab", 2);
    TRTypesetterAppendCodeUnits(text, u"\nc", 2);

    /* Nothing is available in the middle of a batch, and nothing can be copied either. */
    assert(TRTypesetterCreateSimpleLine(text, 0, 2, 0.0f) == nullptr);
    assert(TRTypesetterSuggestForwardBreak(text, 0, 2, 100.0f, TRBreakModeLine) == TRInvalidIndex);
    assert(TRTypesetterCreateCopy(text) == nullptr);

    /* The attributes are set in the batch, and what they change is shaped when it ends. */
    TRAttribute size = {};
    size.type = TRAttributeTypeSize;
    size.value.typeSize = 1024.0f;
    assert(TRTypesetterSetAttribute(text, 0, 2, &size));
    assert(TRTypesetterRemoveAttribute(text, 0, 2, TRAttributeTypeSize));
    assert(TRTypesetterSetAttribute(text, 0, 2, &size));

    TRTypesetterEndEditing(text);

    TRComposedLineRef line = TRTypesetterCreateSimpleLine(text, 0, 2, 0.0f);
    assert(line != nullptr && TRComposedLineGetWidth(line) == (A + B) / 2.0f);
    TRComposedLineRelease(line);
    assert(paragraphsOf(text).size() == 2);

    /* The attributes of a batch go along with the edits that are made in it, in any order. */
    TRTypesetterBeginEditing(text);
    assert(TRTypesetterSetAttribute(text, 0, 4, &size));
    TRTypesetterAppendCodeUnits(text, u"\nab", 3);
    assert(TRTypesetterSetAttribute(text, 3, 4, &size));
    assert(TRTypesetterRemoveAttribute(text, 4, 2, TRAttributeTypeSize));
    TRTypesetterEndEditing(text);

    assert(paragraphsOf(text).size() == 3);
    line = TRTypesetterCreateSimpleLine(text, 0, 2, 0.0f);
    assert(line != nullptr && TRComposedLineGetWidth(line) == (A + B) / 2.0f);
    TRComposedLineRelease(line);

    TRTypesetterRelease(text);
}

void TypesetterTests::testLaterParagraphsMatchTheFirst() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"a b c\na b c", typeface, EmSize);

    /* The same line gets the same justified width in the second paragraph as in the first one. */
    TRComposedLineRef first = TRTypesetterCreateJustifiedLine(text, 0, 5, 1.0f, 4000.0f);
    TRComposedLineRef second = TRTypesetterCreateJustifiedLine(text, 6, 5, 1.0f, 4000.0f);
    assert(first != nullptr && second != nullptr);
    assert(TRComposedLineGetWidth(first) == TRComposedLineGetWidth(second));

    TRGlyphRunRef firstRun = TRComposedLineGetGlyphRun(first, 0);
    TRGlyphRunRef secondRun = TRComposedLineGetGlyphRun(second, 0);
    assert(TRGlyphRunGetGlyphCount(firstRun) == TRGlyphRunGetGlyphCount(secondRun));
    for (TRUInteger i = 0; i < TRGlyphRunGetGlyphCount(firstRun); i++) {
        assert(TRGlyphRunGetGlyphAdvancesPtr(firstRun)[i] == TRGlyphRunGetGlyphAdvancesPtr(secondRun)[i]);
    }

    TRComposedLineRelease(second);
    TRComposedLineRelease(first);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testHelpersCrossParagraphs() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"ab\ncd", typeface, EmSize);

    /* A break never leaves the paragraph that the range starts in. */
    assert(TRTypesetterSuggestForwardBreak(text, 0, 5, 100000.0f, TRBreakModeLine) == 3);
    assert(TRTypesetterSuggestBackwardBreak(text, 0, 5, 100000.0f, TRBreakModeLine) == 3);

    /* The measure and the cursors go on into the next paragraph. */
    assert(TextSourceMeasureRange(&text->source, 1, 4)
           == TextSourceMeasureRange(&text->source, 1, 3)
              + TextSourceMeasureRange(&text->source, 3, 4));
    RunCursor cursor;
    assert(TextSourceFindRun(&text->source, 4, &cursor));
    assert(cursor.start == 3 && cursor.paragraph.start == 3);
    assert(TextSourceMoveToPreviousRun(&text->source, &cursor));
    assert(cursor.end == 3 && cursor.paragraph.start == 0);
    assert(!TextSourceMoveToPreviousRun(&text->source, &cursor));
    assert(TextSourceMoveToNextRun(&text->source, &cursor) && cursor.start == 3);
    assert(!TextSourceMoveToNextRun(&text->source, &cursor));

    TRTypesetterRelease(text);

    text = makeTestText(u" \n a", typeface, EmSize);
    assert(TextSourceGetLeadingWhitespaceEnd(&text->source, 0, 4) == 3);
    assert(TextSourceGetTrailingWhitespaceStart(&text->source, 0, 3) == 0);
    assert(TextSourceFindWhitespace(&text->source, 2, 4) == 2);
    assert(TextSourceGetTrailingWhitespaceStart(&text->source, 0, 4) == 4);

    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

/* ---------- Equality ---------- */

static TRAttribute makeAttribute(TRAttributeType type) {
    TRAttribute attribute = {};
    attribute.type = type;

    return attribute;
}

static TRAttribute floatAttribute(TRAttributeType type, TRFloat TRAttributeValue::*member,
    TRFloat value) {
    TRAttribute attribute = makeAttribute(type);
    attribute.value.*member = value;

    return attribute;
}

/* Compares in both directions, which MUST give the same answer. */
static bool isEqual(TRTypesetterRef first, TRTypesetterRef second) {
    TRBoolean result = TRTypesetterIsEqual(first, second);
    assert(TRTypesetterIsEqual(second, first) == result);

    return result == TRTrue;
}

/* A text of two paragraphs that has an attribute on a range of it. */
static TRMutableTypesetterRef makeAttributedText(const TRAttribute &attribute,
    TRUInteger index = 0, TRUInteger length = 2) {
    TRMutableTypesetterRef text = makeTestText(u"ab c\ndef");
    assert(TRTypesetterSetAttribute(text, index, length, &attribute));

    return text;
}

void TypesetterTests::testEqualContent() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRAttribute defaults = makeAttribute(TRAttributeTypeface);
    defaults.value.typeface = typeface;

    TRTypesetterRef first = TRTypesetterCreate(u"abc\nab", 6, TRStringEncodingUTF16, &defaults, 1);
    TRTypesetterRef second = TRTypesetterCreate(u"abc\nab", 6, TRStringEncodingUTF16, &defaults, 1);
    assert(first != nullptr && second != nullptr && first != second);

    assert(isEqual(first, first));
    assert(isEqual(first, second));
    assert(isEqual(nullptr, nullptr));
    assert(!isEqual(first, nullptr));

    /* A mutable typesetter with the same content is equal to an immutable one. */
    TRMutableTypesetterRef copy = TRTypesetterCreateMutableCopy(first);
    assert(isEqual(first, copy));

    TRTypesetterRef empty = TRTypesetterCreate(nullptr, 0, TRStringEncodingUTF16, &defaults, 1);
    TRMutableTypesetterRef mutableEmpty = TRTypesetterCreateMutable(TRStringEncodingUTF16,
        &defaults, 1);
    assert(isEqual(empty, mutableEmpty));
    assert(!isEqual(empty, first));

    /* A typesetter whose text was all deleted is as good as a new one. */
    TRTypesetterDeleteCodeUnits(copy, 0, 6);
    assert(isEqual(empty, copy));

    TRTypesetterRelease(mutableEmpty);
    TRTypesetterRelease(empty);
    TRTypesetterRelease(copy);
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testUnequalText() {
    TRTypesetterRef base = TRTypesetterCreate(u"abc", 3, TRStringEncodingUTF16, nullptr, 0);
    TRTypesetterRef changed = TRTypesetterCreate(u"abd", 3, TRStringEncodingUTF16, nullptr, 0);
    TRTypesetterRef shorter = TRTypesetterCreate(u"ab", 2, TRStringEncodingUTF16, nullptr, 0);
    TRTypesetterRef utf8 = TRTypesetterCreate("abc", 3, TRStringEncodingUTF8, nullptr, 0);
    TRTypesetterRef utf32 = TRTypesetterCreate(U"abc", 3, TRStringEncodingUTF32, nullptr, 0);

    assert(!isEqual(base, changed));
    assert(!isEqual(base, shorter));
    assert(!isEqual(base, utf8));
    assert(!isEqual(base, utf32));

    TRTypesetterRelease(utf32);
    TRTypesetterRelease(utf8);
    TRTypesetterRelease(shorter);
    TRTypesetterRelease(changed);
    TRTypesetterRelease(base);
}

void TypesetterTests::testUnequalAttributes() {
    /* The same font that is loaded twice gives two typefaces. */
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRTypefaceRef reloaded = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    TRReplacementRef replacement = createReplacement(&state, false);
    TRReplacementRef otherReplacement = createReplacement(&state, false);
    TROpenTypeFeature smallCaps = { TRTagMake('s', 'm', 'c', 'p'), 1 };
    TROpenTypeFeature tabular = { TRTagMake('t', 'n', 'u', 'm'), 1 };
    TRFontFeaturesRef features = TRFontFeaturesCreate(&smallCaps, 1);
    TRFontFeaturesRef otherFeatures = TRFontFeaturesCreate(&tabular, 1);
    int firstData = 0;
    int secondData = 0;
    vector<pair<TRAttribute, TRAttribute>> pairs;

    auto addPair = [&pairs](TRAttributeType type, auto member, auto value, auto otherValue) {
        TRAttribute attribute = makeAttribute(type);
        TRAttribute other = makeAttribute(type);
        attribute.value.*member = value;
        other.value.*member = otherValue;
        pairs.push_back({ attribute, other });
    };
    auto addFloats = [&addPair](TRAttributeType type, TRFloat TRAttributeValue::*member) {
        addPair(type, member, 1.0f, 2.0f);
    };

    addPair(TRAttributeTypeface, &TRAttributeValue::typeface, typeface, reloaded);
    addFloats(TRAttributeTypeSize, &TRAttributeValue::typeSize);
    addFloats(TRAttributeScaleX, &TRAttributeValue::scaleX);
    addFloats(TRAttributeScaleY, &TRAttributeValue::scaleY);
    addFloats(TRAttributeBaselineOffset, &TRAttributeValue::baselineOffset);
    addFloats(TRAttributeObliqueness, &TRAttributeValue::obliqueness);
    addPair(TRAttributeReplacement, &TRAttributeValue::replacement, replacement, otherReplacement);
    addPair(TRAttributeForegroundColor, &TRAttributeValue::foregroundColor, 1u, 2u);
    addPair(TRAttributeBackgroundColor, &TRAttributeValue::backgroundColor, 1u, 2u);
    addPair(TRAttributeUnderline, &TRAttributeValue::underline, TRBoolean(TRTrue),
        TRBoolean(TRFalse));
    addPair(TRAttributeStrikethrough, &TRAttributeValue::strikethrough, TRBoolean(TRTrue),
        TRBoolean(TRFalse));
    addPair(TRAttributeDecorationColor, &TRAttributeValue::decorationColor, 1u, 2u);
    addPair(TRAttributeUserData, &TRAttributeValue::userData,
        static_cast<const void *>(&firstData), static_cast<const void *>(&secondData));
    addPair(TRAttributeLanguage, &TRAttributeValue::language, TRTagMake('U', 'R', 'D', ' '),
        TRTagMake('E', 'N', 'G', ' '));
    addPair(TRAttributeFontFeatures, &TRAttributeValue::fontFeatures, features, otherFeatures);
    addPair(TRAttributeTextAlignment, &TRAttributeValue::textAlignment,
        TRTextAlignment(TRTextAlignmentLeft), TRTextAlignment(TRTextAlignmentCenter));
    addFloats(TRAttributeFirstLineHeadIndent, &TRAttributeValue::firstLineHeadIndent);
    addFloats(TRAttributeHeadIndent, &TRAttributeValue::headIndent);
    addFloats(TRAttributeTailIndent, &TRAttributeValue::tailIndent);
    addPair(TRAttributeFirstIndentLineCount, &TRAttributeValue::firstIndentLineCount,
        TRUInteger(1), TRUInteger(2));
    addFloats(TRAttributeParagraphSpacingBefore, &TRAttributeValue::paragraphSpacingBefore);
    addFloats(TRAttributeParagraphSpacing, &TRAttributeValue::paragraphSpacing);
    addFloats(TRAttributeLineHeightMultiple, &TRAttributeValue::lineHeightMultiple);
    addFloats(TRAttributeMinimumLineHeight, &TRAttributeValue::minimumLineHeight);
    addFloats(TRAttributeMaximumLineHeight, &TRAttributeValue::maximumLineHeight);
    addFloats(TRAttributeLineSpacing, &TRAttributeValue::lineSpacing);

    /* Every type of attribute is covered. */
    assert(pairs.size() == TRAttributeDecorationColor
                           + (TRAttributeLineSpacing - TRAttributeTextAlignment + 1));

    TRMutableTypesetterRef plain = makeTestText(u"ab c\ndef");

    for (const auto &values : pairs) {
        TRMutableTypesetterRef first = makeAttributedText(values.first);
        TRMutableTypesetterRef same = makeAttributedText(values.first);
        TRMutableTypesetterRef other = makeAttributedText(values.second);

        assert(isEqual(first, same));
        assert(!isEqual(first, other));
        assert(!isEqual(first, plain));

        TRTypesetterRelease(other);
        TRTypesetterRelease(same);
        TRTypesetterRelease(first);
    }

    /* Font features are compared by their settings, not by pointer. */
    TRFontFeaturesRef sameFeatures = TRFontFeaturesCreate(&smallCaps, 1);
    TRAttribute attribute = makeAttribute(TRAttributeFontFeatures);
    attribute.value.fontFeatures = features;
    TRMutableTypesetterRef first = makeAttributedText(attribute);
    attribute.value.fontFeatures = sameFeatures;
    TRMutableTypesetterRef second = makeAttributedText(attribute);
    assert(isEqual(first, second));
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);

    /* A NaN is not equal to another one, but a typesetter is equal to itself. */
    attribute = floatAttribute(TRAttributeHeadIndent, &TRAttributeValue::headIndent,
        numeric_limits<TRFloat>::quiet_NaN());
    first = makeAttributedText(attribute);
    second = makeAttributedText(attribute);
    assert(isEqual(first, first));
    assert(!isEqual(first, second));
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);

    TRTypesetterRelease(plain);
    TRFontFeaturesRelease(sameFeatures);
    TRFontFeaturesRelease(otherFeatures);
    TRFontFeaturesRelease(features);
    TRReplacementRelease(otherReplacement);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(reloaded);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testAttributeRanges() {
    TRAttribute color = makeAttribute(TRAttributeForegroundColor);
    color.value.foregroundColor = 7;
    TRAttribute scale = floatAttribute(TRAttributeScaleX, &TRAttributeValue::scaleX, 2.0f);

    TRMutableTypesetterRef whole = makeAttributedText(color, 0, 4);
    TRTypesetterSetAttribute(whole, 1, 2, &scale);

    /* The same value on another range is not equal. */
    TRMutableTypesetterRef moved = makeAttributedText(color, 1, 4);
    TRTypesetterSetAttribute(moved, 1, 2, &scale);
    assert(!isEqual(whole, moved));

    /* The order of the changes and the pieces that they are made in do not matter. */
    TRMutableTypesetterRef pieces = makeAttributedText(scale, 2, 1);
    TRTypesetterSetAttribute(pieces, 3, 1, &color);
    TRTypesetterSetAttribute(pieces, 0, 1, &color);
    TRTypesetterSetAttribute(pieces, 1, 1, &scale);
    TRTypesetterSetAttribute(pieces, 1, 2, &color);
    assert(isEqual(whole, pieces));

    /* A paragraph attribute covers its whole paragraph, whichever part of it it is set on. */
    TRAttribute indent = floatAttribute(TRAttributeHeadIndent, &TRAttributeValue::headIndent, 4.0f);
    TRMutableTypesetterRef atStart = makeAttributedText(indent, 0, 1);
    TRMutableTypesetterRef atEnd = makeAttributedText(indent, 3, 1);
    TRMutableTypesetterRef onSecond = makeAttributedText(indent, 5, 1);
    assert(isEqual(atStart, atEnd));
    assert(!isEqual(atStart, onSecond));

    /* A value that is set is not equal to none, even if it is the one that is used without it. */
    TRMutableTypesetterRef plain = makeTestText(u"ab c\ndef");
    TRMutableTypesetterRef unscaled = makeAttributedText(
        floatAttribute(TRAttributeScaleX, &TRAttributeValue::scaleX, 1.0f));
    assert(!isEqual(plain, unscaled));

    TRTypesetterRemoveAttribute(unscaled, 0, 2, TRAttributeScaleX);
    assert(isEqual(plain, unscaled));

    TRTypesetterRelease(unscaled);
    TRTypesetterRelease(plain);
    TRTypesetterRelease(onSecond);
    TRTypesetterRelease(atEnd);
    TRTypesetterRelease(atStart);
    TRTypesetterRelease(pieces);
    TRTypesetterRelease(moved);
    TRTypesetterRelease(whole);
}

static TRTypesetterRef createWithDefaults(const vector<TRAttribute> &defaults) {
    TRTypesetterRef typesetter = TRTypesetterCreate(u"abc", 3, TRStringEncodingUTF16,
        defaults.data(), defaults.size());
    assert(typesetter != nullptr);

    return typesetter;
}

void TypesetterTests::testEqualityOfDefaults() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRTypefaceRef reloaded = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    TRReplacementRef replacement = createReplacement(&state, false);
    TROpenTypeFeature smallCaps = { TRTagMake('s', 'm', 'c', 'p'), 1 };
    TRFontFeaturesRef features = TRFontFeaturesCreate(&smallCaps, 1);
    TRFontFeaturesRef sameFeatures = TRFontFeaturesCreate(&smallCaps, 1);

    TRAttribute typefaceDefault = makeAttribute(TRAttributeTypeface);
    typefaceDefault.value.typeface = typeface;
    TRAttribute reloadedDefault = makeAttribute(TRAttributeTypeface);
    reloadedDefault.value.typeface = reloaded;
    TRAttribute replacementDefault = makeAttribute(TRAttributeReplacement);
    replacementDefault.value.replacement = replacement;
    TRAttribute languageDefault = makeAttribute(TRAttributeLanguage);
    languageDefault.value.language = TRTagMake('U', 'R', 'D', ' ');
    TRAttribute featuresDefault = makeAttribute(TRAttributeFontFeatures);
    featuresDefault.value.fontFeatures = features;

    TRAttribute colorDefault = makeAttribute(TRAttributeForegroundColor);
    colorDefault.value.foregroundColor = 7;

    /* Each of these changes something of the defaults. */
    const vector<TRAttribute> changes = {
        reloadedDefault,
        floatAttribute(TRAttributeTypeSize, &TRAttributeValue::typeSize, 20.0f),
        floatAttribute(TRAttributeBaselineOffset, &TRAttributeValue::baselineOffset, 2.0f),
        floatAttribute(TRAttributeObliqueness, &TRAttributeValue::obliqueness, 0.5f),
        floatAttribute(TRAttributeScaleX, &TRAttributeValue::scaleX, 2.0f),
        floatAttribute(TRAttributeScaleY, &TRAttributeValue::scaleY, 2.0f),
        replacementDefault,
        languageDefault,
        featuresDefault,
        floatAttribute(TRAttributeHeadIndent, &TRAttributeValue::headIndent, 2.0f),
        colorDefault
    };

    TRTypesetterRef base = createWithDefaults({ typefaceDefault });

    for (const TRAttribute &change : changes) {
        TRTypesetterRef first = createWithDefaults({ typefaceDefault, change });
        TRTypesetterRef second = createWithDefaults({ typefaceDefault, change });

        assert(isEqual(first, second));
        assert(!isEqual(base, first));

        TRTypesetterRelease(second);
        TRTypesetterRelease(first);
    }

    /* Font features are compared by their settings. */
    TRTypesetterRef first = createWithDefaults({ featuresDefault });
    featuresDefault.value.fontFeatures = sameFeatures;
    TRTypesetterRef second = createWithDefaults({ featuresDefault });
    assert(isEqual(first, second));
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);

    /* Features with no settings are not the same as no features. */
    TRFontFeaturesRef noSettings = TRFontFeaturesCreate(nullptr, 0);
    featuresDefault.value.fontFeatures = noSettings;
    first = createWithDefaults({ typefaceDefault, featuresDefault });
    assert(!isEqual(base, first));
    TRTypesetterRelease(first);
    TRFontFeaturesRelease(noSettings);

    /* A default that is the value used without one changes nothing, and neither does no value. */
    TRAttribute noReplacement = makeAttribute(TRAttributeReplacement);
    noReplacement.value.replacement = nullptr;
    first = createWithDefaults({ typefaceDefault, replacementDefault, noReplacement,
        floatAttribute(TRAttributeTypeSize, &TRAttributeValue::typeSize, 16.0f),
        floatAttribute(TRAttributeScaleX, &TRAttributeValue::scaleX, 1.0f) });
    assert(isEqual(base, first));
    TRTypesetterRelease(first);

    first = createWithDefaults({ typefaceDefault,
        floatAttribute(TRAttributeTypeSize, &TRAttributeValue::typeSize, -5.0f) });
    second = createWithDefaults({ typefaceDefault,
        floatAttribute(TRAttributeTypeSize, &TRAttributeValue::typeSize, 0.0f) });
    assert(isEqual(first, second));
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);

    /* A NaN default is only equal between a typesetter and its copies, which share the defaults,
     * while a NaN value of a text is not equal to that of a copy. */
    const TRAttribute nanSize = floatAttribute(TRAttributeTypeSize, &TRAttributeValue::typeSize,
        numeric_limits<TRFloat>::quiet_NaN());
    first = createWithDefaults({ typefaceDefault, nanSize });
    second = createWithDefaults({ typefaceDefault, nanSize });
    TRTypesetterRef copy = TRTypesetterCreateCopy(first);
    assert(isEqual(first, copy));
    assert(!isEqual(first, second));
    TRTypesetterRelease(copy);

    TRMutableTypesetterRef text = TRTypesetterCreateMutableCopy(base);
    TRTypesetterSetCodeUnits(text, u"abc", 3);
    assert(TRTypesetterSetAttribute(text, 0, 3, &nanSize));
    copy = TRTypesetterCreateCopy(text);
    assert(isEqual(text, text));
    assert(!isEqual(text, copy));
    TRTypesetterRelease(copy);
    TRTypesetterRelease(text);
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);

    TRTypesetterRelease(base);
    TRFontFeaturesRelease(sameFeatures);
    TRFontFeaturesRelease(features);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(reloaded);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testDefaultsInSheenBidiText() {
    TRAttribute defaults[2] = {};
    defaults[0].type = TRAttributeTypeSize;
    defaults[0].value.typeSize = 20.0f;
    defaults[1].type = TRAttributeForegroundColor;
    defaults[1].value.foregroundColor = 7;

    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults, 2);
    assert(TRTypesetterAppendCodeUnits(text, u"abcd", 4));
    assert(TRTypesetterSetAttribute(text, 1, 1, &defaults[0]));

    /* The queries of SheenBidi report the defaults, and a set value that equals one merges. */
    SBTextRef sbText = TRTypesetterGetSheenBidiText(text);
    SBAttributeListRef list = SBAttributeListCreate();
    assert(SBTextGetRunInfo(sbText, 0, 4, SBTextRunBoundaryAttribute, nullptr, nullptr, nullptr,
        list) == 4);
    /* The two defaults that are given, and the five other values that are used without one. */
    assert(SBAttributeListGetCount(list) == 7);
    SBAttributeListRelease(list);

    /* The attributes of the typesetter are the set ones, so a set value ends their run. */
    const TRUInteger lengths[] = { 1, 1, 2 };
    const TRUInteger counts[] = { 0, 1, 0 };
    TRUInteger index = 0;

    for (size_t i = 0; i < 3; i++) {
        TRUInteger length = 0;
        TRAttributeListRef attributes = TRTypesetterCopyAttributes(text, index, &length);

        assert(length == lengths[i]);
        assert(TRAttributeListGetCount(attributes) == counts[i]);
        TRAttributeListRelease(attributes);
        index += length;
    }

    TRTypesetterRelease(text);
}

void TypesetterTests::testEqualityAcrossEdits() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRMutableTypesetterRef text = makeTestText(u"abc\nab", typeface, EmSize);
    TRMutableTypesetterRef copy = TRTypesetterCreateMutableCopy(text);
    TRAttribute color = makeAttribute(TRAttributeForegroundColor);
    color.value.foregroundColor = 7;

    assert(isEqual(text, copy));

    TRTypesetterAppendCodeUnits(copy, u"c", 1);
    assert(!isEqual(text, copy));
    TRTypesetterDeleteCodeUnits(copy, 6, 1);
    assert(isEqual(text, copy));

    /* A batch of edits can be compared while it is open. */
    TRTypesetterBeginEditing(copy);
    assert(isEqual(text, copy));

    TRTypesetterSetAttribute(copy, 1, 2, &color);
    assert(!isEqual(text, copy));
    TRTypesetterRemoveAttribute(copy, 1, 2, TRAttributeForegroundColor);
    assert(isEqual(text, copy));

    TRTypesetterReplaceCodeUnits(copy, 0, 1, u"x", 1);
    assert(!isEqual(text, copy));
    TRTypesetterReplaceCodeUnits(copy, 0, 1, u"a", 1);
    assert(isEqual(text, copy));

    TRTypesetterEndEditing(copy);
    assert(isEqual(text, copy));

    TRTypesetterRelease(copy);
    TRTypesetterRelease(text);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testNullObjectValues() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    TRReplacementRef replacement = createReplacement(&state, false);
    TROpenTypeFeature smallCaps = { TRTagMake('s', 'm', 'c', 'p'), 1 };
    TRFontFeaturesRef features = TRFontFeaturesCreate(&smallCaps, 1);

    TRMutableTypesetterRef text = makeTestText(u"abc", typeface, EmSize);
    TRAttribute attribute = makeAttribute(TRAttributeReplacement);
    attribute.value.replacement = replacement;
    assert(TRTypesetterSetAttribute(text, 1, 1, &attribute));
    attribute = makeAttribute(TRAttributeFontFeatures);
    attribute.value.fontFeatures = features;
    assert(TRTypesetterSetAttribute(text, 0, 3, &attribute));

    TRTypesetterRef original = TRTypesetterCreateCopy(text);
    const TRAttributeType types[] = {
        TRAttributeTypeface, TRAttributeReplacement, TRAttributeFontFeatures
    };

    for (TRAttributeType type : types) {
        TRAttribute none = makeAttribute(type);

        assert(!TRTypesetterSetAttribute(text, 0, 3, &none));
        assert(!TRTypesetterSetAttribute(text, 1, 0, &none));
        assert(isEqual(original, text));

        TRTypesetterBeginEditing(text);
        assert(!TRTypesetterSetAttribute(text, 0, 3, &none));
        TRTypesetterEndEditing(text);
        assert(isEqual(original, text));
    }

    TRTypesetterRelease(original);
    TRTypesetterRelease(text);
    TRFontFeaturesRelease(features);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testEqualityOfEditedTexts() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    TRReplacementRef replacement = createReplacement(&state, false);
    TRAttribute defaults = makeAttribute(TRAttributeTypeface);
    defaults.value.typeface = typeface;

    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, &defaults, 1);

    /* The one that is built from the attributes of the text has the same content. */
    auto check = [&]() {
        TRTypesetterRef rebuilt = create(text, &defaults, 1);
        assert(isEqual(text, rebuilt));
        TRTypesetterRelease(rebuilt);
    };

    TRAttribute color = makeAttribute(TRAttributeForegroundColor);
    color.value.foregroundColor = 7;
    TRAttribute replaced = makeAttribute(TRAttributeReplacement);
    replaced.value.replacement = replacement;

    assert(TRTypesetterSetCodeUnits(text, u"abc abc\nabc abc\nabc", 19));
    check();
    assert(TRTypesetterSetAttribute(text, 2, 9, &color));
    check();
    setTestFloat(text, 0, 5, TRAttributeTypeSize, 20.0f);
    setTestFloat(text, 9, 1, TRAttributeHeadIndent, 5.0f);
    check();
    assert(TRTypesetterSetAttribute(text, 12, 3, &replaced));
    check();
    assert(TRTypesetterInsertCodeUnits(text, 4, u"x\ny", 3));
    check();
    assert(TRTypesetterDeleteCodeUnits(text, 9, 4));
    check();
    assert(TRTypesetterReplaceCodeUnits(text, 0, 3, u"cb", 2));
    check();
    assert(TRTypesetterRemoveAttribute(text, 3, 5, TRAttributeForegroundColor));
    check();
    TRTypesetterBeginEditing(text);
    setTestFloat(text, 1, 6, TRAttributeTypeSize, 20.0f);
    assert(TRTypesetterAppendCodeUnits(text, u"\nab", 3));
    TRTypesetterEndEditing(text);
    check();

    TRTypesetterRelease(text);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(typeface);
}

void TypesetterTests::testRetainCounts() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    ReplacementState state;
    state.width = 50.0f;
    TRReplacementRef replacement = createReplacement(&state, false);
    TROpenTypeFeature smallCaps = { TRTagMake('s', 'm', 'c', 'p'), 1 };
    TRFontFeaturesRef features = TRFontFeaturesCreate(&smallCaps, 1);

    TRAttribute defaults[3] = {
        makeAttribute(TRAttributeTypeface),
        makeAttribute(TRAttributeFontFeatures),
        makeAttribute(TRAttributeReplacement)
    };
    defaults[0].value.typeface = typeface;
    defaults[1].value.fontFeatures = features;
    defaults[2].value.replacement = replacement;

    auto checkReleased = [&]() {
        assert(AtomicUIntLoad(&typeface->_base.retainCount) == 1);
        assert(AtomicUIntLoad(&replacement->_base.retainCount) == 1);
        assert(AtomicUIntLoad(&features->_base.retainCount) == 1);
    };

    /* As defaults, and as the values of a text too. */
    for (TRUInteger defaultCount : { 3, 2 }) {
        TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults,
            defaultCount);
        TRTypesetterSetCodeUnits(text, u"abc abc abc", 11);
        assert(TRTypesetterSetAttribute(text, 0, 2, &defaults[0]));
        assert(TRTypesetterSetAttribute(text, 2, 2, &defaults[1]));
        assert(TRTypesetterSetAttribute(text, 8, 2, &defaults[2]));

        TRTypesetterRef copy = TRTypesetterCreateCopy(text);
        TRMutableTypesetterRef mutableCopy = TRTypesetterCreateMutableCopy(text);
        TRTypesetterRelease(text);
        assert(TRTypesetterDeleteCodeUnits(mutableCopy, 1, 3));

        TRComposedLineRef line = TRTypesetterCreateSimpleLine(copy, 0, 11, 0.0f);
        TRComposedLineRef token = TRTypesetterCreateTruncationToken(copy, 0, 11,
            TRTruncationPlaceEnd, nullptr, 0, TRStringEncodingUTF16);
        TRComposedLineRef truncated = TRTypesetterCreateTruncatedLine(copy, 0, 11,
            TRComposedLineGetWidth(line) / 2.0f, TRBreakModeCharacter, TRTruncationPlaceEnd,
            token);
        TRComposedLineRef justified = TRTypesetterCreateJustifiedLine(copy, 0, 11, 1.0f,
            TRComposedLineGetWidth(line) * 2.0f);
        assert(line != nullptr && token != nullptr && truncated != nullptr && justified != nullptr);

        TRTypesetterRelease(mutableCopy);
        TRTypesetterRelease(copy);
        assert(AtomicUIntLoad(&typeface->_base.retainCount) > 1);

        TRComposedLineRelease(justified);
        TRComposedLineRelease(truncated);
        TRComposedLineRelease(token);
        TRComposedLineRelease(line);
        checkReleased();
    }

    TRFontFeaturesRelease(features);
    TRReplacementRelease(replacement);
    TRTypefaceRelease(typeface);
}
