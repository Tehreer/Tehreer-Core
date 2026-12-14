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
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <SheenBidi/SheenBidi.h>

#include <Tehreer/TRSheenBidi.h>
#include <Tehreer/TRTypesetter.h>

extern "C" {
#include <API/TRTypesetter.h>
#include <Core/AtomicUInt.h>
#include <Text/AttributeRegistry.h>
}

#include "TypesetterTextTests.h"

using namespace std;
using namespace Tehreer;

constexpr size_t NumThreads = 8;
constexpr size_t Iterations = 1000;

void TypesetterTextTests::run() {
    testCreateUTF8();
    testCreateUTF16();
    testCreateUTF32();
    testCreateEmpty();
    testGetCodeUnitsRange();
    testGetCodeUnitsPtr();
    testRangesAreChecked();
    testSheenBidiText();
    testCreateCopy();
    testCreateMutable();
    testAppendInsertDelete();
    testSetAndReplace();
    testBatchEditing();
    testCreateMutableCopy();
    testRetainRelease();
    testConcurrentReads();
}

static string readUTF8(TRTypesetterRef text) {
    string result(TRTypesetterGetLength(text), '\0');
    TRTypesetterGetCodeUnits(text, 0, result.size(), &result[0]);

    return result;
}

static TRMutableTypesetterRef createMutableText(const char *string) {
    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF8, nullptr, 0);
    assert(text != nullptr);

    TRTypesetterAppendCodeUnits(text, string, strlen(string));

    return text;
}

void TypesetterTextTests::testCreateUTF8() {
    const char string[] = "Hello \xD9\x85";
    TRTypesetterRef text = TRTypesetterCreate(string, strlen(string), TRStringEncodingUTF8, nullptr, 0);

    assert(text != nullptr);
    assert(TRTypesetterGetEncoding(text) == TRStringEncodingUTF8);
    assert(TRTypesetterGetLength(text) == 8);
    assert(readUTF8(text) == string);
    assert(text->isMutable == TRFalse);

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testCreateUTF16() {
    const u16string string = u"H\u00E9llo \U0001F600";
    TRTypesetterRef text = TRTypesetterCreate(string.data(), string.size(), TRStringEncodingUTF16, nullptr, 0);

    assert(text != nullptr);
    assert(TRTypesetterGetEncoding(text) == TRStringEncodingUTF16);
    assert(TRTypesetterGetLength(text) == 8);

    u16string copy(string.size(), 0);
    TRTypesetterGetCodeUnits(text, 0, copy.size(), &copy[0]);
    assert(copy == string);

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testCreateUTF32() {
    const u32string string = U"abc\U0001F600";
    TRTypesetterRef text = TRTypesetterCreate(string.data(), string.size(), TRStringEncodingUTF32, nullptr, 0);

    assert(text != nullptr);
    assert(TRTypesetterGetEncoding(text) == TRStringEncodingUTF32);
    assert(TRTypesetterGetLength(text) == 4);

    u32string copy(string.size(), 0);
    TRTypesetterGetCodeUnits(text, 0, copy.size(), &copy[0]);
    assert(copy == string);

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testCreateEmpty() {
    TRTypesetterRef text = TRTypesetterCreate("", 0, TRStringEncodingUTF8, nullptr, 0);

    assert(text != nullptr);
    assert(TRTypesetterGetLength(text) == 0);

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testGetCodeUnitsRange() {
    const char string[] = "abcdefgh";
    TRTypesetterRef text = TRTypesetterCreate(string, 8, TRStringEncodingUTF8, nullptr, 0);
    char buffer[4] = { 0 };

    TRTypesetterGetCodeUnits(text, 2, 3, buffer);
    assert(memcmp(buffer, "cde", 3) == 0);

    TRTypesetterGetCodeUnits(text, 7, 1, buffer);
    assert(buffer[0] == 'h');

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testGetCodeUnitsPtr() {
    /* The pointer gives the code units of each encoding as they are stored, without a copy. */
    const char utf8[] = "abc\xD8\xA7";
    const char16_t utf16[] = u"ab\u0627";
    const char32_t utf32[] = U"a\U0001F600";
    TRTypesetterRef text = TRTypesetterCreate(utf8, 5, TRStringEncodingUTF8, nullptr, 0);
    assert(memcmp(TRTypesetterGetCodeUnitsPtr(text), utf8, 5) == 0);
    assert(TRTypesetterGetCodeUnitsPtr(text) == SBTextGetCodeUnitsPtr(TRTypesetterGetSheenBidiText(text)));
    TRTypesetterRelease(text);

    text = TRTypesetterCreate(utf16, 3, TRStringEncodingUTF16, nullptr, 0);
    assert(memcmp(TRTypesetterGetCodeUnitsPtr(text), utf16, 3 * sizeof(char16_t)) == 0);
    TRTypesetterRelease(text);

    text = TRTypesetterCreate(utf32, 2, TRStringEncodingUTF32, nullptr, 0);
    assert(memcmp(TRTypesetterGetCodeUnitsPtr(text), utf32, 2 * sizeof(char32_t)) == 0);
    TRTypesetterRelease(text);

    /* A mutable text gives its current code units after an edit, and in a batch of edits. */
    TRMutableTypesetterRef mutableText = createMutableText("hello");
    TRTypesetterInsertCodeUnits(mutableText, 5, " world", 6);
    assert(memcmp(TRTypesetterGetCodeUnitsPtr(mutableText), "hello world", 11) == 0);

    TRTypesetterBeginEditing(mutableText);
    TRTypesetterDeleteCodeUnits(mutableText, 0, 6);
    assert(memcmp(TRTypesetterGetCodeUnitsPtr(mutableText), "world", 5) == 0);
    TRTypesetterEndEditing(mutableText);

    /* An empty text has nothing to point at, so the pointer is not read. */
    TRTypesetterDeleteCodeUnits(mutableText, 0, 5);
    assert(TRTypesetterGetLength(mutableText) == 0);
    TRTypesetterGetCodeUnitsPtr(mutableText);
    TRTypesetterRelease(mutableText);
}

void TypesetterTextTests::testRangesAreChecked() {
    const TRUInteger max = TRInvalidIndex;
    const char string[] = "abcdefgh";
    TRTypesetterRef text = TRTypesetterCreate(string, 8, TRStringEncodingUTF8, nullptr, 0);
    char buffer[16];

    /* Code units are only copied from a range that is within the text. */
    memset(buffer, '.', sizeof(buffer));
    assert(TRTypesetterGetCodeUnits(text, 6, 2, buffer));
    assert(memcmp(buffer, "gh.", 3) == 0);
    assert(TRTypesetterGetCodeUnits(text, 8, 0, buffer));
    assert(!TRTypesetterGetCodeUnits(text, 6, 10, buffer));
    assert(!TRTypesetterGetCodeUnits(text, 6, max, buffer));
    assert(!TRTypesetterGetCodeUnits(text, 8, 3, buffer));
    assert(!TRTypesetterGetCodeUnits(text, 100, 3, buffer));
    assert(!TRTypesetterGetCodeUnits(text, max, max, buffer));
    assert(!TRTypesetterGetCodeUnits(text, 0, 8, nullptr));
    assert(memcmp(buffer, "gh.", 3) == 0);

    /* The attributes of a position that is not in the text are not there. */
    TRUInteger length = 99;
    assert(TRTypesetterCopyAttributes(text, 8, &length) == nullptr && length == 0);
    assert(TRTypesetterCopyAttributes(text, max, nullptr) == nullptr);
    TRTypesetterRelease(text);

    TRMutableTypesetterRef mutableText = TRTypesetterCreateMutable(TRStringEncodingUTF8, nullptr, 0);
    assert(TRTypesetterAppendCodeUnits(mutableText, "abcd", 4));

    /* An index can be the end of the text to insert there, but not past it. */
    assert(TRTypesetterInsertCodeUnits(mutableText, 4, "ef", 2));
    assert(TRTypesetterGetLength(mutableText) == 6);
    assert(!TRTypesetterInsertCodeUnits(mutableText, 7, "XX", 2));
    assert(!TRTypesetterInsertCodeUnits(mutableText, max, "XX", 2));
    assert(TRTypesetterGetLength(mutableText) == 6);
    TRTypesetterGetCodeUnits(mutableText, 0, 6, buffer);
    assert(memcmp(buffer, "abcdef", 6) == 0);

    /* A range that is not in the text is not deleted, not even a part of it. */
    assert(!TRTypesetterDeleteCodeUnits(mutableText, 4, max));
    assert(!TRTypesetterDeleteCodeUnits(mutableText, 4, 3));
    assert(!TRTypesetterDeleteCodeUnits(mutableText, 10, 2));
    assert(TRTypesetterGetLength(mutableText) == 6);
    assert(TRTypesetterDeleteCodeUnits(mutableText, 4, 2));
    assert(TRTypesetterDeleteCodeUnits(mutableText, 2, 0));
    assert(TRTypesetterGetLength(mutableText) == 4);

    assert(!TRTypesetterReplaceCodeUnits(mutableText, 3, 50, "XY", 2));
    assert(!TRTypesetterReplaceCodeUnits(mutableText, 99, 5, "Z", 1));
    assert(TRTypesetterGetLength(mutableText) == 4);
    assert(TRTypesetterReplaceCodeUnits(mutableText, 3, 1, "XY", 2));
    assert(TRTypesetterGetLength(mutableText) == 5);
    TRTypesetterGetCodeUnits(mutableText, 0, 5, buffer);
    assert(memcmp(buffer, "abcXY", 5) == 0);

    /* Replacing with nothing deletes the range. */
    assert(TRTypesetterReplaceCodeUnits(mutableText, 0, 2, nullptr, 0));
    assert(TRTypesetterGetLength(mutableText) == 3);

    /* Missing code units change nothing. */
    assert(!TRTypesetterInsertCodeUnits(mutableText, 1, nullptr, 3));
    assert(!TRTypesetterAppendCodeUnits(mutableText, nullptr, 3));
    assert(!TRTypesetterReplaceCodeUnits(mutableText, 0, 1, nullptr, 3));
    assert(!TRTypesetterSetCodeUnits(mutableText, nullptr, 3));
    assert(TRTypesetterGetLength(mutableText) == 3);

    /* An attribute is only set on a range that is in the text, with a type that is known. */
    TRAttribute attribute = {};
    attribute.type = TRAttributeTypeSize;
    attribute.value.typeSize = 12.0f;
    assert(!TRTypesetterSetAttribute(mutableText, 1, max, &attribute));
    assert(!TRTypesetterSetAttribute(mutableText, 1, 3, &attribute));
    assert(!TRTypesetterSetAttribute(mutableText, 99, 2, &attribute));
    assert(!TRTypesetterSetAttribute(mutableText, 0, 3, nullptr));
    assert(TRTypesetterSetAttribute(mutableText, 0, 0, &attribute));

    TRAttribute unknown = {};
    unknown.type = 1000;
    assert(!TRTypesetterSetAttribute(mutableText, 0, 3, &unknown));

    assert(TRTypesetterSetAttribute(mutableText, 1, 2, &attribute));
    TRAttributeListRef list = TRTypesetterCopyAttributes(mutableText, 0, &length);
    assert(TRAttributeListGetCount(list) == 0 && length == 1);
    TRAttributeListRelease(list);

    list = TRTypesetterCopyAttributes(mutableText, 1, &length);
    assert(TRAttributeListGetCount(list) == 1 && length == 2);

    /* Items that are not in a list are not given. */
    assert(TRAttributeListGetItem(list, 0) != nullptr);
    assert(TRAttributeListGetItem(list, 1) == nullptr);
    assert(TRAttributeListGetItem(list, max) == nullptr);
    TRAttributeListRelease(list);

    assert(!TRTypesetterRemoveAttribute(mutableText, 2, max, TRAttributeTypeSize));
    assert(!TRTypesetterRemoveAttribute(mutableText, 50, 5, TRAttributeTypeSize));
    assert(!TRTypesetterRemoveAttribute(mutableText, 0, 3, 1000));
    assert(TRTypesetterRemoveAttribute(mutableText, 2, 1, TRAttributeTypeSize));
    list = TRTypesetterCopyAttributes(mutableText, 1, &length);
    assert(TRAttributeListGetCount(list) == 1 && length == 1);
    TRAttributeListRelease(list);

    /* Text that is not given cannot be made. */
    assert(TRTypesetterCreate(nullptr, 3, TRStringEncodingUTF8, nullptr, 0) == nullptr);

    /* An encoding that is not known cannot be used, for an immutable text or a mutable one. */
    assert(TRTypesetterCreate("abc", 3, 3, nullptr, 0) == nullptr);
    assert(TRTypesetterCreate("abc", 3, 0xFFFF, nullptr, 0) == nullptr);
    assert(TRTypesetterCreate(nullptr, 0, 3, nullptr, 0) == nullptr);
    assert(TRTypesetterCreateMutable(3, nullptr, 0) == nullptr);
    assert(TRTypesetterCreateMutable(0xFFFFFFFF, nullptr, 0) == nullptr);

    TRTypesetterRelease(mutableText);
}

void TypesetterTextTests::testSheenBidiText() {
    TRTypesetterRef text = TRTypesetterCreate("abc", 3, TRStringEncodingUTF8, nullptr, 0);
    SBTextRef sbText = TRTypesetterGetSheenBidiText(text);

    assert(sbText != nullptr);
    assert(SBTextGetCodeUnitCount(sbText) == 3);
    assert(SBTextGetEncoding(sbText) == SBStringEncodingUTF8);
    SBAttributeRegistryRef registry = SBTextGetAttributeRegistry(sbText);
    assert(SBAttributeRegistryGetAttributeID(registry, "Typeface")
        == AttributeRegistryGetAttributeID(TRAttributeTypeface));

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testCreateCopy() {
    TRTypesetterRef text = TRTypesetterCreate("copy me", 7, TRStringEncodingUTF8, nullptr, 0);
    TRTypesetterRef copy = TRTypesetterCreateCopy(text);

    assert(copy != nullptr);
    assert(copy != text);
    assert(copy->isMutable == TRFalse);
    assert(TRTypesetterGetEncoding(copy) == TRStringEncodingUTF8);
    assert(readUTF8(copy) == "copy me");

    TRTypesetterRelease(text);
    assert(readUTF8(copy) == "copy me");

    TRTypesetterRelease(copy);
}

void TypesetterTextTests::testCreateMutable() {
    TRMutableTypesetterRef text = TRTypesetterCreateMutable(TRStringEncodingUTF16, nullptr, 0);

    assert(text != nullptr);
    assert(text->isMutable == TRTrue);
    assert(text->isEditing == TRFalse);
    assert(TRTypesetterGetEncoding(text) == TRStringEncodingUTF16);
    assert(TRTypesetterGetLength(text) == 0);

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testAppendInsertDelete() {
    TRMutableTypesetterRef text = createMutableText("abc");
    assert(readUTF8(text) == "abc");

    TRTypesetterAppendCodeUnits(text, "def", 3);
    assert(readUTF8(text) == "abcdef");

    TRTypesetterInsertCodeUnits(text, 3, "XY", 2);
    assert(readUTF8(text) == "abcXYdef");

    TRTypesetterDeleteCodeUnits(text, 3, 2);
    assert(readUTF8(text) == "abcdef");

    TRTypesetterDeleteCodeUnits(text, 0, 6);
    assert(TRTypesetterGetLength(text) == 0);

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testSetAndReplace() {
    TRMutableTypesetterRef text = createMutableText("hello");

    TRTypesetterSetCodeUnits(text, "world!", 6);
    assert(readUTF8(text) == "world!");

    TRTypesetterReplaceCodeUnits(text, 1, 4, "ar", 2);
    assert(readUTF8(text) == "war!");

    TRTypesetterReplaceCodeUnits(text, 0, 0, ">> ", 3);
    assert(readUTF8(text) == ">> war!");

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testBatchEditing() {
    TRMutableTypesetterRef text = createMutableText("abc");

    TRTypesetterBeginEditing(text);
    assert(text->isEditing == TRTrue);

    TRTypesetterAppendCodeUnits(text, "def", 3);
    TRTypesetterInsertCodeUnits(text, 0, ">", 1);
    TRTypesetterEndEditing(text);

    assert(text->isEditing == TRFalse);
    assert(readUTF8(text) == ">abcdef");

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testCreateMutableCopy() {
    TRTypesetterRef original = TRTypesetterCreate("origin", 6, TRStringEncodingUTF8, nullptr, 0);
    TRMutableTypesetterRef copy = TRTypesetterCreateMutableCopy(original);

    assert(copy != nullptr);
    assert(copy->isMutable == TRTrue);
    assert(readUTF8(copy) == "origin");

    TRTypesetterAppendCodeUnits(copy, "!", 1);
    assert(readUTF8(copy) == "origin!");
    assert(readUTF8(original) == "origin");

    TRMutableTypesetterRef nested = TRTypesetterCreateMutableCopy(copy);
    TRTypesetterDeleteCodeUnits(nested, 0, 3);
    assert(readUTF8(nested) == "gin!");
    assert(readUTF8(copy) == "origin!");

    TRTypesetterRelease(nested);
    TRTypesetterRelease(copy);
    TRTypesetterRelease(original);
}

void TypesetterTextTests::testRetainRelease() {
    TRTypesetterRef text = TRTypesetterCreate("abc", 3, TRStringEncodingUTF8, nullptr, 0);

    assert(TRTypesetterRetain(text) == text);
    assert(AtomicUIntLoad(&text->_base.retainCount) == 2);

    TRTypesetterRelease(text);
    assert(AtomicUIntLoad(&text->_base.retainCount) == 1);
    assert(readUTF8(text) == "abc");

    TRTypesetterRelease(text);
}

void TypesetterTextTests::testConcurrentReads() {
    const char string[] = "concurrent reads";
    TRTypesetterRef text = TRTypesetterCreate(string, strlen(string), TRStringEncodingUTF8, nullptr, 0);
    vector<thread> threads;

    for (size_t i = 0; i < NumThreads; i++) {
        threads.emplace_back([text, &string]() {
            for (size_t j = 0; j < Iterations; j++) {
                TRTypesetterRef retained = TRTypesetterRetain(text);
                assert(TRTypesetterGetLength(retained) == strlen(string));
                assert(readUTF8(retained) == string);

                TRTypesetterRelease(retained);
            }
        });
    }

    for (auto &t : threads) {
        t.join();
    }

    assert(AtomicUIntLoad(&text->_base.retainCount) == 1);

    TRTypesetterRelease(text);
}

#ifdef STANDALONE_TESTING

int main() {
    TypesetterTextTests tests;
    tests.run();

    return 0;
}

#endif
