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

#ifndef _TEHREER__ATTRIBUTE_LIST_TESTS_H
#define _TEHREER__ATTRIBUTE_LIST_TESTS_H

namespace Tehreer {

class AttributeListTests {
public:
    AttributeListTests() = default;

    void run();

private:
    void testNoAttributes();
    void testTypeSizeAttribute();
    void testRunLengths();
    void testRemoveAttribute();
    void testCopyInEditingBatch();
    void testSetCodeUnitsClearsAttributes();
    void testOverwriteAttribute();
    void testMultipleAttributes();
    void testTypefaceAttribute();
    void testTypefaceRetainBalance();
    void testUnknownAttributeType();
    void testListOutlivesText();
    void testRunAttributeValues();
    void testParagraphAttributeValues();
    void testParagraphAttributesCoverParagraphs();
    void testEqualParagraphAttributesMerge();
    void testReplacementAttribute();
    void testReplacementRetainBalance();
    void testForegroundColorAttribute();
    void testDecorationAttributes();
    void testUserDataAttribute();
    void testRegisterAfterTypesetter();
};

}

#endif
