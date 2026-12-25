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
#include <iostream>
#include <string>
#include <vector>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRComposedFrame.h>
#include <Tehreer/TRComposedLine.h>
#include <Tehreer/TRFrameResolver.h>
#include <Tehreer/TRTypesetter.h>

#include "TestText.h"
#include "TestTypeface.h"

#include "FrameTests.h"

using namespace std;
using namespace Tehreer;

static TRFloat lineTop(TRComposedLineRef line) {
    return TRComposedLineGetOrigin(line).y - TRComposedLineGetAscent(line);
}

static TRFloat lineBottom(TRComposedLineRef line) {
    return TRComposedLineGetOrigin(line).y + TRComposedLineGetDescent(line)
         + TRComposedLineGetLeading(line);
}

static TRSize makeSize(TRFloat width, TRFloat height)
{
    TRSize size = { width, height };

    return size;
}

void FrameTests::run() {
    testSingleLine();
    testFitting();
    testWrapping();
    testFrameRange();
    testHeightLimit();
    testMaxLines();
    testTruncation();
    testTruncationAcrossParagraphs();
    testAlignments();
    testIndents();
    testParagraphSpacing();
    testLineHeights();
    testDefaultParagraphStyles();
    testJustification();
    testJustificationWithNaNLevel();
    testJustificationWithTailIndent();
    testRightToLeft();
    testIndexOfLine();
    testClusterStartAtPosition();
    testSelection();
    testSelectionIsClipped();
    testSelectionPaddingFollowsEachLine();
    testTruncatedSelection();
    testRangesAreChecked();
    testFramesOutliveResolver();
}

/*
 * In the test font, the glyphs 'a', 'b' and 'c' are 1114, 1149 and 1072 units wide, and every other
 * character, including the space, shows the notdef glyph that is 908 units wide. At a point size of
 * 2048 these are the widths as they are, with an ascent of 1900 and a descent of 500.
 */
constexpr TRFloat EmSize = 2048.0f;
constexpr TRFloat A = 1114.0f;
constexpr TRFloat B = 1149.0f;
constexpr TRFloat C = 1072.0f;
constexpr TRFloat Notdef = 908.0f;
constexpr TRFloat Ascent = 1900.0f;
constexpr TRFloat Height = 2400.0f;

static bool isNear(TRFloat a, TRFloat b) {
    return fabsf(a - b) < 0.01f;
}

struct Fixture {
    TRTypefaceRef typeface;
    TRMutableTypesetterRef text;
    TRTypesetterRef typesetter;
    TRFrameResolverRef resolver;

    explicit Fixture(const u16string &string) {
        typeface = createTestTypeface("Roboto-Regular.abc.ttf");
        text = makeTestText(string, typeface, EmSize);
        typesetter = TRTypesetterCreateCopy(text);
        assert(typesetter != nullptr);

        resolver = TRFrameResolverCreate();
        assert(resolver != nullptr);
        TRFrameResolverSetTypesetter(resolver, typesetter);
    }

    TRComposedFrameRef frame(TRUInteger start, TRUInteger end) {
        TRComposedFrameRef result = TRFrameResolverCreateFrame(resolver, start, end - start);
        assert(result != nullptr);

        return result;
    }

    TRComposedFrameRef frame() {
        return frame(0, TRTypesetterGetLength(text));
    }

    ~Fixture() {
        TRFrameResolverRelease(resolver);
        TRTypesetterRelease(typesetter);
        TRTypesetterRelease(text);
        TRTypefaceRelease(typeface);
    }
};

static void setParagraphCount(TRMutableTypesetterRef text, TRAttributeType type, TRUInteger value) {
    TRAttribute attribute = {};
    attribute.type = type;
    attribute.value.firstIndentLineCount = value;
    TRTypesetterSetAttribute(text, 0, TRTypesetterGetLength(text), &attribute);
}

static void setAlignment(TRMutableTypesetterRef text, TRTextAlignment alignment) {
    TRAttribute attribute = {};
    attribute.type = TRAttributeTextAlignment;
    attribute.value.textAlignment = alignment;
    TRTypesetterSetAttribute(text, 0, TRTypesetterGetLength(text), &attribute);
}

static void setParagraph(TRMutableTypesetterRef text, TRAttributeType type, TRFloat value) {
    setTestFloat(text, 0, TRTypesetterGetLength(text), type, value);
}

void FrameTests::testSingleLine() {
    Fixture f(u"abc");
    TRComposedFrameRef frame = f.frame();

    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert(TRComposedFrameGetStartIndex(frame) == 0);
    assert(TRComposedFrameGetEndIndex(frame) == 3);

    TRComposedLineRef line = TRComposedFrameGetLine(frame, 0);
    assert(TRComposedLineGetOrigin(line).x == 0.0f);
    assert(TRComposedLineGetOrigin(line).y == Ascent);
    assert(lineTop(line) == 0.0f);
    assert(lineBottom(line) == Height);

    /* A frame without a size is as big as it can be. */
    assert(TRComposedFrameGetWidth(frame) > 1.0e30f);
    assert(TRComposedFrameGetHeight(frame) > 1.0e30f);

    TRComposedFrameRelease(frame);
}

void FrameTests::testFitting() {
    Fixture f(u"abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(10000.0f, 10000.0f));
    TRFrameResolverSetFitsHorizontally(f.resolver, TRTrue);
    TRFrameResolverSetFitsVertically(f.resolver, TRTrue);

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetWidth(frame) == A + B + C);
    assert(TRComposedFrameGetHeight(frame) == Height);
    TRComposedFrameRelease(frame);

    /* Lines are moved with the frame that shrinks, as their alignment says. */
    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentRight);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 0.0f));
    TRComposedFrameRelease(frame);
}

void FrameTests::testWrapping() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));
    TRFrameResolverSetFitsVertically(f.resolver, TRTrue);

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);

    TRComposedLineRef first = TRComposedFrameGetLine(frame, 0);
    TRComposedLineRef second = TRComposedFrameGetLine(frame, 1);
    assert(TRComposedLineGetStartIndex(first) == 0 && TRComposedLineGetEndIndex(first) == 4);
    assert(TRComposedLineGetStartIndex(second) == 4 && TRComposedLineGetEndIndex(second) == 7);

    assert(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).y == Height + Ascent);
    assert(TRComposedFrameGetHeight(frame) == 2.0f * Height);
    assert(TRComposedFrameGetWidth(frame) == 3500.0f);

    TRComposedFrameRelease(frame);
}

void FrameTests::testFrameRange() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));

    TRComposedFrameRef frame = f.frame(4, 7);
    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert(TRComposedFrameGetStartIndex(frame) == 4);
    assert(TRComposedFrameGetEndIndex(frame) == 7);
    TRComposedFrameRelease(frame);
}

void FrameTests::testHeightLimit() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 3000.0f));

    /* The second line would end at 4800. */
    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert(TRComposedFrameGetStartIndex(frame) == 0);
    assert(TRComposedFrameGetEndIndex(frame) == 4);
    TRComposedFrameRelease(frame);

    /* There is a line even if the frame is smaller than it. */
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 0.0f));
    frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 1);
    TRComposedFrameRelease(frame);
}

void FrameTests::testMaxLines() {
    Fixture f(u"abc abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 3);
    TRComposedFrameRelease(frame);

    TRFrameResolverSetMaxLines(f.resolver, 2);
    frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(TRComposedFrameGetStartIndex(frame) == 0);
    assert(TRComposedFrameGetEndIndex(frame) == 8);
    TRComposedFrameRelease(frame);
}

void FrameTests::testTruncation() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6000.0f, Height));
    TRFrameResolverSetTruncationMode(f.resolver, TRBreakModeCharacter);

    /* Without truncation, the frame shows what fits. */
    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert((TRComposedFrameGetEndIndex(frame) - TRComposedFrameGetStartIndex(frame)) == 4);
    TRComposedFrameRelease(frame);

    /* The last line is cut so that the three dots fit after 'ab'. */
    TRFrameResolverSetTruncationPlace(f.resolver, TRTruncationPlaceEnd);
    frame = f.frame();
    assert((TRComposedFrameGetEndIndex(frame) - TRComposedFrameGetStartIndex(frame)) == 4);
    TRComposedFrameRelease(frame);

    TRFrameResolverSetTruncationEnabled(f.resolver, TRTrue);
    frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert((TRComposedFrameGetEndIndex(frame) - TRComposedFrameGetStartIndex(frame)) == 7);

    TRComposedLineRef line = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetWidth(line), A + B + 3.0f * Notdef));
    assert(TRComposedLineGetStartIndex(line) == 0);
    assert(TRComposedLineGetEndIndex(line) == 7);
    TRComposedFrameRelease(frame);

    /* A line that shows the token is not justified, as it would lose it. */
    TRFrameResolverSetJustificationEnabled(f.resolver, TRTrue);
    frame = f.frame();
    assert(isNear(TRComposedLineGetWidth(TRComposedFrameGetLine(frame, 0)), A + B + 3.0f * Notdef));
    assert(TRComposedLineIsTruncated(TRComposedFrameGetLine(frame, 0)));
    TRComposedFrameRelease(frame);
    TRFrameResolverSetJustificationEnabled(f.resolver, TRFalse);

    /* There is nothing to cut if everything fits. */
    TRFrameResolverSetFrameSize(f.resolver, makeSize(10000.0f, Height));
    frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert(isNear(TRComposedLineGetWidth(TRComposedFrameGetLine(frame, 0)), 2.0f * (A + B + C) + Notdef));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetTruncationEnabled(f.resolver, TRFalse);
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6000.0f, Height));
    frame = f.frame();
    assert((TRComposedFrameGetEndIndex(frame) - TRComposedFrameGetStartIndex(frame)) == 4);
    TRComposedFrameRelease(frame);
}

void FrameTests::testTruncationAcrossParagraphs() {
    Fixture f(u"abc abc\nabc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6000.0f, Height));
    TRFrameResolverSetTruncationMode(f.resolver, TRBreakModeCharacter);
    TRFrameResolverSetTruncationPlace(f.resolver, TRTruncationPlaceEnd);
    TRFrameResolverSetTruncationEnabled(f.resolver, TRTrue);

    /* The frame fills up in the first paragraph, but it still covers the whole range. */
    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 1);
    assert(TRComposedLineIsTruncated(TRComposedFrameGetLine(frame, 0)));
    assert(TRComposedFrameGetStartIndex(frame) == 0);
    assert((TRComposedFrameGetEndIndex(frame) - TRComposedFrameGetStartIndex(frame)) == 15);
    TRComposedFrameRelease(frame);

    /* A range in the middle of the text ends where it is asked to. */
    frame = f.frame(2, 12);
    assert(TRComposedFrameGetStartIndex(frame) == 2);
    assert((TRComposedFrameGetEndIndex(frame) - TRComposedFrameGetStartIndex(frame)) == 10);
    TRComposedFrameRelease(frame);
}

void FrameTests::testAlignments() {
    Fixture f(u"abc");
    const TRFloat width = A + B + C;
    TRFrameResolverSetFrameSize(f.resolver, makeSize(5000.0f, 5000.0f));

    TRComposedFrameRef frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 0.0f));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentTrailing);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 5000.0f - width));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentCenter);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, (5000.0f - width) / 2.0f));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetVerticalAlignment(f.resolver, TRVerticalAlignmentCenter);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).y, Ascent + (5000.0f - Height) / 2.0f));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetVerticalAlignment(f.resolver, TRVerticalAlignmentBottom);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).y, Ascent + 5000.0f - Height));
    TRComposedFrameRelease(frame);

    /* The alignment of a paragraph wins over the one of the resolver. */
    setAlignment(f.text, TRTextAlignmentRight);
    TRTypesetterRelease(f.typesetter);
    f.typesetter = TRTypesetterCreateCopy(f.text);
    TRFrameResolverSetTypesetter(f.resolver, f.typesetter);
    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentLeft);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 5000.0f - width));
    TRComposedFrameRelease(frame);

    /* A default alignment wins over the one of the resolver too, and the text wins over it. */
    TRAttribute defaults[2] = {};
    defaults[0].type = TRAttributeTextAlignment;
    defaults[0].value.textAlignment = TRTextAlignmentRight;
    defaults[1].type = TRAttributeTypeface;
    defaults[1].value.typeface = f.typeface;

    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults, 2);
    TRTypesetterSetCodeUnits(text, u"abc", 3);
    TRFrameResolverSetTypesetter(f.resolver, text);
    frame = f.frame(0, 3);
    TRFloat defaultWidth = TRComposedLineGetWidth(TRComposedFrameGetLine(frame, 0));
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x,
        5000.0f - defaultWidth));
    TRComposedFrameRelease(frame);

    setAlignment(text, TRTextAlignmentLeft);
    frame = f.frame(0, 3);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 0.0f));
    TRComposedFrameRelease(frame);

    TRTypesetterRelease(text);
}

static void useText(Fixture &f) {
    TRTypesetterRelease(f.typesetter);
    f.typesetter = TRTypesetterCreateCopy(f.text);
    assert(f.typesetter != nullptr);
    TRFrameResolverSetTypesetter(f.resolver, f.typesetter);
}

void FrameTests::testIndents() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3700.0f, 100000.0f));
    setParagraph(f.text, TRAttributeFirstLineHeadIndent, 100.0f);
    setParagraph(f.text, TRAttributeHeadIndent, 300.0f);
    useText(f);

    /* The first line has 3600 for text, and the second has 3400. */
    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 100.0f));
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).x, 300.0f));
    TRComposedFrameRelease(frame);

    /* Two lines use the first line indent. */
    setParagraphCount(f.text, TRAttributeFirstIndentLineCount, 2);
    useText(f);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).x, 100.0f));
    TRComposedFrameRelease(frame);

    /* With none, all of them use the head indent. */
    setParagraphCount(f.text, TRAttributeFirstIndentLineCount, 0);
    useText(f);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 300.0f));
    TRComposedFrameRelease(frame);

    /* A tail indent that is not positive is a margin at the trailing edge. */
    setParagraphCount(f.text, TRAttributeFirstIndentLineCount, 1);
    setParagraph(f.text, TRAttributeFirstLineHeadIndent, 0.0f);
    setParagraph(f.text, TRAttributeHeadIndent, 0.0f);
    setParagraph(f.text, TRAttributeTailIndent, -200.0f);
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3600.0f, 100000.0f));
    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentTrailing);
    useText(f);
    frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).x, 3400.0f - (A + B + C)));
    TRComposedFrameRelease(frame);
}

void FrameTests::testParagraphSpacing() {
    Fixture f(u"abc\nabc");
    setParagraph(f.text, TRAttributeParagraphSpacing, 100.0f);
    setParagraph(f.text, TRAttributeParagraphSpacingBefore, 50.0f);
    useText(f);
    TRFrameResolverSetFitsVertically(f.resolver, TRTrue);

    /* The spacing before the first paragraph and after the last one does not count. */
    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).y, Ascent));
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).y, Height + 150.0f + Ascent));
    assert(isNear(TRComposedFrameGetHeight(frame), 2.0f * Height + 150.0f));
    TRComposedFrameRelease(frame);
}

void FrameTests::testLineHeights() {
    Fixture f(u"abc");
    TRFrameResolverSetFitsVertically(f.resolver, TRTrue);

    TRFrameResolverSetLineHeightMultiplier(f.resolver, 2.0f);
    TRComposedFrameRef frame = f.frame();
    TRComposedLineRef line = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetAscent(line), Ascent + Height / 2.0f));
    assert(isNear(TRComposedLineGetDescent(line), 500.0f + Height / 2.0f));
    assert(isNear(TRComposedFrameGetHeight(frame), 2.0f * Height));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetLineHeightMultiplier(f.resolver, 1.0f);
    TRFrameResolverSetExtraLineSpacing(f.resolver, 100.0f);
    frame = f.frame();
    line = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetLeading(line), 100.0f));
    assert(isNear(TRComposedFrameGetHeight(frame), Height + 100.0f));
    TRComposedFrameRelease(frame);

    /* The styles of the paragraphs: multiple, minimum, maximum, and line spacing. */
    TRFrameResolverSetExtraLineSpacing(f.resolver, 0.0f);
    setParagraph(f.text, TRAttributeLineHeightMultiple, 1.5f);
    setParagraph(f.text, TRAttributeLineSpacing, 10.0f);
    useText(f);
    frame = f.frame();
    line = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetAscent(line), Ascent + Height / 2.0f));
    assert(isNear(TRComposedLineGetLeading(line), 10.0f));
    TRComposedFrameRelease(frame);

    setParagraph(f.text, TRAttributeLineHeightMultiple, 0.0f);
    setParagraph(f.text, TRAttributeLineSpacing, 0.0f);
    setParagraph(f.text, TRAttributeMinimumLineHeight, 3000.0f);
    useText(f);
    frame = f.frame();
    assert(isNear(TRComposedFrameGetHeight(frame), 3000.0f));
    TRComposedFrameRelease(frame);

    setParagraph(f.text, TRAttributeMinimumLineHeight, 0.0f);
    setParagraph(f.text, TRAttributeMaximumLineHeight, 2000.0f);
    useText(f);
    frame = f.frame();
    assert(isNear(TRComposedFrameGetHeight(frame), 2000.0f));
    TRComposedFrameRelease(frame);
}

static TRAttribute floatDefault(TRAttributeType type, TRFloat TRAttributeValue::*member,
    TRFloat value) {
    TRAttribute attribute = {};
    attribute.type = type;
    attribute.value.*member = value;

    return attribute;
}

/* Uses a text that only has its attributes as defaults, along with the typeface and size. */
static void useDefaults(Fixture &f, const u16string &string, vector<TRAttribute> defaults) {
    TRAttribute attribute = {};
    attribute.type = TRAttributeTypeface;
    attribute.value.typeface = f.typeface;
    defaults.push_back(attribute);
    defaults.push_back(floatDefault(TRAttributeTypeSize, &TRAttributeValue::typeSize, EmSize));

    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16,
        defaults.data(), defaults.size());
    assert(text != nullptr);
    TRTypesetterSetCodeUnits(text, string.data(), string.size());

    TRTypesetterRelease(f.typesetter);
    f.typesetter = text;
    TRFrameResolverSetTypesetter(f.resolver, f.typesetter);
}

void FrameTests::testDefaultParagraphStyles() {
    Fixture f(u"abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3700.0f, 100000.0f));

    const TRAttribute firstLineIndent = floatDefault(TRAttributeFirstLineHeadIndent,
        &TRAttributeValue::firstLineHeadIndent, 100.0f);
    const TRAttribute headIndent = floatDefault(TRAttributeHeadIndent,
        &TRAttributeValue::headIndent, 300.0f);
    useDefaults(f, u"abc abc", { firstLineIndent, headIndent });

    TRComposedFrameRef frame = f.frame(0, 7);
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 100.0f));
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).x, 300.0f));
    TRComposedFrameRelease(frame);

    TRAttribute lineCount = {};
    lineCount.type = TRAttributeFirstIndentLineCount;
    lineCount.value.firstIndentLineCount = 2;
    useDefaults(f, u"abc abc", { firstLineIndent, headIndent, lineCount });
    frame = f.frame(0, 7);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).x, 100.0f));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetFrameSize(f.resolver, makeSize(3600.0f, 100000.0f));
    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentTrailing);
    useDefaults(f, u"abc abc", { floatDefault(TRAttributeTailIndent,
        &TRAttributeValue::tailIndent, -200.0f) });
    frame = f.frame(0, 7);
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).x,
        3400.0f - (A + B + C)));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetFitsVertically(f.resolver, TRTrue);
    useDefaults(f, u"abc\nabc", {
        floatDefault(TRAttributeParagraphSpacing, &TRAttributeValue::paragraphSpacing, 100.0f),
        floatDefault(TRAttributeParagraphSpacingBefore,
            &TRAttributeValue::paragraphSpacingBefore, 50.0f)
    });
    frame = f.frame(0, 7);
    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 1)).y,
        Height + 150.0f + Ascent));
    TRComposedFrameRelease(frame);

    useDefaults(f, u"abc", {
        floatDefault(TRAttributeLineHeightMultiple, &TRAttributeValue::lineHeightMultiple, 1.5f),
        floatDefault(TRAttributeLineSpacing, &TRAttributeValue::lineSpacing, 10.0f)
    });
    frame = f.frame(0, 3);
    TRComposedLineRef line = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetAscent(line), Ascent + Height / 2.0f));
    assert(isNear(TRComposedLineGetLeading(line), 10.0f));
    TRComposedFrameRelease(frame);

    useDefaults(f, u"abc", { floatDefault(TRAttributeMinimumLineHeight,
        &TRAttributeValue::minimumLineHeight, 3000.0f) });
    frame = f.frame(0, 3);
    assert(isNear(TRComposedFrameGetHeight(frame), 3000.0f));
    TRComposedFrameRelease(frame);

    useDefaults(f, u"abc", { floatDefault(TRAttributeMaximumLineHeight,
        &TRAttributeValue::maximumLineHeight, 2000.0f) });
    frame = f.frame(0, 3);
    assert(isNear(TRComposedFrameGetHeight(frame), 2000.0f));
    TRComposedFrameRelease(frame);
}

void FrameTests::testJustification() {
    Fixture f(u"ab ab ab");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6000.0f, 100000.0f));
    TRFrameResolverSetJustificationEnabled(f.resolver, TRTrue);

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);

    /* The first line takes the width, and the last line of the paragraph stays as it is. */
    TRComposedLineRef first = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetWidth(first) - TRComposedLineGetTrailingWhitespaceExtent(first), 6000.0f));
    assert(isNear(TRComposedLineGetWidth(TRComposedFrameGetLine(frame, 1)), A + B));
    assert(isNear(TRComposedLineGetOrigin(first).y, Ascent));
    TRComposedFrameRelease(frame);

    /* The margins of the paragraph are left out of the width that the line takes. */
    TRFrameResolverSetJustificationEnabled(f.resolver, TRTrue);
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6100.0f, 100000.0f));
    setParagraph(f.text, TRAttributeFirstLineHeadIndent, 100.0f);
    useText(f);
    frame = f.frame();
    first = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetOrigin(first).x, 100.0f));
    assert(isNear(TRComposedLineGetWidth(first) - TRComposedLineGetTrailingWhitespaceExtent(first), 6000.0f));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetJustificationEnabled(f.resolver, TRFalse);
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6000.0f, 100000.0f));
    setParagraph(f.text, TRAttributeFirstLineHeadIndent, 0.0f);
    useText(f);
    frame = f.frame();
    first = TRComposedFrameGetLine(frame, 0);
    assert(isNear(TRComposedLineGetWidth(first) - TRComposedLineGetTrailingWhitespaceExtent(first), 2.0f * (A + B) + Notdef));
    TRComposedFrameRelease(frame);
}

void FrameTests::testJustificationWithNaNLevel() {
    /*
     * The first line is "ab ab ", with an inner space. The long word is broken by characters, so
     * the second line is "abcab", which has no space, and the third one is "cabc ", which has only
     * a trailing space.
     */
    Fixture f(u"ab ab abcabcabc ab");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(6000.0f, 100000.0f));
    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentLeft);
    TRFrameResolverSetJustificationEnabled(f.resolver, TRTrue);
    TRFrameResolverSetJustificationLevel(f.resolver, NAN);

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 4);

    /* The line with an inner space gets a NaN width, and a NaN x of the origin with it. */
    TRComposedLineRef spaced = TRComposedFrameGetLine(frame, 0);
    assert(TRComposedLineGetEndIndex(spaced) == 6);
    assert(std::isnan(TRComposedLineGetWidth(spaced)));
    assert(std::isnan(TRComposedLineGetOrigin(spaced).x));
    assert(isNear(TRComposedLineGetOrigin(spaced).y, Ascent));

    /* The lines without inner spaces keep their width and their origin. */
    TRComposedLineRef unspaced = TRComposedFrameGetLine(frame, 1);
    assert(TRComposedLineGetEndIndex(unspaced) == 11);
    assert(isNear(TRComposedLineGetWidth(unspaced), 2.0f * (A + B) + C));
    assert(isNear(TRComposedLineGetOrigin(unspaced).x, 0.0f));

    TRComposedLineRef trailing = TRComposedFrameGetLine(frame, 2);
    assert(TRComposedLineGetEndIndex(trailing) == 16);
    assert(isNear(TRComposedLineGetWidth(trailing), A + B + 2.0f * C + Notdef));
    assert(isNear(TRComposedLineGetOrigin(trailing).x, 0.0f));

    /* The last line of the paragraph is not justified. */
    assert(isNear(TRComposedLineGetWidth(TRComposedFrameGetLine(frame, 3)), A + B));

    TRComposedFrameRelease(frame);
}

/*
 * Justifies the first line of the text in a frame of the width, with the indents and the alignment,
 * and checks that the text of the line spans from the left edge to the given extent.
 */
static void checkJustifiedSpan(const u16string &string, TRFloat frameWidth, TRFloat headIndent,
    TRFloat tailIndent, TRTextAlignment alignment, TRFloat textLeft, TRFloat textExtent) {
    Fixture f(string);
    setParagraph(f.text, TRAttributeFirstLineHeadIndent, headIndent);
    setParagraph(f.text, TRAttributeHeadIndent, headIndent);
    setParagraph(f.text, TRAttributeTailIndent, tailIndent);
    useText(f);
    TRFrameResolverSetFrameSize(f.resolver, makeSize(frameWidth, 100000.0f));
    TRFrameResolverSetTextAlignment(f.resolver, alignment);
    TRFrameResolverSetJustificationEnabled(f.resolver, TRTrue);

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);

    /* The trailing whitespace is on the right of an LTR line, and on the left of an RTL one. */
    TRComposedLineRef first = TRComposedFrameGetLine(frame, 0);
    TRFloat trailing = TRComposedLineGetTrailingWhitespaceExtent(first);
    TRFloat left = TRComposedLineGetOrigin(first).x;
    if ((TRComposedLineGetParagraphLevel(first) & 1) == 1) {
        left += trailing;
    }
    assert(trailing > 0.0f);
    assert(isNear(left, textLeft));
    assert(isNear(TRComposedLineGetWidth(first) - trailing, textExtent));

    TRComposedFrameRelease(frame);
}

void FrameTests::testJustificationWithTailIndent() {
    const u16string ltr = u"ab ab ab";
    const u16string rtl = u"\u05E9\u05E9 \u05E9\u05E9 \u05E9\u05E9";

    /* A negative tail indent is a margin at the trailing edge: the right in LTR, the left in RTL. */
    checkJustifiedSpan(ltr, 6200.0f, 0.0f, -200.0f, TRTextAlignmentLeading, 0.0f, 6000.0f);
    checkJustifiedSpan(rtl, 6200.0f, 0.0f, -200.0f, TRTextAlignmentLeading, 200.0f, 6000.0f);

    /* A positive tail indent is the distance of the trailing edge from the leading one. */
    checkJustifiedSpan(ltr, 6500.0f, 0.0f, 6000.0f, TRTextAlignmentLeading, 0.0f, 6000.0f);
    checkJustifiedSpan(rtl, 6500.0f, 0.0f, 6000.0f, TRTextAlignmentLeading, 500.0f, 6000.0f);

    /* Both margins are kept, whatever the alignment. */
    checkJustifiedSpan(ltr, 6300.0f, 100.0f, -200.0f, TRTextAlignmentLeading, 100.0f, 6000.0f);
    checkJustifiedSpan(rtl, 6300.0f, 100.0f, -200.0f, TRTextAlignmentLeading, 200.0f, 6000.0f);
    checkJustifiedSpan(ltr, 6300.0f, 100.0f, -200.0f, TRTextAlignmentTrailing, 100.0f, 6000.0f);
    checkJustifiedSpan(rtl, 6300.0f, 100.0f, -200.0f, TRTextAlignmentCenter, 200.0f, 6000.0f);
    checkJustifiedSpan(ltr, 6500.0f, 0.0f, 6000.0f, TRTextAlignmentRight, 0.0f, 6000.0f);
    checkJustifiedSpan(rtl, 6500.0f, 0.0f, 6000.0f, TRTextAlignmentLeft, 500.0f, 6000.0f);
}

void FrameTests::testRightToLeft() {
    Fixture f(u"שלום");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(5000.0f, 5000.0f));

    /* Leading is the right edge in a right-to-left paragraph. */
    TRComposedFrameRef frame = f.frame();
    TRComposedLineRef line = TRComposedFrameGetLine(frame, 0);
    assert(TRComposedLineGetParagraphLevel(line) == 1);
    assert(isNear(TRComposedLineGetOrigin(line).x, 5000.0f - 4.0f * Notdef));
    TRComposedFrameRelease(frame);

    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentLeft);
    frame = f.frame();
    assert(isNear(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x, 0.0f));
    TRComposedFrameRelease(frame);
}

void FrameTests::testIndexOfLine() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 0) == 0);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 3) == 0);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 4) == 1);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 6) == 1);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 7) == 1);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 8) == TRInvalidIndex);

    assert(TRComposedFrameGetLineIndexAtPosition(frame, { 10.0f, 100.0f }) == 0);
    assert(TRComposedFrameGetLineIndexAtPosition(frame, { 10.0f, 3000.0f }) == 1);
    assert(TRComposedFrameGetLineIndexAtPosition(frame, { 10.0f, -50.0f }) == 1);
    assert(TRComposedFrameGetLineIndexAtPosition(frame, { 10.0f, 99999.0f }) == 1);

    TRComposedFrameRelease(frame);
}

static void collectRect(void *userData, TRRect rect, TRBoolean *) {
    static_cast<vector<TRRect> *>(userData)->push_back(rect);
}

void FrameTests::testSelectionIsClipped() {
    /* Every glyph is wider than the frame, which has no way to break it any further. */
    Fixture f(u"abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(1000.0f, 100000.0f));
    TRFrameResolverSetTextAlignment(f.resolver, TRTextAlignmentLeft);

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 3);

    vector<TRRect> rects;
    assert(TRComposedFrameEnumerateSelection(frame, 0, 1, collectRect, &rects));
    assert(rects.size() == 1);
    assert(isNear(rects[0].origin.x, 0.0f));
    assert(isNear(rects[0].size.width, TRComposedFrameGetWidth(frame)));
    assert(rects[0].size.width < A);

    TRComposedFrameRelease(frame);

    /* A frame without width has no rectangles. */
    TRFrameResolverSetFrameSize(f.resolver, makeSize(0.0f, 100000.0f));
    frame = f.frame();
    rects.clear();
    assert(TRComposedFrameEnumerateSelection(frame, 0, 3, collectRect, &rects));
    assert(rects.empty());
    TRComposedFrameRelease(frame);

    /* The line of right-to-left text wider than the frame starts before the left edge. */
    Fixture g(u"\u05E9");
    TRFrameResolverSetFrameSize(g.resolver, makeSize(500.0f, 100000.0f));
    frame = g.frame();
    assert(TRComposedLineGetOrigin(TRComposedFrameGetLine(frame, 0)).x < 0.0f);
    assert(TRComposedFrameEnumerateSelection(frame, 0, 1, collectRect, &rects));
    assert(rects.size() == 1);
    assert(isNear(rects[0].origin.x, 0.0f) && isNear(rects[0].size.width, 500.0f));
    TRComposedFrameRelease(frame);
}

void FrameTests::testTruncatedSelection() {
    const TRTruncationPlace places[] = {
        TRTruncationPlaceEnd, TRTruncationPlaceStart, TRTruncationPlaceMiddle
    };

    for (TRTruncationPlace place : places) {
        Fixture f(u"abc abc abc abc abc");
        TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));
        TRFrameResolverSetTruncationEnabled(f.resolver, TRTrue);
        TRFrameResolverSetTruncationPlace(f.resolver, place);
        TRFrameResolverSetMaxLines(f.resolver, 2);

        /* The truncated line covers the range of the frame, so every code unit has a line. */
        TRComposedFrameRef frame = f.frame();
        assert(TRComposedFrameGetEndIndex(frame) == 19);
        assert(TRComposedLineIsTruncated(TRComposedFrameGetLine(frame, 1)));
        assert(TRComposedLineGetEndIndex(TRComposedFrameGetLine(frame, 1)) == 19);
        for (TRUInteger index = 0; index < 19; index++) {
            assert(TRComposedFrameGetLineIndexForCodeUnit(frame, index) != TRInvalidIndex);
        }

        /* Every range is selected without trouble, within the frame. */
        for (TRUInteger start = 0; start < 19; start++) {
            for (TRUInteger end = start + 1; end <= 19; end++) {
                vector<TRRect> rects;
                assert(TRComposedFrameEnumerateSelection(frame, start, end - start, collectRect, &rects));

                for (const TRRect &rect : rects) {
                    assert(rect.origin.x >= 0.0f);
                    assert(rect.origin.x + rect.size.width <= TRComposedFrameGetWidth(frame) + 0.01f);
                }
            }
        }

        TRComposedFrameRelease(frame);
    }
}

void FrameTests::testSelectionPaddingFollowsEachLine() {
    /* The first paragraph is right-to-left and the second is left-to-right. */
    Fixture f(u"שלום\nabc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(5000.0f, 100000.0f));

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);

    TRComposedLineRef first = TRComposedFrameGetLine(frame, 0);
    assert(TRComposedLineGetParagraphLevel(first) == 1);
    assert(TRComposedLineGetParagraphLevel(TRComposedFrameGetLine(frame, 1)) == 0);

    vector<TRRect> rects;
    assert(TRComposedFrameEnumerateSelection(frame, 2, 5, collectRect, &rects));

    /* The text of the first line ends at its left in its own direction, so the padding is there. */
    TRFloat firstLeft = TRComposedLineGetOrigin(first).x;
    bool hasPadding = false;
    for (const TRRect &rect : rects) {
        if (rect.origin.y < Height && isNear(rect.origin.x, 0.0f)
                && isNear(rect.size.width, firstLeft)) {
            hasPadding = true;
        }
    }
    assert(hasPadding);

    TRComposedFrameRelease(frame);
}

void FrameTests::testClusterStartAtPosition() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));

    TRComposedFrameRef frame = f.frame();
    TRFloat firstY = Ascent - Height / 2.0f;
    TRFloat secondY = firstY + Height;

    /* The line is chosen by the y, and the x is measured from the origin of the line. */
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 1.0f, firstY }) == 0);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { A + 1.0f, firstY }) == 1);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { A + B + C + 1.0f, firstY }) == 3);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 1.0f, secondY }) == 4);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { A + B + 1.0f, secondY }) == 6);

    /* Nothing is hit outside of the text. */
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { -1.0f, firstY }) == TRInvalidIndex);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 3400.0f, secondY }) == TRInvalidIndex);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 1.0f, -50.0f }) == TRInvalidIndex);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 1.0f, 99999.0f }) == TRInvalidIndex);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { NAN, firstY }) == TRInvalidIndex);
    TRComposedFrameRelease(frame);

    /* The origin of a right-to-left line is on the right, and its first letter is the rightmost. */
    Fixture g(u"\u05E9\u05DC\u05D5\u05DD");
    TRFrameResolverSetFrameSize(g.resolver, makeSize(5000.0f, 5000.0f));

    frame = g.frame();
    TRFloat left = 5000.0f - 4.0f * Notdef;
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { left - 1.0f, firstY }) == TRInvalidIndex);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { left + 1.0f, firstY }) == 3);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 4999.0f, firstY }) == 0);
    assert(TRComposedFrameGetClusterStartAtPosition(frame, { 5000.0f, firstY }) == TRInvalidIndex);
    TRComposedFrameRelease(frame);
}

void FrameTests::testSelection() {
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(4300.0f, 100000.0f));

    TRComposedFrameRef frame = f.frame();
    assert(TRComposedFrameGetLineCount(frame) == 2);

    /* A range in a line is covered by the parts of the line. */
    vector<TRRect> rects;
    TRComposedFrameEnumerateSelection(frame, 1, 1, collectRect, &rects);
    assert(rects.size() == 1);
    assert(isNear(rects[0].origin.x, A) && isNear(rects[0].size.width, B));
    assert(isNear(rects[0].origin.y, 0.0f) && isNear(rects[0].size.height, Height));

    /* A range over two lines has the paddings in between. */
    rects.clear();
    TRComposedFrameEnumerateSelection(frame, 2, 4, collectRect, &rects);
    assert(rects.size() == 3);

    assert(isNear(rects[0].origin.x, A + B) && isNear(rects[0].size.width, C + Notdef));
    assert(isNear(rects[1].origin.x, A + B + C + Notdef));
    assert(isNear(rects[1].origin.x + rects[1].size.width, 4300.0f));

    /* The padding that leads to the text of the last line is empty here, so it is not passed. */
    assert(isNear(rects[2].origin.x, 0.0f) && isNear(rects[2].size.width, A + B));
    assert(isNear(rects[2].origin.y, Height) && isNear(rects[2].size.height, Height));

    TRComposedFrameRelease(frame);

    /* A line in the middle is covered completely. */
    Fixture g(u"abc abc abc");
    TRFrameResolverSetFrameSize(g.resolver, makeSize(4300.0f, 100000.0f));
    frame = g.frame();
    assert(TRComposedFrameGetLineCount(frame) == 3);
    rects.clear();
    TRComposedFrameEnumerateSelection(frame, 0, 11, collectRect, &rects);
    bool hasMid = false;
    for (const TRRect &rect : rects) {
        if (isNear(rect.origin.y, Height) && isNear(rect.size.width, 4300.0f)) {
            hasMid = true;
        }
    }
    assert(hasMid);
    TRComposedFrameRelease(frame);
}

namespace {

void stopAfterFirstRect(void *userData, TRRect, TRBoolean *stop) {
    (*static_cast<size_t *>(userData))++;
    *stop = TRTrue;
}

}

void FrameTests::testRangesAreChecked() {
    const TRUInteger max = TRInvalidIndex;
    Fixture f(u"abc abc");
    TRFrameResolverSetFrameSize(f.resolver, makeSize(4300.0f, 100000.0f));

    /* A range that is within the text is the frame, up to the end of the text. */
    TRComposedFrameRef frame = TRFrameResolverCreateFrame(f.resolver, 4, 3);
    assert(frame != nullptr);
    assert(TRComposedFrameGetStartIndex(frame) == 4);
    assert(TRComposedFrameGetEndIndex(frame) == 7);
    TRComposedFrameRelease(frame);

    frame = TRFrameResolverCreateFrame(f.resolver, 0, 7);
    assert(frame != nullptr);

    /* There is no line past the last one. The end of the frame belongs to its last line, while no
     * code unit beyond it has a line. */
    assert(TRComposedFrameGetLine(frame, 2) == nullptr);
    assert(TRComposedFrameGetLine(frame, max) == nullptr);
    assert(TRComposedFrameGetLine(frame, 1) != nullptr);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 7) == 1);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 8) == TRInvalidIndex);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, max) == TRInvalidIndex);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 99) == TRInvalidIndex);
    assert(TRComposedFrameGetLineIndexForCodeUnit(frame, 0) == 0);

    /* A selection is only of a range that is within the frame. */
    vector<TRRect> expected;
    assert(TRComposedFrameEnumerateSelection(frame, 2, 4, collectRect, &expected));
    assert(!expected.empty());

    vector<TRRect> everything;
    assert(TRComposedFrameEnumerateSelection(frame, 0, 7, collectRect, &everything));
    assert(!everything.empty());

    vector<TRRect> nothing;
    assert(!TRComposedFrameEnumerateSelection(frame, 0, 8, collectRect, &nothing));
    assert(!TRComposedFrameEnumerateSelection(frame, 0, max, collectRect, &nothing));
    assert(!TRComposedFrameEnumerateSelection(frame, 7, 3, collectRect, &nothing));
    assert(!TRComposedFrameEnumerateSelection(frame, 99, 3, collectRect, &nothing));
    assert(!TRComposedFrameEnumerateSelection(frame, max, max, collectRect, &nothing));
    assert(nothing.empty());

    /* An empty range is within the frame, and selects nothing. */
    assert(TRComposedFrameEnumerateSelection(frame, 3, 0, collectRect, &nothing));
    assert(nothing.empty());

    /* The enumeration stops when the function says so, even across the lines of a range. */
    size_t stopped = 0;
    assert(TRComposedFrameEnumerateSelection(frame, 2, 4, stopAfterFirstRect, &stopped));
    assert(stopped == 1);
    TRComposedFrameRelease(frame);

    /* There is no frame for a range that is empty or not within the text, or without text. */
    assert(TRFrameResolverCreateFrame(f.resolver, 0, 8) == nullptr);
    assert(TRFrameResolverCreateFrame(f.resolver, 7, 3) == nullptr);
    assert(TRFrameResolverCreateFrame(f.resolver, 99, 3) == nullptr);
    assert(TRFrameResolverCreateFrame(f.resolver, 3, 0) == nullptr);
    assert(TRFrameResolverCreateFrame(f.resolver, 0, max) == nullptr);
    assert(TRFrameResolverCreateFrame(f.resolver, max, max) == nullptr);

    TRFrameResolverRef bare = TRFrameResolverCreate();
    assert(TRFrameResolverCreateFrame(bare, 0, 3) == nullptr);
    TRFrameResolverRelease(bare);

    /* An empty text has nothing to lay out either. */
    TRMutableTypesetterRef empty = makeTestText(u"", f.typeface, EmSize);
    TRTypesetterRef emptyTypesetter = TRTypesetterCreateCopy(empty);
    assert(emptyTypesetter != nullptr);
    TRFrameResolverSetTypesetter(f.resolver, emptyTypesetter);
    assert(TRFrameResolverCreateFrame(f.resolver, 0, 5) == nullptr);
    assert(TRFrameResolverCreateFrame(f.resolver, 0, 0) == nullptr);
    TRTypesetterRelease(emptyTypesetter);
    TRTypesetterRelease(empty);
}

void FrameTests::testFramesOutliveResolver() {
    TRComposedFrameRef frame;
    {
        Fixture f(u"abc abc");
        TRFrameResolverSetFrameSize(f.resolver, makeSize(3500.0f, 100000.0f));
        frame = f.frame();
    }

    assert(TRComposedFrameGetLineCount(frame) == 2);
    assert(isNear(TRComposedLineGetWidth(TRComposedFrameGetLine(frame, 0)), A + B + C + Notdef));

    TRComposedFrameRetain(frame);
    TRComposedFrameRelease(frame);
    TRComposedFrameRelease(frame);
}

#ifdef STANDALONE_TESTING

int main() {
    FrameTests tests;
    tests.run();

    return 0;
}

#endif
