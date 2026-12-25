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
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

#include <SheenBidi/SheenBidi.h>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRAttributeList.h>
#include <Tehreer/TRBase.h>
#include <Tehreer/TRComposedLine.h>
#include <Tehreer/TRGlyphRun.h>
#include <Tehreer/TRReplacement.h>
#include <Tehreer/TRSheenBidi.h>
#include <Tehreer/TRTypesetter.h>

#include "CustomAttributeTests.h"
#include "TestText.h"
#include "TestTypeface.h"

using namespace std;
using namespace Tehreer;

namespace {

/* A value that is equal to another one with the same key. */
struct Tag {
    explicit Tag(int key) : key(key) { }

    int key;
    atomic<int> references{0};
};

/* Compared by the keys of the tags. */
const TRAttributeType LinkType = TRAttributeFirstCustom;
/* Kept with `retain` and `release`, but compared by address. */
const TRAttributeType NoteType = TRAttributeFirstCustom + 1;
/* Has no callbacks at all. */
const TRAttributeType PlainType = TRAttributeFirstCustom + 2;
/* Applies to paragraphs. */
const TRAttributeType ParagraphType = TRAttributeFirstCustom + 3;
/* Keeps the text apart in shaping. */
const TRAttributeType ShapingType = TRAttributeFirstCustom + 4;
/* Has no group. */
const TRAttributeType QuietType = TRAttributeFirstCustom + 5;
/* Has no group, and applies to paragraphs. */
const TRAttributeType QuietParagraphType = TRAttributeFirstCustom + 6;
/* Has a group of the owner. */
const TRAttributeType OwnerType = TRAttributeFirstCustom + 7;
/* The number of registered attributes, which is enough for names of more than one digit. */
const TRUInteger RegisteredCount = 12;
/* The first type that was not registered. */
const TRAttributeType UnknownType = TRAttributeFirstCustom + RegisteredCount;

const TRAttributeGroup OwnerGroup = 7;

atomic<int> comparisons{0};

const Tag *tagOf(const void *value) {
    return static_cast<const Tag *>(value);
}

atomic<int> &referencesOf(const void *value) {
    return const_cast<Tag *>(tagOf(value))->references;
}

TRBoolean equalTags(const void *first, const void *second) {
    assert(first != nullptr && second != nullptr && first != second);
    comparisons++;

    /* Any value that is not zero is true. */
    return tagOf(first)->key == tagOf(second)->key ? 2 : 0;
}

void retainTag(const void *value) {
    assert(value != nullptr);
    referencesOf(value)++;
}

void releaseTag(const void *value) {
    assert(value != nullptr);
    assert(referencesOf(value)-- > 0);
}

void *failToAllocate(SBUInteger, void *) {
    return nullptr;
}

void deallocateNothing(void *, void *) { }

void computeRoom(void *, TRFloat, TRReplacementRoom *room) {
    room->ascent = 10.0f;
    room->descent = 2.0f;
    room->extent = 100.0f;
}

TRAttribute customAttribute(const Tag *tag, TRAttributeType type) {
    TRAttribute attribute = {};
    attribute.type = type;
    attribute.value.custom = tag;

    return attribute;
}

void setTag(TRMutableTypesetterRef text, TRUInteger index, TRUInteger length, const Tag *tag,
    TRAttributeType type = LinkType) {
    TRAttribute attribute = customAttribute(tag, type);
    assert(TRTypesetterSetAttribute(text, index, length, &attribute));
}

/* The value of an attribute at an index, and how far it goes. Without one, false is returned. */
bool readTag(TRTypesetterRef typesetter, TRUInteger index, const Tag **tag,
    TRUInteger *length = nullptr, TRAttributeType type = LinkType) {
    TRAttributeListRef list = TRTypesetterCopyAttributes(typesetter, index, length);
    assert(list != nullptr);

    bool isFound = false;
    for (TRUInteger i = 0; i < TRAttributeListGetCount(list); i++) {
        const TRAttribute *attribute = TRAttributeListGetItem(list, i);

        if (attribute->type == type) {
            *tag = tagOf(attribute->value.custom);
            isFound = true;
        }
    }

    TRAttributeListRelease(list);

    return isFound;
}

const Tag *tagAt(TRTypesetterRef typesetter, TRUInteger index, TRAttributeType type = LinkType) {
    const Tag *tag = nullptr;
    assert(readTag(typesetter, index, &tag, nullptr, type));

    return tag;
}

bool isEqual(TRTypesetterRef first, TRTypesetterRef second) {
    TRBoolean result = TRTypesetterIsEqual(first, second);
    assert(TRTypesetterIsEqual(second, first) == result);

    return result == TRTrue;
}

/* The value of a registered attribute in the list of a run, or NULL. */
const void *valueOfRun(TRGlyphRunRef run, TRAttributeType type) {
    TRAttributeListRef list = TRGlyphRunGetAttributes(run);
    const void *value = nullptr;

    for (TRUInteger i = 0; list && i < TRAttributeListGetCount(list); i++) {
        if (TRAttributeListGetItem(list, i)->type == type) {
            value = TRAttributeListGetItem(list, i)->value.custom;
        }
    }

    return value;
}

const Tag *tagOfRun(TRComposedLineRef line, TRUInteger runIndex, TRAttributeType type = LinkType) {
    return tagOf(valueOfRun(TRComposedLineGetGlyphRun(line, runIndex), type));
}

}

void CustomAttributeTests::run() {
    /* Attributes are registered for the whole process, before every other test. */
    testRegister();
    testUnknownTypes();
    testScopes();
    testGroups();
    testIndependentAttributes();
    testEquality();
    testNullValue();
    testNeighbouringValues();
    testDefaults();
    testDefaultsOfLines();
    testEditsAndCopies();
    testGlyphRuns();
    testTruncatedAndJustifiedLines();
    testConcurrentLines();
    testReplacements();
    testParagraphEdits();
    testManyAttributes();
}

void CustomAttributeTests::testRegister() {
    TRCustomAttributeInfo attributes[RegisteredCount] = {};

    for (auto &attribute : attributes) {
        attribute.group = TRAttributeGroupPaint;
        attribute.retain = retainTag;
        attribute.release = releaseTag;
    }
    attributes[LinkType - TRAttributeFirstCustom].equal = equalTags;
    attributes[PlainType - TRAttributeFirstCustom].retain = nullptr;
    attributes[PlainType - TRAttributeFirstCustom].release = nullptr;
    attributes[ParagraphType - TRAttributeFirstCustom].scope = TRAttributeScopeParagraph;
    attributes[ParagraphType - TRAttributeFirstCustom].equal = equalTags;
    attributes[ShapingType - TRAttributeFirstCustom].group = TRAttributeGroupShaping;
    attributes[ShapingType - TRAttributeFirstCustom].equal = equalTags;
    attributes[QuietType - TRAttributeFirstCustom].group = TRAttributeGroupNone;
    attributes[QuietParagraphType - TRAttributeFirstCustom].group = TRAttributeGroupNone;
    attributes[QuietParagraphType - TRAttributeFirstCustom].scope = TRAttributeScopeParagraph;
    attributes[OwnerType - TRAttributeFirstCustom].group = OwnerGroup;

    /* A typesetter that could not be created does not count as one. */
    assert(TRTypesetterCreate(nullptr, 3, TRStringEncodingUTF16, nullptr, 0) == nullptr);
    assert(TRTypesetterCreate("a", 1, 99, nullptr, 0) == nullptr);
    assert(TRTypesetterCreateMutable(99, nullptr, 0) == nullptr);

    assert(!TRAttributeRegisterCustom(nullptr, RegisteredCount));
    assert(!TRAttributeRegisterCustom(attributes, 0));

    /* A scope that is not valid, even in the last one, registers nothing. */
    attributes[RegisteredCount - 1].scope = 2;
    assert(!TRAttributeRegisterCustom(attributes, RegisteredCount));
    attributes[RegisteredCount - 1].scope = TRAttributeScopeCharacter;

    /* So does one of `retain` and `release` without the other. */
    attributes[RegisteredCount - 1].release = nullptr;
    assert(!TRAttributeRegisterCustom(attributes, RegisteredCount));
    attributes[RegisteredCount - 1].release = releaseTag;
    attributes[RegisteredCount - 1].retain = nullptr;
    assert(!TRAttributeRegisterCustom(attributes, RegisteredCount));
    attributes[RegisteredCount - 1].retain = retainTag;

    /* A registration that fails for the lack of memory can be made again. */
    SBAllocatorProtocol protocol = {};
    protocol.allocateBlock = failToAllocate;
    protocol.deallocateBlock = deallocateNothing;

    SBAllocatorRef allocator = SBAllocatorCreate(&protocol, nullptr);
    assert(allocator != nullptr);
    SBAllocatorSetDefault(allocator);
    assert(!TRAttributeRegisterCustom(attributes, RegisteredCount));
    SBAllocatorSetDefault(nullptr);
    SBAllocatorRelease(allocator);

    assert(TRAttributeRegisterCustom(attributes, RegisteredCount));

    /* They are registered once. */
    assert(!TRAttributeRegisterCustom(attributes, RegisteredCount));

    /* The descriptions were copied. */
    for (auto &attribute : attributes) {
        attribute = {};
    }
}

void CustomAttributeTests::testUnknownTypes() {
    Tag tag(1);
    TRMutableTypesetterRef text = makeTestText(u"abc");
    const TRAttributeType types[] = {
        0, 16, 0x7F, 0x8B, TRAttributeFirstCustom - 1, UnknownType, 0xFFFFFFFF
    };

    for (TRAttributeType type : types) {
        TRAttribute attribute = customAttribute(&tag, type);
        assert(!TRTypesetterSetAttribute(text, 0, 3, &attribute));
        assert(!TRTypesetterRemoveAttribute(text, 0, 3, type));
    }
    assert(tag.references == 0);

    TRTypesetterRelease(text);
}

void CustomAttributeTests::testScopes() {
    Tag paragraph(1), link(2);
    TRMutableTypesetterRef text = makeTestText(u"ab\ncd");

    /* A paragraph attribute covers the paragraphs that it touches, and a character one does not. */
    setTag(text, 1, 1, &paragraph, ParagraphType);
    setTag(text, 1, 1, &link, LinkType);

    const Tag *found = nullptr;
    TRUInteger length = 0;
    assert(readTag(text, 0, &found, &length, ParagraphType) && found == &paragraph);
    assert(!readTag(text, 0, &found) && !readTag(text, 3, &found, nullptr, ParagraphType));
    assert(tagAt(text, 2, ParagraphType) == &paragraph && !readTag(text, 2, &found));

    /* It is only removed from the paragraphs that lie wholly within the range. */
    assert(TRTypesetterRemoveAttribute(text, 0, 2, ParagraphType));
    assert(tagAt(text, 0, ParagraphType) == &paragraph);
    assert(TRTypesetterRemoveAttribute(text, 0, 3, ParagraphType));
    assert(!readTag(text, 1, &found, nullptr, ParagraphType) && paragraph.references == 0);

    TRTypesetterRelease(text);
    assert(link.references == 0);
}

void CustomAttributeTests::testGroups() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    Tag tag(1), same(1), quiet(2), owner(3);
    TRMutableTypesetterRef text = makeTestText(u"abc", typeface, 20.0f);

    auto runCount = [&]() {
        TRComposedLineRef line = TRTypesetterCreateSimpleLine(text, 0, 3, 0.0f);
        TRUInteger count = TRComposedLineGetGlyphRunCount(line);

        for (TRUInteger i = 0; i < count; i++) {
            /* A run has the value of shaping that the text has where it starts. */
            TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, i);
            const Tag *expected = nullptr;
            readTag(text, TRGlyphRunGetStartIndex(run), &expected, nullptr, ShapingType);
            assert(tagOfRun(line, i, ShapingType) == expected);
            assert(tagOfRun(line, i, QuietType) == nullptr);
            assert(tagOfRun(line, i, OwnerType) == nullptr);
        }
        TRComposedLineRelease(line);

        return count;
    };

    /* Neither no group nor a group of the owner splits the runs of a line. */
    setTag(text, 1, 1, &quiet, QuietType);
    setTag(text, 1, 1, &owner, OwnerType);
    assert(runCount() == 1);

    /* The group is that of the attribute in SheenBidi. */
    SBAttributeFilter filter = {};
    filter.attributeID = SBAttributeIDNone;
    filter.group = OwnerGroup;
    filter.scope = SBAttributeScopeAny;
    assert(SBTextGetRunInfo(TRTypesetterGetSheenBidiText(text), 0, 3, SBTextRunBoundaryAttribute,
        &filter, nullptr, nullptr, nullptr) == 1);

    /* Shaping is kept apart where the value changes, also after it was done once. */
    setTag(text, 1, 1, &tag, ShapingType);
    assert(runCount() == 3);
    setTag(text, 0, 1, &same, ShapingType);
    assert(runCount() == 2);
    setTag(text, 2, 1, &same, ShapingType);
    assert(runCount() == 1);
    assert(TRTypesetterRemoveAttribute(text, 0, 1, ShapingType));
    assert(runCount() == 2);

    TRTypesetterRelease(text);
    assert(tag.references == 0 && same.references == 0);
    assert(quiet.references == 0 && owner.references == 0);

    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testIndependentAttributes() {
    Tag link(1), note(2), plain(3);
    TRMutableTypesetterRef text = makeTestText(u"abcd");

    setTag(text, 0, 3, &link, LinkType);
    setTag(text, 1, 3, &note, NoteType);
    setTag(text, 2, 1, &plain, PlainType);
    assert(plain.references == 0);

    /* Each attribute has its own range. */
    const Tag *found = nullptr;
    assert(tagAt(text, 0, LinkType) == &link && !readTag(text, 0, &found, nullptr, NoteType));
    assert(tagAt(text, 2, LinkType) == &link && tagAt(text, 2, NoteType) == &note);
    assert(tagAt(text, 2, PlainType) == &plain);
    assert(tagAt(text, 3, NoteType) == &note && !readTag(text, 3, &found, nullptr, LinkType));

    /* Removing one leaves the others. */
    assert(TRTypesetterRemoveAttribute(text, 0, 4, LinkType));
    assert(link.references == 0 && note.references > 0);
    assert(tagAt(text, 2, NoteType) == &note && tagAt(text, 2, PlainType) == &plain);

    TRTypesetterRelease(text);
    assert(note.references == 0 && plain.references == 0);
}

void CustomAttributeTests::testEquality() {
    Tag first(1), same(1), other(2);
    TRMutableTypesetterRef left = makeTestText(u"abc");
    TRMutableTypesetterRef right = makeTestText(u"abc");

    setTag(left, 1, 1, &first);
    assert(!isEqual(left, right));

    setTag(right, 1, 1, &same);
    comparisons = 0;
    assert(isEqual(left, right));
    assert(comparisons > 0);

    setTag(right, 1, 1, &other);
    assert(!isEqual(left, right));

    /* The same value of another attribute is not equal. */
    assert(TRTypesetterRemoveAttribute(right, 1, 1, LinkType));
    setTag(right, 1, 1, &first, NoteType);
    assert(!isEqual(left, right));

    /* Without `equal`, a value is only equal to itself. */
    assert(TRTypesetterRemoveAttribute(left, 1, 1, LinkType));
    setTag(left, 1, 1, &same, NoteType);
    assert(!isEqual(left, right));
    setTag(left, 1, 1, &first, NoteType);
    assert(isEqual(left, right));

    TRTypesetterRelease(right);
    TRTypesetterRelease(left);
    assert(first.references == 0 && same.references == 0 && other.references == 0);
}

void CustomAttributeTests::testNullValue() {
    Tag tag(1);
    TRMutableTypesetterRef left = makeTestText(u"abc");
    TRMutableTypesetterRef right = makeTestText(u"abc");

    /* The callbacks assert that they are never given NULL. */
    setTag(left, 0, 3, nullptr);
    assert(!isEqual(left, right));

    setTag(right, 0, 3, nullptr);
    assert(isEqual(left, right));

    const Tag *found = &tag;
    assert(readTag(left, 0, &found) && found == nullptr);

    setTag(right, 0, 3, &tag);
    assert(!isEqual(left, right));

    TRTypesetterRelease(right);
    TRTypesetterRelease(left);
    assert(tag.references == 0);
}

void CustomAttributeTests::testNeighbouringValues() {
    Tag first(1), second(1), third(1);
    TRMutableTypesetterRef pieces = makeTestText(u"abcd");
    TRMutableTypesetterRef whole = makeTestText(u"abcd");

    setTag(pieces, 0, 2, &first);
    setTag(pieces, 2, 2, &second);
    setTag(whole, 0, 4, &third);

    /* Equal values of neighbouring text become one of them. */
    TRUInteger length = 0;
    const Tag *found = nullptr;
    assert(readTag(pieces, 0, &found, &length));
    assert(length == 4);
    assert(found == &first || found == &second);
    assert(tagAt(pieces, 3) == found);
    assert(isEqual(pieces, whole));

    TRTypesetterRelease(whole);
    TRTypesetterRelease(pieces);
    assert(first.references == 0 && second.references == 0 && third.references == 0);
}

void CustomAttributeTests::testDefaults() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    Tag link(1), sameLink(1), otherLink(2), shaping(3), sameShaping(3), quiet(4);

    auto create = [&](const Tag *linkTag, const Tag *shapingTag) {
        TRAttribute defaults[5] = {
            customAttribute(linkTag, LinkType),
            customAttribute(shapingTag, ShapingType),
            customAttribute(&quiet, QuietType),
            /* A type that is not registered is skipped. */
            customAttribute(&quiet, UnknownType),
            {}
        };
        defaults[4].type = TRAttributeTypeface;
        defaults[4].value.typeface = typeface;

        TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults, 5);
        assert(text != nullptr);
        TRTypesetterSetCodeUnits(text, u"abc", 3);

        return text;
    };

    TRMutableTypesetterRef first = create(&link, &shaping);
    TRMutableTypesetterRef second = create(&sameLink, &sameShaping);
    TRMutableTypesetterRef third = create(&otherLink, &shaping);
    assert(quiet.references == 3);

    /* They are compared by their `equal` callbacks. */
    assert(isEqual(first, second));
    assert(!isEqual(first, third));

    /* The text does not report them. */
    const Tag *found = nullptr;
    assert(!readTag(first, 0, &found) && !readTag(first, 0, &found, nullptr, ShapingType));

    auto runCount = [&]() {
        TRComposedLineRef line = TRTypesetterCreateSimpleLine(first, 0, 3, 0.0f);
        TRUInteger count = TRComposedLineGetGlyphRunCount(line);
        TRComposedLineRelease(line);

        return count;
    };

    /* A value that is equal to the default does not keep the text apart, and another one does. */
    setTag(first, 1, 1, &sameShaping, ShapingType);
    assert(runCount() == 1);
    setTag(first, 1, 1, &otherLink, ShapingType);
    assert(runCount() == 3);

    TRTypesetterRelease(third);
    TRTypesetterRelease(second);
    TRTypesetterRelease(first);
    assert(link.references == 0 && sameLink.references == 0 && otherLink.references == 0);
    assert(shaping.references == 0 && sameShaping.references == 0 && quiet.references == 0);

    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testDefaultsOfLines() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    Tag link(1), own(2), paragraph(3), shaping(4);
    int data = 0;

    TRAttribute defaults[9] = {
        customAttribute(&link, LinkType),
        customAttribute(&paragraph, ParagraphType),
        customAttribute(&shaping, ShapingType),
        {}, {}, {}, {}, {}, {}
    };
    defaults[3].type = TRAttributeTypeface;
    defaults[3].value.typeface = typeface;
    defaults[4].type = TRAttributeForegroundColor;
    defaults[4].value.foregroundColor = 7;
    defaults[5].type = TRAttributeUnderline;
    defaults[5].value.underline = TRTrue;
    defaults[6].type = TRAttributeUserData;
    defaults[6].value.userData = &data;
    defaults[7].type = TRAttributeBackgroundColor;
    defaults[7].value.backgroundColor = 8;
    defaults[8].type = TRAttributeStrikethrough;
    defaults[8].value.strikethrough = TRTrue;

    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, defaults, 9);
    assert(text != nullptr);
    TRTypesetterSetCodeUnits(text, u"abc abc abc", 11);

    /* What the text sets wins over the defaults, also when it turns something off. */
    setTag(text, 0, 1, &own);
    TRAttribute attribute = {};
    attribute.type = TRAttributeForegroundColor;
    attribute.value.foregroundColor = 9;
    assert(TRTypesetterSetAttribute(text, 0, 1, &attribute));
    attribute = {};
    attribute.type = TRAttributeUnderline;
    attribute.value.underline = TRFalse;
    assert(TRTypesetterSetAttribute(text, 0, 1, &attribute));

    TRComposedLineRef line = TRTypesetterCreateSimpleLine(text, 0, 11, 0.0f);
    TRFloat width = TRComposedLineGetWidth(line);
    TRComposedLineRef token = TRTypesetterCreateTruncationToken(text, 0, 11,
        TRTruncationPlaceEnd, nullptr, 0, TRStringEncodingUTF16);
    assert(token != nullptr);
    TRComposedLineRef truncated = TRTypesetterCreateTruncatedLine(text, 0, 11, width / 2.0f,
        TRBreakModeCharacter, TRTruncationPlaceEnd, token);
    assert(truncated != nullptr);
    TRTypesetterRelease(text);

    auto check = [&](TRGlyphRunRef run, const Tag *linkTag, TRColor color, bool isUnderlined,
                     bool isToken = false) {
        TRColor found = 0;

        assert(tagOf(valueOfRun(run, LinkType)) == linkTag);
        assert(tagOf(valueOfRun(run, ParagraphType)) == &paragraph);
        /* Only registered values are given. A token has only the defaults of painting. */
        TRUInteger count = (isToken ? 2 : 3);
        TRAttributeListRef list = TRGlyphRunGetAttributes(run);
        assert(list != nullptr && TRAttributeListGetCount(list) == count);
        assert(TRAttributeListGetItem(list, count) == nullptr);
        assert(tagOf(valueOfRun(run, ShapingType)) == (isToken ? nullptr : &shaping));
        assert(valueOfRun(run, NoteType) == nullptr);
        assert(TRGlyphRunGetForegroundColor(run, &found) && found == color);
        assert(TRGlyphRunGetBackgroundColor(run, &found) && found == 8);
        assert(TRGlyphRunHasUnderline(run) == (isUnderlined ? TRTrue : TRFalse));
        assert(TRGlyphRunHasStrikethrough(run));
        assert(TRGlyphRunGetUserData(run) == &data);
    };

    assert(TRComposedLineGetGlyphRunCount(line) == 2);
    check(TRComposedLineGetGlyphRun(line, 0), &own, 9, false);
    check(TRComposedLineGetGlyphRun(line, 1), &link, 7, true);

    /* The truncation token is painted with the defaults too. */
    TRUInteger last = TRComposedLineGetGlyphRunCount(truncated) - 1;
    check(TRComposedLineGetGlyphRun(truncated, last), &link, 7, true, true);
    check(TRComposedLineGetGlyphRun(token, 0), &link, 7, true, true);

    /* A list that is retained keeps its values after the run is gone. */
    TRAttributeListRef kept = TRAttributeListRetain(
        TRGlyphRunGetAttributes(TRComposedLineGetGlyphRun(line, 0)));

    TRComposedLineRelease(token);
    TRComposedLineRelease(truncated);
    TRComposedLineRelease(line);
    assert(own.references > 0 && TRAttributeListGetCount(kept) == 3);
    TRAttributeListRelease(kept);
    assert(link.references == 0 && own.references == 0);
    assert(paragraph.references == 0 && shaping.references == 0);

    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testEditsAndCopies() {
    Tag link(1), other(2);
    TRMutableTypesetterRef text = makeTestText(u"ab cd");

    setTag(text, 0, 2, &link);
    setTag(text, 3, 2, &other);
    assert(link.references > 0 && other.references > 0);

    assert(TRTypesetterInsertCodeUnits(text, 1, u"xy", 2));
    assert(tagAt(text, 1) == &link && tagAt(text, 3) == &link);
    assert(tagAt(text, 5) == &other);

    assert(TRTypesetterReplaceCodeUnits(text, 0, 2, u"z", 1));
    assert(tagAt(text, 0) == &link);
    assert(tagAt(text, 4) == &other);

    assert(TRTypesetterDeleteCodeUnits(text, 0, 3));
    assert(tagAt(text, 2) == &other);

    TRTypesetterRef copy = TRTypesetterCreateCopy(text);
    TRMutableTypesetterRef mutableCopy = TRTypesetterCreateMutableCopy(text);
    assert(isEqual(text, copy));

    /* An edit of the original leaves the copies with their values. */
    assert(TRTypesetterRemoveAttribute(text, 0, TRTypesetterGetLength(text), LinkType));
    assert(tagAt(copy, 2) == &other && tagAt(mutableCopy, 2) == &other);
    assert(!isEqual(text, copy));

    TRTypesetterRelease(mutableCopy);
    TRTypesetterRelease(copy);
    TRTypesetterRelease(text);
    assert(link.references == 0 && other.references == 0);
}

void CustomAttributeTests::testGlyphRuns() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    Tag first(1), same(1), other(2);
    TRMutableTypesetterRef text = makeTestText(u"abc", typeface, 20.0f);

    /* A run that has no registered attribute has no list. */
    TRComposedLineRef bare = TRTypesetterCreateSimpleLine(text, 0, 3, 0.0f);
    assert(TRGlyphRunGetAttributes(TRComposedLineGetGlyphRun(bare, 0)) == nullptr);
    TRComposedLineRelease(bare);

    /* Nor does one whose values may all change within a run. */
    Tag alone(9);
    setTag(text, 0, 3, &alone, QuietType);
    bare = TRTypesetterCreateSimpleLine(text, 0, 3, 0.0f);
    assert(TRGlyphRunGetAttributes(TRComposedLineGetGlyphRun(bare, 0)) == nullptr);
    TRComposedLineRelease(bare);
    assert(TRTypesetterRemoveAttribute(text, 0, 3, QuietType));

    setTag(text, 0, 1, &first);
    setTag(text, 1, 1, &same);
    setTag(text, 2, 1, &other);
    Tag note(3), paragraph(4), shaping(5), quiet(6), owner(7), quietParagraph(8);
    setTag(text, 1, 1, &note, NoteType);
    setTag(text, 0, 1, &paragraph, ParagraphType);
    setTag(text, 1, 1, &shaping, ShapingType);
    setTag(text, 1, 1, &quiet, QuietType);
    setTag(text, 1, 1, &owner, OwnerType);
    setTag(text, 2, 1, &quietParagraph, QuietParagraphType);

    TRTypesetterRef typesetter = TRTypesetterCreateCopy(text);
    TRComposedLineRef line = TRTypesetterCreateSimpleLine(typesetter, 0, 3, 0.0f);
    TRTypesetterRelease(typesetter);
    TRTypesetterRelease(text);

    /* A run ends where the value of any attribute changes, and not between equal ones. */
    assert(TRComposedLineGetGlyphRunCount(line) == 3);
    assert(TRGlyphRunGetStartIndex(TRComposedLineGetGlyphRun(line, 1)) == 1);
    assert(TRGlyphRunGetStartIndex(TRComposedLineGetGlyphRun(line, 2)) == 2);

    /* The line keeps the values of the text that it was made from. */
    assert(first.references + same.references > 0 && other.references > 0 && note.references > 0);
    assert(tagOfRun(line, 0)->key == 1 && tagOfRun(line, 1)->key == 1);
    assert(tagOfRun(line, 2) == &other);
    assert(tagOfRun(line, 0, NoteType) == nullptr);
    assert(tagOfRun(line, 1, NoteType) == &note);

    /* A value of shaping is on its run, as are the ones of a paragraph on all of them. */
    assert(tagOfRun(line, 0, ShapingType) == nullptr);
    assert(tagOfRun(line, 1, ShapingType) == &shaping);
    assert(tagOfRun(line, 0, ParagraphType) == &paragraph);
    assert(tagOfRun(line, 2, ParagraphType) == &paragraph);
    assert(tagOfRun(line, 0, QuietParagraphType) == &quietParagraph);
    assert(tagOfRun(line, 1, QuietParagraphType) == &quietParagraph);

    /* A value that may change within a run is not given: no group, or one of the owner. */
    assert(tagOfRun(line, 1, QuietType) == nullptr && tagOfRun(line, 1, OwnerType) == nullptr);

    /* Types that the run has no value of. */
    assert(tagOfRun(line, 1, PlainType) == nullptr && tagOfRun(line, 1, UnknownType) == nullptr);
    assert(tagOfRun(line, 1, TRAttributeForegroundColor) == nullptr);

    TRComposedLineRelease(line);
    assert(first.references == 0 && same.references == 0 && other.references == 0);
    assert(note.references == 0 && paragraph.references == 0);
    assert(shaping.references == 0 && quiet.references == 0 && owner.references == 0);
    assert(quietParagraph.references == 0);

    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testTruncatedAndJustifiedLines() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    Tag link(1), dots(2);

    TRMutableTypesetterRef text = makeTestText(u"abc abc abc", typeface, 20.0f);
    setTag(text, 0, 11, &link);
    TRMutableTypesetterRef tokenText = makeTestText(u"c", typeface, 20.0f);
    setTag(tokenText, 0, 1, &dots);

    TRComposedLineRef full = TRTypesetterCreateSimpleLine(text, 0, 11, 0.0f);
    TRComposedLineRef token = TRTypesetterCreateSimpleLine(tokenText, 0, 1, 0.0f);
    TRFloat width = TRComposedLineGetWidth(full);
    TRComposedLineRelease(full);

    TRComposedLineRef truncated = TRTypesetterCreateTruncatedLine(text, 0, 11, width / 2.0f,
        TRBreakModeCharacter, TRTruncationPlaceEnd, token);
    TRComposedLineRef justified = TRTypesetterCreateJustifiedLine(text, 0, 11, 1.0f, width * 2.0f);
    assert(truncated != nullptr && justified != nullptr);
    assert(TRComposedLineGetWidth(justified) > width);

    TRComposedLineRelease(token);
    TRTypesetterRelease(tokenText);
    TRTypesetterRelease(text);

    TRUInteger runCount = TRComposedLineGetGlyphRunCount(truncated);
    assert(runCount == 2);
    assert(tagOfRun(truncated, 0) == &link);
    assert(tagOfRun(truncated, 1) == &dots);
    for (TRUInteger i = 0; i < TRComposedLineGetGlyphRunCount(justified); i++) {
        assert(tagOfRun(justified, i) == &link);
    }

    TRComposedLineRelease(justified);
    TRComposedLineRelease(truncated);
    assert(link.references == 0 && dots.references == 0);

    /* The text that is kept has its own values where it is cut at the start or in the middle. */
    Tag head(3), middle(4), tail(5);
    text = makeTestText(u"abc abc abc", typeface, 20.0f);
    setTag(text, 0, 4, &head);
    setTag(text, 4, 4, &middle);
    setTag(text, 8, 3, &tail);
    tokenText = makeTestText(u"c", typeface, 20.0f);
    setTag(tokenText, 0, 1, &dots);
    token = TRTypesetterCreateSimpleLine(tokenText, 0, 1, 0.0f);

    for (TRTruncationPlace place : { TRTruncationPlaceStart, TRTruncationPlaceMiddle }) {
        truncated = TRTypesetterCreateTruncatedLine(text, 0, 11, width / 2.0f,
            TRBreakModeCharacter, place, token);
        assert(truncated != nullptr);

        bool hasToken = false, hasHead = false, hasTail = false;
        for (TRUInteger i = 0; i < TRComposedLineGetGlyphRunCount(truncated); i++) {
            TRGlyphRunRef run = TRComposedLineGetGlyphRun(truncated, i);
            const Tag *tag = tagOfRun(truncated, i);

            if (tag == &dots) {
                hasToken = true;
            } else {
                TRUInteger start = TRGlyphRunGetStartIndex(run);
                assert(tag == (start < 4 ? &head : start < 8 ? &middle : &tail));
                hasHead = hasHead || tag == &head;
                hasTail = hasTail || tag == &tail;
            }
        }
        assert(hasToken && hasTail);
        assert(hasHead == (place == TRTruncationPlaceMiddle));

        TRComposedLineRelease(truncated);
    }

    TRComposedLineRelease(token);
    TRTypesetterRelease(tokenText);
    TRTypesetterRelease(text);
    assert(head.references == 0 && middle.references == 0 && tail.references == 0);
    assert(dots.references == 0);

    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testConcurrentLines() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    Tag link(1);
    TRMutableTypesetterRef text = makeTestText(u"abc abc", typeface, 20.0f);
    setTag(text, 0, 3, &link);
    TRTypesetterRef typesetter = TRTypesetterCreateCopy(text);
    TRTypesetterRelease(text);
    Tag edited(2);

    vector<thread> threads;
    for (int i = 0; i < 4; i++) {
        threads.emplace_back([&]() {
            for (int j = 0; j < 100; j++) {
                TRComposedLineRef line = TRTypesetterCreateSimpleLine(typesetter, 0, 7, 0.0f);
                assert(tagOfRun(line, 0) == &link);
                TRComposedLineRelease(line);

                const Tag *found = nullptr;
                assert(readTag(typesetter, 0, &found) && found == &link);

                TRTypesetterRef copy = TRTypesetterCreateCopy(typesetter);
                TRMutableTypesetterRef mutableCopy = TRTypesetterCreateMutableCopy(typesetter);
                assert(isEqual(typesetter, copy) && isEqual(typesetter, mutableCopy));
                setTag(mutableCopy, 0, 3, &edited);
                assert(TRTypesetterInsertCodeUnits(mutableCopy, 3, u" ab", 3));
                assert(!isEqual(typesetter, mutableCopy));
                assert(isEqual(typesetter, copy));

                TRComposedLineRef token = TRTypesetterCreateTruncationToken(copy, 0, 7,
                    TRTruncationPlaceEnd, nullptr, 0, TRStringEncodingUTF16);
                TRComposedLineRef truncated = TRTypesetterCreateTruncatedLine(typesetter, 0, 7,
                    40.0f, TRBreakModeCharacter, TRTruncationPlaceEnd, token);
                TRComposedLineRef justified = TRTypesetterCreateJustifiedLine(typesetter, 0, 7,
                    1.0f, 500.0f);
                assert(tagOfRun(truncated, 0) == &link && tagOfRun(justified, 0) == &link);

                TRComposedLineRelease(justified);
                TRComposedLineRelease(truncated);
                TRComposedLineRelease(token);
                TRTypesetterRelease(mutableCopy);
                TRTypesetterRelease(copy);
            }
        });
    }
    for (auto &worker : threads) {
        worker.join();
    }

    TRTypesetterRelease(typesetter);
    assert(link.references == 0 && edited.references == 0);

    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testReplacements() {
    TRTypefaceRef typeface = createTestTypeface("Roboto-Regular.abc.ttf");
    TRReplacementCallbacks callbacks = { computeRoom, nullptr };
    TRReplacementRef replacement = TRReplacementCreate(&callbacks, nullptr,
        TRReplacementKindInline);
    Tag shaping(1), link(2), note(3);
    TRMutableTypesetterRef text = makeTestText(u"abcabc", typeface, 20.0f);

    TRAttribute attribute = {};
    attribute.type = TRAttributeReplacement;
    attribute.value.replacement = replacement;
    assert(TRTypesetterSetAttribute(text, 1, 4, &attribute));

    /* Nothing that changes inside of a replacement splits it, nor do the values of shaping. */
    setTag(text, 3, 3, &shaping, ShapingType);
    setTag(text, 3, 2, &link, LinkType);
    setTag(text, 1, 1, &note, NoteType);

    TRComposedLineRef line = TRTypesetterCreateSimpleLine(text, 0, 6, 0.0f);
    assert(TRComposedLineGetGlyphRunCount(line) == 3);

    TRGlyphRunRef run = TRComposedLineGetGlyphRun(line, 1);
    assert(TRGlyphRunGetStartIndex(run) == 1 && TRGlyphRunGetEndIndex(run) == 5);
    assert(TRGlyphRunGetReplacement(run) == replacement);
    assert(TRGlyphRunGetWidth(run) == 100.0f);

    /* It has the values of its first code unit. */
    assert(tagOfRun(line, 1, NoteType) == &note);
    assert(tagOfRun(line, 1, LinkType) == nullptr);

    TRComposedLineRelease(line);
    TRTypesetterRelease(text);
    assert(shaping.references == 0 && link.references == 0 && note.references == 0);

    TRReplacementRelease(replacement);
    TRTypefaceRelease(typeface);
}

void CustomAttributeTests::testParagraphEdits() {
    Tag first(1), second(2);
    TRMutableTypesetterRef text = makeTestText(u"ab\ncd");
    const Tag *found = nullptr;
    TRUInteger length = 0;

    setTag(text, 0, 1, &first, ParagraphType);
    setTag(text, 3, 1, &second, ParagraphType);

    /* Paragraphs that are joined take the value of the first one. */
    assert(TRTypesetterDeleteCodeUnits(text, 2, 1));
    assert(readTag(text, 0, &found, &length, ParagraphType));
    assert(found == &first && length == 4);
    assert(second.references == 0);

    /* Both parts of a paragraph that is split keep it. */
    assert(TRTypesetterInsertCodeUnits(text, 2, u"\n", 1));
    assert(tagAt(text, 0, ParagraphType) == &first);
    assert(tagAt(text, 3, ParagraphType) == &first && tagAt(text, 4, ParagraphType) == &first);

    /* That is also so where the first one has no value. */
    assert(TRTypesetterRemoveAttribute(text, 0, 3, ParagraphType));
    assert(tagAt(text, 3, ParagraphType) == &first);
    assert(TRTypesetterDeleteCodeUnits(text, 2, 1));
    assert(!readTag(text, 0, &found, nullptr, ParagraphType));
    assert(!readTag(text, 3, &found, nullptr, ParagraphType));
    assert(first.references == 0);

    TRTypesetterRelease(text);
}

void CustomAttributeTests::testManyAttributes() {
    vector<unique_ptr<Tag>> tags;
    TRMutableTypesetterRef text = makeTestText(u"abc");

    for (TRUInteger i = 0; i < RegisteredCount; i++) {
        tags.emplace_back(new Tag(static_cast<int>(i)));
        setTag(text, 0, 3, tags[i].get(), TRAttributeFirstCustom + i);
    }

    /* Each of them is an attribute of its own. */
    for (TRUInteger i = 0; i < RegisteredCount; i++) {
        assert(tagAt(text, 0, TRAttributeFirstCustom + i) == tags[i].get());
    }

    TRTypesetterRelease(text);

    for (auto &tag : tags) {
        assert(tag->references == 0);
    }
}

#ifdef STANDALONE_TESTING

int main() {
    CustomAttributeTests tests;
    tests.run();

    return 0;
}

#endif
