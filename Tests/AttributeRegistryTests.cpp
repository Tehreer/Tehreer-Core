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
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#include <SheenBidi/SheenBidi.h>

#include <Tehreer/TRAttribute.h>

extern "C" {
#include <Text/AttributeRegistry.h>
}

#include "AttributeRegistryTests.h"

using namespace std;
using namespace Tehreer;

constexpr size_t NumThreads = 16;

void AttributeRegistryTests::run() {
    testAttributeIDs();
    testUnknownAttributeType();
    testDefaultConfig();
    testRegisteredAttributeInfo();
    testAllAttributeTypes();
    testParagraphScopes();
    testEqualValuesMergeRuns();
    testConcurrentAccess();
}

void AttributeRegistryTests::testAttributeIDs() {
    SBAttributeID typefaceID = AttributeRegistryGetAttributeID(TRAttributeTypeface);
    SBAttributeID pointSizeID = AttributeRegistryGetAttributeID(TRAttributeTypeSize);

    assert(typefaceID != SBAttributeIDNone);
    assert(pointSizeID != SBAttributeIDNone);
    assert(typefaceID != pointSizeID);

    assert(AttributeRegistryGetAttributeID(TRAttributeTypeface) == typefaceID);
    assert(AttributeRegistryGetAttributeID(TRAttributeTypeSize) == pointSizeID);
}

/* A config that uses the registry, which lives as long as the test program does. */
static SBTextConfigRef TestConfig() {
    struct Holder {
        SBTextConfigRef config = AttributeRegistryCreateConfig(nullptr, 0);
        ~Holder() { SBTextConfigRelease(config); }
    };
    static Holder holder;

    return holder.config;
}

/* Returns the length of the run at the index over which the attributes stay the same. */
static SBUInteger attributeRunLength(SBTextRef text, SBUInteger index) {
    return SBTextGetRunInfo(text, index, SBTextGetCodeUnitCount(text) - index,
        SBTextRunBoundaryAttribute, nullptr, nullptr, nullptr, nullptr);
}

void AttributeRegistryTests::testUnknownAttributeType() {
    assert(AttributeRegistryGetAttributeID(0) == SBAttributeIDNone);
    assert(AttributeRegistryGetAttributeID(27) == SBAttributeIDNone);
    assert(AttributeRegistryGetAttributeID(100) == SBAttributeIDNone);
    assert(AttributeRegistryGetAttributeID(0xFFFF) == SBAttributeIDNone);
}

void AttributeRegistryTests::testDefaultConfig() {
    TRAttribute attribute = {};
    attribute.type = TRAttributeHeadIndent;
    attribute.value.headIndent = 20.0f;

    SBTextConfigRef config = AttributeRegistryCreateConfig(nullptr, 0);
    SBTextConfigRef other = AttributeRegistryCreateConfig(&attribute, 1);

    assert(config != nullptr);
    assert(other != nullptr);
    assert(other != config);

    /* The given default is that of the texts of its config, beside the initial values. */
    SBAttributeID headIndentID = AttributeRegistryGetAttributeID(TRAttributeHeadIndent);
    SBAttributeID typeSizeID = AttributeRegistryGetAttributeID(TRAttributeTypeSize);

    for (SBTextConfigRef each : { config, other }) {
        SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8, each);
        SBTextAppendCodeUnits(text, "ab", 2);

        const TRAttribute *typeSize = static_cast<const TRAttribute *>(
            SBTextGetAttributeAtIndex(text, 0, typeSizeID, nullptr, nullptr));
        const TRAttribute *headIndent = static_cast<const TRAttribute *>(
            SBTextGetAttributeAtIndex(text, 0, headIndentID, nullptr, nullptr));

        assert(typeSize != nullptr && typeSize->value.typeSize == 16.0f);
        if (each == other) {
            assert(headIndent != nullptr && headIndent->value.headIndent == 20.0f);
        } else {
            assert(headIndent == nullptr);
        }

        SBTextRelease(text);
    }

    SBTextConfigRelease(other);
    SBTextConfigRelease(config);
}

void AttributeRegistryTests::testRegisteredAttributeInfo() {
    SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8,
        TestConfig());
    SBAttributeRegistryRef registry = SBTextGetAttributeRegistry(text);
    SBAttributeID typefaceID = AttributeRegistryGetAttributeID(TRAttributeTypeface);
    SBAttributeID pointSizeID = AttributeRegistryGetAttributeID(TRAttributeTypeSize);
    SBAttributeInfo info;

    assert(SBAttributeRegistryGetAttributeID(registry, "Typeface") == typefaceID);
    assert(SBAttributeRegistryGetAttributeID(registry, "TypeSize") == pointSizeID);
    assert(SBAttributeRegistryGetAttributeID(registry, "Unknown") == SBAttributeIDNone);

    assert(SBAttributeRegistryGetAttributeInfo(registry, typefaceID, &info) == SBTrue);
    assert(strcmp(info.name, "Typeface") == 0);
    assert(info.group == AttributeGroupShaping);
    assert(info.scope == SBAttributeScopeCharacter);

    assert(SBAttributeRegistryGetAttributeInfo(registry, pointSizeID, &info) == SBTrue);
    assert(strcmp(info.name, "TypeSize") == 0);
    assert(info.group == AttributeGroupShaping);
    assert(info.scope == SBAttributeScopeCharacter);

    SBTextRelease(text);
}

struct AttributeSpec {
    TRAttributeType type;
    const char *name;
    SBAttributeGroup group;
    SBAttributeScope scope;
};

constexpr SBAttributeGroup Shaping = AttributeGroupShaping;
constexpr SBAttributeGroup Paint = AttributeGroupPaint;
constexpr SBAttributeGroup None = SBAttributeGroupNone;

static const AttributeSpec Specs[] = {
    { TRAttributeTypeface, "Typeface", Shaping, SBAttributeScopeCharacter },
    { TRAttributeTypeSize, "TypeSize", Shaping, SBAttributeScopeCharacter },
    { TRAttributeScaleX, "ScaleX", Shaping, SBAttributeScopeCharacter },
    { TRAttributeScaleY, "ScaleY", Shaping, SBAttributeScopeCharacter },
    { TRAttributeBaselineOffset, "BaselineOffset", Shaping, SBAttributeScopeCharacter },
    { TRAttributeObliqueness, "Obliqueness", Shaping, SBAttributeScopeCharacter },
    { TRAttributeReplacement, "Replacement", Shaping, SBAttributeScopeCharacter },
    { TRAttributeLanguage, "Language", Shaping, SBAttributeScopeCharacter },
    { TRAttributeFontFeatures, "FontFeatures", Shaping, SBAttributeScopeCharacter },
    { TRAttributeForegroundColor, "ForegroundColor", Paint, SBAttributeScopeCharacter },
    { TRAttributeUserData, "UserData", Paint, SBAttributeScopeCharacter },
    { TRAttributeBackgroundColor, "BackgroundColor", Paint, SBAttributeScopeCharacter },
    { TRAttributeUnderline, "Underline", Paint, SBAttributeScopeCharacter },
    { TRAttributeStrikethrough, "Strikethrough", Paint, SBAttributeScopeCharacter },
    { TRAttributeDecorationColor, "DecorationColor", Paint, SBAttributeScopeCharacter },
    { TRAttributeTextAlignment, "TextAlignment", None, SBAttributeScopeParagraph },
    { TRAttributeFirstLineHeadIndent, "FirstLineHeadIndent", None, SBAttributeScopeParagraph },
    { TRAttributeHeadIndent, "HeadIndent", None, SBAttributeScopeParagraph },
    { TRAttributeTailIndent, "TailIndent", None, SBAttributeScopeParagraph },
    { TRAttributeFirstIndentLineCount, "FirstIndentLineCount", None, SBAttributeScopeParagraph },
    { TRAttributeParagraphSpacingBefore, "ParagraphSpacingBefore", None, SBAttributeScopeParagraph },
    { TRAttributeParagraphSpacing, "ParagraphSpacing", None, SBAttributeScopeParagraph },
    { TRAttributeLineHeightMultiple, "LineHeightMultiple", None, SBAttributeScopeParagraph },
    { TRAttributeMinimumLineHeight, "MinimumLineHeight", None, SBAttributeScopeParagraph },
    { TRAttributeMaximumLineHeight, "MaximumLineHeight", None, SBAttributeScopeParagraph },
    { TRAttributeLineSpacing, "LineSpacing", None, SBAttributeScopeParagraph }
};
constexpr size_t SpecCount = sizeof(Specs) / sizeof(Specs[0]);

void AttributeRegistryTests::testAllAttributeTypes() {
    /* The types of each scope are numbered without gaps, from one and from 0x80. */
    for (size_t i = 0; i < 15; i++) {
        assert(Specs[i].type == i + 1);
    }
    for (size_t i = 15; i < SpecCount; i++) {
        assert(Specs[i].type == 0x80 + (i - 15));
    }

    SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8,
        TestConfig());
    SBAttributeRegistryRef registry = SBTextGetAttributeRegistry(text);
    vector<SBAttributeID> ids;

    for (const AttributeSpec &spec : Specs) {
        SBAttributeID id = AttributeRegistryGetAttributeID(spec.type);
        SBAttributeInfo info;

        assert(id != SBAttributeIDNone);
        assert(SBAttributeRegistryGetAttributeID(registry, spec.name) == id);
        assert(SBAttributeRegistryGetAttributeInfo(registry, id, &info) == SBTrue);
        assert(strcmp(info.name, spec.name) == 0);
        assert(info.group == spec.group);
        assert(info.scope == spec.scope);

        for (SBAttributeID other : ids) {
            assert(other != id);
        }
        ids.push_back(id);
    }

    SBTextRelease(text);
}

void AttributeRegistryTests::testParagraphScopes() {
    /* A paragraph attribute that is set on a part of a paragraph covers all of it. */
    SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8,
        TestConfig());
    SBTextAppendCodeUnits(text, "ab\ncd\nef", 8);

    TRAttribute attribute = {};
    attribute.type = TRAttributeHeadIndent;
    attribute.value.headIndent = 20.0f;
    SBTextSetAttribute(text, 4, 1, AttributeRegistryGetAttributeID(TRAttributeHeadIndent), &attribute);

    SBAttributeListRef list = SBAttributeListCreate();
    SBTextGetExplicitAttributes(text, 0, nullptr, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 0);
    assert(attributeRunLength(text, 0) == 3);

    SBTextGetExplicitAttributes(text, 3, nullptr, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 1);
    assert(attributeRunLength(text, 3) == 3);

    SBTextGetExplicitAttributes(text, 6, nullptr, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 0);
    assert(attributeRunLength(text, 6) == 2);
    SBAttributeListRelease(list);

    SBTextRelease(text);
}

static SBMutableTextRef createText() {
    SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8,
        TestConfig());

    SBTextAppendCodeUnits(text, "abcd", 4);

    return text;
}

static void setPointSize(SBMutableTextRef text, SBUInteger index, SBUInteger length, TRFloat size) {
    TRAttribute attribute = {};
    attribute.type = TRAttributeTypeSize;
    attribute.value.typeSize = size;

    SBTextSetAttribute(text, index, length,
        AttributeRegistryGetAttributeID(TRAttributeTypeSize), &attribute);
}

static SBUInteger firstRunLength(SBMutableTextRef text) {
    return attributeRunLength(text, 0);
}

void AttributeRegistryTests::testEqualValuesMergeRuns() {
    SBMutableTextRef text = createText();

    setPointSize(text, 0, 2, 12.0f);
    setPointSize(text, 2, 2, 12.0f);
    assert(firstRunLength(text) == 4);

    setPointSize(text, 2, 2, 14.0f);
    assert(firstRunLength(text) == 2);

    SBTextRelease(text);
}

void AttributeRegistryTests::testConcurrentAccess() {
    vector<SBAttributeID> typefaceIDs(NumThreads, SBAttributeIDNone);
    vector<SBAttributeID> pointSizeIDs(NumThreads, SBAttributeIDNone);
    vector<thread> threads;

    for (size_t i = 0; i < NumThreads; i++) {
        threads.emplace_back([&typefaceIDs, &pointSizeIDs, i]() {
            typefaceIDs[i] = AttributeRegistryGetAttributeID(TRAttributeTypeface);
            pointSizeIDs[i] = AttributeRegistryGetAttributeID(TRAttributeTypeSize);
        });
    }

    for (auto &t : threads) {
        t.join();
    }

    for (size_t i = 0; i < NumThreads; i++) {
        assert(typefaceIDs[i] != SBAttributeIDNone);
        assert(typefaceIDs[i] == typefaceIDs[0]);
        assert(pointSizeIDs[i] == pointSizeIDs[0]);
    }
}

#ifdef STANDALONE_TESTING

int main() {
    AttributeRegistryTests tests;
    tests.run();

    return 0;
}

#endif
