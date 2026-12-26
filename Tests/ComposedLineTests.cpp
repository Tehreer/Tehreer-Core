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

#include <atomic>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRComposedLine.h>
#include <Tehreer/TRGlyphCache.h>
#include <Tehreer/TRGlyphRun.h>
#include <Tehreer/TRRenderer.h>
#include <Tehreer/TRReplacement.h>
#include <Tehreer/TRTypesetter.h>

extern "C" {
#include <API/TRComposedLine.h>
#include <API/TRGlyphRun.h>
#include <API/TRRenderer.h>
#include <API/TRTypesetter.h>
#include <Core/AtomicUInt.h>
#include <Layout/LineResolver.h>
}

#include "TestText.h"
#include "TestTypeface.h"

#include "ComposedLineTests.h"

using namespace std;
using namespace Tehreer;

void ComposedLineTests::run() {
    testSimpleLine();
    testGlyphRun();
    testLineOfSubrange();
    testTrailingWhitespace();
    testDistances();
    testIndexOfCodeUnit();
    testClusterStartAtDistance();
    testClusterStartInMixedDirections();
    testClusterStartOfSurrogatePair();
    testClusterStartOfComplexScript();
    testEnumerateVisualEdges();
    testIndicesAreChecked();
    testInkBoxRestoresRenderer();
    testEnumerationCanStop();
    testPenOffset();
    testPaintAttributesSplitRuns();
    testDecorationAttributesSplitRuns();
    testMixedDirections();
    testRightToLeftParagraph();
    testRunsAreRelativeToTheirRange();
    testClusterCutByLine();
    testBackwardClusterOfManyGlyphs();
    testJustifiedCopiesAreIndependent();
    testLineMetricsFromTallestRun();
    testBoundingBox();
    testReplacementLines();
    testBlockLine();
    testTruncation();
    testTruncationToken();
    testDefaultTokenEncodings();
    testJustifiedLine();
    testLinesOutliveTypesetter();
    testConcurrentLines();
}

/*
 * In the test font, the glyphs 'a', 'b' and 'c' are 1114, 1149 and 1072 units wide, and every other
 * character, including the space, shows the notdef glyph that is 908 units wide. The units per em
 * are 2048, so a point size of 2048 gives these widths as they are, and an ascent of 1900 and a
 * descent of 500.
 */
constexpr TRFloat EmSize = 2048.0f;
constexpr TRFloat A = 1114.0f;
constexpr TRFloat B = 1149.0f;
constexpr TRFloat C = 1072.0f;
constexpr TRFloat Notdef = 908.0f;

struct Fixture {
    TRTypefaceRef typeface;
    TRMutableTypesetterRef text;
    TRTypesetterRef typesetter;

    explicit Fixture(const u16string &string, const char *fontName = "Roboto-Regular.abc.ttf",
        TRFloat typeSize = EmSize) {
        typeface = createTestTypeface(fontName);
        text = makeTestText(string, typeface, typeSize);
        typesetter = nullptr;
    }

    TRTypesetterRef make() {
        if (typesetter) {
            TRTypesetterRelease(typesetter);
        }
        typesetter = TRTypesetterCreateCopy(text);
        assert(typesetter != nullptr);

        return typesetter;
    }

    TRComposedLineRef line(TRUInteger start, TRUInteger end) {
        if (!typesetter) {
            make();
        }

        TRComposedLineRef result = TRTypesetterCreateSimpleLine(typesetter, start, end - start, 0.0f);
        assert(result != nullptr);

        return result;
    }

    ~Fixture() {
        if (typesetter) {
            TRTypesetterRelease(typesetter);
        }
        TRTypesetterRelease(text);
        TRTypefaceRelease(typeface);
    }
};

static vector<TRFloat> floats(const TRFloat *pointer, size_t count) {
    return vector<TRFloat>(pointer, pointer + count);
}

/* The distances are given through a pointer, which is what the tests need only for a valid index. */
static TRFloat runDistance(TRGlyphRunRef run, TRUInteger codeUnitIndex) {
    TRFloat distance = -12345.0f;
    bool isFound = TRGlyphRunGetCodeUnitDistance(run, codeUnitIndex, &distance);
    assert(isFound);

    return distance;
}

static TRFloat lineDistance(TRComposedLineRef line, TRUInteger codeUnitIndex) {
    TRFloat distance = -12345.0f;
    bool isFound = TRComposedLineGetCodeUnitDistance(line, codeUnitIndex, &distance);
    assert(isFound);

    return distance;
}

static vector<TRUInteger> sizes(const TRUInteger *pointer, size_t count) {
    return vector<TRUInteger>(pointer, pointer + count);
}

void ComposedLineTests::testSimpleLine() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);

    TRRange range = { TRComposedLineGetStartIndex(line), TRComposedLineGetEndIndex(line) - TRComposedLineGetStartIndex(line) };
    assert(range.index == 0 && range.length == 3);
    assert(TRComposedLineGetParagraphLevel(line) == 0);
    assert(TRComposedLineGetOrigin(line).x == 0.0f && TRComposedLineGetOrigin(line).y == 0.0f);

    assert(TRComposedLineGetAscent(line) == 1900.0f);
    assert(TRComposedLineGetDescent(line) == 500.0f);
    assert(TRComposedLineGetLeading(line) == 0.0f);
    assert(TRComposedLineGetHeight(line) == 2400.0f);
    assert(TRComposedLineGetWidth(line) == A + B + C);
    assert(TRComposedLineGetTrailingWhitespaceExtent(line) == 0.0f);
    assert(!TRComposedLineIsBlock(line));

    assert(TRComposedLineGetGlyphRunCount(line) == 1);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testGlyphRun() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);

    TRRange range = { TRGlyphRunGetStartIndex(run), TRGlyphRunGetEndIndex(run) - TRGlyphRunGetStartIndex(run) };
    assert(range.index == 0 && range.length == 3);
    assert(TRGlyphRunGetStartExtraLength(run) == 0 && TRGlyphRunGetEndExtraLength(run) == 0);
    assert(TRGlyphRunGetBidiLevel(run) == 0);
    assert(TRGlyphRunGetWritingDirection(run) == TRWritingDirectionLeftToRight);
    assert(!TRGlyphRunIsBackward(run));
    assert(TRGlyphRunGetTypeface(run) == f.typeface);
    assert(TRGlyphRunGetTypeSize(run) == EmSize);
    assert(TRGlyphRunGetScaleX(run) == 1.0f && TRGlyphRunGetScaleY(run) == 1.0f);
    assert(TRGlyphRunGetReplacement(run) == nullptr);
    assert(TRGlyphRunGetOrigin(run).x == 0.0f);

    assert(TRGlyphRunGetAscent(run) == 1900.0f && TRGlyphRunGetDescent(run) == 500.0f);
    assert(TRGlyphRunGetLeading(run) == 0.0f);
    assert(TRGlyphRunGetWidth(run) == A + B + C);
    assert(TRGlyphRunGetHeight(run) == 2400.0f);

    assert(TRGlyphRunGetGlyphCount(run) == 3);
    const TRGlyphID *ids = TRGlyphRunGetGlyphIDsPtr(run);
    assert(ids[0] == 1 && ids[1] == 2 && ids[2] == 3);
    assert((floats(TRGlyphRunGetGlyphAdvancesPtr(run), 3) == vector<TRFloat>{ A, B, C }));
    for (size_t i = 0; i < 3; i++) {
        assert(TRGlyphRunGetGlyphOffsetsPtr(run)[i].x == 0.0f);
        assert(TRGlyphRunGetGlyphOffsetsPtr(run)[i].y == 0.0f);
    }

    assert(TRGlyphRunGetClusterMapCount(run) == 3);
    assert((sizes(TRGlyphRunGetClusterMapPtr(run), 3) == vector<TRUInteger>{ 0, 1, 2 }));

    for (TRUInteger i = 0; i < 3; i++) {
        assert(TRGlyphRunGetClusterStart(run, i) == i);
        assert(TRGlyphRunGetClusterEnd(run, i) == i + 1);
    }

    TRColor color;
    assert(!TRGlyphRunGetForegroundColor(run, &color));

    TRComposedLineRelease(line);
}

void ComposedLineTests::testLineOfSubrange() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(1, 3);

    assert(TRComposedLineGetStartIndex(line) == 1);
    assert(TRComposedLineGetWidth(line) == B + C);
    assert(TRComposedLineGetGlyphRunCount(line) == 1);

    /* The run has the glyphs of its range only, and its distances start at zero. */
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);
    assert(TRGlyphRunGetStartIndex(run) == 1 && (TRGlyphRunGetEndIndex(run) - TRGlyphRunGetStartIndex(run)) == 2);
    assert(TRGlyphRunGetGlyphCount(run) == 2);
    assert(TRGlyphRunGetGlyphIDsPtr(run)[0] == 2 && TRGlyphRunGetGlyphIDsPtr(run)[1] == 3);
    assert((floats(TRGlyphRunGetGlyphAdvancesPtr(run), 2) == vector<TRFloat>{ B, C }));
    assert((sizes(TRGlyphRunGetClusterMapPtr(run), 2) == vector<TRUInteger>{ 0, 1 }));
    assert(runDistance(run, 1) == 0.0f);
    assert(runDistance(run, 2) == B);
    assert(runDistance(run, 3) == B + C);

    TRComposedLineRelease(line);

    line = f.line(0, 1);
    assert(TRComposedLineGetWidth(line) == A);
    TRComposedLineRelease(line);

    line = f.line(2, 3);
    assert(TRComposedLineGetWidth(line) == C);
    TRComposedLineRelease(line);
}

void ComposedLineTests::testTrailingWhitespace() {
    Fixture f(u"ab c  ");

    /* "ab c" is 4 + 908 + 1072 wide, and the two spaces at the end add 2 * 908. */
    TRComposedLineRef line = f.line(0, 6);
    assert(TRComposedLineGetWidth(line) == A + B + Notdef + C + 2 * Notdef);
    assert(TRComposedLineGetTrailingWhitespaceExtent(line) == 2 * Notdef);
    TRComposedLineRelease(line);

    line = f.line(0, 4);
    assert(TRComposedLineGetTrailingWhitespaceExtent(line) == 0.0f);
    TRComposedLineRelease(line);

    line = f.line(0, 3);
    assert(TRComposedLineGetTrailingWhitespaceExtent(line) == Notdef);
    TRComposedLineRelease(line);

    /* A line of nothing but whitespace is all trailing. */
    line = f.line(4, 6);
    assert(TRComposedLineGetTrailingWhitespaceExtent(line) == TRComposedLineGetWidth(line));
    TRComposedLineRelease(line);
}

void ComposedLineTests::testDistances() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);

    assert(lineDistance(line, 0) == 0.0f);
    assert(lineDistance(line, 1) == A);
    assert(lineDistance(line, 2) == A + B);
    /* The end of the line is the whole width. */
    assert(lineDistance(line, 3) == A + B + C);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testIndexOfCodeUnit() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);

    /* The closest boundary is found, and the ends are the limits. */
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, -100.0f) == 0);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, 0.0f) == 0);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, A / 2.0f - 1.0f) == 0);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, A / 2.0f + 1.0f) == 1);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, A + 10.0f) == 1);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, A + B - 10.0f) == 2);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, A + B + C - 1.0f) == 3);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, 100000.0f) == 3);

    TRComposedLineRelease(line);
}

static TRUInteger clusterStartAt(TRComposedLineRef line, TRFloat distance) {
    return TRComposedLineGetClusterStartAtDistance(line, distance);
}

void ComposedLineTests::testClusterStartAtDistance() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);
    TRFloat width = A + B + C;

    /* The cluster that is hit is found, not the closest boundary. */
    assert(clusterStartAt(line, 0.0f) == 0);
    assert(clusterStartAt(line, A - 1.0f) == 0);
    assert(clusterStartAt(line, A + 1.0f) == 1);
    assert(clusterStartAt(line, A + B - 1.0f) == 1);
    assert(clusterStartAt(line, A + B) == 2);
    assert(clusterStartAt(line, width - 1.0f) == 2);

    /* The ends are not clamped. */
    assert(clusterStartAt(line, -1.0f) == TRInvalidIndex);
    assert(clusterStartAt(line, width) == TRInvalidIndex);
    assert(clusterStartAt(line, width + 100.0f) == TRInvalidIndex);
    assert(clusterStartAt(line, NAN) == TRInvalidIndex);
    assert(clusterStartAt(line, -INFINITY) == TRInvalidIndex);
    assert(clusterStartAt(line, INFINITY) == TRInvalidIndex);

    TRComposedLineRelease(line);

    /* A line of a subrange gives indices of the text. */
    line = f.line(1, 3);
    assert(clusterStartAt(line, 1.0f) == 1);
    assert(clusterStartAt(line, B + 1.0f) == 2);
    TRComposedLineRelease(line);
}

void ComposedLineTests::testClusterStartInMixedDirections() {
    Fixture f(u"ab \u05E9\u05DC\u05D5\u05DD cd");
    TRComposedLineRef line = f.line(0, 10);
    TRFloat hebrew = A + B + Notdef;

    assert(clusterStartAt(line, 1.0f) == 0);
    assert(clusterStartAt(line, A + 1.0f) == 1);
    assert(clusterStartAt(line, A + B + 1.0f) == 2);

    /* The first letter of the word is at the right end of it. */
    assert(clusterStartAt(line, hebrew + 1.0f) == 6);
    assert(clusterStartAt(line, hebrew + Notdef + 1.0f) == 5);
    assert(clusterStartAt(line, hebrew + 2.0f * Notdef + 1.0f) == 4);
    assert(clusterStartAt(line, hebrew + 3.0f * Notdef + 1.0f) == 3);
    assert(clusterStartAt(line, hebrew + 4.0f * Notdef - 1.0f) == 3);

    /* The text after the word continues to the right. */
    assert(clusterStartAt(line, hebrew + 4.0f * Notdef + 1.0f) == 7);
    assert(clusterStartAt(line, hebrew + 5.0f * Notdef + 1.0f) == 8);
    assert(clusterStartAt(line, hebrew + 5.0f * Notdef + C + 1.0f) == 9);
    assert(clusterStartAt(line, TRComposedLineGetWidth(line)) == TRInvalidIndex);

    TRComposedLineRelease(line);

    /* In a right-to-left paragraph the first letter is at the right end of the line. */
    Fixture g(u"\u05E9\u05DC\u05D5\u05DD");
    line = g.line(0, 4);
    assert(TRComposedLineGetParagraphLevel(line) == 1);
    assert(clusterStartAt(line, 1.0f) == 3);
    assert(clusterStartAt(line, Notdef + 1.0f) == 2);
    assert(clusterStartAt(line, 2.0f * Notdef + 1.0f) == 1);
    assert(clusterStartAt(line, 4.0f * Notdef - 1.0f) == 0);
    assert(clusterStartAt(line, 4.0f * Notdef) == TRInvalidIndex);
    TRComposedLineRelease(line);
}

void ComposedLineTests::testClusterStartOfSurrogatePair() {
    Fixture f(u"a\U0001F600" "b");
    TRComposedLineRef line = f.line(0, 4);

    /* The caret edge in the middle of the pair does not split it. */
    assert(clusterStartAt(line, A - 1.0f) == 0);
    assert(clusterStartAt(line, A + 1.0f) == 1);
    assert(clusterStartAt(line, A + Notdef / 2.0f - 1.0f) == 1);
    assert(clusterStartAt(line, A + Notdef / 2.0f + 1.0f) == 1);
    assert(clusterStartAt(line, A + Notdef - 1.0f) == 1);
    assert(clusterStartAt(line, A + Notdef + 1.0f) == 3);
    TRComposedLineRelease(line);

    /* A line that is cut in the middle of the pair starts at its start. */
    line = f.line(2, 4);
    assert(clusterStartAt(line, 1.0f) == 2);
    assert(clusterStartAt(line, Notdef / 2.0f + 1.0f) == 3);
    TRComposedLineRelease(line);
}

void ComposedLineTests::testClusterStartOfComplexScript() {
    /* Lam with alef, then a letter with a mark, in a font that shapes them into joined glyphs. */
    const char *urduFont = "NotoNastaliqUrdu-Regular.ttf";
    const u16string strings[] = { u"\u0644\u0627", u"\u0627\u0628\u064E\u0631\u0627", u"\u0627\u0628\u0631" };

    for (const u16string &string : strings) {
        Fixture f(string, urduFont, 40.0f);
        TRUInteger length = TRTypesetterGetLength(f.text);
        TRComposedLineRef line = f.line(0, length);
        TRFloat width = TRComposedLineGetWidth(line);
        vector<bool> isHit(length, false);

        /* Every position hits a cluster start of its run, and every cluster is hit somewhere. */
        for (TRFloat distance = 0.0f; distance < width; distance += 0.25f) {
            TRUInteger clusterStart = clusterStartAt(line, distance);
            assert(clusterStart != TRInvalidIndex && clusterStart < length);

            TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);
            assert(TRGlyphRunGetClusterStart(run, clusterStart) == clusterStart);
            isHit[clusterStart] = true;
        }

        TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);
        assert(TRGlyphRunGetBidiLevel(run) == 1);

        for (TRUInteger index = 0; index < length; index++) {
            if (TRGlyphRunGetClusterStart(run, index) == index) {
                assert(isHit[index] || TRGlyphRunGetClusterEnd(run, index) == index);
            } else {
                assert(!isHit[index]);
            }
        }

        /* The start of the text is at the right end. */
        assert(clusterStartAt(line, width - 0.1f) == 0);
        assert(clusterStartAt(line, width) == TRInvalidIndex);
        TRComposedLineRelease(line);
    }
}

namespace {

struct Edges {
    vector<pair<TRFloat, TRFloat>> parts;
};

void collectEdge(void *userData, TRFloat left, TRFloat right, TRBoolean *) {
    static_cast<Edges *>(userData)->parts.push_back({ left, right });
}

}

void ComposedLineTests::testEnumerateVisualEdges() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);

    Edges edges;
    assert(TRComposedLineEnumerateVisualEdges(line, 1, 2, collectEdge, &edges));
    assert(edges.parts.size() == 1);
    assert(edges.parts[0].first == A && edges.parts[0].second == A + B + C);

    /* The whole line is a range, and an empty one has nothing. */
    edges.parts.clear();
    assert(TRComposedLineEnumerateVisualEdges(line, 0, 3, collectEdge, &edges));
    assert(edges.parts.size() == 1);
    assert(edges.parts[0].first == 0.0f && edges.parts[0].second == A + B + C);

    edges.parts.clear();
    assert(TRComposedLineEnumerateVisualEdges(line, 1, 0, collectEdge, &edges));
    assert(edges.parts.empty());

    /* A range that is not within the line has nothing, and the function says so. */
    assert(!TRComposedLineEnumerateVisualEdges(line, 0, 100, collectEdge, &edges));
    assert(!TRComposedLineEnumerateVisualEdges(line, 5, 3, collectEdge, &edges));
    assert(edges.parts.empty());

    TRComposedLineRelease(line);
}

void ComposedLineTests::testIndicesAreChecked() {
    const TRUInteger max = TRInvalidIndex;
    Fixture f(u"abcabc");
    TRComposedLineRef line = f.line(2, 5);

    /* There is a run only for an index that is less than their count. */
    assert(TRComposedLineGetGlyphRun(line, 0) != nullptr);
    assert(TRComposedLineGetGlyphRun(line, TRComposedLineGetGlyphRunCount(line)) == nullptr);
    assert(TRComposedLineGetGlyphRun(line, max) == nullptr);

    /* A code unit that is out of the line has no distance. */
    TRFloat distance = -1.0f;
    assert(TRComposedLineGetCodeUnitDistance(line, 2, &distance));
    TRFloat start = distance;
    assert(TRComposedLineGetCodeUnitDistance(line, 5, &distance));
    TRFloat end = distance;
    distance = -1.0f;
    assert(!TRComposedLineGetCodeUnitDistance(line, 0, &distance));
    assert(!TRComposedLineGetCodeUnitDistance(line, 1, &distance));
    assert(!TRComposedLineGetCodeUnitDistance(line, 6, &distance));
    assert(!TRComposedLineGetCodeUnitDistance(line, max, &distance));
    assert(distance == -1.0f);

    /* Only a range that is within the line has parts, and nothing is passed for another one. */
    struct Collected {
        vector<pair<TRFloat, TRFloat>> parts;
    } collected;
    auto collect = [](void *userData, TRFloat left, TRFloat right, TRBoolean *) {
        static_cast<Collected *>(userData)->parts.push_back({ left, right });
    };

    assert(TRComposedLineEnumerateVisualEdges(line, 2, 3, collect, &collected));
    assert(collected.parts.size() == 1);
    assert(collected.parts[0].first == 0.0f && collected.parts[0].second == end - start);

    collected.parts.clear();
    assert(!TRComposedLineEnumerateVisualEdges(line, 0, max, collect, &collected));
    assert(!TRComposedLineEnumerateVisualEdges(line, 0, 4, collect, &collected));
    assert(!TRComposedLineEnumerateVisualEdges(line, 2, 4, collect, &collected));
    assert(!TRComposedLineEnumerateVisualEdges(line, 5, 4, collect, &collected));
    assert(!TRComposedLineEnumerateVisualEdges(line, max, max, collect, &collected));
    assert(!TRComposedLineEnumerateVisualEdges(line, 1, 2, collect, &collected));
    assert(collected.parts.empty());

    /* An empty range is within the line, and has no parts. */
    assert(TRComposedLineEnumerateVisualEdges(line, 3, 0, collect, &collected));
    assert(collected.parts.empty());

    /* The queries of a run need a code unit of the run. */
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);
    TRUInteger runStart = TRGlyphRunGetStartIndex(run);
    TRUInteger runEnd = TRGlyphRunGetEndIndex(run);

    assert(TRGlyphRunGetClusterStart(run, runStart) == runStart);
    assert(TRGlyphRunGetClusterEnd(run, runEnd - 1) == runEnd);
    assert(TRGlyphRunGetClusterStart(run, runStart - 1) == TRInvalidIndex);
    assert(TRGlyphRunGetClusterStart(run, runEnd) == TRInvalidIndex);
    assert(TRGlyphRunGetClusterEnd(run, max) == TRInvalidIndex);

    /* The distance is for the boundaries of the run, and the clusters that it splits. */
    assert(TRGlyphRunGetCodeUnitDistance(run, runStart, &distance));
    assert(TRGlyphRunGetCodeUnitDistance(run, runEnd, &distance));
    assert(!TRGlyphRunGetCodeUnitDistance(run, runStart - TRGlyphRunGetStartExtraLength(run) - 1,
        &distance));
    assert(!TRGlyphRunGetCodeUnitDistance(run, runEnd + TRGlyphRunGetEndExtraLength(run) + 1,
        &distance));
    assert(!TRGlyphRunGetCodeUnitDistance(run, max, &distance));

    TRComposedLineRelease(line);
}

void ComposedLineTests::testInkBoxRestoresRenderer() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);

    TRTypefaceRef other = createTestTypeface("Roboto-Variable.abc.ttf");
    TRRendererRef renderer = TRRendererCreate();
    TRRendererSetTypeface(renderer, other);
    TRRendererSetTypeSize(renderer, 7.0f);
    TRRendererSetScaleX(renderer, 3.0f);
    TRRendererSetScaleY(renderer, 4.0f);
    TRRendererSetWritingDirection(renderer, TRWritingDirectionRightToLeft);
    TRTypefaceRelease(other);

    TRRect box = TRGlyphRunComputeInkBox(run, renderer);
    assert(box.size.width > 0.0f && box.size.height > 0.0f);
    TRRect lineBox = TRComposedLineComputeInkBox(line, renderer);
    assert(lineBox.size.width > 0.0f);

    /* The renderer was set up for the run to measure it, and it is as it was after that. */
    assert(renderer->typeface != f.typeface);
    assert(renderer->typeSize == 7.0f);
    assert(renderer->scaleX == 3.0f && renderer->scaleY == 4.0f);
    assert(renderer->writingDirection == TRWritingDirectionRightToLeft);

    /* A renderer without a typeface has none after it either. */
    TRRendererRef bare = TRRendererCreate();
    TRGlyphRunComputeInkBox(run, bare);
    assert(renderer != bare && bare->typeface == nullptr);

    TRRendererRelease(bare);
    TRRendererRelease(renderer);
    TRComposedLineRelease(line);
}

namespace {

void stopAfterFirst(void *userData, TRFloat, TRFloat, TRBoolean *stop) {
    auto *count = static_cast<size_t *>(userData);

    (*count)++;
    *stop = TRTrue;
}

}

void ComposedLineTests::testEnumerationCanStop() {
    /* A line of two runs: the right-to-left text is a run of its own. */
    Fixture f(u"ab\u0627\u0628c");
    TRComposedLineRef line = f.line(0, 5);
    assert(TRComposedLineGetGlyphRunCount(line) >= 2);

    size_t all = 0;
    auto count = [](void *userData, TRFloat, TRFloat, TRBoolean *) {
        (*static_cast<size_t *>(userData))++;
    };
    assert(TRComposedLineEnumerateVisualEdges(line, 0, 5, count, &all));
    assert(all >= 2);

    size_t stopped = 0;
    assert(TRComposedLineEnumerateVisualEdges(line, 0, 5, stopAfterFirst, &stopped));
    assert(stopped == 1);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testPenOffset() {
    Fixture f(u"ab c ");
    TRComposedLineRef line = f.line(0, 5);

    /* The width without the trailing whitespace is 4243 - 908 + 908 = 3171 + 1072. */
    TRFloat visible = A + B + Notdef + C;
    assert(TRComposedLineGetWidth(line) == visible + Notdef);
    assert(TRComposedLineGetPenOffset(line, 0.0f, 10000.0f) == 0.0f);
    assert(TRComposedLineGetPenOffset(line, 1.0f, 10000.0f) == 10000.0f - visible);
    assert(TRComposedLineGetPenOffset(line, 0.5f, 10000.0f) == (10000.0f - visible) * 0.5f);

    TRComposedLineRelease(line);

    /* In a right-to-left paragraph the whitespace is at the left of the line, so it moves back. */
    Fixture rtl(u"\u05E9\u05DC ");
    line = rtl.line(0, 3);
    assert(TRComposedLineGetParagraphLevel(line) == 1);
    TRFloat extent = TRComposedLineGetWidth(line);
    TRFloat trailing = TRComposedLineGetTrailingWhitespaceExtent(line);
    assert(trailing == Notdef);
    assert(TRComposedLineGetPenOffset(line, 1.0f, 5000.0f) == (5000.0f - (extent - trailing)) - trailing);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testPaintAttributesSplitRuns() {
    Fixture f(u"abc");

    TRAttribute color = {};
    color.type = TRAttributeForegroundColor;
    color.value.foregroundColor = TRColorMake(0xFF, 0x11, 0x22, 0x33);
    TRTypesetterSetAttribute(f.text, 1, 1, &color);

    TRComposedLineRef line = f.line(0, 3);

    /* There is a run for each part that is painted alike, though the text is shaped as a whole. */
    assert(TRComposedLineGetGlyphRunCount(line) == 3);

    TRGlyphRunRef plain = TRComposedLineGetGlyphRun(line, 0);
    TRGlyphRunRef colored = TRComposedLineGetGlyphRun(line, 1);
    TRGlyphRunRef last = TRComposedLineGetGlyphRun(line, 2);

    assert(TRGlyphRunGetStartIndex(plain) == 0 && (TRGlyphRunGetEndIndex(plain) - TRGlyphRunGetStartIndex(plain)) == 1);
    assert(TRGlyphRunGetStartIndex(colored) == 1);
    assert(TRGlyphRunGetStartIndex(last) == 2);

    TRColor value = 0;
    assert(!TRGlyphRunGetForegroundColor(plain, &value));
    assert(TRGlyphRunGetForegroundColor(colored, &value) && value == TRColorMake(0xFF, 0x11, 0x22, 0x33));
    assert(!TRGlyphRunGetForegroundColor(last, &value));

    /* Each run starts where the one before it ends, and the line is as wide as all of them. */
    assert(TRGlyphRunGetOrigin(plain).x == 0.0f);
    assert(TRGlyphRunGetOrigin(colored).x == A);
    assert(TRGlyphRunGetOrigin(last).x == A + B);
    assert(TRComposedLineGetWidth(line) == A + B + C);

    /* The glyphs of each run are its own. */
    assert(TRGlyphRunGetGlyphIDsPtr(colored)[0] == 2);
    assert(TRGlyphRunGetGlyphIDsPtr(last)[0] == 3);

    TRComposedLineRelease(line);

    /* A line that covers a part of the paint spans only has the parts of them. */
    line = f.line(1, 3);
    assert(TRComposedLineGetGlyphRunCount(line) == 2);
    assert(TRGlyphRunGetStartIndex(TRComposedLineGetGlyphRun(line, 0)) == 1);
    TRComposedLineRelease(line);
}

void ComposedLineTests::testDecorationAttributesSplitRuns() {
    Fixture f(u"abc");

    TRAttribute background = {};
    background.type = TRAttributeBackgroundColor;
    background.value.backgroundColor = TRColorMake(0xFF, 0x01, 0x02, 0x03);
    TRTypesetterSetAttribute(f.text, 0, 2, &background);

    TRAttribute underline = {};
    underline.type = TRAttributeUnderline;
    underline.value.underline = TRTrue;
    TRTypesetterSetAttribute(f.text, 1, 1, &underline);

    TRAttribute strikethrough = {};
    strikethrough.type = TRAttributeStrikethrough;
    strikethrough.value.strikethrough = TRTrue;
    TRTypesetterSetAttribute(f.text, 1, 2, &strikethrough);

    TRAttribute decoration = {};
    decoration.type = TRAttributeDecorationColor;
    decoration.value.decorationColor = TRColorMake(0xFF, 0x04, 0x05, 0x06);
    TRTypesetterSetAttribute(f.text, 2, 1, &decoration);

    TRComposedLineRef line = f.line(0, 3);

    /* Every change of them makes a run of its own, though the text is shaped as a whole. */
    assert(TRComposedLineGetGlyphRunCount(line) == 3);

    TRGlyphRunRef first = TRComposedLineGetGlyphRun(line, 0);
    TRGlyphRunRef second = TRComposedLineGetGlyphRun(line, 1);
    TRGlyphRunRef third = TRComposedLineGetGlyphRun(line, 2);
    assert(TRGlyphRunGetStartIndex(second) == 1 && TRGlyphRunGetStartIndex(third) == 2);

    const TRColor firstColor = TRColorMake(0xFF, 0x01, 0x02, 0x03);
    const TRColor decorationColor = TRColorMake(0xFF, 0x04, 0x05, 0x06);
    TRColor color = 0;
    bool isSet = TRGlyphRunGetBackgroundColor(first, &color);
    assert(isSet == true && color == firstColor);
    isSet = TRGlyphRunGetBackgroundColor(second, &color);
    assert(isSet == true && color == firstColor);
    isSet = TRGlyphRunGetBackgroundColor(third, &color);
    assert(isSet == false);

    assert(!TRGlyphRunHasUnderline(first) && TRGlyphRunHasUnderline(second) && !TRGlyphRunHasUnderline(third));
    assert(!TRGlyphRunHasStrikethrough(first) && TRGlyphRunHasStrikethrough(second));
    assert(TRGlyphRunHasStrikethrough(third));

    isSet = TRGlyphRunGetDecorationColor(first, &color);
    assert(isSet == false);
    isSet = TRGlyphRunGetDecorationColor(second, &color);
    assert(isSet == false);
    isSet = TRGlyphRunGetDecorationColor(third, &color);
    assert(isSet == true && color == decorationColor);

    /* A copy and a justified copy keep them. */
    TRGlyphRunRef copy = TRGlyphRunCreateCopy(second);
    assert(TRGlyphRunHasUnderline(copy) && TRGlyphRunHasStrikethrough(copy));
    isSet = TRGlyphRunGetBackgroundColor(copy, &color);
    assert(isSet == true && color == firstColor);
    TRGlyphRunRelease(copy);

    const TRFloat wider[] = { B + 10.0f };
    TRGlyphRunRef justified = TRGlyphRunCreateJustified(third, wider);
    assert(TRGlyphRunHasStrikethrough(justified));
    isSet = TRGlyphRunGetDecorationColor(justified, &color);
    assert(isSet == true && color == decorationColor);
    TRGlyphRunRelease(justified);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testMixedDirections() {
    Fixture f(u"ab \u05E9\u05DC\u05D5\u05DD cd");
    TRComposedLineRef line = f.line(0, 10);
    size_t count = TRComposedLineGetGlyphRunCount(line);

    assert(count == 4);
    assert(TRComposedLineGetParagraphLevel(line) == 0);

    /* A single right-to-left word keeps its place in a left-to-right line. */
    const size_t starts[] = { 0, 3, 7, 8 };
    const size_t ends[] = { 3, 7, 8, 10 };
    TRFloat origin = 0.0f;

    for (size_t i = 0; i < count; i++) {
        TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, i);
        TRRange range = { TRGlyphRunGetStartIndex(run), TRGlyphRunGetEndIndex(run) - TRGlyphRunGetStartIndex(run) };

        assert(range.index == starts[i] && range.index + range.length == ends[i]);
        assert(TRGlyphRunGetOrigin(run).x == origin);
        origin += TRGlyphRunGetWidth(run);
    }

    assert(TRComposedLineGetWidth(line) == origin);
    assert(TRGlyphRunGetBidiLevel(TRComposedLineGetGlyphRun(line, 1)) == 1);
    assert(TRGlyphRunGetWritingDirection(TRComposedLineGetGlyphRun(line, 1)) == TRWritingDirectionRightToLeft);

    /* Distances inside of the right-to-left word grow from its right edge to the left. */
    TRGlyphRunRef hebrew = TRComposedLineGetGlyphRun(line, 1);
    assert(runDistance(hebrew, 3) == 4 * Notdef);
    assert(runDistance(hebrew, 4) == 3 * Notdef);
    assert(runDistance(hebrew, 7) == 0.0f);

    /*
     * The line positions follow the visual order. A boundary between two runs is that of the run
     * that it starts, so the one after the Hebrew word is at the start of the run that follows
     * it, which is on the far side of the word from where the word starts.
     */
    TRFloat latinWidth = A + B + Notdef;
    assert(lineDistance(line, 3) == latinWidth + 4 * Notdef);
    assert(lineDistance(line, 5) == latinWidth + 2 * Notdef);
    assert(lineDistance(line, 7) == latinWidth + 4 * Notdef);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testRightToLeftParagraph() {
    Fixture f(u"\u05E9\u05DC ab");
    TRComposedLineRef line = f.line(0, 5);

    assert(TRComposedLineGetParagraphLevel(line) == 1);

    /*
     * The Hebrew letters and the space after them are one run at the level of the paragraph, and the
     * Latin letters are embedded at the level above it, so they are on the left.
     */
    assert(TRComposedLineGetGlyphRunCount(line) == 2);
    TRGlyphRunRef latin = TRComposedLineGetGlyphRun(line, 0);
    TRGlyphRunRef hebrew = TRComposedLineGetGlyphRun(line, 1);

    assert(TRGlyphRunGetStartIndex(latin) == 3 && (TRGlyphRunGetEndIndex(latin) - TRGlyphRunGetStartIndex(latin)) == 2);
    assert(TRGlyphRunGetBidiLevel(latin) == 2);
    assert(TRGlyphRunGetStartIndex(hebrew) == 0 && (TRGlyphRunGetEndIndex(hebrew) - TRGlyphRunGetStartIndex(hebrew)) == 3);
    assert(TRGlyphRunGetBidiLevel(hebrew) == 1);

    assert(TRGlyphRunGetOrigin(latin).x == 0.0f);
    assert(TRGlyphRunGetOrigin(hebrew).x == A + B);
    assert(TRComposedLineGetWidth(line) == A + B + 3 * Notdef);

    /* The start of the text is at the right end of the line. */
    assert(lineDistance(line, 0) == TRComposedLineGetWidth(line));
    assert(lineDistance(line, 1) == A + B + 2 * Notdef);
    assert(lineDistance(line, 2) == A + B + Notdef);
    assert(lineDistance(line, 3) == 0.0f);
    assert(lineDistance(line, 4) == A);

    /*
     * A position past the ends of a run gives the last or the first index of the run in the order
     * of its code units, in either direction, as it does on the platforms.
     */
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, TRComposedLineGetWidth(line) + 50.0f) == 3);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, -50.0f) == 0);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(line, A + B + 100.0f) == 3);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testRunsAreRelativeToTheirRange() {
    Fixture f(u"abcabc");
    setTestFloat(f.text, 3, 3, TRAttributeScaleX, 2.0f);
    TRComposedLineRef line = f.line(2, 5);

    /* The range goes across two text runs, which are shaped alike except for the scale. */
    assert(TRComposedLineGetGlyphRunCount(line) == 2);

    TRGlyphRunRef first = TRComposedLineGetGlyphRun(line, 0);
    TRGlyphRunRef second = TRComposedLineGetGlyphRun(line, 1);

    assert(TRGlyphRunGetGlyphCount(first) == 1 && TRGlyphRunGetGlyphIDsPtr(first)[0] == 3);
    assert(TRGlyphRunGetGlyphCount(second) == 2);
    assert(TRGlyphRunGetScaleX(first) == 1.0f && TRGlyphRunGetScaleX(second) == 2.0f);
    assert(TRGlyphRunGetWidth(first) == C);
    assert(TRGlyphRunGetWidth(second) == (A + B) * 2.0f);
    assert(TRGlyphRunGetOrigin(second).x == C);
    assert(TRComposedLineGetWidth(line) == C + (A + B) * 2.0f);
    assert(TRGlyphRunGetClusterStart(second, 4) == 4);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testClusterCutByLine() {
    /* The emoji is a cluster of two code units, and a line is cut in the middle of it. */
    Fixture f(u"a\U0001F600" "b");
    TRComposedLineRef line = f.line(2, 4);
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);

    assert(TRGlyphRunGetStartIndex(run) == 2 && (TRGlyphRunGetEndIndex(run) - TRGlyphRunGetStartIndex(run)) == 2);
    assert(TRGlyphRunGetStartExtraLength(run) == 1);
    assert(TRGlyphRunGetEndExtraLength(run) == 0);

    /* It has the glyph of the cluster, which is shared with the other side of the cut. */
    assert(TRGlyphRunGetGlyphCount(run) == 2);
    assert(TRGlyphRunGetGlyphIDsPtr(run)[0] == 0 && TRGlyphRunGetGlyphIDsPtr(run)[1] == 2);

    /* The cluster map and the caret edges start at the first code unit of the cluster. */
    assert(TRGlyphRunGetClusterMapCount(run) == 3);
    assert((sizes(TRGlyphRunGetClusterMapPtr(run), 3) == vector<TRUInteger>{ 0, 0, 1 }));

    assert(TRGlyphRunGetClusterStart(run, 2) == 1);
    assert(TRGlyphRunGetClusterEnd(run, 2) == 3);
    assert(TRGlyphRunGetClusterStart(run, 3) == 3);

    /* Distances are measured from the cut, so those inside the cluster are negative or zero. */
    assert(runDistance(run, 2) == 0.0f);
    assert(runDistance(run, 3) == Notdef / 2.0f);
    assert(runDistance(run, 4) == Notdef / 2.0f + B);
    assert(TRGlyphRunGetWidth(run) == Notdef / 2.0f + B);

    TRComposedLineRelease(line);

    /* A line that ends in the middle has extra code units at its end instead. */
    line = f.line(0, 2);
    run = TRComposedLineGetGlyphRun(line, 0);
    assert(TRGlyphRunGetStartExtraLength(run) == 0 && TRGlyphRunGetEndExtraLength(run) == 1);
    assert(TRGlyphRunGetClusterMapCount(run) == 3);
    assert(TRGlyphRunGetGlyphCount(run) == 2);
    assert(TRGlyphRunGetWidth(run) == A + Notdef / 2.0f);
    TRComposedLineRelease(line);
}

/*
 * A digit and a keycap between Urdu words make a left-to-right run of the Arabic script, which is
 * shaped backward, and whose only cluster has a glyph for each of the two characters.
 */
void ComposedLineTests::testBackwardClusterOfManyGlyphs() {
    Fixture f(u"2\u20E3 \u0645\u0644\u06A9", "NotoNastaliqUrdu-Regular.ttf", 100.0f);
    TRComposedLineRef line = f.line(0, 6);
    TRFloat lineAdvance = 0.0f;
    bool isFound = false;

    for (TRUInteger i = 0; i < TRComposedLineGetGlyphRunCount(line); i++) {
        TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, i);
        const TRFloat *advances = TRGlyphRunGetGlyphAdvancesPtr(run);
        TRFloat runAdvance = 0.0f;

        for (TRUInteger j = 0; j < TRGlyphRunGetGlyphCount(run); j++) {
            runAdvance += advances[j];
        }

        if (TRGlyphRunGetStartIndex(run) == 0) {
            isFound = true;
            assert(TRGlyphRunGetEndIndex(run) == 2);
            assert(TRGlyphRunIsBackward(run));
            assert(TRGlyphRunGetGlyphCount(run) == 2);
        }

        assert(fabsf(TRGlyphRunGetWidth(run) - runAdvance) < 1e-3f);
        lineAdvance += runAdvance;
    }

    assert(isFound);
    assert(fabsf(TRComposedLineGetWidth(line) - lineAdvance) < 1e-3f);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testJustifiedCopiesAreIndependent() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);
    TRGlyphRunRef run = (TRGlyphRunRef)TRComposedLineGetGlyphRun(line, 0);

    const TRFloat wider[] = { A + 10.0f, B + 20.0f, C + 30.0f };
    TRGlyphRunRef justified = TRGlyphRunCreateJustified(run, wider);
    assert(justified != nullptr);

    /* The justified run has its own advances and edges, and shares the glyphs. */
    assert(TRGlyphRunGetAdvances(justified) == justified->justifiedAdvances);
    assert((floats(TRGlyphRunGetGlyphAdvancesPtr(justified), 3) == vector<TRFloat>{ A + 10, B + 20, C + 30 }));
    assert(TRGlyphRunGetGlyphIDsPtr(justified) == TRGlyphRunGetGlyphIDsPtr(run));
    assert(TRGlyphRunGetWidth(justified) == A + B + C + 60.0f);
    assert(runDistance(justified, 1) == A + 10.0f);
    assert(runDistance(justified, 2) == A + B + 30.0f);

    /* The original is not changed. */
    assert(TRGlyphRunGetWidth(run) == A + B + C);
    assert(TRGlyphRunGetGlyphAdvancesPtr(run)[0] == A);

    /* A copy of a justified run is justified too. */
    TRGlyphRunRef copy = TRGlyphRunCreateCopy(justified);
    assert(TRGlyphRunGetWidth(copy) == A + B + C + 60.0f);
    assert(TRGlyphRunGetAdvances(copy) == copy->justifiedAdvances);
    assert(copy->justifiedAdvances != justified->justifiedAdvances);

    TRGlyphRunRelease(copy);
    TRGlyphRunRelease(justified);
    TRComposedLineRelease(line);
}

void ComposedLineTests::testLineMetricsFromTallestRun() {
    Fixture f(u"abc");
    setTestFloat(f.text, 1, 1, TRAttributeTypeSize, 4096.0f);
    TRComposedLineRef line = f.line(0, 3);

    /* The line takes the greatest ascent and descent of its runs. */
    assert(TRComposedLineGetGlyphRunCount(line) == 3);
    assert(TRComposedLineGetAscent(line) == 3800.0f);
    assert(TRComposedLineGetDescent(line) == 1000.0f);
    assert(TRGlyphRunGetAscent(TRComposedLineGetGlyphRun(line, 0)) == 1900.0f);
    assert(TRGlyphRunGetAscent(TRComposedLineGetGlyphRun(line, 1)) == 3800.0f);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testBoundingBox() {
    Fixture f(u"abc");
    TRComposedLineRef line = f.line(0, 3);

    TRRendererRef renderer = TRRendererCreate();
    TRGlyphCacheRef cache = TRGlyphCacheCreate(1024 * 1024);
    TRRendererSetGlyphCache(renderer, cache);

    TRRect box = TRComposedLineComputeInkBox(line, renderer);
    assert(box.size.width > 0.0f && box.size.height > 0.0f);

    /* The glyphs are above the baseline, and the box is to the right of the start of the line. */
    assert(box.origin.y < 0.0f);
    assert(box.origin.x + box.size.width <= TRComposedLineGetWidth(line) + 4.0f);

    /* The box is the same for a run alone. */
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 0);
    TRRect runBox = TRGlyphRunComputeInkBox(run, renderer);
    assert(runBox.origin.x == box.origin.x && runBox.size.width == box.size.width);

    TRRendererRelease(renderer);
    TRGlyphCacheRelease(cache);
    TRComposedLineRelease(line);
}

namespace {

void computeRoom(void *userData, TRFloat layoutWidth, TRReplacementRoom *room) {
    room->ascent = 300.0f;
    room->descent = 100.0f;
    room->extent = *static_cast<TRFloat *>(userData) + (layoutWidth > 0.0f ? layoutWidth : 0.0f);
}

TRReplacementRef createReplacement(TRFloat *width, bool isBlock) {
    TRReplacementCallbacks callbacks = { computeRoom, nullptr };
    return TRReplacementCreate(&callbacks, width,
        isBlock ? TRReplacementKindBlock : TRReplacementKindInline);
}

}

void ComposedLineTests::testReplacementLines() {
    Fixture f(u"a\uFFFCb");
    TRFloat width = 500.0f;
    TRReplacementRef replacement = createReplacement(&width, false);

    TRAttribute attribute = {};
    attribute.type = TRAttributeReplacement;
    attribute.value.replacement = replacement;
    TRTypesetterSetAttribute(f.text, 1, 1, &attribute);

    TRComposedLineRef line = f.line(0, 3);
    assert(TRComposedLineGetGlyphRunCount(line) == 3);

    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 1);
    assert(TRGlyphRunGetReplacement(run) == replacement);
    assert(TRGlyphRunGetWidth(run) == 500.0f);
    assert(TRGlyphRunGetAscent(run) == 300.0f && TRGlyphRunGetDescent(run) == 100.0f);
    assert(TRGlyphRunGetLeading(run) == 0.0f);
    assert(TRGlyphRunGetGlyphCount(run) == 1);
    assert(TRGlyphRunGetOrigin(run).x == A);

    /* The line is as wide as all of it, and as tall as its tallest run. */
    assert(TRComposedLineGetWidth(line) == A + 500.0f + B);
    assert(TRComposedLineGetAscent(line) == 1900.0f);
    assert(TRComposedLineGetLeading(line) == 0.0f);
    assert(lineDistance(line, 2) == A + 500.0f);

    /* Its box is that of its room. */
    TRRendererRef renderer = TRRendererCreate();
    TRRect box = TRGlyphRunComputeInkBox(run, renderer);
    assert(box.size.width == 500.0f && box.size.height == 400.0f);
    TRRendererRelease(renderer);

    TRComposedLineRelease(line);
    TRReplacementRelease(replacement);
}

void ComposedLineTests::testBlockLine() {
    Fixture f(u"\uFFFC\n");
    TRFloat width = 0.0f;
    TRReplacementRef block = createReplacement(&width, true);

    TRAttribute attribute = {};
    attribute.type = TRAttributeReplacement;
    attribute.value.replacement = block;
    TRTypesetterSetAttribute(f.text, 0, 1, &attribute);

    TRComposedLineRef line = f.line(0, 2);

    /* The line of a block has the metrics of the block, not those of the newline after it. */
    assert(TRComposedLineIsBlock(line));
    assert(TRComposedLineGetAscent(line) == 300.0f);
    assert(TRComposedLineGetDescent(line) == 100.0f);
    assert(TRComposedLineGetLeading(line) == 0.0f);

    TRComposedLineRelease(line);

    /* A line that is made for a frame gets the room that the width of the frame gives. */
    line = LineResolverCreateSimpleLine(&f.typesetter->source, 0, 2, 120.0f);
    assert(TRComposedLineGetWidth(line) >= 120.0f);
    assert(TRGlyphRunGetWidth(TRComposedLineGetGlyphRun(line, 0)) == 120.0f);
    TRComposedLineRelease(line);

    line = TRTypesetterCreateSimpleLine(f.typesetter, 0, 2, 150.0f);
    assert(line != nullptr);
    assert(TRGlyphRunGetWidth(TRComposedLineGetGlyphRun(line, 0)) == 150.0f);
    assert(!TRComposedLineIsTruncated(line));
    TRComposedLineRelease(line);

    TRReplacementRelease(block);
}

static TRComposedLineRef makeToken(TRTypesetterRef typesetter, TRRange range, TRTruncationPlace place,
    const char16_t *token) {
    TRComposedLineRef line = TRTypesetterCreateTruncationToken(typesetter, range.index, range.length, place, token,
        std::char_traits<char16_t>::length(token), TRStringEncodingUTF16);
    assert(line != nullptr);

    return line;
}

void ComposedLineTests::testTruncation() {
    Fixture f(u"abcabc");
    TRTypesetterRef typesetter = f.make();
    const TRRange all = { 0, 6 };
    const TRFloat extent = 3500.0f;

    /* The token is 'c', so 2428 units are left for the text. */
    TRComposedLineRef token = makeToken(typesetter, all, TRTruncationPlaceEnd, u"c");
    assert(TRComposedLineGetWidth(token) == C);

    TRComposedLineRef end = TRTypesetterCreateTruncatedLine(typesetter, all.index, all.length, extent,
        TRBreakModeCharacter, TRTruncationPlaceEnd, token);
    assert(end != nullptr);
    assert(TRComposedLineGetWidth(end) == A + B + C);
    assert(TRComposedLineGetStartIndex(end) == 0);
    assert(TRComposedLineGetEndIndex(end) == 6);
    assert(TRComposedLineGetGlyphRunCount(end) == 2);
    assert(TRComposedLineIsTruncated(end));

    TRComposedLineRef start = TRTypesetterCreateTruncatedLine(typesetter, all.index, all.length, extent,
        TRBreakModeCharacter, TRTruncationPlaceStart, token);
    assert(start != nullptr);
    assert(TRComposedLineGetWidth(start) == C + B + C);
    assert(TRComposedLineGetStartIndex(start) == 0);
    assert(TRComposedLineGetEndIndex(start) == 6);
    assert(TRComposedLineGetGlyphRunCount(start) == 2);
    assert(TRComposedLineIsTruncated(start));

    TRComposedLineRef middle = TRTypesetterCreateTruncatedLine(typesetter, all.index, all.length, extent,
        TRBreakModeCharacter, TRTruncationPlaceMiddle, token);
    assert(middle != nullptr);
    assert(TRComposedLineGetWidth(middle) == A + C + C);
    assert(TRComposedLineGetStartIndex(middle) == 0);
    assert((TRComposedLineGetEndIndex(middle) - TRComposedLineGetStartIndex(middle)) == 6);
    assert(TRComposedLineGetGlyphRunCount(middle) == 3);
    assert(TRComposedLineIsTruncated(middle));

    /* The token has the range [0, 1) in its own text, which must not match the text at index 0. */
    Edges edges;
    assert(TRComposedLineEnumerateVisualEdges(end, 0, 6, collectEdge, &edges));
    assert(edges.parts.size() == 1);
    assert(TRComposedLineGetCodeUnitIndexAtDistance(end, A + B + C / 2.0f) == 2);

    /* Nothing is cut out if the text fits. */
    TRComposedLineRef fits = TRTypesetterCreateTruncatedLine(typesetter, all.index, all.length, 10000.0f,
        TRBreakModeCharacter, TRTruncationPlaceEnd, token);
    assert(fits != nullptr);
    assert(TRComposedLineGetWidth(fits) == 2.0f * (A + B + C));
    assert(TRComposedLineGetGlyphRunCount(fits) == 1);
    assert(!TRComposedLineIsTruncated(fits));

    TRComposedLineRelease(fits);
    TRComposedLineRelease(middle);
    TRComposedLineRelease(start);
    TRComposedLineRelease(end);
    TRComposedLineRelease(token);
}

void ComposedLineTests::testTruncationToken() {
    Fixture f(u"abc");
    TRTypesetterRef typesetter = f.make();

    /* The default token has three dots, as the test font lacks the ellipsis character. */
    TRComposedLineRef token = TRTypesetterCreateTruncationToken(typesetter, 0, 3,
        TRTruncationPlaceEnd, nullptr, 0, TRStringEncodingUTF16);
    assert(token != nullptr);
    assert(TRComposedLineGetWidth(token) == 3.0f * Notdef);
    TRComposedLineRelease(token);

    token = makeToken(typesetter, { 0, 3 }, TRTruncationPlaceEnd, u"bb");
    assert(TRComposedLineGetWidth(token) == 2.0f * B);
    TRComposedLineRelease(token);
}

void ComposedLineTests::testDefaultTokenEncodings() {
    /* The default token is made in the encoding of the text, so each of them has its own code units. */
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    const TRStringEncoding encodings[] = {
        TRStringEncodingUTF8, TRStringEncodingUTF16, TRStringEncodingUTF32
    };

    for (TRStringEncoding encoding : encodings) {
        TRMutableTypesetterRef text = TRTypesetterCreateMutable(encoding, nullptr, 0);
        assert(text != nullptr);

        const char32_t source[] = U"abc";
        TRBoolean isAppended = TRFalse;

        for (TRUInteger index = 0; index < 3; index++) {
            if (encoding == TRStringEncodingUTF8) {
                const char unit = static_cast<char>(source[index]);
                isAppended = TRTypesetterAppendCodeUnits(text, &unit, 1);
            } else if (encoding == TRStringEncodingUTF16) {
                const char16_t unit = static_cast<char16_t>(source[index]);
                isAppended = TRTypesetterAppendCodeUnits(text, &unit, 1);
            } else {
                isAppended = TRTypesetterAppendCodeUnits(text, &source[index], 1);
            }

            assert(isAppended);
        }

        TRAttribute attribute = {};
        attribute.type = TRAttributeTypeface;
        attribute.value.typeface = typeface;
        TRTypesetterSetAttribute(text, 0, 3, &attribute);

        attribute.type = TRAttributeTypeSize;
        attribute.value.typeSize = EmSize;
        TRTypesetterSetAttribute(text, 0, 3, &attribute);

        TRTypesetterRef typesetter = TRTypesetterCreateCopy(text);
        assert(typesetter != nullptr);

        TRComposedLineRef token = TRTypesetterCreateTruncationToken(typesetter, 0, 3,
            TRTruncationPlaceEnd, nullptr, 0, encoding);
        assert(token != nullptr);
        assert(TRComposedLineGetWidth(token) == 3.0f * Notdef);

        TRComposedLineRelease(token);
        TRTypesetterRelease(typesetter);
        TRTypesetterRelease(text);
    }

    TRTypefaceRelease(typeface);
}

void ComposedLineTests::testJustifiedLine() {
    Fixture f(u"a b ");
    TRTypesetterRef typesetter = f.make();
    const TRFloat natural = A + Notdef + B;

    TRComposedLineRef full = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, 1.0f, 4000.0f);
    assert(full != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(full) - 4000.0f) < 0.01f);

    /* Only the space is widened. */
    TRGlyphRunRef run = TRComposedLineGetGlyphRun(full, 0);
    assert(TRGlyphRunGetGlyphAdvancesPtr(run)[0] == A);
    assert(std::fabs(TRGlyphRunGetGlyphAdvancesPtr(run)[1] - (Notdef + 4000.0f - natural)) < 0.01f);
    assert(TRGlyphRunGetGlyphAdvancesPtr(run)[2] == B);

    TRComposedLineRef half = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, 0.5f, 4000.0f);
    assert(half != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(half) - (natural + (4000.0f - natural) / 2.0f)) < 0.01f);

    /* A trailing space is not counted for the justification. */
    TRComposedLineRef trailing = TRTypesetterCreateJustifiedLine(typesetter, 0, 4, 1.0f, 4000.0f);
    assert(trailing != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(trailing) - 4000.0f - Notdef) < 0.01f);

    /*
     * The extent is compared with the width without the trailing space, so one between that width
     * and the whole width still stretches the line, and the trailing space is added on top.
     */
    const TRFloat between = natural + Notdef / 2.0f;
    TRComposedLineRef narrow = TRTypesetterCreateJustifiedLine(typesetter, 0, 4, 1.0f, between);
    assert(narrow != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(narrow) - (between + Notdef)) < 0.01f);
    assert(TRComposedLineGetTrailingWhitespaceExtent(narrow) == Notdef);

    /* Without inner spaces, the line stays as it is. */
    TRComposedLineRef none = TRTypesetterCreateJustifiedLine(typesetter, 0, 1, 1.0f, 4000.0f);
    assert(none != nullptr);
    assert(TRComposedLineGetWidth(none) == A);

    /* A factor above 1 stretches the line no more than 1 does, and one below 0 leaves it as it is. */
    TRComposedLineRef over = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, 2.0f, 4000.0f);
    assert(over != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(over) - 4000.0f) < 0.01f);

    TRComposedLineRef under = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, -1.0f, 4000.0f);
    assert(under != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(under) - natural) < 0.01f);

    /* A NaN factor is kept, so the width is NaN as documented. */
    TRComposedLineRef unknown = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, NAN, 4000.0f);
    assert(unknown != nullptr);
    assert(std::isnan(TRComposedLineGetWidth(unknown)));

    /* A factor of 0 or less leaves the line as it is, whatever the extent is. */
    TRComposedLineRef endless = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, 0.0f, INFINITY);
    assert(endless != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(endless) - natural) < 0.01f);

    TRComposedLineRef negative = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, -1.0f,
        -INFINITY);
    assert(negative != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(negative) - natural) < 0.01f);

    TRComposedLineRef undefined = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, 0.0f, NAN);
    assert(undefined != nullptr);
    assert(std::fabs(TRComposedLineGetWidth(undefined) - natural) < 0.01f);

    /* With a factor above 0, an infinite extent makes the width infinite as well. */
    TRComposedLineRef infinite = TRTypesetterCreateJustifiedLine(typesetter, 0, 3, 0.5f, INFINITY);
    assert(infinite != nullptr);
    assert(TRComposedLineGetWidth(infinite) == INFINITY);

    /* Without inner spaces, a NaN factor or a NaN extent leaves the line as it is. */
    TRComposedLineRef unknownFactor = TRTypesetterCreateJustifiedLine(typesetter, 0, 1, NAN,
        4000.0f);
    assert(unknownFactor != nullptr);
    assert(TRComposedLineGetWidth(unknownFactor) == A);

    TRComposedLineRef unknownExtent = TRTypesetterCreateJustifiedLine(typesetter, 0, 1, 0.5f, NAN);
    assert(unknownExtent != nullptr);
    assert(TRComposedLineGetWidth(unknownExtent) == A);

    TRComposedLineRelease(unknownExtent);
    TRComposedLineRelease(unknownFactor);
    TRComposedLineRelease(infinite);
    TRComposedLineRelease(undefined);
    TRComposedLineRelease(negative);
    TRComposedLineRelease(endless);
    TRComposedLineRelease(unknown);
    TRComposedLineRelease(under);
    TRComposedLineRelease(over);
    TRComposedLineRelease(none);
    TRComposedLineRelease(narrow);
    TRComposedLineRelease(trailing);
    TRComposedLineRelease(half);
    TRComposedLineRelease(full);
}

void ComposedLineTests::testLinesOutliveTypesetter() {
    TRComposedLineRef line;

    {
        Fixture f(u"abc");
        line = f.line(0, 3);
    }

    /* The line keeps the shaped text that it needs, and the typeface. */
    assert(TRComposedLineGetWidth(line) == A + B + C);
    assert(TRGlyphRunGetGlyphIDsPtr(TRComposedLineGetGlyphRun(line, 0))[1] == 2);
    assert(TRGlyphRunGetTypeface(TRComposedLineGetGlyphRun(line, 0)) != nullptr);
    assert(runDistance(TRComposedLineGetGlyphRun(line, 0), 2) == A + B);

    TRComposedLineRelease(line);
}

void ComposedLineTests::testConcurrentLines() {
    Fixture f(u"ab c ab ca b");
    f.make();
    atomic<int> failures{0};
    vector<thread> threads;

    /* A typesetter is shared, and each thread makes the lines and uses them. */
    for (size_t t = 0; t < 8; t++) {
        threads.emplace_back([&]() {
            for (size_t i = 0; i < 100; i++) {
                TRComposedLineRef line = TRTypesetterCreateSimpleLine(f.typesetter, 1, 9, 0.0f);

                if (!line || (TRComposedLineGetEndIndex(line) - TRComposedLineGetStartIndex(line)) != 9
                        || lineDistance(line, 10) <= lineDistance(line, 2)) {
                    failures++;
                }

                if (line) {
                    TRComposedLineRelease(line);
                }
            }
        });
    }

    for (auto &t : threads) {
        t.join();
    }

    assert(failures == 0);
}

#ifdef STANDALONE_TESTING

int main() {
    ComposedLineTests tests;
    tests.run();

    return 0;
}

#endif
